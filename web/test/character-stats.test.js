'use strict';

const test = require('node:test');
const assert = require('node:assert');
const stats = require('../lib/character-stats');

test('lee la base de DefaultClassInfo.txt', () => {
  const table = stats.parseClassInfo('//Class Str Dex Vit Ene\n0\t18\t18\t15\t30\t60\t60 // Dark Wizard\n1 28 20 25 10 110 20\nend\n2 1 1 1 1');
  assert.deepStrictEqual(table[0], { strength: 18, dexterity: 18, vitality: 15, energy: 30 });
  assert.deepStrictEqual(table[1], { strength: 28, dexterity: 20, vitality: 25, energy: 10 });
  assert.strictEqual(table[2], undefined);
});

test('redistribuir devuelve lo que había de más', () => {
  const result = stats.redistribute({ Class: 17, Strength: 128, Dexterity: 20, Vitality: 75, Energy: 10, LevelUpPoint: 7 }, null);
  assert.deepStrictEqual(result, { strength: 28, dexterity: 20, vitality: 25, energy: 10, returned: 150, points: 157 });
});

test('una estadística por debajo de la base no resta puntos', () => {
  const result = stats.redistribute({ Class: 0, Strength: 1, Dexterity: 18, Vitality: 15, Energy: 40, LevelUpPoint: 0 }, null);
  assert.strictEqual(result.returned, 10);
  assert.strictEqual(result.strength, 18);
});

test('clase sin base conocida', () => {
  assert.strictEqual(stats.redistribute({ Class: 240 }, {}), null);
});
