# Pulse: production update workflow

The owner wants future changes requested in this chat published automatically, without manual file uploads. The existing production URL is **https://pulse-nq.netlify.app**. Never create a replacement site or change that URL without explicit authorization.

1. Edit the original source in `src/`, retaining the silver/graphite palette, UI-only fixtures and motion accessibility unless the owner asks otherwise.
2. Run the relevant Playwright/UI checks and `npm run build:site`.
3. Preferred publishing: once the existing Netlify project is linked to the private GitHub repository `fixedlook/royal`, commit and push only `arena/b7cce056-royal`. The Netlify production branch must match that branch for automatic production updates. `netlify.toml` defines the build command and publish directory.
4. Direct publishing with `npm run deploy:site` is an alternative only when valid Netlify authorization and network access are available. The previous session's temporary login is not part of this checkout. Never request credentials in chat or commit tokens; have the owner authorize through the provider's secure UI.
5. Verify Netlify's completed production deployment and the public website before reporting a change as live. A successful build or Git push is not proof of a deployment. If access or the GitHub link is missing, explicitly report the blocker rather than claiming publication.

Non-secret provider/site IDs and the last known deployment snapshot are in `pulse-deployment.json` at the repository root. Generated previews live in `.artifacts/`, and production HTML in `site/`; both are ignored by Git. Root-level HTML exports and `Pulse-source.zip` are historical snapshots, not current build inputs.

The GitHub repository is private. Browser-delivered HTML/CSS/JavaScript is necessarily public, as with any client-side website. Actual news fetching, calibrated scoring, accounts and alert delivery are still deferred.
