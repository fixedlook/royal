import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const preview = path.join(root, '.artifacts', 'Pulse-preview.html');
const output = path.join(root, 'site');
if (!fs.existsSync(preview)) throw new Error('Run npm run export:preview first.');
fs.mkdirSync(output, { recursive: true });
fs.copyFileSync(preview, path.join(output, 'index.html'));
console.log(`Website build ready: ${path.join(output, 'index.html')}`);
