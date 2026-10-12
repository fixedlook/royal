// Live wire — host-portable aggregation core (moved verbatim from
// netlify/functions/news.mjs 2026-10-12 so identical logic serves both hosts).
// Keys (if any) live ONLY in host env vars; they are never echoed or logged.
// Normalizes to { items: [{id,title,url,source,lane,ts}], meta: {generated_at, lanes} }.
// Env is injected per call because serverless runtimes differ: Netlify wrappers
// read process.env; Cloudflare Workers expose context.env instead.

const TTL_MS = 30_000;
// Descriptive UA with a way to contact the operator — SEC fair-access policy
// requires exactly this. UPDATE when the operator's email becomes available.
const UA = "royal-news/0.4 (news aggregator; contact via https://github.com/fixedlook/royal)";

const LANES = [
  { lane: "wire", name: "StockTitan", kind: "rss", url: "https://www.stocktitan.net/rss/", limit: 40 },
  { lane: "newswire-official", name: "Federal Reserve", kind: "rss", url: "https://www.federalreserve.gov/feeds/press_all.xml", limit: 10 },
  { lane: "macro-official", name: "BLS", kind: "rss", url: "https://www.bls.gov/feed/bls_latest.rss", limit: 10 },
  { lane: "macro-official", name: "ECB", kind: "rss", url: "https://www.ecb.europa.eu/rss/press.html", limit: 10 },
  { lane: "filings", name: "SEC EDGAR 8-K", kind: "rss", url: "https://www.sec.gov/cgi-bin/browse-edgar?action=getcurrent&type=8-K&output=atom", limit: 15 },
  { lane: "social-delayed", name: "Truth Social (CNN archive, delayed)", kind: "cnn", url: "https://ix.cnn.io/data/truth-social/truth_archive.json", limit: 10, maxAgeHours: 24 },
];

// --- tiny RSS/Atom parser (same logic class as the spike validator) ---
function parseRssItems(xml) {
  if (typeof xml !== "string") return [];
  return [...xml.matchAll(/<(item|entry)[\s>]([\s\S]*?)<\/\1>/g)].map(([, , body]) => {
    const grab = (re) => {
      const m = body.match(re);
      return m ? m[m.length - 1].replace(/<!\[CDATA\[|\]\]>/g, "").trim() : "";
    };
    const link = grab(/<link[^>]*>([\s\S]*?)<\/link>/i) || grab(/<link[^>]*href="([^"]+)"/i);
    const dateRaw = grab(/<(pubDate|published|updated|dc:date)[^>]*>([\s\S]*?)?<\/\1>/i);
    return { title: grab(/<title[^>]*>([\s\S]*?)<\/title>/i), url: link, dateRaw };
  });
}

const hash26 = (s) => { let h = 5381; for (const c of s) h = ((h * 33) ^ c.charCodeAt(0)) >>> 0; return h.toString(36); };
const stripHtml = (s) => s.replace(/<[^>]+>/g, "").replace(/\s+/g, " ").trim();
const normTitle = (s) => s.toLowerCase().replace(/[^a-z0-9]+/g, " ").trim();

async function fetchText(url) {
  const res = await fetch(url, { headers: { "user-agent": UA, accept: "application/rss+xml, application/atom+xml, application/json, */*" }, signal: AbortSignal.timeout(9_000), redirect: "follow" });
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  return { text: await res.text(), lastModified: res.headers.get("last-modified") };
}

