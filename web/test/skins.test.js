const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const skins = require('../lib/skins');

const REPO_FILE = path.join(__dirname, '..', '..', 'server', 'MuServer', 'Data', 'Skins', 'Skins.toml');
const read = (file) => fs.readFileSync(file, 'utf8').replace(/\r\n/g, '\n');

test('skins: el Skins.toml del repo es el que arma el panel', () => {
  const text = read(REPO_FILE);
  const data = skins.parse(text);
  assert.equal(data.skins.length, 8);
  assert.deepEqual(data.skins[0], { key: 'rainbow_spirit', kind: 'wings', classes: ['fe'], free: false });
  assert.deepEqual(data.skins.find((s) => s.key === 'blueeye_scepter').classes, ['dk', 'mg']);
  assert.deepEqual(data.codes.map((c) => c.code), ['arcoiris', 'blueeye', 'butterfree']);
  assert.equal(skins.build(data, data.header), text);
});

test('skins: lo que guarda el panel lo vuelve a leer igual', () => {
  const sent = {
    skins: [
      { key: 'alas_navidad', kind: 'wings', classes: ['mg', 'dw'], free: false },
      { key: 'gorro', kind: 'pet', classes: ['dw', 'dk', 'fe', 'mg'], free: true }
    ],
    codes: [{ code: 'NAVIDAD2026', skins: ['alas_navidad', 'gorro', 'gorro'] }]
  };
  const data = skins.validate(sent);
  // Las clases salen en orden y todas equivale a ninguna; el código va en minúsculas.
  assert.deepEqual(data.skins[0].classes, ['dw', 'mg']);
  assert.deepEqual(data.skins[1].classes, []);
  assert.deepEqual(data.codes[0], { code: 'navidad2026', skins: ['alas_navidad', 'gorro'] });
  const text = skins.build(data);
  assert.match(text, /free = true/);
  assert.doesNotMatch(text, /classes = \["dw", "dk", "fe", "mg"\]/);
  assert.deepEqual(skins.parse(text).skins, data.skins);
  assert.deepEqual(skins.parse(text).codes, data.codes);
});

test('skins: las mismas reglas que el server', () => {
  const ok = { key: 'alas', kind: 'wings', classes: [], free: false };
  assert.throws(() => skins.validate({ skins: [{ ...ok, key: 'Alas' }] }), /'key'/);
  assert.throws(() => skins.validate({ skins: [{ ...ok, key: 'a'.repeat(16) }] }), /'key'/);
  assert.throws(() => skins.validate({ skins: [{ ...ok, kind: 'helm' }] }), /'kind'/);
  assert.throws(() => skins.validate({ skins: [{ ...ok, classes: ['bk'] }] }), /'classes'/);
  assert.throws(() => skins.validate({ skins: [ok, ok] }), /repetida/);
  assert.throws(() => skins.validate({ skins: [ok], codes: [{ code: 'a-b', skins: ['alas'] }] }), /'code'/);
  assert.throws(() => skins.validate({ skins: [ok], codes: [{ code: 'x', skins: [] }] }), /'skins'/);
  assert.throws(() => skins.validate({ skins: [ok], codes: [{ code: 'x', skins: ['otra'] }] }), /no está en las skins/);
  assert.throws(() => skins.validate({ skins: [ok], codes: [{ code: 'x', skins: ['alas'] }, { code: 'X', skins: ['alas'] }] }), /repetido/);
  assert.throws(() => skins.parse('[[skin]]\nkey = "a"\nkind = "set"\nfoo = 1\n'), /campo desconocido/);
  assert.throws(() => skins.parse('[[recipe]]\nid = 1\n'), /sección desconocida/);
  // Sin archivo: sin skins, con el encabezado de siempre.
  assert.deepEqual(skins.parse(''), { header: skins.DEFAULT_HEADER, skins: [], codes: [] });
});
