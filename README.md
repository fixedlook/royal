# Royal — NQ news intelligence UI

A responsive, front-end-only Nasdaq futures news workspace. The **Silver** revision combines pearl-white surfaces, silver/graphite accents, frosted glass, architectural typography, a flowing Chinese-dragon sculpture, and coordinated idle motion. The active UI is fully monochrome—no purple accents.

**Every headline, price, calendar event, confidence value and trap score is a fictional fixture.** No news provider, scoring model, account system, rule evaluation, or notification delivery is connected. Confidence is not a win-rate prediction; this prototype is not financial advice.

## Run

```bash
npm ci
npm run dev
```

Vite listens on `0.0.0.0:5173` and accepts the Arena live-preview host. `npm run build` creates production assets.

## Silver glass design

- An open, elongated dragon pose: a distinct head on the right, a continuous neck/torso, two shoulder legs, two hip legs, and a tapering tail ending on the left; **no closed ring or head/tail merge**
- Optimized transparent artwork, rather than a studio-background rectangle, so atmospheric light and glass can show around its silhouette
- A separated hero composition that keeps the artwork, title, and information from competing for the same space
- **Syne** display typography, **Manrope** body typography, and Geist Mono for numerical data; all fonts are local and included in the offline export
- Frosted panels, soft specular borders, neutral metallic glow, subtle texture/grid, an animated light field and energy paths
- Quiet dragon floating, cursor parallax/tilt, hover zoom, and persistent tap/keyboard zoom
- Pointer-following glass highlights, animated chart accents, and button sheen/press feedback
- Slow idle edge reflections and breathing glass highlights across summary cards, news cards, context panels, landing-page features, calendar, alert rules, popovers and dialogs
- A gently drifting bias arrow, sweeping meter highlights, an orbiting decorative confidence glint, and a trap-marker halo; all scores, segment proportions, marker positions and click targets stay fixed
- Staggered utility-icon, status-dot, navigation and button idle effects; reduced motion disables every loop
- Spacious news cards and score panels; explicit direction labels, including white bullish badges
- Horizontal desktop navigation and a mobile drawer; the complete head-to-tail silhouette fits smaller screens

The dragon is AI-generated **2D artwork with CSS movement**, not a rigged 3D/WebGL model. The active asset is `public/images/dragon-flow.webp`; its original and transparent PNG are preserved alongside it. Previous artwork is not used by the app.

## Enter and exit animations

The signal brief slides in, then **slides out with a fading blurred backdrop before it is unmounted**. All three dismissal paths — close button, clicking outside, and Escape — use the same presence lifecycle. Reopening cancels pending dismissal. Body scrolling stays locked throughout the exit, and focus is restored to the opening control.

Dialogs, the mobile drawer, filters, notifications, market selector, and toasts also have exit transitions. `src/usePresence.js` retains dismissed UI for the matching CSS duration and removes it immediately when motion is reduced.

Both the app's persistent **Reduce Motion** setting and the OS preference disable animation. Motion preferences never hide content or change fixture scores.

## Included functional UI

- Fixed NQ snapshot with selectable 1H/4H/1D fixture charts and a clearly labeled demo session
- Market bias, confidence and trap-risk summaries
- Search; bullish/bearish/neutral tabs; category/source/impact/risk filters; sorting
- Story detail with rationale, evidence, reversal caution, and related tickers
- Locally saved watchlist
- Demo economic calendar with day selection, impact filtering and expandable explanations; per-day event counts, a focus-day summary strip with an impact legend, forecast-vs-previous trend chips, and an expanded view with forecast/previous/impact stat cards
- Local alert-rule creation, threshold editing, pause/enable and delete controls; **no evaluation or delivery**. Rules read as instrument cards: saved/active counters, ACTIVE/PAUSED status pills, and direction/confidence/trap chips with mini threshold meters
- Compact-feed, motion and reset preferences
- Slash or Ctrl/Cmd+K search; focus-trapped dialogs/drawer; Escape dismissal

Home is the default. `#radar`, `#watchlist`, `#calendar` and `#alerts` support direct initial navigation. Browser storage is used where available; opaque/sandboxed viewers fall back to session state.

## Files

- `src/data.js` — all fictional records and chart fixtures
- `src/App.jsx` — workspace components and UI state
- `src/Home.jsx` — home and sculpture interaction
- `src/usePresence.js` — exit lifecycle and OS motion preference
- `src/styles.css` — shared spacious layout and responsive rules
- `src/home.css` — cinematic hero and landing-page layout
- `src/lumen.css` — glass, neutral light, typography and entry/exit motion
- `src/idle.css` — silver palette and coordinated idle animations

