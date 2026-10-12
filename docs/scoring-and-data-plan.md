# Scoring methodology and data-source plan

Status: working draft, approved in principle by the owner on 2026-10-11. Scoring
is not implemented yet; all UI values remain fictional fixtures until this plan
passes its own validation gates. Do not treat this document as predictive or as
financial advice.

## 1. Methodology backbone (approved in principle)

Adopted from the owner's methodology spec: direction, confidence, and trap risk
are three **separate** outputs; confidence is an honestly labeled
**evidence-strength index**, not a probability; trap risk is a separate
direction-conditioned fragility calculation; hard gates produce explicit
**withheld / stale / insufficient / invalidated** states; duplicate coverage of
one event cannot create independent confirmations; assessments are immutable
(timestamped history, never revised with later information); explanations are
generated from actual calculation contributions; LLM self-reported confidence is
ignored. Validation has three layers: calculation tests, honest point-in-time
historical evaluation (purging/embargo, pre-registered metrics, logged tuning
configurations), and a frozen forward shadow-test window before any
probability-shaped claim may exist.

### Amendments adopted from review (2026-10-11)

1. Hand weights (0.30P, 0.20A, …) are provisional. Ship flag-count / ordinal
   logic first; decimal weights require a documented sensitivity analysis, or a
   small fitted model on shadow-test labels later. Scores stay monotonic in the
   underlying flags either way.
2. Confidence carries a time-decay term; every assessment shows its time and
   expiry.
3. Trap factors are z-scored against time-of-day distributions; the volatility
   unit and overextension reference (expected move per event type) are pinned in
   versioned config. Added factor **R — reaction already done** (remaining
   follow-through is thin when the move already happened by assessment time).
4. Confidence is capped by the effective number of independent sources (original
   wires, not articles).
5. The hard gates become an **event-type registry**: each event type declares
   its required fields (e.g., CPI: actual, consensus, prior, revisions), making
   every gate unit-testable.
6. The LLM is restricted to structured extraction (pinned model version,
   schema-validated output, golden-set regression tests, raw text archived). All
   scoring downstream is deterministic.
7. Triple-barrier labeling uses tick or 1-second data so barrier-touch order is
   known; ambiguous observations are never counted as wins.
8. The evaluation plan is pre-registered: primary metrics, benchmarks, and the
   trap acceptance criterion (monotonic adverse-first rate by score decile) are
   frozen before tuning begins; everything else is exploratory.
9. Futures roll: the back-adjustment method is documented; labels overlapping
   roll windows are excluded or flagged so a roll never masquerades as an
   economic move.
10. Optional later additions: a second outcome horizon (15/60 minutes) and a
    separate chop/illiquidity badge dimension (trap risk is not overloaded with
    different concepts).

## 2. Daily bias (owner requirement)

A session-level assessment, computed from that day's event assessments and the
scheduled context — never a free-floating score.

- **States:** Bullish / Bearish / Neutral / **Mixed** / **Withheld** (+ Stale).
- **Inputs:** only non-withheld, unexpired assessments from the session,
  weighted by event-class weight and time-decayed. Cluster-deduplicated; echo
  reports add no independent weight.
- **Coverage cap:** too few qualifying independent assessments → Withheld, not a
  shaky directional label.
- **Conflict rule:** strong evidence in both directions → Mixed; it is never
  averaged into a false Neutral.
- **Expiry:** the earlier of session close or the next scheduled high-impact
  release; assessment time and expiry are displayed.
- **Invalidation:** a correction of a central fact creates a new, timestamped
  assessment; history is immutable.
- Like everything else here, the daily bias is an evidence index, not a
  probability, and it never alters per-story scores.
- Display (when implemented): a "Daily bias" card in the radar overview with
  expiry, the top directional drivers, and one counter-evidence line.

## 3. Data sources — selection precedes final gate fields

The hard gates only exist if providers deliver the required fields. Providers
differ in timestamp precision, first-release versus echo handling, archive
depth, and redistribution terms — so a short spike per candidate is required
before the registry's required-fields are finalised. Four data classes:

The shortlist below was verified against live provider docs in October 2026.
Tier limits and pricing are perishable — re-verify each at implementation
time, and spike-test every channel before its required-fields are finalised.

### A. Headline / news feed (free spine)

Needs: second-precision timestamps, first-release versus update distinction,
source identity (for clustering and source-independence), archive depth for
evaluation, low latency, and terms that allow storage and redisplay. Verified
free stack (owner-approved; every channel still spike-tested with real keys):

- **Finnhub** — primary live loop: 60 calls/min, no daily cap; general and
  company news with source/timestamp/URL; company news up to 1 year back
  (North America); earnings calendar (1 month) with estimates.
