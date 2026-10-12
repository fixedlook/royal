import test from "node:test";
import assert from "node:assert/strict";
import {
  validateFinnhubNews, validateFinnhubCompanyNews, validateFinnhubEarnings, validateFinnhubArchiveProbe,
  validateFinnhubLaneScan,
  validateMarketauxNews, validateMarketauxEntitySearch,
  validateRss, parseRssItems, validateCnnArchive,
} from "./lib.mjs";

const now = Math.floor(Date.now() / 1000);
const noHardFails = (checks) => checks.every((c) => c.ok || c.warn);

const goodFinnhubNews = [
  { id: 1, category: "general", datetime: now - 60, headline: "A x", source: "Reuters", summary: "s", url: "https://ex.co/1" },
  { id: 2, category: "general", datetime: now - 120, headline: "B x", source: "Bloomberg", summary: "s", url: "https://ex.co/2" },
  { id: 3, category: "general", datetime: now - 180, headline: "C x", source: "Dow Jones", summary: "s", url: "https://ex.co/3" },
];
const allOk = (checks) => checks.every((c) => c.ok);

test("finnhub news validator passes on healthy payload", () => {
  assert.ok(allOk(validateFinnhubNews(goodFinnhubNews, now)));
});

test("finnhub news: a long weekend tail is fine; a stale head is advisory-only", () => {
  const weekend = [...goodFinnhubNews, { id: 4, datetime: now - 91 * 3600, headline: "old", source: "AP", url: "https://x.co/4", summary: "s", category: "general" }];
  assert.ok(allOk(validateFinnhubNews(weekend, now)), "fresh head + old tail should pass (span is informational)");
  const stale = goodFinnhubNews.map((i) => ({ ...i, datetime: now - 3 * 3600 }));
  const staleChecks = validateFinnhubNews(stale, now);
  assert.ok(noHardFails(staleChecks), "stale head is a warning, not a failure");
  assert.ok(staleChecks.some((c) => c.warn), "warning recorded for the thin lane");
});

test("finnhub lane scan: fresh lanes pass; all-stale lanes warn (not fail)", () => {
  const mixed = [
    { name: "forex", items: [{ datetime: now - 600 }] },
    { name: "general", items: [{ datetime: now - 5 * 3600 }] },
  ];
  assert.ok(allOk(validateFinnhubLaneScan(mixed, now)));
  const allStale = [
    { name: "forex", items: [{ datetime: now - 5 * 3600 }] },
    { name: "crypto", items: [{ datetime: now - 9 * 3600 }] },
  ];
  const checks = validateFinnhubLaneScan(allStale, now);
  assert.ok(noHardFails(checks) && checks.some((c) => c.warn && c.name.includes("NO lane")));
  assert.ok(validateFinnhubLaneScan([{ name: "empty", items: [] }], now).some((c) => c.warn));
});

test("finnhub news validator flags missing source and duplicate ids", () => {
  const bad = [
    { id: 1, datetime: now, headline: "A", source: "", url: "https://x.co/1" },
    { id: 1, datetime: now, headline: "B", source: "x", url: "https://x.co/2" },
    { id: 2, datetime: now, headline: "C", source: "y", url: "https://x.co/3" },
  ];
  const checks = validateFinnhubNews(bad, now);
  assert.equal(checks.find((c) => c.name.includes("source identity")).ok, false);
  assert.equal(checks.find((c) => c.name.includes("unique ids")).ok, false);
});

test("finnhub company-news: deep tail passes, shallow tail is advisory-only", () => {
  const deep = [{ id: 1, datetime: now - 80 * 86400, headline: "old", source: "x", url: "https://x.co" }];
  assert.ok(allOk(validateFinnhubCompanyNews(deep, 90, now)));
  const shallow = [{ id: 1, datetime: now - 10 * 86400, headline: "new", source: "x", url: "https://x.co" }];
  const checks = validateFinnhubCompanyNews(shallow, 90, now);
  assert.ok(noHardFails(checks) && checks.some((c) => c.warn && c.name.includes("tail")));
});

test("finnhub earnings requires estimates on >50% of rows", () => {
  const ok = { earningsCalendar: [
    { date: "2026-10-20", symbol: "AAPL", epsEstimate: 1.7, revenueEstimate: 90e9 },
    { date: "2026-10-21", symbol: "MSFT", epsEstimate: 3.1, revenueEstimate: null },
  ] };
  assert.ok(allOk(validateFinnhubEarnings(ok)));
  const empty = { earningsCalendar: [{ date: "2026-10-20", symbol: "AAPL", epsEstimate: null, revenueEstimate: null }] };
  assert.ok(!allOk(validateFinnhubEarnings(empty)));
});

