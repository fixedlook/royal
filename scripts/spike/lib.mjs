// Pure validators for provider spike checks.
// Each validator returns [{name, ok, detail}] — no network, no secrets.
// The required fields come from docs/scoring-and-data-plan.md, section 3.

export function check(name, ok, detail = "", warn = false) {
  return { name, ok: Boolean(ok), warn: Boolean(warn), detail: String(detail) };
}

// A WARN is a measured fact that shapes design decisions — not an error.
export function warn(name, detail = "") {
  return check(name, false, detail, true);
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
  out.push(
    minAge !== null && minAge < 60 * 60
      ? check("news: newest item under 60 min old (live latency)", true, `newest is ${(minAge / 60).toFixed(0)}m old`)
      : warn(
        `news: newest item older than 60 min — ${minAge === null ? "no parseable ages" : `${(minAge / 60).toFixed(0)}m — free 'general' is a thin top-news lane, not a wire; wire flow comes from StockTitan/RSS per plan §3`}`,
      ),
  );
  out.push(check(
    "news: batch shape (informational)",
    true,
    maxAge === null ? "n/a" : `${items.length} items across ${(maxAge / 3600).toFixed(1)}h ≈ ${(items.length / Math.max(maxAge / 86400, 0.04)).toFixed(0)}/day`,
  ));
  return out;
}

// Per-lane scan across Finnhub categories + per-symbol company-news windows.
// lanes: [{name, items}] — records which free lanes are actually dense/fresh.
export function validateFinnhubLaneScan(lanes, now = Math.floor(Date.now() / 1000)) {
  const out = [];
  const fresh = [];
  for (const lane of lanes) {
    if (!Array.isArray(lane.items) || lane.items.length === 0) {
      out.push(warn(`lane ${lane.name}: no items returned`));
      continue;
    }
    const ages = lane.items.map((i) => now - i.datetime).filter((a) => Number.isFinite(a) && a >= 0);
    const minAge = ages.length ? Math.min(...ages) : null;
    const freshMin = minAge === null ? null : Math.round(minAge / 60);
    if (freshMin !== null && freshMin < 60) fresh.push(lane.name);
    out.push(check(
      `lane ${lane.name}: newest ${freshMin === null ? "n/a" : `${freshMin}m`} old (${lane.items.length} items) — informational`,
      true,
    ));
  }
  const dense = lanes.filter((l) => Array.isArray(l.items) && l.items.length >= 50).map((l) => l.name);
  out.push(
    fresh.length > 0
      ? check("at least one lane fresh (<60m head)", true, fresh.join(", "))
      : warn("NO lane had a sub-60m head — free Finnhub heads are stale across the board; the live wire role belongs to StockTitan/RSS, Finnhub serves per-symbol depth"),
  );
  if (dense.length > 0) out.push(check("dense lanes (>=50 items/window)", true, dense.join(", ")));
  return out;
}

export function validateFinnhubCompanyNews(items, windowDays = 90, now = Math.floor(Date.now() / 1000)) {
  const out = [];
  out.push(check("company-news: returns items", Array.isArray(items) && items.length > 0, `${items?.length ?? 0} items`));
  if (!Array.isArray(items) || items.length === 0) return out;
  const earliest = Math.min(...items.filter((i) => isSecondPrecisionUnix(i.datetime)).map((i) => i.datetime));
  // Tail depth decided by validateFinnhubArchiveProbe; here it is informational.
  out.push(Number.isFinite(earliest) && earliest <= now - 60 * DAY
    ? check(`company-news: archive depth proven (earliest item >60d old within a ${windowDays}d window)`, true, `earliest is ${((now - earliest) / DAY).toFixed(0)}d old`)
    : warn(`company-news: ${windowDays}d window served only ~${Number.isFinite(earliest) ? ((now - earliest) / DAY).toFixed(0) : "?"}d of tail — see archive probe for the depth verdict`),
  );
  const perDay = items.length / Math.max((now - (Number.isFinite(earliest) ? earliest : now)) / DAY, 0.5);
  out.push(check("company-news: observed density (informational)", true, `${items.length} items, ≈${perDay.toFixed(0)}/day`));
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
  const gotItems = Array.isArray(items) && items.length > 0;
  out.push(gotItems
    ? check("company-news: archive probe verdict — deep archive confirmed (paginate day-by-day for backfill)", true, `${items.length} items in a ~1-year-old window`)
    : warn("company-news: archive probe verdict — free tier is RECENT-ONLY (0 items in a ~1-year-old window); historical evaluation corpus must be accumulated or sourced elsewhere"),
  );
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
    "cnn-truth-archive: backfill corpus depth",
    posts.length >= 10_000,
    `${posts.length} posts on file`,
  ));
  const lastModAge = lastModifiedMs === null ? null : nowMs - lastModifiedMs;
  out.push(lastModAge !== null && lastModAge <= 15 * 60_000
    ? check("cnn-truth-archive: live cadence (HTTP Last-Modified ≤ 15 min)", true, `refreshed ${(lastModAge / 60_000).toFixed(1)} min ago`)
    : warn(`cnn-truth-archive: last refreshed ${lastModAge === null ? "unknown" : `${(lastModAge / 60_000).toFixed(0)} min`} ago — NOT a live lane today; use as backfill corpus, gated relay decision covers the live presidential lane`),
  );
  return out;
}

export function summarize(provider, checks) {
  const failures = checks.filter((c) => !c.ok && !c.warn);
  const warnings = checks.filter((c) => c.warn);
  return { provider, when: new Date().toISOString(), pass: failures.length === 0, warnings: warnings.length, checks };
}

