import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const buildScript = fileURLToPath(new URL('./build-site.mjs', import.meta.url));
const preview = '<!doctype html><title>Royal — NQ News Intelligence</title><main>Royal</main>';

function project(t, withPreview = true) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'royal-build-test-'));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  fs.mkdirSync(path.join(root, 'scripts'));
  fs.copyFileSync(buildScript, path.join(root, 'scripts', 'build-site.mjs'));
  if (withPreview) {
    fs.mkdirSync(path.join(root, '.artifacts'));
    fs.writeFileSync(path.join(root, '.artifacts', 'Royal-preview.html'), preview);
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

test('local builds do not claim a Netlify Git revision', t => {
  const root = project(t);
  const result = build(root);
  assert.equal(result.status, 0, result.stderr);
  const version = JSON.parse(fs.readFileSync(path.join(root, 'site', 'version.json'), 'utf8'));
  assert.equal(version.app, 'Royal');
  assert.equal(version.commit, null);
});

test('missing current preview fails instead of reusing a historical Pulse export', t => {
  const root = project(t, false);
  fs.writeFileSync(path.join(root, 'Pulse-preview.html'), '<title>Pulse</title>');
  const result = build(root);
  assert.notEqual(result.status, 0);
  assert.match(result.stderr, /Run npm run export:preview first/);
  assert.equal(fs.existsSync(path.join(root, 'site', 'index.html')), false);
});