const marketauxPayload = {
  meta: { found: 1200, returned: 3, limit: 3, page: 1 },
  data: [
    { uuid: "a", title: "t", url: "https://x.co/a", source: "reuters.com", language: "en", published_at: "2026-10-12T09:30:00.000000Z", entities: [{ symbol: "AAPL", name: "Apple", sentiment_score: 0.32 }] },
    { uuid: "b", title: "t2", url: "https://x.co/b", source: "cnbc.com", language: "en", published_at: "2026-10-12T09:31:00.000000Z", entities: [{ symbol: "AAPL", name: "Apple", sentiment_score: -0.1 }] },
  ],
};

test("marketaux news validator passes on healthy payload", () => {
  assert.ok(allOk(validateMarketauxNews(marketauxPayload)));
});

test("marketaux validator flags bad timestamps/sentiment", () => {
  const bad = { meta: { found: 1, returned: 1, limit: 3, page: 1 }, data: [
    { title: "t", url: "https://x.co", source: "s", published_at: "yesterday", entities: [{ symbol: "AAPL", sentiment_score: 2 }] },
  ] };
  const checks = validateMarketauxNews(bad);
  assert.equal(checks.find((c) => c.name.includes("timestamps")).ok, false);
  assert.equal(checks.find((c) => c.name.includes("sentiment_score")).ok, false);
});

test("marketaux entity search validator", () => {
  assert.ok(allOk(validateMarketauxEntitySearch({ data: [{ symbol: "AAPL", name: "Apple Inc" }] })));
  assert.ok(!allOk(validateMarketauxEntitySearch({ data: [{ symbol: "" }] })));
});

test("rss parser handles rss + atom, validator enforces timestamps", () => {
  const rss = `<rss><channel>
    <item><title>Fed holds rates</title><link>https://fed.co/1</link><pubDate>Mon, 12 Oct 2026 14:00:00 +0000</pubDate></item>
    <item><title>Second headline</title><link>https://fed.co/2</link><pubDate>Mon, 12 Oct 2026 14:05:00 +0000</pubDate></item>
  </channel></rss>`;
  assert.equal(parseRssItems(rss).length, 2);
  assert.ok(allOk(validateRss(rss, "fixture")));

  const atom = `<feed><entry><title>8-K filed</title><link href="https://sec.gov/x"/><published>2026-10-12T14:00:00Z</published></entry></feed>`;
  const items = parseRssItems(atom);
  assert.equal(items.length, 1);
  assert.equal(items[0].link, "https://sec.gov/x");
  assert.ok(allOk(validateRss(atom, "atom")));
});

test("finnhub archive probe: deep = pass, recent-only = advisory warning with the verdict", () => {
  assert.ok(allOk(validateFinnhubArchiveProbe([{ id: 1 }])));
  const empty = validateFinnhubArchiveProbe([]);
  assert.ok(noHardFails(empty) && empty.every((c) => c.warn) && empty[0].name.includes("RECENT-ONLY"));
});

test("cnn truth-social archive validator (real shape: root array)", () => {
  const t = Date.now();
  const mkCorpus = (n, newestAgeMs) => Array.from({ length: n }, (_, i) => ({
    id: String(n - i), created_at: new Date(t - newestAgeMs - i * 60_000).toISOString(), content: `p${i}`,
  }));
  const corpus = mkCorpus(10_001, 4 * 3600_000); // 10k posts, newest 4h old (quiet hours)
  const freshFile = t - 3 * 60_000;
  // quiet-hours posts + freshly refreshed file + real corpus => full pass
  assert.ok(allOk(validateCnnArchive(corpus, freshFile, t)));
  // stale file => cadence becomes an advisory warning, not a failure
  const stale = validateCnnArchive(corpus, t - 2 * 3600_000, t);
  assert.ok(noHardFails(stale) && stale.some((c) => c.warn && c.name.includes("NOT a live lane")));
  // tiny corpus fails the backfill-depth check (hard)
  const tiny = mkCorpus(3, 60_000);
  assert.ok(!validateCnnArchive(tiny, freshFile, t).find((c) => c.name.includes("corpus")).ok);
  // object shape still tolerated; garbage fails hard
  assert.ok(allOk(validateCnnArchive({ posts: corpus }, freshFile, t)));
  assert.ok(!validateCnnArchive({ error: "nope" }, freshFile, t)[0].ok);
});