- **Primary-source RSS** — the speed layer for scheduled macro: Federal Reserve
  press releases, BLS, BEA, US Treasury, ECB press feeds; SEC EDGAR full-text
  filings; PR Newswire / Business Wire / GlobeNewswire company releases;
  StockTitan (free real-time aggregator of official releases, the closest
  free thing to a wire squawk). Free, official, seconds after release.
- **Marketaux** — enrichment only: 100 requests/day; entity/ticker tagging and
  per-article sentiment (extraction hints, never a score). Lookup/cache on
  Finnhub-flagged stories — the day budget cannot carry a poll loop.
- **Polygon.io (Massive)** — redundancy: 5 calls/min; ticker news with
  publisher metadata.
- **Alpha Vantage** — backfill/prototypes only: 25 requests/day total cannot
  carry a live loop.
- **Stockdata.org** — alternate enrichment: 100 requests/day, news + sentiment.

Anchor benchmark: FinancialJuice (the product this stack is measured against)
has no API and its free tier is delayed — the stack above exceeds it for
machine use; its real-time product is Pro-tier paid.

### B. Economic calendar with expectations (consensus)

The gate-critical class, and the honest weak spot. **Trading Economics** (whose
guest key was verified discontinued July 2026) is now paid-only, and free
consensus history is effectively unavailable. Verified free options:

- **FXMacroData free — LIVE-VERIFIED 2026-10-12 (agent, keyless calls):**
  - `/v1/calendar/usd` — 416 official scheduled releases, second-precision UTC
    + local datetimes, stable event IDs, importance tiers (market_tier 1–3),
    source attribution; `data_quality` reports `is_official: true` and
    `point_in_time_safe: true`. Qualifies to power the real calendar UI and
    the daily-bias expiry logic.
  - `/v1/announcements/usd/{indicator}` — official actuals with prior values,
    revision snapshots (`revisions= latest|first|final|all`), nanosecond
    capture metadata. Anonymous window: last 90 days; true to the docs,
    **releases are withheld for 15 minutes** on the anonymous tier
    (`freemium_delay.delay_minutes: 15`, confirmed in the response itself).
  - **No survey consensus / forecast field** — only actuals and priors (a
    `/v1/predictions/*` endpoint exists but is their model, unverified; do not
    treat as consensus). The expectation-comparison gate therefore still
    reports "expectation comparison unavailable" until a paid calendar is
    chosen (~$50/mo FXMacroData Individual brings real-time releases; Trading
    Economics restored is the consensus-history candidate).
- **Finnhub earnings calendar** — 1-month window with estimates (earnings only).
- **ALFRED (St. Louis Fed)** — free point-in-time vintage actuals with revision
  history; no consensus. The gold standard for honest backtesting of actuals.
- **Forex Factory weekly XML** — forecast/previous/impact, current week only;
  unofficial: display-only prototype use (ToS gray; no history).

Consequence for the gates: until a paid consensus provider is chosen, events
without proven consensus score as "expectation comparison unavailable"
(the insufficient-information gate), never silently omitted — the gates were
designed for exactly this state.

### C. NQ market data

Needs: CME NQ tick or 1-second bars, documented continuous-contract handling
(roll), historical depth for triple-barrier labeling, and a real-time snapshot
for trap eligibility. Candidates: Databento (GLBX; onboarding credits should
cover a first full historical pull — verify current terms), dxFeed or Rithmic
(enterprise), Polygon futures. Roll/back-adjustment documentation is part of
the spike.

### D. Social / head-of-state channel (speed layer — gated, owner-asked)

Distinct value: unscheduled posts (e.g. presidential policy posts) and fast
terminal-flash reposts that precede wire write-ups. Verified October 2026:

- **X (Twitter) official API: the free tier is write-only — no reads.**
  Reading is pay-per-use credits (≈$0.005/post read; pricing in flux through
  2026 — re-verify) or legacy Basic ≈$200/month. Unofficial relay APIs
  (e.g. twitterapi.io ≈$0.00015/post) are cheap and fast but ToS-gray:
  prototype/spike use only, never production. Accounts worth the read cost:
  fast terminal-echo accounts (@DeItaone/Walter Bloomberg, @FirstSquawk,
  @LiveSquawk, @zerohedge).
- **Truth Social** — the primary venue for presidential posts (first and often
  only there). No official API. Verified free/cheap paths:
  - **CNN public archive** (ix.cnn.io/data/truth-social/truth_archive.json),
    refreshed ~5 minutes, free — baseline, backfill, and display fallback;
    too slow for trading edge.
  - **Unofficial relays** (Apify Truth-Social actors ≈$2/1,000 posts,
    schedulable at minute cadence; ScrapeCreators JSON endpoint) —
    prototype-grade, ToS-gray.
- **Non-negotiable rules:** ingest raw post text + timestamps only; never
  accept vendor "AI trading signal/confidence" wrappers (discarded per the
  no-vendor-sentiment rule). A lone social post is **single-source** until an
  independent outlet confirms, so it stays capped and low-confidence by
  design — the gates already enforce this. `social-post` is its own event
  type in the registry, with dedupe against the news channel within a
  ±60-second echo window.

