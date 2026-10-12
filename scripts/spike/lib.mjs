// Pure validators for provider spike checks.
// Each validator returns [{name, ok, detail}] — no network, no secrets.
// The required fields come from docs/scoring-and-data-plan.md, section 3.

export function check(name, ok, detail = "") {
  return { name, ok: Boolean(ok), detail: String(detail) };
}

const DAY = 86400;

function isSecondPrecisionUnix(v) {
  return Number.isInteger(v) && v > 1_000_000_000;
}

export function validateFinnhubNews(items, now = Math.floor(Date.now() / 1000)) {
  const out = [];
  out.push(check("news: returns items", Array.isArray(items) && items.length > 0, `${items?.length ?? 0} items`));
  if (!Array.isArray(items) || items.length === 0) return out;
  out.push(check(
    "news: headline on every item",
    items.every((i) => typeof i.headline === "string" && i.headline.length > 0),
  ));
  out.push(check(
    "news: source identity on every item",
    items.every((i) => typeof i.source === "string" && i.source.length > 0),
  ));
  out.push(check(
    "news: article URL on every item",
    items.every((i) => /^https?:\/\//.test(i.url ?? "")),
  ));
  const badTs = items.filter((i) => !isSecondPrecisionUnix(i.datetime)).length;
  out.push(check("news: second-precision timestamps", badTs === 0, `${badTs} bad of ${items.length}`));
  const ids = new Set(items.map((i) => i.id));
  out.push(check("news: unique ids (dedupe key)", ids.size === items.length, `${ids.size} unique of ${items.length}`));
  const sources = new Set(items.map((i) => i.source));
  out.push(check(
    "news: at least 3 distinct sources (clustering usable)",
    sources.size >= 3,
    `${sources.size} distinct: ${[...sources].slice(0, 6).join(", ")}`,
  ));
  const ages = items.map((i) => now - i.datetime).filter((a) => a >= 0);
  const maxAge = ages.length ? Math.max(...ages) : null;
  const minAge = ages.length ? Math.min(...ages) : null;
  out.push(check(
    "news: newest item under 120 min old (live latency)",
    minAge !== null && minAge < 120 * 60,
    minAge === null ? "no parseable ages" : `newest is ${(minAge / 60).toFixed(0)}m old`,
  ));
  out.push(check(
    "news: batch span (informational; weekends span days)",
    true,
    maxAge === null ? "n/a" : `${items.length} items across ${(maxAge / 3600).toFixed(1)}h`,
  ));
  return out;
}

export function validateFinnhubCompanyNews(items, windowDays = 90, now = Math.floor(Date.now() / 1000)) {
  const out = [];
  out.push(check("company-news: returns items", Array.isArray(items) && items.length > 0, `${items?.length ?? 0} items`));
  if (!Array.isArray(items) || items.length === 0) return out;
  const earliest = Math.min(...items.filter((i) => isSecondPrecisionUnix(i.datetime)).map((i) => i.datetime));
  // Depth proof: data reaches at least 60 days back inside the requested window.
  out.push(check(
    `company-news: archive depth proven (earliest item >${60}d old within a ${windowDays}d window)`,
    Number.isFinite(earliest) && earliest <= now - 60 * DAY,
    Number.isFinite(earliest) ? `earliest is ${((now - earliest) / DAY).toFixed(0)}d old` : "no timestamps",
  ));
  out.push(check(
    "company-news: url + source on every item",
    items.every((i) => /^https?:\/\//.test(i.url ?? "") && (i.source ?? "").length > 0),
  ));
  return out;
}

export function validateFinnhubEarnings(payload) {
  const out = [];
  const rows = payload?.earningsCalendar;
  out.push(check("earnings: calendar array present", Array.isArray(rows), Array.isArray(rows) ? `${rows.length} rows` : "missing"));
  if (!Array.isArray(rows) || rows.length === 0) return out;
  const withEst = rows.filter((r) => r.epsEstimate != null || r.revenueEstimate != null).length;
  out.push(check(
    "earnings: consensus estimates present (>50% of rows)",
    withEst > 0 && withEst > rows.length / 2,
    `${withEst} of ${rows.length} rows have estimates`,
  ));
  out.push(check(
    "earnings: every row has date + symbol",
    rows.every((r) => typeof r.date === "string" && typeof r.symbol === "string"),
  ));
  return out;
}

export function validateMarketauxNews(payload) {
  const out = [];
  const data = payload?.data;
  out.push(check("news: data array present", Array.isArray(data), Array.isArray(data) ? `${data.length} articles` : "missing"));
  if (!Array.isArray(data) || data.length === 0) return out;
  out.push(check("news: meta budget counter present", payload?.meta && payload.meta.found != null && payload.meta.limit != null));
  const badTs = data.filter((a) => !/\d{2}:\d{2}:\d{2}/.test(a.published_at ?? "") || Number.isNaN(Date.parse(a.published_at))).length;
  out.push(check("news: second-precision ISO timestamps", badTs === 0, `${badTs} bad of ${data.length}`));
  const missingEntities = data.filter((a) => !Array.isArray(a.entities)).length;
  out.push(check("news: entity tagging present on every article", missingEntities === 0));
  const tagged = data.flatMap((a) => a.entities ?? []);
  if (tagged.length > 0) {
    out.push(check(
      "news: entities carry symbol",
      tagged.every((e) => typeof e.symbol === "string" && e.symbol.length > 0),
      `${new Set(tagged.map((e) => e.symbol)).size} distinct symbols`,
    ));
    out.push(check(
      "news: sentiment_score within [-1, 1] (extraction hint only)",
      tagged.every((e) => typeof e.sentiment_score === "number" && e.sentiment_score >= -1 && e.sentiment_score <= 1),
    ));
  }
  out.push(check("news: source + url on every article", data.every((a) => (a.source ?? "").length > 0 && /^https?:\/\//.test(a.url ?? ""))));
  return out;
}

export function validateMarketauxEntitySearch(payload) {
  const out = [];
  const data = payload?.data;
  out.push(check("entity/search: data array present", Array.isArray(data), Array.isArray(data) ? `${data.length} entities` : "missing"));
  if (!Array.isArray(data) || data.length === 0) return out;
  out.push(check(
    "entity/search: symbol + name on every entity",
    data.every((e) => (e.symbol ?? "").length > 0 && (e.name ?? "").length > 0),
  ));
  return out;
}

// --- tiny zero-dep RSS/Atom parser (spike adequacy; the real pipeline uses a proper parser) ---
export function parseRssItems(xml) {
  if (typeof xml !== "string" || xml.length === 0) return [];
  const blocks = [...xml.matchAll(/<(item|entry)[\s>]([\s\S]*?)<\/\1>/g)];
  return blocks.map(([, , body]) => {
    const grab = (re) => {
      const m = body.match(re);
      // last capture group = inner content (some tag regexes capture the tag name first)
      return m ? m[m.length - 1].replace(/<!\[CDATA\[|\]\]>/g, "").trim() : "";
    };
    return {
      title: grab(/<title[^>]*>([\s\S]*?)<\/title>/i),
      link: grab(/<link[^>]*>([\s\S]*?)<\/link>/i) || grab(/<link[^>]*href="([^"]+)"/i),
      pubDate: grab(/<(pubDate|published|updated|dc:date)[^>]*>([\s\S]*?)?<\/\1>/i)
        .split(" ")
        .filter((x) => x.length > 0)
        .join(" "),
    };
  });
}

export function validateRss(xml, feedName = "feed") {
  const items = parseRssItems(xml);
  const out = [check(`${feedName}: items parsed`, items.length > 0, `${items.length} items`)];
  if (items.length === 0) return out;
  out.push(check(
    `${feedName}: title + link + parseable timestamp on every item`,
    items.every((i) => i.title.length > 0 && i.link.length > 0 && !Number.isNaN(Date.parse(i.pubDate))),
    items[0]?.pubDate ? `latest: ${items[0].pubDate}` : "",
  ));
  return out;
}

export function validateFinnhubArchiveProbe(items) {
  const out = [];
  out.push(check(
    "company-news: free archive probe (a window ~1 year old returns data)",
    Array.isArray(items) && items.length > 0,
    Array.isArray(items)
      ? `${items.length} items in old window — ${items.length > 0 ? "deep archive confirmed; the 5-day tail earlier means per-call caps, so paginate day-by-day for backfill" : "empty: free tier is recent-only; plan must source backfill elsewhere"}`
      : "no response array",
  ));
  return out;
}

export function validateCnnArchive(json, lastModifiedMs = null, nowMs = Date.now()) {
  const out = [];
  // Ground truth (verified 2026-10-12): root is an ARRAY of posts. Stay tolerant
  // in case it ever switches back to an object containing a posts array.
  let posts = null;
  if (Array.isArray(json)) posts = json;
  else if (json && typeof json === "object") {
    for (const v of Object.values(json)) {
      if (Array.isArray(v) && v.length > 0 && v[0] && v[0].created_at != null) { posts = v; break; }
    }
  }
  out.push(check(
    "cnn-truth-archive: JSON parses and contains posts",
    Array.isArray(posts) && posts.length > 0 && posts.every((p) => p.id != null && !Number.isNaN(Date.parse(p.created_at))),
    posts ? `${posts.length} posts, root ${Array.isArray(json) ? "array" : "object"}` : "no post array found",
  ));
  if (!posts) return out;
  const latest = Math.max(...posts.map((p) => Date.parse(p.created_at)).filter((t) => !Number.isNaN(t)));
  out.push(check(
    "cnn-truth-archive: newest post age (informational; quiet hours are normal)",
    true,
    Number.isFinite(latest) ? `newest post is ${((nowMs - latest) / 3_600_000).toFixed(1)}h old` : "no timestamps",
  ));
  out.push(check(
    "cnn-truth-archive: file still being refreshed (HTTP Last-Modified ≤ 15 min)",
    lastModifiedMs !== null && nowMs - lastModifiedMs <= 15 * 60_000,
    lastModifiedMs === null ? "no Last-Modified header" : `refreshed ${((nowMs - lastModifiedMs) / 60_000).toFixed(1)} min ago`,
  ));
  return out;
}

export function summarize(provider, checks) {
  const failures = checks.filter((c) => !c.ok);
  return { provider, when: new Date().toISOString(), pass: failures.length === 0, checks };
}
