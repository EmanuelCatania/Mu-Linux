'use strict';

const test = require('node:test');
const assert = require('node:assert');
const accountPassword = require('../lib/account-password');

test('bcrypt: lo que genera make() se verifica y no pide migrar', async () => {
  const stored = await accountPassword.make('secreto1', true);
  assert.strictEqual(stored.sql, '?');
  assert.strictEqual(stored.value.length, accountPassword.HASH_LENGTH);
  assert.ok(accountPassword.isHash(stored.value));
  assert.deepStrictEqual(await accountPassword.verify(stored.value, 'secreto1'), { ok: true, legacy: false });
  assert.deepStrictEqual(await accountPassword.verify(stored.value, 'secreto2'), { ok: false, legacy: false });
});

test('hash generado por el JoinServer (crypt_blowfish, $2b$)', async () => {
  // Vector de OpenBSD/crypt_blowfish: "U*U" con sal fija.
  const stored = Buffer.from('$2a$05$CCCCCCCCCCCCCCCCCCCCC.E5YPO9kmyuRGyh0XouQYb4YMJKvyOeW', 'latin1');
  assert.deepStrictEqual(await accountPassword.verify(stored, 'U*U'), { ok: true, legacy: false });
});

test('MD5 binario viejo: lo decide MySQL; si coincide entra y pide migrar', async () => {
  const stored = Buffer.alloc(16, 0x12);
  assert.deepStrictEqual(await accountPassword.verify(stored, 'clave99', 1), { ok: true, legacy: true });
  assert.deepStrictEqual(await accountPassword.verify(stored, 'clave99', 0), { ok: false, legacy: false });
});

test('un hash bcrypt no se acepta por la coincidencia MD5', async () => {
  const stored = Buffer.from('$2a$05$CCCCCCCCCCCCCCCCCCCCC.E5YPO9kmyuRGyh0XouQYb4YMJKvyOeW', 'latin1');
  assert.deepStrictEqual(await accountPassword.verify(stored, 'otra', 1), { ok: false, legacy: false });
});

test('texto plano viejo: entra y pide migrar', async () => {
  assert.deepStrictEqual(await accountPassword.verify(Buffer.from('abc123'), 'abc123'), { ok: true, legacy: true });
});

test('contraseña vacía nunca entra', async () => {
  assert.deepStrictEqual(await accountPassword.verify(Buffer.alloc(0), '', 1), { ok: false, legacy: false });
});

test('sin la columna ancha el MD5 lo calcula MySQL', async () => {
  assert.deepStrictEqual(await accountPassword.make('clave99', false), { sql: 'UNHEX(MD5(?))', value: 'clave99' });
});

test('reglas de la contraseña nueva: mínimo en caracteres, tope en bytes', () => {
  const { problem } = accountPassword;
  assert.strictEqual(problem('abcde'), 'short');
  assert.strictEqual(problem('abcdef'), '');
  assert.strictEqual(problem('ñandú1'), '');
  assert.strictEqual(problem('a'.repeat(72)), '');
  assert.strictEqual(problem('a'.repeat(73)), 'long');
  assert.strictEqual(problem('密'.repeat(24)), '');
  assert.strictEqual(problem('密'.repeat(25)), 'long');
  assert.strictEqual(problem('una frase "con" \'comillas\' y espacios'), '');
  assert.strictEqual(problem('abc\u0007def'), 'invalid');
});

test('la misma ñ escrita de dos formas es la misma contraseña', async () => {
  const stored = await accountPassword.make('contrasen\u0303a', true);
  assert.strictEqual((await accountPassword.verify(stored.value, 'contrase\u00f1a')).ok, true);
  assert.strictEqual((await accountPassword.verify(stored.value, 'contrasen\u0303a')).ok, true);
  assert.strictEqual((await accountPassword.verify(stored.value, 'contrasena')).ok, false);
});
