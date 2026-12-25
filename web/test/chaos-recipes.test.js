const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const recipes = require('../lib/chaos-recipes');

const REPO_FILE = path.join(__dirname, '..', '..', 'server', 'MuServer', 'Data', 'ChaosMix', 'Recipes.toml');
const STATIONS_FILE = path.join(__dirname, '..', '..', 'server', 'MuServer', 'Data', 'ChaosMix', 'Npcs.toml');
const read = (file) => fs.readFileSync(file, 'utf8').replace(/\r\n/g, '\n');

test('chaos-recipes: el Recipes.toml del repo es el que arma el panel', () => {
  const text = read(REPO_FILE);
  const { header, recipes: list } = recipes.parse(text);
  assert.equal(list.length, 41);
  assert.equal(list[0].id, 20);
  assert.equal(list[0].npc, recipes.GOBLIN_NPC);
  assert.deepEqual(list[0].result, { section: 13, index: 400, level: 0 });
  // El Celestial Warden: skill al arma, sin resultado.
  assert.equal(list[1].kind, 'add_skill');
  assert.equal(list[1].npc, 220);
  assert.equal(list[1].ratePerLevel, 3);
  assert.equal(list[1].rateLuck, 20);
  assert.equal(list[1].result, null);
  // En la guía del panel, el skill va con el botón 1 y el resto del Warden con el 2.
  assert.equal(list[0].menu, 0);
  assert.equal(list[1].menu, 1);
  assert.ok(list.slice(2, 39).every((r) => r.menu === 2));
  // Los ocho tintes del brillo (el Glow Crystal con el nivel del color) y el que lo saca.
  assert.deepEqual(list.slice(2, 10).map((r) => [r.kind, r.glow, r.ingredients[0].index, r.ingredients[0].minLevel, r.ingredients[0].maxLevel]),
    [1, 2, 3, 4, 5, 6, 7, 8].map((glow) => ['dye', glow, 100, glow - 1, glow - 1]));
  // Los otros 16 colores: glow 9..12 del (14, 100) +8..+11 y 13..24 del de mezclas (14, 101).
  assert.deepEqual(list.slice(10, 26).map((r) => [r.kind, r.glow, r.ingredients[0].index, r.ingredients[0].minLevel]),
    Array.from({ length: 16 }, (_, k) => k + 9).map((glow) => ['dye', glow, glow <= 12 ? 100 : 101, glow <= 12 ? glow - 1 : glow - 13]));
  // Y las 12 mezclas: dos Glow Crystals del 100 dan uno del 101, siempre.
  for (const [n, r] of list.slice(26, 38).entries()) {
    assert.equal(r.kind, 'create');
    assert.equal(r.rate, 100);
    assert.deepEqual(r.ingredients.map((ing) => ing.index), [100, 100]);
    assert.deepEqual(r.result, { section: 14, index: 101, level: n });
  }
  // El que saca el color va último: en la guía del panel no muestra ítems.
  assert.equal(list[38].kind, 'undye');
  assert.deepEqual(list[38].ingredients, []);
  // 0.99: el entrenador de mascotas (NPC 226) revive el Dark Horse y el Dark Raven
  // con el Spirit de cada una (13,31 +0 y +1).
  assert.deepEqual(list.slice(39).map((r) => [r.id, r.npc, r.menu, r.kind, r.rate, r.money, r.result.section, r.result.index]),
    [[60, 226, 1, 'create', 60, 5000000, 13, 4], [61, 226, 2, 'create', 60, 1000000, 13, 5]]);
  assert.deepEqual(list.slice(39).map((r) => [r.ingredients[0].index, r.ingredients[0].minLevel, r.ingredients[0].maxLevel]),
    [[31, 0, 0], [31, 1, 1]]);
  assert.equal(recipes.build(list, header), text);
  // Cada `npc` es el Chaos Goblin o un NPC de Npcs.toml.
  const stations = recipes.parseStations(read(STATIONS_FILE));
  assert.deepEqual(stations, [
    { index: 220, name: 'Celestial Warden', menu: ['Weapon Skill', 'Glow Dye'] },
    { index: 226, name: 'Pet Trainer', menu: ['Dark Horse', 'Dark Raven'] }
  ]);
  recipes.checkNpcs(list, stations);
  assert.throws(() => recipes.checkNpcs(list, []), /'npc' = 220/);
  // Un botón que el NPC no tiene, o el Chaos Goblin con `menu`: error.
  assert.throws(() => recipes.checkNpcs(list, [{ index: 220, name: 'W', menu: ['A'] }]), /'menu' = 2/);
  assert.throws(() => recipes.checkNpcs([{ ...list[0], menu: 1 }], stations), /'menu' = 1/);
  assert.throws(() => recipes.parse('[[recipe]]\nid = 41\nnpc = 220\nmenu = 3\nkind = "undye"\nname = "A"\n'), /'menu'/);
});

test('chaos-recipes: add_skill lo arma el panel y no lleva resultado', () => {
  const sent = [{
    id: 40, npc: 220, kind: 'add_skill', ratePerLevel: 3, rateLuck: 20,
    name: { Eng: 'Skill', Spn: '', Por: '' }, help: { Eng: [], Spn: [], Por: [] }, rate: 50, money: 1000000,
    ingredients: [{ section: 12, index: 15, count: 1, minLevel: 0, maxLevel: 15 }],
    result: { section: 14, index: 13, level: 0 }
  }];
  const list = recipes.validate({ recipes: sent });
  assert.equal(list[0].result, null);
  const text = recipes.build(list);
  assert.match(text, /npc = 220\nkind = "add_skill"\n/);
  assert.match(text, /rate_per_level = 3\nrate_luck = 20\n/);
  assert.doesNotMatch(text, /result/);
  assert.deepEqual(recipes.parse(text).recipes, list);
  // Un `result` en una add_skill es un error, igual que en el server.
  assert.throws(() => recipes.parse(`${text}result = { item = [14, 13] }\n`), /campo desconocido 'result'/);
  assert.throws(() => recipes.parse('[[recipe]]\nid = 41\nkind = "paint"\nname = "A"\nrate = 1\ningredients = [{ item = [12, 15] }]\n'), /'kind'/);
});

