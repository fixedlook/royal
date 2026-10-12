// Cloudflare Workers adapter for the live wire — serves /api/news from the
// shared portable core; everything else falls through to static assets
// (Vite build in site/, uploaded with the Worker). Keys come from Worker
// env vars (Settings → Environment variables) and are never echoed.
import { wireHandler } from "../lib/news-wire-core.mjs";

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === "/api/news" && request.method === "GET") {
      return wireHandler({ FINNHUB_TOKEN: env?.FINNHUB_TOKEN }, request);
    }
    return env.ASSETS.fetch(request);
  },
};
