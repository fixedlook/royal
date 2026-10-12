// Live-wire function tests: normalization, dedupe, lane failure tolerance,
// cache, 24h CNN windowing, env-gated Finnhub, and no-secret leakage.
import test from "node:test";
import assert from "node:assert/strict";
import http from "node:http";
import { execFile } from "node:child_process";
import { promisify } from "node:util";
import { mkdtempSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const execFileP = promisify(execFile);
const now = Date.now();
const newsModuleUrl = new URL("../../netlify/functions/news.mjs", import.meta.url).pathname;
const coreModuleUrl = new URL("../../lib/news-wire-core.mjs", import.meta.url).pathname;

// debug endpoint: booleans only
test("debug=newsenv exposes booleans only, never env values", { timeout: 30_000 }, async () => {
  const driver = join(mkdtempSync(join(tmpdir(), "royal-fn-")), "debug.mjs");
  writeFileSync(driver, `import { wireHandler } from ${JSON.stringify(coreModuleUrl)};\nconst noToken = await (await wireHandler({}, new Request("https://x/api/news?debug=newsenv"))).json();\nconst withToken = await (await wireHandler({ FINNHUB_TOKEN: "mock-secret-2" }, new Request("https://x/api/news?debug=newsenv"))).json();\nconsole.log(JSON.stringify({ noToken, withToken }));`);
  const { stdout } = await execFileP(process.execPath, [driver], { env: { PATH: process.env.PATH }, timeout: 30_000 });
  const { noToken, withToken } = JSON.parse(stdout);
  assert.equal(noToken.finnhub_token_configured, false);
  assert.equal(withToken.finnhub_token_configured, true);
  assert.ok(!JSON.stringify({ noToken, withToken }).includes("mock-secret-2"), "env values are never echoed");
});

const rssFeed = (items) => `<rss><channel>${items
  .map(([title, url, date]) => `<item><title>${title}</title><link>${url}</link><pubDate>${date}</pubDate></item>`)
  .join("\n")}\n</channel></rss>`;
const recentDate = new Date(now - 12 * 60_000).toUTCString();

function startMirror(t) {
  const app = http.createServer((req, res) => {
    const send = (payload, type = "application/rss+xml") => { res.writeHead(200, { "content-type": type }); res.end(payload); };
    const u = req.url;
    if (u.includes("stocktitan.net")) {
      return send(rssFeed([
        [`Fed speaker hints at patience t${t}`, `https://st.co/a-${t}`, recentDate],
        ["Chip exports headline", `https://st.co/b-${t}`, new Date(now - 40 * 60_000).toUTCString()],
      ]));
    }
    if (u.includes("federalreserve.gov")) return send(rssFeed([["Federal Reserve issues FOMC statement", `https://fed.co/${t}`, recentDate]]));
    if (u.includes("bls.gov")) { req.socket.destroy(); return; } // lane crash → tolerance check
    if (u.includes("ecb.europa.eu")) return send(rssFeed([["ECB press release", `https://ecb.co/${t}`, new Date(now - 2 * 3600_000).toUTCString()]]));
    if (u.includes("sec.gov")) return send(rssFeed([["Acme Corp 8-K filing", `https://sec.co/${t}`, new Date(now - 30 * 60_000).toUTCString()]]));
    if (u.includes("ix.cnn.io")) {
      return send(JSON.stringify([
        { id: "a", created_at: new Date(now - 3 * 3600_000).toISOString(), content: "Fresh post within 24h", url: `https://ts.co/a-${t}`, media: [] },
        { id: "b", created_at: new Date(now - 40 * 3600_000).toISOString(), content: "TOO OLD", url: `https://ts.co/b-${t}`, media: [] },
      ]), "application/json");
    }
    res.writeHead(404); res.end();
  });
  return new Promise((resolve) => app.listen(0, "127.0.0.1", () => resolve({ app, base: `http://127.0.0.1:${app.address().port}` })));
}

// One request against the handler in a FRESH isolate (no cache carry-over),
// with env overrides — the same pattern the spike tests use.
async function callOnce(env) {
  const driver = join(mkdtempSync(join(tmpdir(), "royal-fn-")), "call.mjs");
  writeFileSync(driver, `import handler from ${JSON.stringify(newsModuleUrl)};\nconst r = await handler(); const body = await r.text(); console.log(JSON.stringify({ status: r.status, cache: r.headers.get("x-wire-cache"), body }));`);
  const { stdout } = await execFileP(process.execPath, [driver], {
    env: { PATH: process.env.PATH, NEWS_WIRE_BASE_URL: env.NEWS_WIRE_BASE_URL, FINNHUB_TOKEN: env.FINNHUB_TOKEN ?? "", FINNHUB_BASE_URL: env.FINNHUB_BASE_URL ?? "" },
    timeout: 30_000,
  });
  const parsed = JSON.parse(stdout);
  return { ...parsed, json: JSON.parse(parsed.body) };
}

test("live wire aggregates lanes, dedupes, tolerates a crashed lane, filters old CNN posts", { timeout: 60_000 }, async () => {
  const t = Date.now();
  const { app, base } = await startMirror(t);
  try {
    const { status, cache, json } = await callOnce({ NEWS_WIRE_BASE_URL: base });
    assert.equal(status, 200);
    assert.equal(cache, "miss");
    assert.ok(Array.isArray(json.items) && json.items.length === 6, `expected 6 items, got ${json.items.length}: ${json.items.map((i) => i.title).join(" | ")}`);
    assert.equal(json.items.some((i) => i.title === "TOO OLD"), false, "CNN window excludes posts older than 24h");
    const blsLane = json.meta.lanes.find((l) => l.name === "BLS");
    assert.ok(!blsLane.ok, "crashed lane recorded as not-ok without killing the payload");
    assert.ok(json.meta.lanes.find((l) => l.name === "Finnhub general").skipped.includes("no FINNHUB_TOKEN"), "finnhub lane skipped without env");
    const ts = json.items.map((i) => Date.parse(i.ts));
    assert.deepEqual(ts, [...ts].sort((a, b) => b - a), "sorted newest first");
    const norm = json.items.map((i) => i.title.toLowerCase());
    assert.equal(new Set(norm).size, norm.length, "no duplicate titles");
    for (const i of json.items) assert.ok(i.url && i.ts && i.source && i.lane && i.id, "normalized fields present");
    assert.ok(!JSON.stringify(json).includes("mock-secret"), "never echoes a token");
  } finally { app.close(); }
});

test("finnhub lane merges only when env is set; in-memory cache serves repeats", { timeout: 60_000 }, async () => {
  const t = Date.now();
  const { app, base } = await startMirror(t + 1);
  const finnhubApp = http.createServer((req, res) => {
    res.writeHead(200, { "content-type": "application/json" });
    res.end(JSON.stringify([{ id: 1, datetime: Math.floor(now / 1000) - 120, headline: `Wire flash ${t}`, source: "Reuters", summary: "", url: `https://fh.co/${t}` }]));
  });
  await new Promise((r) => finnhubApp.listen(0, "127.0.0.1", r));
  const fhBase = `http://127.0.0.1:${finnhubApp.address().port}`;
  try {
    const { json } = await callOnce({ NEWS_WIRE_BASE_URL: base, FINNHUB_TOKEN: "mock-secret", FINNHUB_BASE_URL: fhBase });
    const fh = json.items.find((i) => i.lane === "newswire");
    assert.ok(fh, "finnhub item merged when token present");
    assert.equal(fh.source, "Reuters");
    assert.ok(!JSON.stringify(json).includes("mock-secret"), "never echoes a token");

    const driver = join(mkdtempSync(join(tmpdir(), "royal-fn-")), "twice.mjs");
    writeFileSync(driver, `import handler from ${JSON.stringify(newsModuleUrl)};\nconst a = await handler(); await a.text(); const b = await handler(); console.log(JSON.stringify({ a: a.headers.get("x-wire-cache"), b: b.headers.get("x-wire-cache") }));`);
    const { stdout } = await execFileP(process.execPath, [driver], { env: { PATH: process.env.PATH, NEWS_WIRE_BASE_URL: base }, timeout: 30_000 });
    const caches = JSON.parse(stdout);
    assert.equal(caches.a, "miss");
    assert.equal(caches.b, "hit", "30s in-memory cache serves repeat polls");
  } finally { app.close(); finnhubApp.close(); }
});
