# Royal: production update workflow

The owner wants future changes requested in this chat published automatically, without manual file uploads. The last verified production URL is **https://pulse-nq.netlify.app**. The owner has requested renaming the same Netlify project to **royal-nq** (intended URL **https://royal-nq.netlify.app**). That provider-side rename is pending; changing repository files does not rename a Netlify address. Never create a replacement site. Update the current URL in the metadata only after confirming the rename with Netlify and the public website.

1. Edit the original source in `src/`, retaining the silver/graphite palette, UI-only fixtures and motion accessibility unless the owner asks otherwise.
2. Run the relevant Playwright/UI checks and `npm run build:site`.
3. Preferred publishing: once the existing Netlify project is linked to the private GitHub repository `fixedlook/royal`, commit and push only `arena/b7cce056-royal`. The Netlify production branch must match that branch for automatic production updates. `netlify.toml` defines the build command and publish directory.
4. Direct publishing with `npm run deploy:site` is an alternative only when valid Netlify authorization and network access are available. The previous session's temporary login is not part of this checkout. Never request credentials in chat or commit tokens; have the owner authorize through the provider's secure UI.
5. Verify Netlify's completed production deployment and the public website before reporting a change as live. A successful build or Git push is not proof of a deployment. If access or the GitHub link is missing, explicitly report the blocker rather than claiming publication.

Non-secret provider/site IDs, the last known deployment snapshot, and the requested rename are in `royal-deployment.json` at the repository root. Generated previews live in `.artifacts/`, and production HTML in `site/`; both are ignored by Git. The generated preview is `Royal-preview.html`. Root-level Pulse HTML exports and `Pulse-source.zip` are historical snapshots, not current build inputs.

Original `pulse.*` browser-storage keys are intentionally retained to avoid resetting existing preferences during the rebrand. A hostname change uses a different browser origin, so local preferences do not automatically transfer between the old and new addresses.

The GitHub repository is private. Browser-delivered HTML/CSS/JavaScript is necessarily public, as with any client-side website. Actual news fetching, calibrated scoring, accounts and alert delivery are still deferred.
