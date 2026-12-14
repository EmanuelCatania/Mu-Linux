'use strict';

// Redistribuir los puntos de un personaje: las cuatro estadísticas vuelven a
// la base de su clase y lo que tenía de más se le devuelve como puntos libres.
// La base sale del mismo Data/Character/DefaultClassInfo.txt que lee el server;
// la vida y el maná máximos los recalcula el GameServer al entrar.

// La del 0.97, por si no se puede leer el archivo del server.
const DEFAULT_BASE = Object.freeze({
  0: { strength: 18, dexterity: 18, vitality: 15, energy: 30 },
  1: { strength: 28, dexterity: 20, vitality: 25, energy: 10 },
  2: { strength: 22, dexterity: 25, vitality: 20, energy: 15 },
  3: { strength: 26, dexterity: 26, vitality: 26, energy: 26 }
});

// "Clase Str Dex Vit Ene ..." por línea, hasta "end".
function parseClassInfo(text) {
  const base = {};
  for (const raw of String(text || '').split(/\r?\n/)) {
    const line = raw.replace(/\/\/.*$/, '').trim();
    if (!line) continue;
    if (line.toLowerCase() === 'end') break;
    const parts = line.split(/\s+/).map(Number);
    if (parts.length < 5 || parts.slice(0, 5).some((n) => !Number.isInteger(n) || n < 0)) continue;
    base[parts[0]] = { strength: parts[1], dexterity: parts[2], vitality: parts[3], energy: parts[4] };
  }
  return base;
}

// La clase del personaje (la columna Class guarda clase * 16 + evolución).
function classOf(dbClass) {
  return Math.floor(Number(dbClass) / 16);
}

// Devuelve las estadísticas nuevas y los puntos libres, o null si la clase no
// tiene base conocida.
function redistribute(character, table) {
  const base = (table && table[classOf(character.Class)]) || DEFAULT_BASE[classOf(character.Class)];
  if (!base) return null;
  const now = {
    strength: Number(character.Strength) || 0,
    dexterity: Number(character.Dexterity) || 0,
    vitality: Number(character.Vitality) || 0,
    energy: Number(character.Energy) || 0
  };
  let returned = 0;
  for (const key of Object.keys(base)) returned += Math.max(0, now[key] - base[key]);
  return { ...base, returned, points: (Number(character.LevelUpPoint) || 0) + returned };
}

module.exports = { DEFAULT_BASE, parseClassInfo, classOf, redistribute };