test('chaos-recipes: dye lleva el color y undye va sin ingredientes; los dos siempre salen', () => {
  const sent = [{
    id: 22, npc: 220, kind: 'dye', glow: 6,
    name: { Eng: 'Red Glow', Spn: '', Por: '' }, help: { Eng: [], Spn: [], Por: [] }, money: 1000000,
    ingredients: [{ section: 14, index: 105, count: 1, minLevel: 0, maxLevel: 15 }]
  }, {
    id: 30, npc: 220, kind: 'undye',
    name: { Eng: 'Remove Glow Color', Spn: '', Por: '' }, help: { Eng: [], Spn: [], Por: [] }, money: 0
  }];
  const list = recipes.validate({ recipes: sent });
  assert.equal(list[0].rate, 100);
  assert.equal(list[0].glow, 6);
  assert.deepEqual(list[1].ingredients, []);
  const text = recipes.build(list);
  assert.match(text, /kind = "dye"\n[^[]*glow = 6\n/);
  assert.doesNotMatch(text, /rate = /);
  assert.deepEqual(recipes.parse(text).recipes, list);
  // Sin color, con un color fuera de la paleta o con `rate`: error, igual que en el server.
  assert.throws(() => recipes.parse('[[recipe]]\nid = 41\nkind = "dye"\nname = "A"\ningredients = [{ item = [14, 100] }]\n'), /'glow'/);
  assert.throws(() => recipes.parse('[[recipe]]\nid = 41\nkind = "dye"\nname = "A"\nglow = 25\ningredients = [{ item = [14, 100] }]\n'), /'glow'/);
  assert.throws(() => recipes.parse('[[recipe]]\nid = 41\nkind = "undye"\nname = "A"\nrate = 50\n'), /campo desconocido 'rate'/);
});

test('chaos-recipes: sin archivo no hay recetas y queda el encabezado por defecto', () => {
  const { header, recipes: list } = recipes.parse('');
  assert.deepEqual(list, []);
  assert.equal(header, recipes.DEFAULT_HEADER);
  assert.equal(recipes.build([], header), recipes.DEFAULT_HEADER);
});

test('chaos-recipes: lo que manda el panel se guarda y se vuelve a leer igual', () => {
  const sent = [{
    id: 21,
    name: { Eng: 'Test Mix', Spn: 'Mezcla de prueba', Por: '' },
    help: { Eng: ['Two souls'], Spn: ['Dos almas'], Por: [] },
    rate: 50,
    money: 0,
    ingredients: [{ section: 14, index: 14, count: 2, minLevel: 0, maxLevel: 15 }, { section: 0, index: 1, count: 1, minLevel: 9, maxLevel: 15 }],
    result: { section: 14, index: 16, level: 0 }
  }];
  const list = recipes.validate({ recipes: sent });
  // Portugués sin nombre usa el inglés; sin ayuda queda vacío (no copia el inglés).
  assert.equal(list[0].name.Por, 'Test Mix');
  assert.deepEqual(list[0].help.Por, []);
  const text = recipes.build(list);
  assert.match(text, /name = \{ Eng = "Test Mix", Spn = "Mezcla de prueba", Por = "Test Mix" \}/);
  assert.match(text, /\{ item = \[14, 14\], count = 2 \}/);
  assert.match(text, /\{ item = \[0, 1\], level = \[9, 15\] \}/);
  assert.doesNotMatch(text, /money/);
  assert.deepEqual(recipes.parse(text).recipes, list);
});

test('chaos-recipes: las mismas reglas que el server', () => {
  const base = () => ({
    id: 30, name: { Eng: 'A', Spn: '', Por: '' }, help: { Eng: [], Spn: [], Por: [] }, rate: 10, money: 0,
    ingredients: [{ section: 14, index: 13, count: 1, minLevel: 0, maxLevel: 15 }], result: { section: 14, index: 14, level: 0 }
  });
  const bad = (change, pattern) => {
    const r = base();
    change(r);
    assert.throws(() => recipes.validate({ recipes: [r] }), pattern);
  };
  bad((r) => { r.id = 11; }, /'id'/);
  bad((r) => { r.rate = 101; }, /'rate'/);
  bad((r) => { r.name.Eng = ''; }, /inglés/);
  bad((r) => { r.name.Eng = 'á'.repeat(24); }, /47 bytes/);
  bad((r) => { r.help.Eng = ['a', 'b', 'c', 'd']; }, /hasta 3/);
  bad((r) => { r.ingredients = []; }, /1 a 8/);
  bad((r) => { r.ingredients[0].count = 33; }, /'count'/);
  bad((r) => { r.ingredients[0].count = 20; r.ingredients.push({ ...r.ingredients[0] }); }, /lugar para 32/);
  bad((r) => { r.kind = 'add_skill'; r.ingredients[0].count = 32; }, /lugar para 31/);
  bad((r) => { r.ingredients[0].minLevel = 9; r.ingredients[0].maxLevel = 3; }, /mínimo, máximo/);
  bad((r) => { r.result.level = 16; }, /'level'/);
  assert.throws(() => recipes.validate({ recipes: [base(), base()] }), /dos veces/);
  assert.throws(() => recipes.parse('[recipes]\n'), /sección desconocida/);
});
