// Skins y códigos: Data/Skins/Skins.toml.
//
// El panel administra el registro: qué carpeta de Content/skin/ del cliente es
// cada skin, de qué tipo es, qué clases la usan, si es gratis, y los códigos
// que las desbloquean.  Los archivos de la skin (modelo, texturas, skin.toml)
// no pasan por acá: se reparten con el menú de parches del launcher.
//
// Las reglas son las de Common/SkinRegistry.cpp del server: si el panel acepta
// el archivo, el server también.  Al guardar se reescribe el archivo entero,
// conservando el bloque de comentarios del principio.

const TOML = require('smol-toml');

const SKINS_FILE = 'Data/Skins/Skins.toml';
const KEY_MAX = 15;                       // SKIN_KEY_SIZE - 1
const KINDS = ['set', 'wings', 'pet', 'weapon'];
const CLASSES = ['dw', 'dk', 'fe', 'mg'];

const DEFAULT_HEADER = `# Skins: cambian cómo se ve un personaje, no sus estadísticas.
#
# Los sets del juego no van acá: completar un set (las cinco piezas; el MG no
# lleva casco) lo desbloquea para la cuenta hasta el +N más bajo de las piezas,
# y un color de Glow Crystal sólo si las cinco están teñidas de ese color.
#
# [[skin]] — una skin de la carpeta Content/skin/<key>/ del cliente:
#   key      1..15 letras (a-z, 0-9, _ y -); es el nombre de la carpeta.
#   kind     "set" (las cinco piezas), "wings" (reemplaza las alas puestas),
#            "pet" (reemplaza al Angel o al Imp, o a la montura que diga su
#            skin.toml) o "weapon" (reemplaza las armas
#            puestas de la categoría que dice su skin.toml).
#   classes  quién puede usarla: "dw", "dk", "fe", "mg".  Sin la lista, todas.
#   free     true: la tienen todas las cuentas sin canjear nada.
#
# [[code]] — un código que se canjea en el chat con "/skin <código>":
#   code     1..15 letras (a-z y 0-9); una sola vez por cuenta.
#   skins    las claves de [[skin]] que desbloquea.
#
# Este archivo lo puede escribir el panel web: se conserva este bloque de
# comentarios y el resto se reescribe.  Los archivos de cada skin se reparten
# con el menú de parches del launcher.

`;

class SkinError extends Error {}

const plain = (v) => v !== null && typeof v === 'object' && !Array.isArray(v);
const KEY_RE = new RegExp(`^[a-z0-9_-]{1,${KEY_MAX}}$`);
const CODE_RE = new RegExp(`^[a-z0-9]{1,${KEY_MAX}}$`);

function checkKeys(table, allowed, where) {
  for (const key of Object.keys(table)) {
    if (!allowed.includes(key)) throw new SkinError(`${where}: campo desconocido '${key}'`);
  }
}

function readSkin(table, where) {
  if (!plain(table)) throw new SkinError(`${where}: cada skin es una tabla [[skin]]`);
  checkKeys(table, ['key', 'kind', 'classes', 'free'], where);
  const key = table.key;
  if (typeof key !== 'string' || !KEY_RE.test(key)) {
    throw new SkinError(`${where}: 'key' va de 1 a ${KEY_MAX} letras: a-z, 0-9, _ y -`);
  }
  if (!KINDS.includes(table.kind)) throw new SkinError(`${where}: 'kind' es "set", "wings", "pet" o "weapon"`);
  let classes = [];
  if (table.classes !== undefined) {
    if (!Array.isArray(table.classes)) throw new SkinError(`${where}: 'classes' es una lista: ["dw", "dk", "fe", "mg"]`);
    for (const c of table.classes) {
      if (!CLASSES.includes(c)) throw new SkinError(`${where}: 'classes': las clases son dw, dk, fe y mg`);
      if (!classes.includes(c)) classes.push(c);
    }
    // Todas las clases es lo mismo que no poner la lista.
    if (classes.length === CLASSES.length) classes = [];
  }
  if (table.free !== undefined && typeof table.free !== 'boolean') throw new SkinError(`${where}: 'free' es true o false`);
  return { key, kind: table.kind, classes: CLASSES.filter((c) => classes.includes(c)), free: table.free === true };
}

