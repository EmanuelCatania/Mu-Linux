'use strict';

// Ítems iniciales (0.98): Data/Util/StarterItems.toml.  Cada [[pack]] es un
// grupo de ítems y las clases que lo reciben la primera vez que el personaje
// entra al juego.  Los límites son los del server (GameServer/StarterItems.h).

const TOML = require('smol-toml');

const FILE = 'Data/Util/StarterItems.toml';
const CLASSES = ['DW', 'DK', 'FE', 'MG', 'DL'];
const MAX_PACKS = 32;
const MAX_PACK_ITEMS = 32;
const MAX_NAME_LENGTH = 60;
const MAX_SECTION = 15;
const MAX_INDEX = 511;

const HEADER = `# Ítems iniciales (0.98): lo que recibe un personaje la primera vez que entra
# al juego.  Se edita también desde el panel web (Editor servidor > Ítems
# iniciales).
#
# Cada [[pack]] es un grupo de ítems y dice qué clases lo reciben.  Un
# personaje recibe todos los packs de su clase, una sola vez.
#
#   [[pack]]
#   name    = "Nombre del pack"            sólo para reconocerlo en el panel
#   classes = ["DW", "DK", "FE", "MG", "DL"]   DW mago, DK caballero, FE elfa, MG gladiador, DL lord (sin la clave, todas)
#   items   = [
#     { item = [sección, índice], level = 0, skill = false, luck = false, option = 0, excellent = 0, durability = 0 },
#   ]
#
# Del ítem sólo \`item\` es obligatorio.
#   level       0 a 15 (en los anillos 13,20: 1 = Ring of Warrior, 2 = Ring of Honor)
#   option      0 a 7; cada punto son +4 (o +1% en los que dan vida)
#   excellent   máscara de opciones excelentes, 0 a 63
#   durability  0 = la que le toca al ítem
#
# Hasta ${MAX_PACKS} packs de ${MAX_PACK_ITEMS} ítems.  Lo que no entra en el inventario se pierde.
# Los cambios se toman al recargar Util y valen para los personajes que
# todavía no entraron nunca.
`;

const isInt = (value, low, high) => Number.isInteger(value) && value >= low && value <= high;

// Deja un ítem con todos sus campos, o tira el error de lo que está mal.
function normalizeItem(raw, where) {
  const src = raw && typeof raw === 'object' ? raw : {};
  const id = Array.isArray(src.item) ? src.item : [src.section, src.index];
  const item = {
    section: Number(id[0]),
    index: Number(id[1]),
    level: Number(src.level ?? 0),
    skill: src.skill === true,
    luck: src.luck === true,
    option: Number(src.option ?? 0),
    excellent: Number(src.excellent ?? 0),
    durability: Number(src.durability ?? 0)
  };
  if (!isInt(item.section, 0, MAX_SECTION) || !isInt(item.index, 0, MAX_INDEX)) {
    throw new Error(`${where}: el ítem va como sección (0 a ${MAX_SECTION}) e índice (0 a ${MAX_INDEX})`);
  }
  if (!isInt(item.level, 0, 15)) throw new Error(`${where}: el nivel va de 0 a 15`);
  if (!isInt(item.option, 0, 7)) throw new Error(`${where}: la opción va de 0 a 7`);
  if (!isInt(item.excellent, 0, 63)) throw new Error(`${where}: las opciones excelentes van de 0 a 63`);
  if (!isInt(item.durability, 0, 255)) throw new Error(`${where}: la durabilidad va de 0 a 255`);
  return item;
}

function normalizePack(raw, n) {
  const src = raw && typeof raw === 'object' ? raw : {};
  const where = `Pack ${n + 1}`;
  const name = String(src.name ?? '').replace(/[\r\n"\\]/g, ' ').trim();
  if (name.length > MAX_NAME_LENGTH) throw new Error(`${where}: el nombre lleva hasta ${MAX_NAME_LENGTH} caracteres`);
  // Sin la clave le toca a todas las clases.
  const classes = src.classes === undefined ? CLASSES.slice() : src.classes;
  if (!Array.isArray(classes) || classes.some((entry) => !CLASSES.includes(entry))) {
    throw new Error(`${where}: las clases son ${CLASSES.join(', ')}`);
  }
  const items = Array.isArray(src.items) ? src.items : [];
  if (items.length > MAX_PACK_ITEMS) throw new Error(`${where}: lleva hasta ${MAX_PACK_ITEMS} ítems`);
  return {
    name,
    classes: CLASSES.filter((entry) => classes.includes(entry)),
    items: items.map((item, i) => normalizeItem(item, `${where}, ítem ${i + 1}`))
  };
}

function normalizePacks(raw) {
  const packs = Array.isArray(raw) ? raw : [];
  if (packs.length > MAX_PACKS) throw new Error(`Hay ${packs.length} packs y el máximo es ${MAX_PACKS}`);
  return packs.map(normalizePack);
}

// Texto del archivo -> packs.  Un archivo vacío o que no existe no tiene packs.
function parseStarterItems(content) {
  const text = String(content ?? '').replace(/^\uFEFF/, '');
  if (!text.trim()) return [];
  let data;
  try {
    data = TOML.parse(text);
  } catch (err) {
    throw new Error(`StarterItems.toml no se puede leer: ${err.message.split('\n')[0]}`);
  }
  return normalizePacks(data.pack);
}

function itemLine(item) {
  const parts = [`item = [${item.section}, ${item.index}]`];
  if (item.level) parts.push(`level = ${item.level}`);
  if (item.skill) parts.push('skill = true');
  if (item.luck) parts.push('luck = true');
  if (item.option) parts.push(`option = ${item.option}`);
  if (item.excellent) parts.push(`excellent = ${item.excellent}`);
  if (item.durability) parts.push(`durability = ${item.durability}`);
  return `  { ${parts.join(', ')} },`;
}

// Packs -> texto del archivo, con la cabecera que explica el formato.
function buildStarterItems(rawPacks) {
  const packs = normalizePacks(rawPacks);
  const blocks = packs.map((pack) => [
    '[[pack]]',
    `name = "${pack.name}"`,
    `classes = [${pack.classes.map((entry) => `"${entry}"`).join(', ')}]`,
    'items = [',
    ...pack.items.map(itemLine),
    ']'
  ].join('\n'));
  return `${HEADER}\n${blocks.join('\n\n')}${blocks.length ? '\n' : ''}`;
}

module.exports = {
  FILE,
  CLASSES,
  MAX_PACKS,
  MAX_PACK_ITEMS,
  MAX_NAME_LENGTH,
  parseStarterItems,
  buildStarterItems,
  normalizePacks
};
