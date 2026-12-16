// Título del sitio y franja de información del inicio.

const test = require('node:test');
const assert = require('node:assert/strict');
const express = require('express');
const { parseItems, parseStored, clean, registerSiteInfo, MAX_ITEMS } = require('../lib/site-info');

test('las filas sin título o sin valor no se guardan, y se recortan', () => {
  const items = parseItems({
    info_label: ['Experiencia', '', 'Drop', 'x'.repeat(50)],
    info_value: ['30x', '20%', '', 'v'],
    info_detail: ['  Normal\n', 'a', 'b', 'd'.repeat(80)]
  });
  assert.deepEqual(items[0], { label: 'Experiencia', value: '30x', detail: 'Normal' });
  assert.equal(items.length, 2);
  assert.equal(items[1].label.length, 30);
  assert.equal(items[1].detail.length, 60);
  assert.deepEqual(parseItems({ info_label: 'Versión', info_value: '0.97k' }), [{ label: 'Versión', value: '0.97k', detail: '' }]);
  const many = Array.from({ length: MAX_ITEMS + 3 }, (_, i) => String(i));
  assert.equal(parseItems({ info_label: many, info_value: many, info_detail: many }).length, MAX_ITEMS);
  assert.deepEqual(parseStored('no es json'), []);
  assert.deepEqual(parseStored('{"a":1}'), []);
  assert.equal(clean(['x'], 10), '');
});

test('guardar pide el CSRF de la sesión', async (t) => {
  let saved = null;
  const app = express();
  app.use(express.urlencoded({ extended: false }));
  // La sesión es la del encabezado: con "x-admin" tiene el token del formulario.
  app.use((req, _res, next) => { req.session = req.get('x-admin') ? { settingsCsrf: 'abc' } : {}; next(); });
  registerSiteInfo(app, {
    pool: { query: async (_sql, values) => { saved = values; return [{}]; } },
    requireAdmin: (_req, _res, next) => next(),
    requirePassword: (_req, _res, next) => next(),
    csrf: (req) => req.session.settingsCsrf
  });
  const server = app.listen(0, '127.0.0.1');
  await new Promise((resolve) => server.once('listening', resolve));
  t.after(() => { server.closeAllConnections(); server.close(); });
  const url = `http://127.0.0.1:${server.address().port}`;
  const post = (form, withSession = true) => fetch(url + '/admin/settings/site', { method: 'POST', redirect: 'manual', headers: { ...(withSession ? { 'x-admin': '1' } : {}), 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams(form) });
  assert.equal((await post({ csrf: 'abc', site_title: 'X' }, false)).status, 403);
  assert.equal((await post({ csrf: 'otro', site_title: 'X' })).status, 403);
  assert.equal(saved, null);
  const ok = await post([['csrf', 'abc'], ['site_title', ' Mi Server '], ['info_label', 'Exp'], ['info_value', '30x'], ['info_detail', '']]);
  assert.equal(ok.status, 302);
  assert.deepEqual(saved, ['Mi Server', JSON.stringify([{ label: 'Exp', value: '30x', detail: '' }])]);
});
