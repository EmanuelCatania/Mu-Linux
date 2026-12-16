// Un handler async que falla no puede tirar la web.

const test = require('node:test');
const assert = require('node:assert/strict');
const express = require('express');
const { guardAsync, errorPage } = require('../lib/async-routes');

test('un error en un handler async responde 500 y la web sigue', async (t) => {
  t.mock.method(console, 'error', () => {});
  const app = guardAsync(express());
  app.use(async (req, res, next) => { if (req.path === '/middleware') throw new Error('x'); next(); });
  app.get('/rota', (req, res, next) => next(), async () => { throw new Error('secreto'); });
  app.get('/sana', async (req, res) => { res.send('ok'); });
  const router = express.Router();
  router.get('/', (req, res) => res.send('router'));
  app.use('/router', router);
  app.use(errorPage);
  app.set('clave', 7);
  assert.equal(app.get('clave'), 7);

  const server = app.listen(0);
  t.after(() => server.close());
  const get = (path, accept = 'text/html') => fetch(`http://127.0.0.1:${server.address().port}${path}`, { headers: { accept } });
  for (const path of ['/rota', '/middleware']) {
    const res = await get(path);
    assert.equal(res.status, 500);
    assert.ok(!(await res.text()).includes('secreto'));
  }
  assert.equal((await get('/rota', 'application/json')).headers.get('content-type'), 'application/json; charset=utf-8');
  assert.equal(await (await get('/sana')).text(), 'ok');
  assert.equal(await (await get('/router')).text(), 'router');
});
