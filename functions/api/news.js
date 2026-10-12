// Cloudflare Pages Function — serves the live wire at /api/news.
// Same shared core as the Netlify adapter (lib/news-wire-core.mjs).
// FINNHUB_TOKEN comes from Pages → Settings → Environment variables (Secret)
// and is only read server-side; the core never echoes it.
import { wireHandler } from "../../lib/news-wire-core.mjs";

export async function onRequestGet(context) {
  return wireHandler({ FINNHUB_TOKEN: context.env?.FINNHUB_TOKEN }, context.request);
}
