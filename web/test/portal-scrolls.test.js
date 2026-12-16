// Pergaminos de portal por mapa: el Town Portal Scroll (14,10) con nivel.  La
// gate de cada nivel existe y es del mapa de su nombre, y los que caen en el
// Devil Square están declarados.

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const TOML = require('smol-toml');
const { parseToml } = require('../lib/drops');
const extras = require('../lib/item-extras');

const DATA = path.join(__dirname, '..', '..', 'server', 'MuServer', 'Data');
const read = (...parts) => fs.readFileSync(path.join(DATA, ...parts), 'utf8');

// Mapa al que tiene que llevar cada uno (el número de su carpeta en Maps/).
const MAPS = { Lorencia: 0, Noria: 3, Devias: 2, Dungeon: 1, 'Lost Tower': 4, Atlans: 7, Tarkan: 8, Stadium: 6, Icarus: 10 };

const levels = () => extras.parseSection(read('Items', '14-potions.toml'))[10].levels;
const mapOf = (l) => l.name.Eng.replace(' Portal Scroll', '');

test('cada nivel del pergamino lleva a una gate de su mapa', () => {
  const gates = new Map();
  for (const folder of fs.readdirSync(path.join(DATA, 'Maps'))) {
    const file = path.join(DATA, 'Maps', folder, 'Gates.toml');
    if (!fs.existsSync(file)) continue;
    for (const g of TOML.parse(fs.readFileSync(file, 'utf8')).gate || []) gates.set(g.index, parseInt(folder, 10));
  }
  assert.deepEqual(levels().map(mapOf).sort(), Object.keys(MAPS).sort());
  for (const l of levels()) {
    assert.ok(l.level >= 1, 'el +0 es el pergamino de siempre');
    assert.equal(gates.get(l.gate), MAPS[mapOf(l)], mapOf(l));
    assert.ok(l.name.Spn && l.name.Por, `${mapOf(l)}: nombre en los tres idiomas`);
  }
});

test('el Devil Square tira todos, y los más altos sólo con los monstruos de más nivel', () => {
  const drops = parseToml([{ path: 'Drops.toml', content: read('Maps', '09-DevilSquare1', 'Drops.toml'), map: 9 }]);
  assert.ok(drops.every((d) => d.section === 14 && d.index === 10));
  assert.deepEqual(drops.map((d) => d.level).sort(), levels().map((l) => l.level).sort());
  const of = (name) => drops.find((d) => d.level === levels().find((l) => mapOf(l) === name).level);
  for (const rare of ['Stadium', 'Icarus']) {
    assert.ok(of(rare).monsterLevelMin > 74, `${rare}: sólo en el Devil Square 4`);
    assert.ok(of(rare).rate < of('Lorencia').rate, `${rare}: más raro que los básicos`);
  }
});

test('levels: textos por idioma o sueltos, y lo que no vale', () => {
  const read1 = (body) => extras.parseSection(`[010]\nlevels = [ ${body} ]\n`)[10];
  const item = read1('{ level = 1, gate = 17, name = "Uno", tooltip = ["a"] }');
  const text = extras.replaceItem('', 14, 10, item);
  assert.match(text, /\{ level = 1, gate = 17, name = \{ Eng = "Uno" \}, tooltip = \{ Eng = \["a"\] \} \},/);
  assert.deepEqual(extras.parseSection(text)[10].levels[0].name, { Eng: 'Uno' });
  for (const bad of ['{ gate = 1 }', '{ level = 16 }', '{ level = 1 }, { level = 1 }', '{ level = 1, name = { Spn = "x" } }', '{ level = 1, otra = 2 }', '{ level = 1, gate = -1 }']) {
    assert.throws(() => read1(bad), extras.ItemExtrasError, bad);
  }
});