function readCode(table, where) {
  if (!plain(table)) throw new SkinError(`${where}: cada código es una tabla [[code]]`);
  checkKeys(table, ['code', 'skins'], where);
  const code = typeof table.code === 'string' ? table.code.toLowerCase() : '';
  if (!CODE_RE.test(code)) throw new SkinError(`${where}: 'code' va de 1 a ${KEY_MAX} letras: a-z y 0-9`);
  if (!Array.isArray(table.skins) || table.skins.length === 0) {
    throw new SkinError(`${where}: falta 'skins' (una lista con las claves que desbloquea)`);
  }
  const skins = [];
  for (const key of table.skins) {
    if (typeof key !== 'string') throw new SkinError(`${where}: 'skins' es una lista de claves`);
    if (!skins.includes(key)) skins.push(key);
  }
  return { code, skins };
}

// Lo mismo que revisa el server después de leer todo.
function crossCheck(skins, codes) {
  const keys = new Set();
  for (const s of skins) {
    if (keys.has(s.key)) throw new SkinError(`la skin '${s.key}' está repetida`);
    keys.add(s.key);
  }
  const seen = new Set();
  for (const c of codes) {
    if (seen.has(c.code)) throw new SkinError(`el código '${c.code}' está repetido`);
    seen.add(c.code);
    for (const key of c.skins) {
      if (!keys.has(key)) throw new SkinError(`el código '${c.code}' desbloquea '${key}', que no está en las skins`);
    }
  }
}

// El encabezado son las líneas de comentario y vacías del principio.
function splitHeader(text) {
  const lines = text.split('\n');
  let n = 0;
  while (n < lines.length && (lines[n].trim() === '' || lines[n].trim().startsWith('#'))) n++;
  return n === 0 ? '' : `${lines.slice(0, n).join('\n').replace(/\s+$/, '')}\n\n`;
}

function parse(text) {
  const normalized = String(text || '').replace(/\r\n/g, '\n');
  let root;
  try {
    root = TOML.parse(normalized);
  } catch (err) {
    throw new SkinError(`Skins.toml no se puede leer: ${err.message}`);
  }
  for (const key of Object.keys(root)) {
    if (key !== 'skin' && key !== 'code') throw new SkinError(`sección desconocida '${key}' (valen [[skin]] y [[code]])`);
  }
  const skins = (root.skin || []).map((t, n) => readSkin(t, `skin ${n + 1}`));
  const codes = (root.code || []).map((t, n) => readCode(t, `código ${n + 1}`));
  crossCheck(skins, codes);
  return { header: normalized.trim() ? splitHeader(normalized) : DEFAULT_HEADER, skins, codes };
}

// Lo que manda el panel: { skins: [...], codes: [...] }.
function validate(body) {
  if (!plain(body)) throw new SkinError('datos inválidos');
  const skins = (Array.isArray(body.skins) ? body.skins : []).map((s, n) => readSkin(
    plain(s) ? { key: s.key, kind: s.kind, classes: s.classes, free: s.free } : s, `skin ${n + 1}`));
  const codes = (Array.isArray(body.codes) ? body.codes : []).map((c, n) => readCode(
    plain(c) ? { code: c.code, skins: c.skins } : c, `código ${n + 1}`));
  crossCheck(skins, codes);
  return { skins, codes };
}

const str = (text) => `"${String(text).replace(/\\/g, '\\\\').replace(/"/g, '\\"')}"`;
const list = (items) => `[${items.map(str).join(', ')}]`;

function build(data, headerText = DEFAULT_HEADER) {
  const blocks = [];
  for (const s of data.skins) {
    let out = `[[skin]]\nkey = ${str(s.key)}\nkind = ${str(s.kind)}\n`;
    if (s.classes.length) out += `classes = ${list(s.classes)}\n`;
    if (s.free) out += 'free = true\n';
    blocks.push(out);
  }
  for (const c of data.codes) blocks.push(`[[code]]\ncode = ${str(c.code)}\nskins = ${list(c.skins)}\n`);
  return headerText + blocks.join('\n');
}

module.exports = { SKINS_FILE, KEY_MAX, KINDS, CLASSES, DEFAULT_HEADER, SkinError, parse, validate, build };
