const test = require('node:test');
const assert = require('node:assert/strict');
const { createTurnstileVerifier, SITEVERIFY_URL } = require('../lib/turnstile');

const silentLogger = { warn() {} };

test('Turnstile falla cerrado si se configura la site key o se exige, y en desarrollo sin configurar pasa', async () => {
  assert.equal(await createTurnstileVerifier({ logger: silentLogger })('', ''), true);
  assert.equal(await createTurnstileVerifier({ siteKey: 'site', logger: silentLogger })('token', ''), false);
  assert.equal(await createTurnstileVerifier({ required: true, logger: silentLogger })('token', ''), false);
});

test('Turnstile verifica contra siteverify y manda el token y la IP', async () => {
  let call = null;
  const verify = createTurnstileVerifier({
    secretKey: 'secret-test',
    logger: silentLogger,
    fetchImpl: async (url, init) => {
      call = { url, init };
      return { ok: true, json: async () => ({ success: true }) };
    }
  });
  assert.equal(await verify('token-test', '203.0.113.10'), true);
  assert.equal(call.url, SITEVERIFY_URL);
  assert.equal(call.init.method, 'POST');
  assert.equal(call.init.headers['Content-Type'], 'application/x-www-form-urlencoded');
  const body = new URLSearchParams(call.init.body);
  assert.equal(body.get('secret'), 'secret-test');
  assert.equal(body.get('response'), 'token-test');
  assert.equal(body.get('remoteip'), '203.0.113.10');
  assert.ok(call.init.signal);
});

test('Turnstile convierte timeout, red y respuestas inválidas en false sin filtrar secretos', async () => {
  const warnings = [];
  const verify = createTurnstileVerifier({
    secretKey: 'secret-test',
    logger: { warn: (...args) => warnings.push(args.join(' ')) },
    timeoutMs: 5,
    fetchImpl: async (_url, { signal }) => new Promise((_resolve, reject) => {
      signal.addEventListener('abort', () => {
        const err = new Error('aborted');
        err.name = 'AbortError';
        reject(err);
      });
    })
  });
  assert.equal(await verify('token-test', ''), false);
  assert.match(warnings[0], /AbortError/);
  assert.doesNotMatch(warnings[0], /secret-test|token-test/);

  assert.equal(await createTurnstileVerifier({ secretKey: 's', logger: silentLogger, fetchImpl: async () => ({ ok: false }) })('t', ''), false);
  assert.equal(await createTurnstileVerifier({ secretKey: 's', logger: silentLogger, fetchImpl: async () => ({ ok: true, json: async () => ({ success: false }) }) })('t', ''), false);
  assert.equal(await createTurnstileVerifier({ secretKey: 's', logger: silentLogger })('', ''), false);
});
