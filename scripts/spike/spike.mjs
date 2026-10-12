#!/usr/bin/env node
// Provider spike runner — verifies the free data stack against the required
// fields in docs/scoring-and-data-plan.md §3. See docs/provider-spike-runbook.md.
//
//   npm run spike            # finnhub + marketaux + rss
//   npm run spike -- finnhub
//   npm run spike -- --provider=rss
//
// Keys come from the environment (FINNHUB_TOKEN / MARKETAUX_TOKEN) or a local
// .env file (gitignored). They are never printed, saved, or sent anywhere but
// the provider endpoints. Reports contain metadata only, safe to share.

import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import {
  check, summarize,
  validateFinnhubNews, validateFinnhubCompanyNews, validateFinnhubEarnings,
  validateFinnhubArchiveProbe, validateFinnhubLaneScan,
  validateMarketauxNews, validateMarketauxEntitySearch,
  validateRss, validateCnnArchive,
} from "./lib.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const REPO = join(HERE, "..", "..");
const OUTDIR = join(HERE, "out");
const UA = "royal-provider-spike/0.1 (contact: owner)";

function loadEnv() {
  try {
    const raw = readFileSync(join(REPO, ".env"), "utf8");
    for (const line of raw.split("\n")) {
      const m = line.match(/^\s*([A-Z0-9_]+)\s*=\s*(.*)\s*$/);
      if (m && !process.env[m[1]]) process.env[m[1]] = m[2].replace(/^["']|["']$/g, "");
    }
  } catch { /* .env optional */ }
}

async function get(url, { headers = {}, asJson = true } = {}) {
  const ac = new AbortController();
  const timer = setTimeout(() => ac.abort(), 15_000);
  try {
    const res = await fetch(url, { headers: { "user-agent": UA, accept: "application/json, application/rss+xml, */*", ...headers }, signal: ac.signal, redirect: "follow" });
    const body = await res.text();
    return { status: res.status, headers: res.headers, body, json: asJson ? tryJson(body) : null };
  } finally { clearTimeout(timer); }
}

const tryJson = (t) => { try { return JSON.parse(t); } catch { return null; } };
const fmtDate = (d) => d.toISOString().slice(0, 10);

function recordHttpStatus(checks, label, r) {
  checks.push(check(`${label}: HTTP 200`, r.status === 200, `status ${r.status}`));
  const remaining = r.headers.get("x-ratelimit-remaining");
  if (remaining != null) checks.push(check(`${label}: rate-limit remaining reported`, true, remaining));
}

// --- Finnhub ----------------------------------------------------------
async function spikeFinnhub(report) {
  const token = process.env.FINNHUB_TOKEN;
  if (!token) {
    report.push(check("env: FINNHUB_TOKEN set", false, "export it or add to .env (never paste in chat)"));
    return report;
  }
  const base = process.env.FINNHUB_BASE_URL ?? "https://finnhub.io";
  const h = { "X-Finnhub-Token": token };

  const news = await get(`${base}/api/v1/news?category=general`, { headers: h });
  recordHttpStatus(report, "general news", news);
  if (news.json) report.push(...validateFinnhubNews(news.json));

  const to = new Date(), from = new Date(Date.now() - 90 * 864e5);
  const cn = await get(`${base}/api/v1/company-news?symbol=AAPL&from=${fmtDate(from)}&to=${fmtDate(to)}`, { headers: h });
  recordHttpStatus(report, "company news", cn);
  if (cn.json) report.push(...validateFinnhubCompanyNews(cn.json));

  // Decisive depth probe: a window ~1 year old. If this returns items, the 5-day
  // tail above is a per-call cap (paginate by day); if empty, free is recent-only.
  const probe = await get(`${base}/api/v1/company-news?symbol=AAPL&from=2025-10-01&to=2025-10-08`, { headers: h });
  recordHttpStatus(report, "archive probe", probe);
  if (probe.json) report.push(...validateFinnhubArchiveProbe(probe.json));

  const ecTo = new Date(Date.now() + 30 * 864e5);
  const ec = await get(`${base}/api/v1/calendar/earnings?from=${fmtDate(new Date())}&to=${fmtDate(ecTo)}`, { headers: h });
  recordHttpStatus(report, "earnings calendar", ec);
  if (ec.json) report.push(...validateFinnhubEarnings(ec.json));

  // Lane scan: which free lanes are actually dense/fresh? (categories + per-symbol 1-day windows)
  const lanes = [];
  for (const category of ["forex", "crypto", "merger"]) {
    const r = await get(`${base}/api/v1/news?category=${category}`, { headers: h });
    lanes.push({ name: category, items: Array.isArray(r.json) ? r.json.slice(0, 50) : null });
    report.push(check(`lane ${category}: HTTP 200`, r.status === 200, `status ${r.status}`));
  }
  const oneDayAgo = new Date(Date.now() - 864e5);
  for (const symbol of ["AAPL", "NVDA", "MSFT"]) {
    const r = await get(`${base}/api/v1/company-news?symbol=${symbol}&from=${fmtDate(oneDayAgo)}&to=${fmtDate(new Date())}`, { headers: h });
    lanes.push({ name: `co:${symbol}(1d)`, items: Array.isArray(r.json) ? r.json : null });
    report.push(check(`lane co:${symbol}: HTTP 200`, r.status === 200, `status ${r.status}`));
  }
  report.push(...validateFinnhubLaneScan(lanes));

  const econ = await get(`${base}/api/v1/calendar/economic?from=${fmtDate(new Date())}&to=${fmtDate(ecTo)}`, { headers: h });
  report.push(check(
    "macro calendar on free tier",
    econ.status === 403 || econ.status === 401 ? true : econ.status === 200,
    econ.status === 403 || econ.status === 401
      ? "confirmed locked (expected — plan uses class B providers)"
      : `status ${econ.status} (200 = bonus: available)`,
  ));
  return report;
}

// --- Marketaux --------------------------------------------------------
async function spikeMarketaux(report) {
  const token = process.env.MARKETAUX_TOKEN;
  if (!token) {
    report.push(check("env: MARKETAUX_TOKEN set", false, "export it or add to .env (never paste in chat)"));
    return report;
  }
  const base = process.env.MARKETAUX_BASE_URL ?? "https://api.marketaux.com";

  const news = await get(`${base}/v1/news/all?language=en&symbols=AAPL&filter_entities=true&limit=3&api_token=${encodeURIComponent(token)}`);
  recordHttpStatus(report, "news/all", news);
  if (news.json) report.push(...validateMarketauxNews(news.json));

  const es = await get(`${base}/v1/entity/search?search=apple&api_token=${encodeURIComponent(token)}`);
  recordHttpStatus(report, "entity/search", es);
  if (es.json) report.push(...validateMarketauxEntitySearch(es.json));
  return report;
}

// --- Keyless RSS / archives -------------------------------------------
const RSS_TARGETS = [
  ["fed-press", "https://www.federalreserve.gov/feeds/press_all.xml", "rss"],
  ["bls-latest", "https://www.bls.gov/feed/bls_latest.rss", "rss"],
  ["ecb-press", "https://www.ecb.europa.eu/rss/press.html", "rss"],
  ["sec-edgar-8k", "https://www.sec.gov/cgi-bin/browse-edgar?action=getcurrent&type=8-K&output=atom", "rss"],
  ["stocktitan", "https://www.stocktitan.net/rss/", "rss"],
  ["cnn-truth-archive", "https://ix.cnn.io/data/truth-social/truth_archive.json", "json"],
];

async function spikeRss(report) {
  // RSS_BASE_URL is a test hook only (pointed at a local mock in spike-mock tests).
  const mirror = process.env.RSS_BASE_URL;
  for (const [name, target, kind] of RSS_TARGETS) {
    const url = mirror ? `${mirror}/past/${target.replace(/^https?:\/\//, "")}` : target;
    const r = await get(url, { asJson: kind === "json" });
    report.push(check(`${name}: reachable (HTTP 200)`, r.status === 200, `status ${r.status}`));
    if (r.status !== 200) continue;
    if (kind === "json") {
      const lastMod = Date.parse(r.headers.get("last-modified") ?? "");
      report.push(...validateCnnArchive(r.json ?? tryJson(r.body), Number.isNaN(lastMod) ? null : lastMod));
    }
    else report.push(...validateRss(r.body, name));
  }
  return report;
}

// --- driver -----------------------------------------------------------
async function main() {
  loadEnv();
  const arg = process.argv[2] ?? "all";
  const provider = arg.replace(/^--provider=/, "");
  const suites = { finnhub: spikeFinnhub, marketaux: spikeMarketaux, rss: spikeRss };
  const picked = provider === "all" ? Object.entries(suites) : (suites[provider] ? [[provider, suites[provider]]] : []);
  if (picked.length === 0) { console.error(`Unknown provider "${provider}". Use: finnhub | marketaux | rss | all`); process.exit(2); }

  mkdirSync(OUTDIR, { recursive: true });
  let allPass = true;
  for (const [name, fn] of picked) {
    const checks = [];
    try { await fn(checks); } catch (err) { checks.push(check("runner: crashed", false, String(err?.message ?? err))); }
    const report = { ...summarize(name, checks), note: "no secrets — safe to share with the agent" };
    allPass &&= report.pass;
    writeFileSync(join(OUTDIR, `${name}.json`), JSON.stringify(report, null, 2));
    const mark = (c) => (c.ok ? "  ✓" : c.warn ? "  ⚠" : "  ✗");
    console.log(`\n${name} — ${report.pass ? "PASS" : "FAIL"}${report.warnings ? ` (${report.warnings} advisory warning${report.warnings > 1 ? "s" : ""} — measured facts, not errors)` : ""}`);
    for (const c of checks) console.log(`${mark(c)} ${c.name}${c.detail ? ` — ${c.detail}` : ""}`);
  }
  console.log(`\nReports (contain NO keys): ${OUTDIR}/*.json — paste or attach these.`);
  process.exit(allPass ? 0 : 1);
}

main();
