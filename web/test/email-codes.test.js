'use strict';

const test = require('node:test');
const assert = require('node:assert');
const codes = require('../lib/email-codes');
const mailer = require('../lib/mailer');

// Una base mínima: sólo las consultas de web_email_codes.
function fakeDb() {
  const rows = new Map();
  return {
    rows,
    async query(sql, params) {
      const key = `${params[0]}|${params[1]}`;
      if (sql.startsWith('SELECT')) return [rows.has(key) ? [rows.get(key)] : []];
      if (sql.startsWith('INSERT')) { rows.set(key, { email: params[2], code_hash: params[3], tries: 0, sent_at: new Date() }); return [{}]; }
      if (sql.startsWith('DELETE')) { rows.delete(key); return [{}]; }
      if (sql.startsWith('UPDATE')) { rows.get(key).tries += 1; return [{}]; }
      throw new Error(sql);
    }
  };
}

test('forma del código y del email', () => {
  assert.match(codes.newCode(), /^[0-9]{6}$/);
  assert.strictEqual(codes.validEmail('yo@ejemplo.com'), true);
  assert.strictEqual(codes.validEmail('sin-arroba'), false);
  assert.strictEqual(codes.validEmail('a b@ejemplo.com'), false);
  assert.strictEqual(codes.validEmail(`${'a'.repeat(50)}@e.com`), false);
  assert.strictEqual(codes.maskEmail('emanuel@ejemplo.com'), 'em*****@ejemplo.com');
});

test('el código sirve una vez y espera un minuto para reenviar', async () => {
  const db = fakeDb();
  const code = await codes.issue(db, 'cuenta', codes.PURPOSE_UNLOCK, 'yo@ejemplo.com');
  assert.match(code, /^[0-9]{6}$/);
  assert.strictEqual(await codes.issue(db, 'cuenta', codes.PURPOSE_UNLOCK, 'yo@ejemplo.com'), null);
  assert.deepStrictEqual(await codes.pending(db, 'cuenta', codes.PURPOSE_UNLOCK), { email: 'yo@ejemplo.com' });
  assert.strictEqual(await codes.redeem(db, 'cuenta', codes.PURPOSE_EMAIL, code), null);       // otro propósito
  assert.deepStrictEqual(await codes.redeem(db, 'cuenta', codes.PURPOSE_UNLOCK, code), { email: 'yo@ejemplo.com' });
  assert.strictEqual(await codes.redeem(db, 'cuenta', codes.PURPOSE_UNLOCK, code), null);
});

test('cinco errores borran el código', async () => {
  const db = fakeDb();
  const code = await codes.issue(db, 'cuenta', codes.PURPOSE_EMAIL, 'yo@ejemplo.com');
  const wrong = code === '000000' ? '111111' : '000000';
  for (let i = 0; i < codes.MAX_TRIES; i += 1) assert.strictEqual(await codes.redeem(db, 'cuenta', codes.PURPOSE_EMAIL, wrong), null);
  assert.strictEqual(await codes.redeem(db, 'cuenta', codes.PURPOSE_EMAIL, code), null);
});

test('un código vencido no sirve', async () => {
  const db = fakeDb();
  const code = await codes.issue(db, 'cuenta', codes.PURPOSE_EMAIL, 'yo@ejemplo.com');
  assert.strictEqual(await codes.redeem(db, 'cuenta', codes.PURPOSE_EMAIL, code, Date.now() + codes.TTL_MS + 1000), null);
});

test('mailer: sin host o remitente no hay mail', () => {
  assert.strictEqual(mailer.settings({}), null);
  assert.strictEqual(mailer.settings({ SMTP_HOST: 'smtp.ejemplo.com' }), null);
  assert.deepStrictEqual(mailer.settings({ SMTP_HOST: 'smtp.ejemplo.com', SMTP_FROM: 'Mu <no@ejemplo.com>', SMTP_USER: 'u', SMTP_PASS: 'p' }),
    { host: 'smtp.ejemplo.com', port: 587, secure: false, from: 'Mu <no@ejemplo.com>', auth: { user: 'u', pass: 'p' } });
  assert.strictEqual(mailer.settings({ SMTP_HOST: 'h', SMTP_FROM: 'f', SMTP_SECURE: '1' }).port, 465);
});
