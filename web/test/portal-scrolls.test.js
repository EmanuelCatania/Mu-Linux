// Pergaminos de portal por mapa (14,102 a 14,110): la gate de cada uno existe y
// es del mapa de su nombre, y los que caen en el Devil Square están declarados.

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const TOML = require('smol-toml');
const { parseToml } = require('../lib/drops');

const DATA = path.join(__dirname, '..', '..', 'server', 'MuServer', 'Data');
const read = (...parts) => fs.readFileSync(path.join(DATA, ...parts), 'utf8');

// Mapa al que tiene que llevar cada uno (el número de su carpeta en Maps/).
const MAPS = { Lorencia: 0, Noria: 3, Devias: 2, Dungeon: 1, 'Lost Tower': 4, Atlans: 7, Tarkan: 8, Stadium: 6, Icarus: 10 };

function scrolls() {
  const out = new Map();
  for (const line of read('Item', 'Item.txt').split(/\r?\n/)) {
    const m = /^(\d+)\t.*"(.+) Portal Scroll".*\t14,010(?:\t\*){5}\t(\d+)\s*$/.exec(line);
    if (m && m[2] !== 'Town') out.set(Number(m[1]), { name: m[2], gate: Number(m[3]) });
  }
  return out;
}

test('cada pergamino de portal lleva a una gate de su mapa', () => {
  const gates = new Map();
  for (const folder of fs.readdirSync(path.join(DATA, 'Maps'))) {
    const file = path.join(DATA, 'Maps', folder, 'Gates.toml');
    if (!fs.existsSync(file)) continue;
    for (const g of TOML.parse(fs.readFileSync(file, 'utf8')).gate || []) gates.set(g.index, parseInt(folder, 10));
  }
  const found = scrolls();
  assert.deepEqual([...found.values()].map((s) => s.name).sort(), Object.keys(MAPS).sort());
  for (const { name, gate } of found.values()) assert.equal(gates.get(gate), MAPS[name], name);
});

test('el Devil Square tira todos, y los más altos sólo con los monstruos de más nivel', () => {
  const drops = parseToml([{ path: 'Drops.toml', content: read('Maps', '09-DevilSquare1', 'Drops.toml'), map: 9 }]);
  const found = scrolls();
  assert.deepEqual(drops.map((d) => d.index).sort(), [...found.keys()].sort());
  const of = (name) => drops.find((d) => found.get(d.index).name === name);
  for (const rare of ['Stadium', 'Icarus']) {
    assert.ok(of(rare).monsterLevelMin > 74, `${rare}: sólo en el Devil Square 4`);
    assert.ok(of(rare).rate < of('Lorencia').rate, `${rare}: más raro que los básicos`);
  }
});
