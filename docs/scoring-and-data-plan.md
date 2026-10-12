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
before the registry's required-fields are finalised. Three data classes:

### A. Headline / news feed

Needs: second-precision timestamps, first-release versus update distinction,
source identity (for clustering and source-independence), months of archive for
evaluation, low latency, and terms that allow storage and redisplay. Candidates
to evaluate (to be verified by spike, not pre-committed): Benzinga, Finnhub,
Polygon.io, Marketaux, Alpha Vantage (evaluation use only until point-in-time
correctness is proven), and enterprise desks such as MT Newswires or LSEG.

### B. Economic calendar with expectations (consensus)

The gate-critical provider: actual / consensus / prior / revised values per
event, release timestamps, and consistent event IDs over history. Candidates:
Trading Economics, Econoday, Finnhub economic calendar. Consensus history is the
scarce resource here — the confidence gates depend on it, so archive depth must
be proven during the spike.

### C. NQ market data

Needs: CME NQ tick or 1-second bars, documented continuous-contract handling
(roll), historical depth for triple-barrier labeling, and a real-time snapshot
for trap eligibility. Candidates: Databento (GLBX), Polygon futures, dxFeed or
Rithmic (enterprise). Roll/back-adjustment documentation is part of the spike.

**Licensing:** displaying headlines inside the UI is redistribution; display
rights must be confirmed in writing before any public launch. API keys never
enter the repository, commits, or chat; they live in the owner's provider
accounts and are injected via environment variables.

## 4. Revised build order

1. Provider spikes with evaluation keys, against the checklists in section 3 —
   owner picks the shortlist.
2. Engine interfaces + event-type registry scaffold (fields marked provisional
   per provider).
3. Scoring engine v1 (flag-count logic) + immutable assessment store +
   calculation tests.
4. Provider integration → manually reviewed shadow assessments.
5. Frozen shadow window → reliability review → only then any probability claims.

## 5. What the UI already supports

The existing bias / confidence / trap slots accept real assessments without
redesign. New UI work is limited to state chips (withheld / stale / invalidated),
assessment-time and expiry display, a daily-bias card in the radar overview, and
state-aware empty cases. Fixtures stay in place until the engine passes its
layer-A calculation tests.