async function laneFetch(lane, env = {}) {
  // NEWS_WIRE_BASE_URL mirrors lanes under <base>/past/<original-url> — test hook only.
  const base = env.NEWS_WIRE_BASE_URL;
  const url = base ? `${base}/past/${lane.url.replace(/^https?:\/\//, "")}` : lane.url;
  const { text } = await fetchText(url);
  if (lane.kind === "cnn") {
    const posts = JSON.parse(text);
    const cutoff = Date.now() - (lane.maxAgeHours ?? 24) * 3_600_000;
    return (Array.isArray(posts) ? posts : [])
      .filter((p) => p && (p.content || p.media?.length) && !Number.isNaN(Date.parse(p.created_at)) && Date.parse(p.created_at) >= cutoff)
      .slice(0, lane.limit)
      .map((p) => ({ id: `social-${hash26(p.url ?? p.id)}`, title: p.content ? stripHtml(p.content).slice(0, 220) : "[media post]", url: p.url, source: lane.name, lane: lane.lane, ts: new Date(p.created_at).toISOString() }));
  }
  return parseRssItems(text)
    .filter((i) => i.title && i.url && !Number.isNaN(Date.parse(i.dateRaw)))
    .slice(0, lane.limit)
    .map((i) => ({ id: `${lane.lane}-${hash26(i.url)}`, title: stripHtml(i.title).slice(0, 220), url: i.url, source: lane.name, lane: lane.lane, ts: new Date(Date.parse(i.dateRaw)).toISOString() }));
}

async function finnhubLane(env = {}) {
  const token = env.FINNHUB_TOKEN;
  if (!token) return { skipped: "no FINNHUB_TOKEN env on host", items: [] };
  const base = env.FINNHUB_BASE_URL ?? "https://finnhub.io";
  const res = await fetch(`${base}/api/v1/news?category=general`, { headers: { "user-agent": UA, "X-Finnhub-Token": token, accept: "application/json" }, signal: AbortSignal.timeout(9_000) });
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  const items = await res.json();
  return {
    items: (Array.isArray(items) ? items : [])
      .filter((i) => i && i.headline && i.url && Number.isInteger(i.datetime))
      .slice(0, 30)
      .map((i) => ({ id: `fh-${hash26(i.url)}`, title: stripHtml(i.headline).slice(0, 220), url: i.url, source: i.source || "Finnhub", lane: "newswire", ts: new Date(i.datetime * 1000).toISOString() })),
  };
}

export async function wireHandler(env = {}, request = null) {
  // Safe ops endpoint: booleans only, never env values. Lets the owner verify
  // Secret placement (e.g. /api/news?debug=newsenv) without exposing anything.
  if (request) {
    const q = new URL(request.url).searchParams;
    if (q.get("debug") === "newsenv") {
      return Response.json({
        finnhub_token_configured: Boolean(env.FINNHUB_TOKEN),
        generated_at: new Date().toISOString(),
      });
    }
  }

  const cache = globalThis.__royalWireCache;
  if (cache && Date.now() - cache.at < TTL_MS) return Response.json(cache.payload, { headers: { "x-wire-cache": "hit" } });

  const lanesStatus = [];
  const tasks = [
    ...LANES.map((lane) => ({ name: lane.name, lane: lane.lane, run: () => laneFetch(lane, env) })),
    { name: "Finnhub general", lane: "newswire", run: () => finnhubLane(env) },
  ];
  const settled = await Promise.allSettled(tasks.map((t) => t.run()));

  const items = [];
  const seenTitles = new Set();
  settled.forEach((r, idx) => {
    const task = tasks[idx];
    if (r.status === "rejected") { lanesStatus.push({ lane: task.lane, name: task.name, ok: false, count: 0, error: String(r.reason?.message ?? r.reason).slice(0, 80) }); return; }
    const laneItems = Array.isArray(r.value) ? r.value : r.value.items;
    const skipped = Array.isArray(r.value) ? undefined : r.value.skipped;
    if (skipped) { lanesStatus.push({ lane: task.lane, name: task.name, ok: false, count: 0, skipped }); return; }
    let added = 0;
    for (const item of laneItems) {
      const key = normTitle(item.title);
      if (seenTitles.has(key)) continue;
      seenTitles.add(key);
      items.push(item);
      added += 1;
    }
    lanesStatus.push({ lane: task.lane, name: task.name, ok: true, count: added });
  });
  items.sort((a, b) => Date.parse(b.ts) - Date.parse(a.ts));

  const payload = { items: items.slice(0, 60), meta: { generated_at: new Date().toISOString(), ttl_seconds: TTL_MS / 1000, lanes: lanesStatus, scored: false } };
  globalThis.__royalWireCache = { at: Date.now(), payload };
  return Response.json(payload, { headers: { "x-wire-cache": "miss" } });
}

export const __internals = { TTL_MS, parseRssItems, normTitle, hash26 };
