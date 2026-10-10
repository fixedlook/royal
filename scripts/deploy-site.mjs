import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const stateFile = path.join(root, 'royal-deployment.json');
if (!fs.existsSync(stateFile)) throw new Error('Deployment metadata is missing. Restore the existing Netlify site configuration; do not create a replacement site.');
const state = JSON.parse(fs.readFileSync(stateFile, 'utf8'));
if (state.provider !== 'netlify' || !state.site_id) throw new Error('The existing Netlify site ID must be configured before publishing.');
if (process.env.NETLIFY_SITE_ID && process.env.NETLIFY_SITE_ID !== state.site_id) throw new Error('NETLIFY_SITE_ID does not match the existing Royal site. Refusing to publish to a different site.');
if (!fs.existsSync(path.join(root, 'site', 'index.html'))) throw new Error('Build the website with npm run build:site first.');

// Prefer Netlify's GitHub integration for automatic builds. Direct publishing
// requires a current CLI login or NETLIFY_AUTH_TOKEN supplied securely by the
// runtime, never credentials committed to the project or pasted into chat.
const env = { ...process.env, NETLIFY_TELEMETRY_DISABLED: '1' };
if (process.env.NETLIFY_AUTH_HOME) {
  env.HOME = process.env.NETLIFY_AUTH_HOME;
  env.XDG_CONFIG_HOME = path.join(env.HOME, '.config');
}
const configHome = env.XDG_CONFIG_HOME || (env.HOME && path.join(env.HOME, '.config'));
const hasLocalConfig = configHome && fs.existsSync(path.join(configHome, 'netlify', 'config.json'));
if (!env.NETLIFY_AUTH_TOKEN && !hasLocalConfig) {
  throw new Error(`Netlify authorization is not available in this session. Link the existing ${state.site_name} site to fixedlook/royal for automatic Git deployments, or authorize the Netlify CLI outside the repository. No replacement site was created.`);
}

const deployArgs = ['deploy', '--prod', '--no-build', '--dir', path.join(root, 'site'), '--site', state.site_id, '--message', 'Royal update from Arena', '--json'];
const args = ['--yes', '--package=node@24', '--package=netlify-cli@27.12.0', '--', 'netlify', ...deployArgs];
console.log(`Publishing to the existing site: ${state.site_url}`);
const child = spawn('npx', args, { cwd: root, env, stdio: ['ignore', 'pipe', 'pipe'] });
let output = '';
child.stdout.on('data', chunk => { output += chunk.toString(); });
child.stderr.on('data', chunk => process.stderr.write(chunk));
const code = await new Promise((resolve, reject) => {
  child.once('error', reject);
  child.once('close', resolve);
});
if (code !== 0) {
  process.stderr.write(output);
  throw new Error('Publishing failed. Check Netlify authorization, renew it if needed, and retry the existing site. No replacement site was created.');
}
let result;
try { result = JSON.parse(output); }
catch { throw new Error('Netlify completed but returned an unexpected response. Verify its deployment status before retrying.'); }
state.status = 'deployed';
state.last_deploy_id = result.deploy_id || result.id || null;
state.last_deploy_url = result.deploy_url || null;
state.last_published_at = new Date().toISOString();
fs.writeFileSync(stateFile, JSON.stringify(state, null, 2) + '\n');
console.log(JSON.stringify(result, null, 2));
console.log(`Live website: ${state.site_url}`);
