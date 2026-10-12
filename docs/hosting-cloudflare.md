# Hosting runbook — Cloudflare Pages (primary), Netlify (backup)

**Why.** On 2026-10-12 Netlify free-tier operational credits ran out:
published sites stay live, but **production deploys pause until the next
billing cycle** (and would keep pausing, since our verify-every-push habit is
credit-hungry). Policy here is no paid upgrades, so the project is now
**host-portable**: the same repo + same `npm run build:site` deploys to either
host, and the browser auto-discovers whichever wire endpoint exists.

**Verified free limits (docs read 2026-10-12):** Cloudflare Pages free =
500 builds/month, 1 concurrent build, 20 min build timeout; **static assets
free and unlimited**; Pages Functions (server-side wire) share the Workers
free quota of **100,000 requests/day**, resetting midnight UTC. Our 20 s
client poll ≈ 4,300 requests/day per open tab — comfortably inside.

## One-time connect (owner, ~5 min)

1. Cloudflare dashboard → **Workers & Pages** → **Create** → **Pages** →
   **Connect to Git** → authorize GitHub → pick `fixedlook/royal`.
2. Build settings:
   - Framework preset: **Vite** (or None — set fields below explicitly)
   - Build command: `npm run build:site`
   - Build output directory: `site`
   - Root directory: *(leave blank — repo root)*
3. **Production branch: `arena/49c75fd3-royal`** — do NOT leave this on
   `main`; production must follow the session branch.
4. Environment variables (Pages → Settings → Environment variables):
   - `NODE_VERSION` = `22` (build environment; Vite needs ≥ 20.19 / 22.12)
   - `FINNHUB_TOKEN` = your Finnhub key, type **Secret**, scope **Production**
     (+ Preview if desired). Server-side only; never pasted in chat or the repo.
5. Deploy. Verify:
   - `https://<project>.pages.dev/version.json` returns the pushed commit
   - `https://<project>.pages.dev/api/news` returns JSON with `meta.lanes`
   - `/.well-known/discord` still serves its text (protected in
     `public/_redirects` above the SPA catch-all)
   - News radar shows LIVE; lane tabs work.
6. Claim the project slug `royal-nq` → you get `royal-nq.pages.dev`.

## If the first Cloudflare build fails importing `../../lib/…`

Pages Functions are esbuild-bundled and relative imports outside the
`functions/` directory should resolve — but if the deploy log shows a resolve
error, copy `lib/news-wire-core.mjs` to `functions/_shared/news-wire-core.mjs`
and change the adapter import accordingly. Agent: record the outcome in
AGENTS.md so the knowledge persists.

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
