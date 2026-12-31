'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const panel = require('../lib/launcher-panel');

test('arma Data/Launcher.json sólo con los campos que tienen valor', () => {
  const config = panel.buildConfig({
    connectServers: 'mu.ejemplo.com:44405\n\n otro.ejemplo.com:44405 ',
    patchUrls: '',
    baseTag: '0.97.50',
    baseSource: '',
    news: 'Hola\r\nmundo',
    web: 'https://mu.ejemplo.com'
  });
  assert.deepEqual(config, {
    connectServers: ['mu.ejemplo.com:44405', 'otro.ejemplo.com:44405'],
    base: { tag: '0.97.50' },
    news: 'Hola\nmundo',
    web: 'https://mu.ejemplo.com'
  });
  assert.equal(panel.serializeConfig({}), '{}\n');
});

test('rechaza lo que el launcher no aceptaría', () => {
  const bad = [
    { connectServers: 'sin-puerto' },
    { connectServers: 'host:70000' },
    { patchUrls: 'ftp://x' },
    { baseTag: 'latest' },
    { baseSource: 'no es repo' },
    { baseKey: 'abc' },
    { web: 'javascript:alert(1)' },
    { news: 'x'.repeat(2001) },
    { connectServers: Array.from({ length: 9 }, (_, i) => `h${i}.com:1`) }
  ];
  for (const input of bad) {
    assert.throws(() => panel.buildConfig(input), panel.LauncherPanelError, JSON.stringify(input).slice(0, 60));
  }
});

test('lee ServerVersion de StartUp.dat', () => {
  const dat = '[GameServerInfo]\r\nServerName=x\r\nServerVersion=0.97.40 ;comentario\r\nServerSerial=abc\r\n';
  assert.equal(panel.parseServerVersion(dat), '0.97.40');
  assert.equal(panel.parseServerVersion('nada'), '');
});

test('avisa si el parche publicado no es de la base que baja el launcher', () => {
  const checks = panel.buildChecks({
    updatesEnabled: true,
    config: { base: { tag: '0.97.50' } },
    configText: '{}',
    status: null,
    manifest: { requires: { base: '0.97.46' } },
    announce: null
  });
  assert.equal(checks.length, 1);
  assert.equal(checks[0].level, 'error');
  assert.match(checks[0].text, /0\.97\.46.*0\.97\.50/);
});

test('lo publicado manda sobre lo guardado y sin diferencias no hay avisos', () => {
  const ok = panel.buildChecks({
    updatesEnabled: true,
    config: { base: { tag: '0.97.46' } },
    configText: '{}',
    status: { patches: { state: 'published' }, launcher: { state: 'ok' }, config: { state: 'ok' } },
    manifest: { requires: { base: '0.97.50' } },
    announce: { base: { tag: '0.97.50' } }
  });
  assert.deepEqual(ok, []);
});

test('informa parches desactivados, JSON roto y errores de mu-patch', () => {
  const checks = panel.buildChecks({
    updatesEnabled: false,
    config: null,
    configText: '{roto',
    status: { patches: { state: 'error', message: 'falta main.exe' }, launcher: { state: 'ok' }, config: { state: 'error', message: 'x' } },
    manifest: null,
    announce: null
  });
  assert.equal(checks.length, 4);
  assert.ok(checks.some((c) => /MU_UPDATE_ENABLED/.test(c.text)));
  assert.ok(checks.some((c) => /falta main\.exe/.test(c.text)));
});

test('resume las releases y descarta borradores', () => {
  const list = panel.summarizeReleases([
    { tag_name: '0.97.50', name: '0.97.50 (pre-release)', prerelease: true, draft: false },
    { tag_name: '0.97.51', draft: true },
    { name: 'sin tag' }
  ]);
  assert.deepEqual(list, [{ tag: '0.97.50', name: '0.97.50 (pre-release)', prerelease: true, published: '' }]);
  assert.deepEqual(panel.summarizeReleases(null), []);
  // Por fecha vendrían intercaladas; se ordenan por versión.
  const mixed = ['0.97.60', '0.98.01', '0.97.100', '0.98.00', '0.97.59'].map((tag) => ({ tag_name: tag }));
  assert.deepEqual(panel.summarizeReleases(mixed).map((r) => r.tag), ['0.98.01', '0.98.00', '0.97.100', '0.97.60', '0.97.59']);
});
