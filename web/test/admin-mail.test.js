'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const mail = require('../lib/admin-mail');

const base = { mode: 'list', names: 'Pepe', subject: 'Hola', body: 'Texto', zen: '', item: '' };

test('separa los nombres por coma, espacio o renglón y saca repetidos', () => {
  assert.deepEqual(mail.parseNames('Pepe, juan\nAna;pepe  Juan'), ['Pepe', 'juan', 'Ana']);
  assert.deepEqual(mail.parseNames(''), []);
});

test('una carta sin regalo', () => {
  const { mail: m, errors } = mail.validateMail(base);
  assert.deepEqual(errors, []);
  assert.equal(m.zen, 0);
  assert.equal(m.item, null);
  assert.equal(m.sender, mail.DEFAULT_SENDER);
});

test('el zen acepta separadores de miles y respeta el tope', () => {
  assert.equal(mail.validateMail({ ...base, zen: '1.000.000' }).mail.zen, 1000000);
  assert.equal(mail.validateMail({ ...base, zen: '2,000,000,000' }).mail.zen, mail.MAX_MONEY);
  assert.ok(mail.validateMail({ ...base, zen: '2000000001' }).errors.length > 0);
  assert.ok(mail.validateMail({ ...base, zen: '-5' }).errors.length > 0);
  assert.ok(mail.validateMail({ ...base, zen: '12abc' }).errors.length > 0);
});

test('el ítem tiene que ser una de las cajas', () => {
  const kundun = mail.validateMail({ ...base, item: 'box-kundun-3' }).mail.item;
  assert.deepEqual([kundun.section, kundun.index, kundun.level], [14, 11, 10]);
  assert.ok(mail.validateMail({ ...base, item: 'excellent-sword' }).errors.length > 0);
  for (const item of mail.GIFT_ITEMS) assert.equal(mail.giftItem(item.key), item);
});

test('los límites son bytes de UTF-8, como en el server', () => {
  assert.deepEqual(mail.validateMail({ ...base, subject: 'a'.repeat(64) }).errors, []);
  assert.ok(mail.validateMail({ ...base, subject: 'a'.repeat(65) }).errors.length > 0);
  assert.ok(mail.validateMail({ ...base, subject: 'ñ'.repeat(33) }).errors.length > 0);
  assert.deepEqual(mail.validateMail({ ...base, body: 'ñ'.repeat(500) }).errors, []);
  assert.ok(mail.validateMail({ ...base, body: 'ñ'.repeat(501) }).errors.length > 0);
});

test('el cuerpo conserva los renglones y el asunto no', () => {
  const { mail: m } = mail.validateMail({ ...base, subject: 'Hola\r\nmundo', body: 'Uno\r\nDos\u0007' });
  assert.equal(m.subject, 'Hola mundo');
  assert.equal(m.body, 'Uno\nDos');
});

test('"todos" no necesita nombres y la lista sí', () => {
  assert.deepEqual(mail.validateMail({ ...base, mode: 'all', names: '' }).errors, []);
  assert.ok(mail.validateMail({ ...base, names: '  ' }).errors.length > 0);
  const many = Array.from({ length: mail.MAX_RECIPIENTS + 1 }, (_, i) => `P${i}`).join(',');
  assert.ok(mail.validateMail({ ...base, names: many }).errors.length > 0);
});

test('la foto: pose, ángulo y zoom', () => {
  const { mail: m, errors } = mail.validateMail({ ...base, photo: 'Pepe', pose: '20', angle: '90', zoom: '3' });
  assert.deepEqual(errors, []);
  assert.deepEqual(m.photo, { name: 'Pepe', pose: 20, dir: (3 << 6) | 15 });
  assert.equal(m.sender, 'Pepe');
  assert.equal(mail.validateMail({ ...base, photo: 'Pepe' }).mail.photo.dir, mail.PHOTO_DEFAULT_ZOOM << 6);
  assert.ok(mail.validateMail({ ...base, photo: 'Pepe', pose: '24' }).errors.length > 0);
  assert.ok(mail.validateMail({ ...base, photo: 'Pepe', angle: '360' }).errors.length > 0);
});

test('sendMail arma la foto con el CharSet guardado', async () => {
  const calls = [];
  const charSet = Buffer.from([0x20, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]);
  const pool = {
    async query(sql, params) {
      calls.push({ sql, params });
      if (sql.includes('information_schema.TABLES')) return [[{ n: 1 }]];
      if (sql.startsWith('SELECT CharSet')) return [[{ CharSet: charSet }]];
      if (sql.startsWith('SELECT Name')) return [[{ Name: 'Pepe' }]];
      return [{ affectedRows: 1 }];
    }
  };
  const { mail: m } = mail.validateMail({ ...base, photo: 'Pepe', pose: '1', angle: '0', zoom: '2' });
  await mail.sendMail(pool, m, 'admin');
  const insert = calls.find((c) => c.sql.startsWith('INSERT INTO FriendMail'));
  assert.deepEqual([...insert.params[3]], [...charSet, 0x80, 1]);

  const empty = { async query(sql) { return sql.includes('information_schema.TABLES') ? [[{ n: 1 }]] : [[]]; } };
  assert.deepEqual(await mail.sendMail(empty, m, 'admin'), { sent: 0, missing: [], noPhoto: 'Pepe' });
});

test('sendMail no manda nada si falta un personaje', async () => {
  const queries = [];
  const pool = {
    async query(sql, params) {
      queries.push(sql);
      if (sql.startsWith('SELECT Name')) return [[{ Name: 'Pepe' }]];
      return [{ affectedRows: 1 }];
    }
  };
  const { mail: m } = mail.validateMail({ ...base, names: 'pepe, Nadie' });
  const result = await mail.sendMail(pool, m, 'admin');
  assert.deepEqual(result, { sent: 0, missing: ['Nadie'] });
  assert.equal(queries.length, 1);
});

test('sendMail inserta con el regalo y deja registro', async () => {
  const calls = [];
  const pool = {
    async query(sql, params) {
      calls.push({ sql, params });
      if (sql.startsWith('SELECT Name')) return [[{ Name: 'Pepe' }]];
      if (sql.startsWith('INSERT INTO FriendMail')) return [{ affectedRows: 1 }];
      return [{}];
    }
  };
  const { mail: m } = mail.validateMail({ ...base, names: 'pepe', zen: '500', item: 'gold-medal' });
  const result = await mail.sendMail(pool, m, 'admin');
  assert.deepEqual(result, { sent: 1, missing: [] });
  const insert = calls.find((c) => c.sql.startsWith('INSERT INTO FriendMail'));
  assert.equal(insert.params[3], null);
  assert.deepEqual(insert.params.slice(4), [500, 14, 11, 6, ['Pepe']]);
  assert.ok(calls.some((c) => c.sql.startsWith('INSERT INTO web_admin_mail')));
});
