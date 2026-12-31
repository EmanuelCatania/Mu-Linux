const test = require('node:test');
const assert = require('node:assert/strict');
const express = require('express');
const session = require('express-session');
const { csrf, valid, newToken, isAdminPath, middleware } = require('../lib/csrf');

test('el token CSRF es aleatorio y se compara en tiempo constante', () => {
  const a = newToken();
  const b = newToken();
  assert.match(a, /^[0-9a-f]{64}$/);
  assert.notEqual(a, b);
  const req = { session: { settingsCsrf: a } };
  assert.equal(csrf(req), a);
  assert.equal(valid(req, a), true);
  assert.equal(valid(req, `${a}0`), false);
  assert.equal(valid(req, b), false);
  assert.equal(valid(req, ['x']), false);
  assert.equal(valid({ session: {} }, a), false);
  assert.equal(isAdminPath({ path: '/admin/password' }), true);
  assert.equal(isAdminPath({ path: '/ADMIN/password' }), true);
  assert.equal(isAdminPath({ path: '/administrator' }), false);
});

test('el middleware protege POST/PUT de /admin por campo o encabezado y rota el token', async (t) => {
  const app = express();
  app.use(express.urlencoded({ extended: false }));
  app.use(session({ secret: 'prueba-local-sin-datos-reales', resave: false, saveUninitialized: false }));
  app.use((req, res, next) => {
    res.locals.t = (text) => text;
    next();
  });
  app.use(middleware());
  app.get('/admin/login', (req, res) => res.json({ csrf: res.locals.csrfToken }));
  app.post('/admin/login', (req, res) => res.json({ ok: true, csrf: res.locals.csrfToken }));
  app.post('/admin/server-editor/api/test', (req, res) => res.json({ ok: true }));
  app.post('/admin/rotate', (req, res) => {
    req.session.settingsCsrf = newToken();
    res.json({ ok: true });
  });
  app.post('/public', (req, res) => res.json({ ok: true }));

  const server = app.listen(0, '127.0.0.1');
  await new Promise((resolve) => server.once('listening', resolve));
  t.after(() => {
    server.closeAllConnections();
    server.close();
  });
  const base = `http://127.0.0.1:${server.address().port}`;
  const first = await fetch(`${base}/admin/login`);
  const cookie = first.headers.get('set-cookie').split(';')[0];
  const { csrf: token } = await first.json();

  assert.equal((await fetch(`${base}/admin/login`, { method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams({ username: 'admin', password: 'x' }), redirect: 'manual' })).status, 403);
  assert.equal((await fetch(`${base}/ADMIN/login`, { method: 'POST', headers: { Cookie: cookie, 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams({ csrf: 'otro' }), redirect: 'manual' })).status, 403);
  assert.equal((await fetch(`${base}/admin/login`, { method: 'POST', headers: { Cookie: cookie, 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams({ csrf: 'otro' }), redirect: 'manual' })).status, 403);
  assert.equal((await fetch(`${base}/admin/login`, { method: 'POST', headers: { Cookie: cookie, 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams({ csrf: token }), redirect: 'manual' })).status, 200);
  assert.equal((await fetch(`${base}/admin/server-editor/api/test`, { method: 'POST', headers: { Cookie: cookie, 'X-CSRF-Token': token, 'Content-Type': 'application/json' }, body: '{}' })).status, 200);
  assert.equal((await fetch(`${base}/admin/server-editor/api/test`, { method: 'POST', headers: { Cookie: cookie, 'Content-Type': 'application/json' }, body: '{}' })).status, 403);
  assert.equal((await fetch(`${base}/public`, { method: 'POST' })).status, 200);

  assert.equal((await fetch(`${base}/admin/rotate`, { method: 'POST', headers: { Cookie: cookie, 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams({ csrf: token }) })).status, 200);
  assert.equal((await fetch(`${base}/admin/login`, { method: 'POST', headers: { Cookie: cookie, 'Content-Type': 'application/x-www-form-urlencoded' }, body: new URLSearchParams({ csrf: token }) })).status, 403);
});
