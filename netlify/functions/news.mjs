// Netlify adapter for the live wire — thin wrapper around the portable core
// (lib/news-wire-core.mjs). Env (incl. test hooks) is piped from process.env
// at call time; keys are never echoed or logged. Behavior MUST stay identical
// to the Cloudflare adapters (worker/index.js, functions/api/news.js).
import { wireHandler } from "../../lib/news-wire-core.mjs";

export default async function handler(request) {
  return wireHandler(
    {
      NEWS_WIRE_BASE_URL: process.env.NEWS_WIRE_BASE_URL,
      FINNHUB_TOKEN: process.env.FINNHUB_TOKEN,
      FINNHUB_BASE_URL: process.env.FINNHUB_BASE_URL,
    },
    request,
  );
}
