import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

// Make the UI usable as one offline HTML file, including local fonts.
// This is particularly useful in file viewers with no network access.
const root = fileURLToPath(new URL('..', import.meta.url));
const dist = path.join(root, 'dist');
const readAsset = (url) => fs.readFileSync(path.join(dist, url.replace(/^\//, '')));
let html = fs.readFileSync(path.join(dist, 'index.html'), 'utf8');

html = html.replace(/<link[^>]*rel="stylesheet"[^>]*href="([^"]+)"[^>]*>/g, (_, url) => {
  let css = readAsset(url).toString('utf8');
  css = css.replace(/url\((['"]?)(\/assets\/[^'")]+)\1\)/g, (_, quote, asset) => {
    const mime = asset.endsWith('.woff2') ? 'font/woff2' : asset.endsWith('.woff') ? 'font/woff' : 'application/octet-stream';
    return `url("data:${mime};base64,${readAsset(asset).toString('base64')}")`;
  });
  return `<style>${css}</style>`;
});

html = html.replace(/<script[^>]*src="([^"]+)"[^>]*><\/script>/g, (_, url) => {
  let js = readAsset(url).toString('utf8').replace(/<\/script/gi, '<\\/script');
  // Public and bundled image URLs must be embedded too: the file viewer is offline.
  js = js.replace(/(["'])(\/(?:images|assets)\/[^"']+\.(?:webp|png|jpe?g|svg))\1/g, (_, quote, asset) => {
    const ext = path.extname(asset).toLowerCase();
    const mime = { '.webp': 'image/webp', '.png': 'image/png', '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg', '.svg': 'image/svg+xml' }[ext];
    return JSON.stringify(`data:${mime};base64,${readAsset(asset).toString('base64')}`);
  });
  return `<script type="module">${js}</script>`;
});

const icon = fs.readFileSync(path.join(root, 'public', 'favicon.svg')).toString('base64');
html = html.replace('href="/favicon.svg"', `href="data:image/svg+xml;base64,${icon}"`);
html = html.replace('<html lang="en">', '<!-- Royal: front-end UI preview. All market data and scores are fictional. -->\n<html lang="en">');
const licenses = ['syne', 'manrope', 'geist-mono'].map(name => {
  const file = path.join(root, 'font-licenses', `${name}-LICENSE.txt`);
  return fs.existsSync(file) ? `${name.toUpperCase()}\n${fs.readFileSync(file, 'utf8')}` : '';
}).filter(Boolean).join('\n\n');
if (licenses) html = html.replace('</head>', `<!-- Embedded typeface license notices\n${licenses.replace(/-->/g, '-- >')}\n-->\n</head>`);
const destination = path.join(root, '.artifacts', 'Royal-preview.html');
fs.mkdirSync(path.dirname(destination), { recursive: true });
fs.writeFileSync(destination, html);
console.log(`Standalone preview created: ${destination} (${Math.round(Buffer.byteLength(html) / 1024)} KB)`);
