import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const preview = path.join(root, '.artifacts', 'Royal-preview.html');
const output = path.join(root, 'site');
if (!fs.existsSync(preview)) throw new Error('Run npm run export:preview first.');
fs.mkdirSync(output, { recursive: true });
fs.copyFileSync(preview, path.join(output, 'index.html'));
// Public, non-secret build information lets us verify Git-connected deploys
// without requiring access to the owner's Netlify account or CLI credentials.
fs.writeFileSync(path.join(output, 'version.json'), JSON.stringify({
  app: 'Royal',
  commit: process.env.COMMIT_REF || null,
  built_at: new Date().toISOString(),
}, null, 2) + '\n');
console.log(`Website build ready: ${path.join(output, 'index.html')}`);
