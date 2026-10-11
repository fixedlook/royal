import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const buildScript = fileURLToPath(new URL('./build-site.mjs', import.meta.url));
const preview = '<!doctype html><title>Royal — NQ News Intelligence</title><main>Royal</main>';
const discordCode = 'dh=54e6bd20aaac44c752933fadad7889185f41d8b0\n';

function project(t, { withPreview = true, withDiscord = true } = {}) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'royal-build-test-'));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  fs.mkdirSync(path.join(root, 'scripts'));
  fs.copyFileSync(buildScript, path.join(root, 'scripts', 'build-site.mjs'));
  if (withPreview) {
    fs.mkdirSync(path.join(root, '.artifacts'));
    fs.writeFileSync(path.join(root, '.artifacts', 'Royal-preview.html'), preview);
  }
  if (withDiscord) {
    fs.mkdirSync(path.join(root, 'public', '.well-known'), { recursive: true });
    fs.writeFileSync(path.join(root, 'public', '.well-known', 'discord'), discordCode);
  }
  return root;
}

function build(root, commit) {
  const env = { ...process.env };
  delete env.COMMIT_REF;
  if (commit) env.COMMIT_REF = commit;
  return spawnSync(process.execPath, [path.join(root, 'scripts', 'build-site.mjs')], {
    cwd: root,
    env,
    encoding: 'utf8',
  });
}

test('production build copies Royal HTML and exposes the supplied Git revision', t => {
  const root = project(t);
  const commit = '400931d4b76b851758c76adc2cb0f43a04386653';
  const result = build(root, commit);
  assert.equal(result.status, 0, result.stderr);
  assert.equal(fs.readFileSync(path.join(root, 'site', 'index.html'), 'utf8'), preview);
  const version = JSON.parse(fs.readFileSync(path.join(root, 'site', 'version.json'), 'utf8'));
  assert.equal(version.app, 'Royal');
  assert.equal(version.commit, commit);
  assert.ok(Number.isFinite(Date.parse(version.built_at)));
  assert.deepEqual(Object.keys(version).sort(), ['app', 'built_at', 'commit']);
});

test('production build publishes the Discord verification file at /.well-known/discord', t => {
  const root = project(t);
  const result = build(root);
  assert.equal(result.status, 0, result.stderr);
  const published = path.join(root, 'site', '.well-known', 'discord');
  assert.equal(fs.existsSync(published), true, 'site/.well-known/discord must be published');
  assert.equal(fs.readFileSync(published, 'utf8'), discordCode);
  assert.match(fs.readFileSync(published, 'utf8'), /^dh=/);
});

test('production build fails when the Discord verification file is missing', t => {
  const root = project(t, { withDiscord: false });
  const result = build(root);
  assert.notEqual(result.status, 0);
  assert.match(result.stderr, /Missing Discord verification file/);
});

test('local builds do not claim a Netlify Git revision', t => {
  const root = project(t);
  const result = build(root);
  assert.equal(result.status, 0, result.stderr);
  const version = JSON.parse(fs.readFileSync(path.join(root, 'site', 'version.json'), 'utf8'));
  assert.equal(version.app, 'Royal');
  assert.equal(version.commit, null);
});

test('missing current preview fails instead of reusing a historical Pulse export', t => {
  const root = project(t, { withPreview: false });
  fs.writeFileSync(path.join(root, 'Pulse-preview.html'), '<title>Pulse</title>');
  const result = build(root);
  assert.notEqual(result.status, 0);
  assert.match(result.stderr, /Run npm run export:preview first/);
  assert.equal(fs.existsSync(path.join(root, 'site', 'index.html')), false);
});
