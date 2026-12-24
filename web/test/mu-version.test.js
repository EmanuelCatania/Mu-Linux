'use strict';

const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const muVersion = require('../lib/mu-version');

test('los valores coinciden con MuVersion.h', (t) => {
  const header = path.join(__dirname, '..', '..', 'server', 'Source', 'MuServer', 'Common', 'MuVersion.h');
  if (!fs.existsSync(header)) return t.skip('fuera del repo (imagen de Docker)');
  const text = fs.readFileSync(header, 'utf8');
  const value = (name) => Number(new RegExp(`#define\\s+${name}\\s+(\\d+)`).exec(text)[1]);
  assert.strictEqual(muVersion.MU_VERSION_097, value('MU_VERSION_097'));
  assert.strictEqual(muVersion.MU_VERSION_098, value('MU_VERSION_098'));
  assert.strictEqual(muVersion.MU_VERSION_099, value('MU_VERSION_099'));
  const def = /#define\s+MU_VERSION\s+(MU_VERSION_\w+)/.exec(text)[1];
  assert.strictEqual(muVersion.DEFAULT_VERSION, value(def));
});

test('el editor usa la misma versión por defecto', (t) => {
  const editor = path.join(__dirname, '..', '..', 'editor', 'mu-version.js');
  if (!fs.existsSync(editor)) return t.skip('fuera del repo (imagen de Docker)');
  const editorVersion = require(editor);
  assert.strictEqual(editorVersion.DEFAULT_VERSION, muVersion.DEFAULT_VERSION);
  assert.strictEqual(editorVersion.MU_VERSION_099, muVersion.MU_VERSION_099);
});

test('versionName y parseVersion', () => {
  assert.strictEqual(muVersion.versionName(9700), '0.97');
  assert.strictEqual(muVersion.versionName(9800), '0.98');
  assert.strictEqual(muVersion.versionName(9900), '0.99');
  assert.strictEqual(muVersion.versionName(10100), '1.01');
  assert.strictEqual(muVersion.parseVersion('9700'), 9700);
  assert.strictEqual(muVersion.parseVersion('basura'), muVersion.DEFAULT_VERSION);
  assert.strictEqual(muVersion.parseVersion(''), muVersion.DEFAULT_VERSION);
});
