// End-to-end spike test against local mock servers — proves the whole runner
// (env loading, HTTP, validators, report files, exit codes) without real keys.
import test from "node:test";
import assert from "node:assert/strict";
import http from "node:http";
import { execFile } from "node:child_process";
import { promisify } from "node:util";
import { readFileSync, rmSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const execFileP = promisify(execFile);
const HERE = dirname(fileURLToPath(import.meta.url));
const SPIKE = join(HERE, "spike.mjs");
const OUTDIR = join(HERE, "out");

const now = Math.floor(Date.now() / 1000);
const json = (res, payload, status = 200) => {
  res.writeHead(status, { "content-type": "application/json", "x-ratelimit-remaining": "59" });
  res.end(JSON.stringify(payload));
};

const finnhubApp = http.createServer((req, res) => {
  const u = new URL(req.url, "http://x");
  if (u.pathname === "/api/v1/news") {
    return json(res, [1, 2, 3].map((i) => ({
      category: "general", datetime: now - i * 300, headline: `H${i}`, id: i,
      image: "", related: "", source: ["Reuters", "Bloomberg", "Dow Jones"][i - 1], summary: "s", url: `https://ex.co/${i}`,
    })));
  }
  if (u.pathname === "/api/v1/company-news") {
    return json(res, [{ id: 9, datetime: now - 80 * 86400, headline: "old", source: "Reuters", url: "https://ex.co/old" }]);
  }
  if (u.pathname === "/api/v1/calendar/earnings") {
    return json(res, { earningsCalendar: [
      { date: "2026-10-20", symbol: "AAPL", epsEstimate: 1.7, revenueEstimate: 9e10 },
      { date: "2026-10-21", symbol: "MSFT", epsEstimate: 3.1, revenueEstimate: 6.5e10 },
    ] });
  }
  if (u.pathname === "/api/v1/calendar/economic") return json(res, { error: "no" }, 403);
  res.writeHead(404); res.end();
});

const marketauxApp = http.createServer((req, res) => {
  const u = new URL(req.url, "http://x");
  if (u.pathname === "/v1/news/all") {
    return json(res, {
      meta: { found: 1200, returned: 2, limit: 3, page: 1 },
      data: [
        { uuid: "a", title: "t", url: "https://x.co/a", source: "reuters.com", language: "en", published_at: "2026-10-12T09:30:00.000000Z", entities: [{ symbol: "AAPL", name: "Apple", sentiment_score: 0.3 }] },
        { uuid: "b", title: "t2", url: "https://x.co/b", source: "cnbc.com", language: "en", published_at: "2026-10-12T09:31:00.000000Z", entities: [{ symbol: "AAPL", name: "Apple", sentiment_score: -0.2 }] },
      ],
    });
  }
  if (u.pathname === "/v1/entity/search") return json(res, { meta: { found: 1 }, data: [{ symbol: "AAPL", name: "Apple Inc" }] });
  res.writeHead(404); res.end();
});

const rssApp = http.createServer((req, res) => {
  const u = new URL(req.url, "http://x");
  if (u.pathname.endsWith(".json")) {
    // Real CNN shape: root is an ARRAY of posts. Deliberately STALE last-modified
    // (2h) — the cadence check must degrade to an advisory warning, not a failure.
    const n = 10_001;
    const posts = Array.from({ length: n }, (_, i) => ({
      id: String(n - i), created_at: new Date(Date.now() - 5 * 60_000 - i * 60_000).toISOString(), content: "p",
    }));
    res.writeHead(200, { "content-type": "application/json", "last-modified": new Date(Date.now() - 2 * 3600_000).toUTCString() });
    return res.end(JSON.stringify(posts));
  }
  res.writeHead(200, { "content-type": "application/rss+xml" });
  res.end(`<rss><channel><item><title>Fixture headline</title><link>https://fed.co/1</link><pubDate>Mon, 12 Oct 2026 14:00:00 +0000</pubDate></item></channel></rss>`);
});

async function listen(app) {
  await new Promise((r) => app.listen(0, "127.0.0.1", r));
  return `http://127.0.0.1:${app.address().port}`;
}

test("spike runner passes end-to-end against mocks", { timeout: 60_000 }, async () => {
  const finnhubBase = await listen(finnhubApp);
  const marketauxBase = await listen(marketauxApp);
  const rssBase = await listen(rssApp);
  const env = {
    ...process.env,
    FINNHUB_TOKEN: "mock-token", MARKETAUX_TOKEN: "mock-token",
    FINNHUB_BASE_URL: finnhubBase, MARKETAUX_BASE_URL: marketauxBase, RSS_BASE_URL: rssBase,
    PATH: process.env.PATH,
  };
  try {
    for (const provider of ["finnhub", "marketaux", "rss"]) {
      const { stdout } = await execFileP(process.execPath, [SPIKE, provider], { env, timeout: 30_000 });
      assert.match(stdout, new RegExp(`${provider} — PASS`), `expected ${provider} to pass:\n${stdout}`);
      const report = JSON.parse(readFileSync(join(OUTDIR, `${provider}.json`), "utf8"));
      assert.equal(report.pass, true, JSON.stringify(report.checks, null, 2));
      const keys = report.checks.map((c) => Object.values(c).join(" ")).join("\n");
      assert.ok(!keys.includes("mock-token"), "report must never contain tokens");
    }
    // Warn semantics proven end-to-end: stale CNN cadence degraded to advisory,
    // suite still PASSED and carried the warning through to the report.
    const rssReport = JSON.parse(readFileSync(join(OUTDIR, "rss.json"), "utf8"));
    assert.ok(rssReport.warnings >= 1, "expected at least one advisory warning in rss report");
    assert.ok(rssReport.checks.some((c) => c.warn && c.name.includes("NOT a live lane")));
    const finnhubReport = JSON.parse(readFileSync(join(OUTDIR, "finnhub.json"), "utf8"));
    assert.match(finnhubReport.checks.some((c) => c.name.includes("at least one lane fresh")) ? "yes" : "no", /yes/, "lane scan verdict recorded");
  } finally {
    finnhubApp.close(); marketauxApp.close(); rssApp.close();
    rmSync(OUTDIR, { recursive: true, force: true });
  }
});
