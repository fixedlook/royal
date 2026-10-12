# Hosting runbook — Cloudflare Workers (primary), Netlify (backup)

**Why.** On 2026-10-12 Netlify free-tier operational credits ran out:
published sites stay live, but **production deploys pause until the next
billing cycle** (and would keep pausing, since our verify-every-push habit is
credit-hungry). Policy here is no paid upgrades, so the project is now
**host-portable**: the same repo + same `npm run build:site` deploys to either
host, and the browser auto-discovers whichever wire endpoint exists.

**Verified free limits (docs read 2026-10-12):** Cloudflare free = 500
builds/month (Pages grid; Workers builds comparable), **static assets free and
unlimited**, and server-side code shares the Workers free quota of
**100,000 requests/day**, resetting midnight UTC. Our 20 s client poll ≈ 4,300
requests/day per open tab — comfortably inside.

## Project shape (created 2026-10-12): Git-connected **Worker** `royal`

The dashboard now steers "Workers & Pages → Create" into a Workers project —
that's fine, we support it natively:

- Build: auto `npm clean-install` → **build command** `npm run build:site`
  (produces `site/`) → **deploy command** `npx wrangler deploy`.
- **`wrangler.jsonc` is committed in the repo and controls the deploy** —
  static assets from `site/` with built-in SPA fallback
  (`not_found_handling`), and `/api/*` routed to the Worker first
  (`run_worker_first`). The auto-scaffold that crashed on 2026-10-12
  ("Cannot modify Vite config") only runs when no config exists; ours exists.
- `worker/index.js` routes `GET /api/news` to the portable wire core
  (`lib/news-wire-core.mjs`) and passes everything else to the assets binding.

### Remaining dashboard settings (owner)

- **Production branch: `arena/49c75fd3-royal`** (Workers & Pages → royal →
  Settings → Build → Branch control). Do NOT leave production on `main`.
- Environment variables (royal → Settings → **Environment variables**):
  - `FINNHUB_TOKEN` = your Finnhub key, type **Secret**, scope **Production**.
    Server-side only; never pasted in chat or the repo.
  - `NODE_VERSION` isn't required (their builder detected nodejs@24 ✓).
- After each deploy, verify:
  - `https://royal.<subdomain>.workers.dev/version.json` shows the pushed commit
    (build reads `CF_PAGES_COMMIT_SHA`/`COMMIT_REF` with git fallback)
  - `.../api/news` returns JSON with `meta.lanes`
  - `/.well-known/discord` still serves its text (real assets beat the SPA
    fallback)
  - News radar shows LIVE; lane tabs work.

## If a deploy fails on the `../../lib` import

Wrangler esbuild-bundles `worker/index.js`; relative imports outside the
directory should resolve. If the deploy log shows a resolve error, copy
`lib/news-wire-core.mjs` next to the worker (e.g. `worker/lib/`) and fix the
import. Agent: record the outcome in AGENTS.md so the knowledge persists.

## Known origin-side blocks (verified 2026-10-12, both hosts)

- **BLS and SEC EDGAR return HTTP 403 to serverless fetchers** — verified from
  both Cloudflare and Netlify (AWS) egress. Their access policies block
  datacenter ASNs generically; browser/direct fetches work. The wire reports
  these lanes honestly as `ok: false` in `meta.lanes` (the UI shows them
  offline) and keeps serving the remaining lanes.
- Mitigation ladder, in order: (1) policy-compliant descriptive User-Agent
  with operator contact — shipped; (2) if still blocked, a third-party text
  relay such as `r.jina.ai` — only with owner's explicit consent (adds an
  upstream dependency); (3) structural fix later: the FXMacroData calendar and
  official announcements cover most of the BLS lane's information need
  anyway (see `docs/scoring-and-data-plan.md` §3B).
- The Finnhub lane reads `FINNHUB_TOKEN` from the host env at request time,
  but env vars are only attached at deploy time — after adding/changing the
  Secret, make sure a new deployment has run (push or "Retry deployment"),
  then check `meta.lanes` shows `{name:"Finnhub general", ok:true}`.
  Placement check without exposing anything: open `/api/news?debug=newsenv` —
  it answers `{ "finnhub_token_configured": true|false }` exactly.
  The Secret must be set at **royal (Workers) → Settings → Environment
  variables** (type Secret, scope Production) — NOT on a Pages project and
  NOT under Build variables.

The Pages-style adapter remains in the repo at `functions/api/news.js`. If you
ever create a Pages project instead (Pages → Connect to Git, framework Vite,
build `npm run build:site`, output `site`, production branch
`arena/49c75fd3-royal`, env `NODE_VERSION=22` + `FINNHUB_TOKEN` secret), it
works with zero further changes.

## Netlify remains a working backup

- `netlify.toml`, `netlify/functions/news.mjs` (adapter over the same core)
  stay in the repo untouched; when credits refresh, Netlify resumes deploys
  from the same branch and serves the wire at `/.netlify/functions/news`.
- The client tries `/api/news` first, then `/.netlify/functions/news`, and
  sticks to whichever answers **wire-shaped JSON** (shape-checked — static
  hosts return SPA HTML with a 200 on missing paths).
- `version.json` (written by `scripts/build-site.mjs`) works on any static
  host; keep verifying it after pushes on whichever host is active.

**Fort-hold rules after migration:** push-to-production loop unchanged
(commit `arena/49c75fd3-royal` + verify `version.json`), keys remain env-only
on the active host, no paid upgrades.
