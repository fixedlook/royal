import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const stateFile = path.join(root, '..', 'pulse-deployment.json');
if (!fs.existsSync(stateFile)) throw new Error('Deployment metadata is missing. Restore the existing Netlify site configuration; do not create a replacement site.');
const state = JSON.parse(fs.readFileSync(stateFile, 'utf8'));
if (state.provider !== 'netlify' || !state.site_id) throw new Error('The existing Netlify site ID must be configured before publishing.');
if (!fs.existsSync(path.join(root, 'site', 'index.html'))) throw new Error('Build the website with npm run build:site first.');

// Credentials stay in a temporary authentication home, never in the project,
// exported HTML, source ZIP, or deployment metadata. Renew authorization if
// the sandbox/session no longer has access; never silently create a new URL.
const authHome = state.auth_home || '/tmp/pulse-netlify-home';
const env = {
  ...process.env,
  HOME: authHome,
  XDG_CONFIG_HOME: path.join(authHome, '.config'),
  NETLIFY_TELEMETRY_DISABLED: '1',
};
const deployArgs = ['deploy', '--prod', '--no-build', '--dir', path.join(root, 'site'), '--site', state.site_id, '--message', 'Pulse update from Arena', '--json'];
const localCli = state.node && state.cli && fs.existsSync(state.node) && fs.existsSync(state.cli);
const command = localCli ? state.node : 'npx';
const args = localCli
  ? [state.cli, ...deployArgs]
  : ['--yes', '--package=node@24', '--package=netlify-cli@27.12.0', '--', 'netlify', ...deployArgs];
console.log(`Publishing to the existing site: ${state.site_url}`);
const child = spawn(command, args, { cwd: root, env, stdio: ['ignore', 'pipe', 'pipe'] });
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
fs.writeFileSync(stateFile, JSON.stringify(state, null, 2));
console.log(JSON.stringify(result, null, 2));
console.log(`Live website: ${state.site_url}`);
