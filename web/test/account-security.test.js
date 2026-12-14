'use strict';

const test = require('node:test');
const assert = require('node:assert');
const security = require('../lib/account-security');

// RFC 6238, apéndice B: secreto "12345678901234567890" con SHA-1.
const RFC_SECRET = security.encodeSecret(Buffer.from('12345678901234567890', 'ascii'));

test('base32 ida y vuelta', () => {
  assert.strictEqual(RFC_SECRET, 'GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ');
  assert.strictEqual(security.decodeSecret(RFC_SECRET).toString('ascii'), '12345678901234567890');
  assert.strictEqual(security.decodeSecret('no es base32!'), null);
  assert.strictEqual(security.newSecret().length, 32);
});

test('TOTP: vectores de la RFC 6238', () => {
  const secret = security.decodeSecret(RFC_SECRET);
  assert.strictEqual(security.codeAt(secret, Math.floor(59 / 30)), 287082);
  assert.strictEqual(security.codeAt(secret, Math.floor(1111111109 / 30)), 81804);
  assert.strictEqual(security.codeAt(secret, Math.floor(1234567890 / 30)), 5924);
});

test('TOTP: ventana de un paso y sin repetir', () => {
  const now = 1111111109;
  const step = Math.floor(now / 30);
  assert.strictEqual(security.verifyCode(RFC_SECRET, '081804', now), step);
  assert.strictEqual(security.verifyCode(RFC_SECRET, '081804', now + 30), step);       // el paso anterior
  assert.strictEqual(security.verifyCode(RFC_SECRET, '081804', now + 90), 0);          // ya venció
  assert.strictEqual(security.verifyCode(RFC_SECRET, '081804', now, step), 0);         // ya usado
  assert.strictEqual(security.verifyCode(RFC_SECRET, '81804', now), 0);                // faltan dígitos
  assert.strictEqual(security.verifyCode(RFC_SECRET, 'abcdef', now), 0);
});

test('secundaria: lo mismo que acepta el JoinServer', () => {
  assert.ok(security.validSecondary('abcd'));
  assert.ok(security.validSecondary('A1b2-C3d4!'));
  assert.ok(!security.validSecondary('abc'));
  assert.ok(!security.validSecondary('12345678901'));
  assert.ok(!security.validSecondary("ab'cd"));
  assert.ok(!security.validSecondary('ab cd'));
  assert.ok(!security.validSecondary('ab\\cd'));
});

test('QR: tamaño por versión y patrones fijos', () => {
  const url = security.otpauthUrl('EmaTrolazo', 'FTMYOCW2VG5IWVABH4BGLCGNAOTGCLSJ');
  assert.strictEqual(url, 'otpauth://totp/MU:EmaTrolazo?secret=FTMYOCW2VG5IWVABH4BGLCGNAOTGCLSJ&issuer=MU');
  const modules = security.qrMatrix(url);
  assert.strictEqual(modules.length, 33);                                   // 76 bytes: versión 4
  assert.strictEqual(security.qrMatrix(url + '&algorithm=SHA1').length, 37);  // versión 5
  // Las tres esquinas con su patrón de búsqueda.
  for (const [x, y] of [[0, 0], [32, 0], [0, 32]]) assert.strictEqual(modules[y][x], true);
  assert.strictEqual(modules[3][3], true);
  assert.strictEqual(modules[1][1], false);
  assert.strictEqual(security.qrMatrix('a').length, 21);                    // versión 1
  assert.strictEqual(security.qrMatrix('x'.repeat(300)), null);             // no entra
  assert.match(security.qrSvg(url), /^<svg [^>]*viewBox="0 0 41 41"/);
});

test('códigos de respaldo: forma y diferencia con la secundaria', () => {
  const code = security.newBackupCode();
  assert.match(code, /^[A-HJ-NP-Z2-9]{5}-[A-HJ-NP-Z2-9]{5}$/);
  assert.strictEqual(security.normalizeBackup(code.toLowerCase()), code.replace('-', ''));
  assert.strictEqual(security.normalizeBackup('12345'), '');
  assert.strictEqual(security.looksLikeBackup(code), true);
  assert.strictEqual(security.looksLikeBackup(code.replace('-', ' ')), true);
  assert.strictEqual(security.looksLikeBackup('123456'), false);        // código de la app
  assert.strictEqual(security.looksLikeBackup('mi-clave'), false);      // una secundaria con guión
});