Build order for this class: free spine (A + B + CNN archive) first; paid X/Truth-Social
reads only after a spike proves they add unique speed over the spine — a
decision gate, not a prerequisite.

### Spike results — run 1 (2026-10-12, owner's free keys)

Verified facts now baked into gate assumptions:

- **Finnhub general news:** 100 items/call, second-precision timestamps, unique
  ids, per-item source (Reuters/CNBC/Bloomberg mixed), 60/min headroom. Batch
  span stretches across weekends — so the latency metric is *newest-item age*,
  never batch depth.
- **Finnhub company news (AAPL, 90-day ask):** 243 items but a 5-day tail in
  run 1 — either per-call caps (paginate by day) or recent-only free depth;
  decided by the archive probe in spike run 2 before backfill plans are frozen.
- **Finnhub earnings calendar:** free, ~1 month window, 1500 rows with
  consensus eps/revenue estimates on most rows → class B earnings coverage.
- **Finnhub macro calendar:** confirmed locked on free (as designed — class B).
- **Marketaux:** all required fields present (entities with sentiment within
  [-1,1], second-precision timestamps, source+url, budget meta); burst headroom
  observed 29/30.
- **RSS layer:** Fed press (20 items), BLS, ECB, SEC EDGAR 8-K (40 items) and
  StockTitan (100 items) all reachable with parseable titles/links/timestamps.
- **CNN Truth Social archive:** root-array JSON `{id, created_at, content,
  url, media, engagement counts}` — content can be empty on media posts;
  freshness is judged by HTTP `Last-Modified`, since newest *post* age
  stretches during quiet hours.

**Run 2 additions (decisive):**

- **Finnhub free is LIVE FLOW ONLY** — the 1-year-old archive probe returned 0
  items (recent-only confirmed, ~5-day tail observed). Historical news cannot
  be backfilled from Finnhub free at any throttle.
- **Finnhub `general` lane is a thin curated top-news lane** (~26 items/day,
  100 items span ~91h; head observed 200 min stale). It is NOT a wire. Wire
  flow = StockTitan + official RSS; dense lanes are per-symbol company news
  (AAPL ≈ 49 items/day). A lane scan in the runner now maps which free lanes
  are dense/fresh each run.
- **CNN archive is backfill-grade, not live** — 36,804-post corpus verified
  (real presidential-post history for trap labeling and backtests), but the
  updater measured hours-stale on 2026-10-12, not the advertised ~5 minutes.
  The live presidential lane remains the gated relay decision in §D.
- **New design decision (spike-derived):** the immutable store keeps **raw
  items** (headline/source/timestamp/url) from the first day of integration,
  not just scored assessments. Free tiers have no useful archive, so the
  evaluation corpus must compound — yesterday's headlines cannot be recalled
  later. Optional backfill supplements: Alpha Vantage news (25 req/day
  trickle; treat as evaluation-only until point-in-time correctness is
  proven) or Marketaux paid history later.

**Licensing:** displaying headlines inside the UI is redistribution; display
rights must be confirmed in writing before any public launch. API keys never
enter the repository, commits, or chat; they live in the owner's provider
accounts and are injected via environment variables.

## 4. Revised build order

1. Provider spikes with evaluation keys, against the checklists in section 3 —
   owner runs `npm run spike` per `docs/provider-spike-runbook.md` (keys stay
   local in `.env`; only the secret-free report comes back to the agent).
2. Engine interfaces + event-type registry scaffold (fields marked provisional
   per provider).
3. Scoring engine v1 (flag-count logic) + immutable assessment store
   (assessments AND raw items — spike-derived; see §3D spike results) +
   calculation tests.
4. Provider integration → manually reviewed shadow assessments.
5. Frozen shadow window → reliability review → only then any probability claims.

## 5. What the UI already supports

Phase 0 is shipped (2026-10-12): the Intelligence feed renders **real
headlines** from the server-side live wire (`/.netlify/functions/news` →
`netlify/functions/news.mjs`) — keyless lanes (StockTitan, Fed, BLS, ECB,
SEC EDGAR, CNN Truth-Social archive ≤24 h) plus an env-gated Finnhub lane.
Items are normalized (title/source/lane/url/timestamp), deduped, and
rendered **without any scores**, explicitly labeled as unscored; fixtures
remain the fallback when the wire is unreachable. Browser code never calls
providers directly; keys only ever live in Netlify env vars.

The remaining UI work mirrors the original assessment: the bias / confidence
/ trap slots accept real assessments without redesign once engine v1 ships.
New UI work is limited to state chips (withheld / stale / invalidated),
assessment-time and expiry display, a daily-bias card in the radar overview,
and state-aware empty cases. Fixtures stay in place until the engine passes its
layer-A calculation tests.