## Credits

Made by **look** — **looktrades** on Discord: [discord.gg/A2H6QmbFGu](https://discord.gg/A2H6QmbFGu). Property of **Glory Corporation** © 2026. The same credit line and Discord link render in the footer of every app view.

## Offline standalone preview

```bash
npm run export:preview
```

Creates `.artifacts/Royal-preview.html` inside the repository (ignored by Git). Scripts, CSS, favicon, fonts and dragon image are embedded; no server or network connection is needed. Saved state persists only for the current session in file viewers that disallow browser storage. The HTML snapshots and source ZIP uploaded at the repository root are historical exports, not build inputs.

## UI checks

```bash
npx playwright install --with-deps chromium
npm test
```

Twenty-eight end-to-end checks cover existing search/filter/sort/watchlist/calendar/alert/preferences workflows, Home/radar navigation, artwork loading, fonts/glass, pointer and keyboard interaction, phone tap zoom, motion preferences, responsive overflow at 320–1440 px, all three signal-brief dismissal paths, retained exit transitions, scroll unlocking and rapid reopening, the neutral gray palette, running idle decorations with unchanged scores, app/OS idle-motion suppression, Royal branding across workspace views, and retention of existing locally saved preferences.

The original `pulse.*` browser-storage keys are retained so rebranding does not reset preferences at the existing address. A domain rename uses a different browser origin; local watchlists and preferences do not automatically transfer to the new address.

## Future integrations

**Already connected (2026-10-12):** the Intelligence feed shows real, auto-refreshing headlines via the server-side live wire (host-portable: `/api/news` on Cloudflare Pages, `/.netlify/functions/news` on Netlify; keyless official/wire lanes + optional Finnhub lane when the owner sets `FINNHUB_TOKEN` as a host env var). Headlines render **without scores** on purpose — scoring waits for engine v1 per the plan. Provider credentials are never exposed in browser code. Hosting: `docs/hosting-cloudflare.md` (Netlify deploys paused on credits 2026-10-12; migrating to Cloudflare Pages).

Remaining: replace the demo score fixtures with assessments from the scoring engine, connect verified calendar data with consensus, and add authenticated accounts and alert delivery.

The approved scoring methodology — separate direction / confidence(evidence-index) / trap outputs, hard gates, the session-level **daily bias**, review amendments, and the provider-first data plan (news, calendar-with-consensus, NQ market data) — lives in [`docs/scoring-and-data-plan.md`](docs/scoring-and-data-plan.md). It governs any future scoring implementation. Provider verification runs locally via `npm run spike` — see [`docs/provider-spike-runbook.md`](docs/provider-spike-runbook.md); API keys stay in a local `.env` and never enter the repo or chat.

## Production deployment

Verified production destination: **https://royal-nq.netlify.app**. The existing project was renamed from `pulse-nq` to `royal-nq`; its site ID is unchanged. The Royal branding is live: a public check on 2026-10-11 showed *Royal — NQ News Intelligence* and the generated `/version.json` reported commit `501af48` built by Netlify from `main`. Later on 2026-10-11 the owner moved the Netlify production branch from `main` to the Arena session branch (currently **`arena/49c75fd3-royal`**): tested pushes to that branch now publish production automatically, and the old open-and-merge release PR workflow is retired. Source code is kept in the private GitHub repository [`fixedlook/royal`](https://github.com/fixedlook/royal). Browser-delivered HTML/CSS/JavaScript is public, as with any client-side website.

### Confirmed Netlify address rename

The owner renamed the **existing** project to `royal-nq`. The new public URL has been checked, and `site_name`, `site_url`, and `admin_url` in `royal-deployment.json` now reflect it. Keep site ID `9342246b-151d-4175-bcc2-75667dfeeda9`; do not create another project. Historical deployment IDs, URLs, and publishing timestamps are preserved rather than treating the hostname rename as a new deploy. The separate `last_live_check` records whether Royal branding was visible.

### Discord site-verification file

Discord verifies site ownership by fetching `https://royal-nq.netlify.app/.well-known/discord`, which must return the single `dh=…` code. The source file is `public/.well-known/discord` and must stay named exactly `discord` — no `.txt` or other extension. Vite copies `public/` only into `dist/`, so the published directory `site/` receives nothing automatically: `scripts/build-site.mjs` explicitly copies `public/.well-known/` to `site/.well-known/` and fails the build if the source file is missing. `netlify.toml` keeps the `/.well-known/*` rewrite above the catch-all `/*` rule; the existing static file wins over non-forced redirect rules. `npm run test:build` covers this copy step.

### Automatic updates from GitHub (recommended)

The existing Netlify project is linked to this repository: Netlify reported checks and a bot comment on [release PR #1](https://github.com/fixedlook/royal/pull/1). That release preview was first blocked before compilation by **"Build failed: unrecognized Git contributor"** for GitHub account `fixedlook`; the owner linked that GitHub identity under **Manage Git contributors**, and production builds from `main` now succeed (confirmed 2026-10-11 through the deployed homepage and `/version.json`). Keep the source private; do not change the plan or add paid seats without explicit owner authorization. Updates need **no manual file uploads or shared access tokens** once the build succeeds.

Expected settings in the **existing** [royal-nq project](https://app.netlify.com/projects/royal-nq), for reference (the GitHub link is already confirmed):

1. Keep the GitHub repository `fixedlook/royal` linked under **Project configuration → Build & deploy → Continuous deployment**. Do not create a replacement Netlify project or reconnect merely because a build failed.
2. Keep the project's configured production branch pointed at the Arena session branch — currently **`arena/49c75fd3-royal`**. The owner configured this on 2026-10-11; do **not** switch it back to `main` or restore the retired open-and-merge release workflow.
3. Leave the base directory empty. Use build command **`npm run build:site`** and publish directory **`site`**. Node 24 and the build settings are already defined in `netlify.toml`.

For requested changes, edit the React source, run `npm run test:build` and `npm run build:site` (plus `npm test` when UI behavior changes), then commit and push **only** the session branch `arena/49c75fd3-royal`. Because Netlify's production branch is that session branch, each push builds and deploys **https://royal-nq.netlify.app** directly — no merge is needed. Open one pull request from the session branch to `main` to keep `main` visible and generate a Netlify deploy preview (`https://deploy-preview-<PR number>--royal-nq.netlify.app`), and **leave the PR open**: never merge or close it, never switch to or push directly to `main`, and do not delete the session branch. Merging is **never required** for updates — production publishes from session-branch pushes whether or not the PR is ever merged, so the PR can stay open indefinitely. Report the branch name and the deploy-preview URL (taken from `gh pr checks` or the Netlify bot comment) after every push, and verify production directly: `https://royal-nq.netlify.app/version.json` must report the pushed commit. Owner-confirmed Netlify settings (2026-10-11): production branch `arena/49c75fd3-royal`, branch deploys limited to it, and deploy previews only for PRs against the production branch — so the standing session→`main` PR may no longer receive fresh preview builds, which is harmless because production itself is the definitive check. If a future session runs on a different `arena/…` branch, the same rules apply to that branch. Confirm the completed Netlify deployment before reporting that an update is live; a successful push alone is not deployment verification.

The production build also generates `/version.json` with the app name, build timestamp, and Netlify's `COMMIT_REF` (or `null` for a local build). This public, non-secret file helps confirm the exact Git commit served by the existing site.

The repository configuration does not establish the Netlify/GitHub link by itself. The previous session's temporary Netlify login is not present in this checkout. Netlify CLI's browser-approval login stores authorization in the environment that initiated it; it is not automatically shared across agent environments. At the latest check, this runtime could not reach the Netlify API, which also prevents starting that login flow here. Git-connected Netlify builds do not require sharing Netlify credentials with this runtime.

### Direct CLI publishing (authorized environments only)

- `npm run build:site` creates the standalone production directory `site/`.
- `npm run deploy:site` rebuilds and publishes to the existing site ID when Netlify authorization and network access are available. It does not create a site or change the URL.
- Use a Netlify CLI login outside the repository or a securely supplied `NETLIFY_AUTH_TOKEN`. An isolated login home can be selected with `NETLIFY_AUTH_HOME`. Never paste credentials into chat or commit them.
- `netlify.toml` supplies route fallback, fresh-version caching, and basic response headers.
- Non-secret site IDs, URLs, and the **last known** deployment snapshot are in `royal-deployment.json` at the repository root. These historical timestamps do not prove a new deployment occurred.
- Generated previews and production output are ignored by Git; builds use current source, not the uploaded HTML snapshots or source ZIP.

Hosting does not change the UI-only scope: market records, news, scores, and calendar values remain fictional fixtures.
