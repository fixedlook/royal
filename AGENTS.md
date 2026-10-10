# Pulse: production update workflow

The owner wants all future changes requested in this chat published automatically, without manual file uploads. The production URL is **https://pulse-nq.netlify.app**.

1. Edit the original source in this project, retaining the silver/graphite palette, UI-only fixtures and motion accessibility unless the owner asks otherwise.
2. Run the relevant Playwright/UI checks and production build.
3. Run `npm run deploy:site` to rebuild and publish to the existing Netlify project.
4. Verify the public website and report the same URL. Do not only update a local preview, and do not silently create a replacement site.

Non-secret provider/site IDs are in `../pulse-deployment.json`. Hosting credentials are outside the saved workspace in a temporary authentication home. If credentials are lost or expire, obtain a fresh owner authorization; never ask for their password or publish tokens. No public GitHub repository was created.

The source remains private. Browser-delivered HTML/CSS/JavaScript is necessarily public, as with any client-side website. Actual news fetching, calibrated scoring, accounts and alert delivery are still deferred.
