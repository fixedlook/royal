import fs from 'node:fs';
import path from 'node:path';
import { execSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const preview = path.join(root, '.artifacts', 'Royal-preview.html');
const output = path.join(root, 'site');
if (!fs.existsSync(preview)) throw new Error('Run npm run export:preview first.');
fs.mkdirSync(output, { recursive: true });
fs.copyFileSync(preview, path.join(output, 'index.html'));
// Discord verifies site ownership by fetching /.well-known/discord. Vite copies
// public/ into dist/, but the published directory is site/, so the verification
// file has to be copied explicitly or the live URL returns a 404. Fail loudly if
// it is ever renamed or removed instead of publishing a broken verification.
const wellKnownSource = path.join(root, 'public', '.well-known');
const discordSource = path.join(wellKnownSource, 'discord');
if (!fs.existsSync(discordSource)) {
  throw new Error(`Missing Discord verification file: ${discordSource}. It must be named exactly "discord" (no extension).`);
}
const wellKnownOutput = path.join(output, '.well-known');
fs.rmSync(wellKnownOutput, { recursive: true, force: true });
fs.cpSync(wellKnownSource, wellKnownOutput, { recursive: true });
if (fs.readFileSync(path.join(wellKnownOutput, 'discord'), 'utf8') !== fs.readFileSync(discordSource, 'utf8')) {
  throw new Error('The published Discord verification file does not match public/.well-known/discord.');
}
// Public, non-secret build information lets us verify Git-connected deploys
// without requiring access to the owner's host account or CLI credentials.
// Host-specific commit envs: Netlify COMMIT_REF, Cloudflare Pages
// CF_PAGES_COMMIT_SHA; repo HEAD is the final fallback (owner-local builds).
let buildCommit;
try {
  buildCommit = process.env.COMMIT_REF || process.env.CF_PAGES_COMMIT_SHA
    || execSync('git rev-parse HEAD', { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] }).trim();
} catch {
  buildCommit = null;
}
fs.writeFileSync(path.join(output, 'version.json'), JSON.stringify({
  app: 'Royal',
  commit: buildCommit,
  built_at: new Date().toISOString(),
}, null, 2) + '\n');
console.log(`Website build ready: ${path.join(output, 'index.html')}`);
console.log(`Discord verification ready: ${path.join(wellKnownOutput, 'discord')}`);
