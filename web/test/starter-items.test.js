'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { CLASSES, MAX_PACKS, MAX_PACK_ITEMS, parseStarterItems, buildStarterItems } = require('../lib/starter-items');

const shipped = path.join(__dirname, '..', '..', 'server', 'MuServer', 'Data', 'Util', 'StarterItems.toml');

test('el archivo que trae el server da los dos anillos a todas las clases', () => {
  const packs = parseStarterItems(fs.readFileSync(shipped, 'utf8'));
  assert.equal(packs.length, 1);
  assert.deepEqual(packs[0].classes, ['DW', 'DK', 'FE', 'MG', 'DL']);   // 0.99: también el Dark Lord
  assert.deepEqual(packs[0].items.map((item) => [item.section, item.index, item.level]), [[13, 20, 1], [13, 20, 2]]);
});

test('un archivo vacío no tiene packs y sin classes le toca a todas', () => {
  assert.deepEqual(parseStarterItems(''), []);
  const packs = parseStarterItems('[[pack]]\nname = "x"\nitems = [ { item = [0, 1] } ]\n');
  assert.deepEqual(packs[0].classes, CLASSES);
  assert.deepEqual(packs[0].items[0], { section: 0, index: 1, level: 0, skill: false, luck: false, option: 0, excellent: 0, durability: 0 });
});

test('lo que se escribe se vuelve a leer igual', () => {
  const packs = [
    { name: 'Arma', classes: ['DK', 'MG'], items: [{ section: 0, index: 1, level: 3, skill: true, luck: true, option: 2, excellent: 5, durability: 40 }] },
    { name: '', classes: [], items: [] }
  ];
  const text = buildStarterItems(packs);
  assert.match(text, /^# Ítems iniciales/);
  assert.match(text, /\{ item = \[0, 1\], level = 3, skill = true, luck = true, option = 2, excellent = 5, durability = 40 \},/);
  assert.deepEqual(parseStarterItems(text), packs);
});

test('el nombre no rompe el TOML', () => {
  const text = buildStarterItems([{ name: 'con "comillas" \\ y\nsalto', classes: ['DW'], items: [] }]);
  assert.equal(parseStarterItems(text)[0].name, 'con  comillas    y salto');
});

test('rechaza lo que el server no leería', () => {
  const pack = (items, extra = {}) => [{ name: 'x', classes: ['DW'], items, ...extra }];
  assert.throws(() => buildStarterItems(pack([{ section: 16, index: 0 }])), /sección/);
  assert.throws(() => buildStarterItems(pack([{ section: 0, index: 0, level: 16 }])), /nivel/);
  assert.throws(() => buildStarterItems(pack([{ section: 0, index: 0, option: 8 }])), /opción/);
  assert.throws(() => buildStarterItems(pack([{ section: 0, index: 0, excellent: 64 }])), /excelentes/);
  assert.throws(() => buildStarterItems(pack([], { classes: ['XX'] })), /clases/);
  assert.throws(() => buildStarterItems(pack(Array.from({ length: MAX_PACK_ITEMS + 1 }, () => ({ section: 0, index: 0 })))), /hasta/);
  assert.throws(() => buildStarterItems(Array.from({ length: MAX_PACKS + 1 }, () => ({ name: 'x', items: [] }))), /máximo/);
  assert.throws(() => parseStarterItems('[[pack'), /no se puede leer/);
});
