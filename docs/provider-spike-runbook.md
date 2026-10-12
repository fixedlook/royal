# Provider spike runbook (owner, ~5 minutes)

Verifies the free data stack from `docs/scoring-and-data-plan.md` §3 against
live accounts. **Keys never enter chat, Git, or tickets** — the scripts read
them from a local `.env` (gitignored) or shell env vars, send them only to the
provider endpoints, and write reports that contain metadata but **no secrets**.

## 1. Put the keys in `.env` (once)

```bash
cd royal
cp .env.example .env      # then open .env and paste your two keys
```

(Windows PowerShell alternative, no file: `$env:FINNHUB_TOKEN="..."`,
`$env:MARKETAUX_TOKEN="..."` in the same shell as step 2.)

## 2. Run the spike

```bash
npm run spike             # finnhub + marketaux + keyless rss/archives
# or individually:
npm run spike -- finnhub
npm run spike -- marketaux
npm run spike -- rss
```

Expected runtime: under a minute. Budgets touched: ~13 Finnhub calls (of
60/min — negligible) and **2 Marketaux calls (of your 100/day)**.

Legend: **✓** verified good · **⚠** advisory — a measured fact that shapes the
design (e.g. "free tier is recent-only"), NOT an error; the run still passes ·
**✗** hard failure (fix or re-run).

## 3. Send the report back

Each run prints a ✓/✗ checklist and writes `scripts/spike/out/<provider>.json`
— **these files contain no keys**; paste their contents (or attach the files)
to the agent. Do NOT paste `.env`, screenshots of the keys, or raw responses.

## What each suite proves

- **finnhub** — second-precision timestamps, source identity, unique ids,
  source diversity, newest-item latency (batch *span* is informational —
  weekends legitimately span days), company-news window behavior plus a
  **1-year-old archive probe** that decides between "per-call caps → paginate
  by day" and "free tier is recent-only → backfill sourced elsewhere", earnings
  calendar with consensus estimates, and that the macro calendar is locked on
  the free tier (expected; class B sources cover macro).
- **marketaux** — entity/symbol tagging, sentiment range sanity (extraction
  hints only, never scores), second-precision timestamps, budget meta fields.
- **rss** — Fed / BLS / ECB / SEC EDGAR / StockTitan feeds reachability and
  parseable titles/links/timestamps, plus the CNN Truth Social archive:
  root-array JSON of posts, freshness judged by the file's HTTP
  `Last-Modified` (the newest *post* can legitimately be hours old during
  quiet hours).

A ✗ is information, not failure: paste the report and the plan gets updated
with what the free tier actually delivers before any gate fields are frozen.
