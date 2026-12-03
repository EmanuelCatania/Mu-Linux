// Recetas del Chaos agregadas: Data/ChaosMix/Recipes.toml.
//
// El panel las muestra y las guarda en un formulario. Las reglas son las mismas
// que aplica el server al leer el archivo (Common/ChaosRecipes.cpp): si el panel
// acepta una receta, el server también. Lo único que el panel no revisa es que
// los items existan en Item.txt; eso lo hace `mu-data validate` y el server al
// cargar (descarta la receta y lo avisa en el log).
//
// Al guardar se reescribe el archivo entero, conservando el bloque de
// comentarios del principio.

const TOML = require('smol-toml');

const RECIPES_FILE = 'Data/ChaosMix/Recipes.toml';
const STATIONS_FILE = 'Data/ChaosMix/Npcs.toml';
const FIRST_ID = 20;          // 1..11 son las recetas del 0.97k
const LAST_ID = 127;          // el cliente guarda el número en un byte con signo
const LANGUAGES = ['Eng', 'Spn', 'Por'];
const TEXT_BYTES = 47;        // nombre y cada línea de ayuda (más el 0 del cliente)
const HELP_LINES = 3;
const MAX_INGREDIENTS = 8;
const CHAOS_BOX_SLOTS = 32;
const MAX_MONEY = 2000000000;
const GOBLIN_NPC = 238;       // sin `npc`: las ofrece el Chaos Goblin
const KINDS = ['create', 'add_skill', 'dye', 'undye'];
const GLOW_MAX = 24;  // los colores de los Glow Crystals (CHAOS_RECIPE_GLOW_MAX)
const STATION_MENU_ITEMS = 2;  // botones del selector de un NPC de mezclas (CHAOS_STATION_MENU_ITEMS)

const DEFAULT_HEADER = `# Recetas del Chaos agregadas.
#
# Las nueve recetas del 0.97k (Chaos Item, Devil Square, +10, +11, Dinorant,
# frutas, alas de 1.º y 2.º nivel, Blood Castle) siguen en el server; sus
# porcentajes y costos están en GameServerInfo - ChaosMix.dat. Acá se agregan
# recetas nuevas. Si el chaos box coincide con una del 0.97k, gana esa.
#
# Este archivo lo puede escribir el panel web: se conserva este bloque de
# comentarios y el resto se reescribe.

`;

class RecipeError extends Error {}

const intIn = (v, min, max) => typeof v === 'number' && Number.isInteger(v) && v >= min && v <= max;
const plain = (v) => v !== null && typeof v === 'object' && !Array.isArray(v);
const sameLines = (a, b) => a.length === b.length && a.every((line, n) => line === b[n]);

function checkKeys(table, allowed, where) {
  for (const key of Object.keys(table)) {
    if (!allowed.includes(key)) throw new RecipeError(`${where}: campo desconocido '${key}'`);
  }
}

function checkText(text, where, what) {
  const bytes = Buffer.byteLength(text, 'utf8');
  if (bytes < 1 || bytes > TEXT_BYTES) {
    throw new RecipeError(`${where}: ${what} tiene que tener entre 1 y ${TEXT_BYTES} bytes (mide ${bytes}; una letra con acento ocupa 2)`);
  }
  if (/[\u0000-\u001f]/.test(text)) throw new RecipeError(`${where}: ${what} no puede llevar saltos de línea ni caracteres de control`);
  return text;
}

function readInt(table, key, min, max, def, where) {
  if (table[key] === undefined) return def;
  if (!intIn(table[key], min, max)) throw new RecipeError(`${where}: '${key}' tiene que ser un entero entre ${min} y ${max}`);
  return table[key];
}

function readPair(table, key, required, min, max, def, where) {
  const v = table[key];
  if (v === undefined) {
    if (required) throw new RecipeError(`${where}: falta '${key}'`);
    return def;
  }
  if (!Array.isArray(v) || v.length !== 2 || !v.every((x) => intIn(x, min, max))) {
    throw new RecipeError(`${where}: '${key}' tiene que ser [a, b] con enteros entre ${min} y ${max}`);
  }
  return [v[0], v[1]];
}

// "texto" o { Eng, Spn, Por }. Devuelve los tres idiomas ya completos.
function readName(node, where) {
  if (node === undefined) throw new RecipeError(`${where}: falta 'name'`);
  const out = {};
  if (typeof node === 'string') {
    for (const lang of LANGUAGES) out[lang] = node;
  } else if (plain(node)) {
    checkKeys(node, LANGUAGES, where);
    for (const lang of LANGUAGES) {
      if (node[lang] !== undefined && typeof node[lang] !== 'string') throw new RecipeError(`${where}: 'name.${lang}' tiene que ser un texto`);
      out[lang] = node[lang] || '';
    }
    if (!out.Eng) throw new RecipeError(`${where}: 'name' tiene que traer al menos el inglés (Eng)`);
  } else {
    throw new RecipeError(`${where}: 'name' es un texto o { Eng = "...", Spn = "...", Por = "..." }`);
  }
  for (const lang of LANGUAGES) out[lang] = checkText(out[lang] || out.Eng, where, 'el nombre');
  return out;
}

function readLines(node, where) {
  if (!Array.isArray(node) || node.length > HELP_LINES) throw new RecipeError(`${where}: 'help' es una lista de hasta ${HELP_LINES} líneas`);
  return node.map((line) => {
    if (typeof line !== 'string') throw new RecipeError(`${where}: cada línea de 'help' es un texto`);
    return checkText(line, where, 'cada línea de ayuda');
  });
}

// ["..."] o { Eng = [...], Spn = [...], Por = [...] }. Un idioma que falta
// usa el inglés; uno presente y vacío queda sin ayuda.
function readHelp(node, where) {
  const out = { Eng: [], Spn: [], Por: [] };
  if (node === undefined) return out;
  if (plain(node)) {
    checkKeys(node, LANGUAGES, where);
    for (const lang of LANGUAGES) if (node[lang] !== undefined) out[lang] = readLines(node[lang], where);
    for (const lang of LANGUAGES.slice(1)) if (node[lang] === undefined) out[lang] = [...out.Eng];
    return out;
  }
  out.Eng = readLines(node, where);
  out.Spn = [...out.Eng];
  out.Por = [...out.Eng];
  return out;
}

function readIngredient(node, where) {
  if (!plain(node)) throw new RecipeError(`${where}: cada ingrediente es { item = [sección, índice], count = N, level = [mín, máx] }`);
  checkKeys(node, ['item', 'count', 'level'], where);
  const [section, index] = readPair(node, 'item', true, 0, 511, null, where);
  const count = readInt(node, 'count', 1, CHAOS_BOX_SLOTS, 1, where);
  const [minLevel, maxLevel] = readPair(node, 'level', false, 0, 15, [0, 15], where);
  if (minLevel > maxLevel) throw new RecipeError(`${where}: 'level' va [mínimo, máximo]`);
  return { section, index, count, minLevel, maxLevel };
}

// Una receta ya leída del TOML (o mandada por el panel con la misma forma).
// add_skill le pone el skill al arma o escudo que acompaña a los ingredientes:
// no lleva `result` y suma rate_per_level por cada +N y rate_luck con luck.
// dye tiñe el brillo del item que acompaña al cristal con el color `glow`, y
// undye se lo saca al item teñido, que va solo: los dos siempre salen (sin
// `rate`) y no llevan `result`; undye tampoco lleva ingredientes.
function readRecipe(table, where) {
  if (!plain(table)) throw new RecipeError(`${where}: cada receta es una tabla [[recipe]]`);
  const kind = table.kind === undefined ? 'create' : table.kind;
  if (!KINDS.includes(kind)) throw new RecipeError(`${where}: 'kind' es "create", "add_skill", "dye" o "undye"`);
  const addSkill = kind === 'add_skill';
  const dye = kind === 'dye';
  const undye = kind === 'undye';
  if (addSkill) checkKeys(table, ['id', 'npc', 'menu', 'kind', 'name', 'help', 'rate', 'rate_per_level', 'rate_luck', 'money', 'ingredients'], where);
  else if (dye) checkKeys(table, ['id', 'npc', 'menu', 'kind', 'name', 'help', 'glow', 'money', 'ingredients'], where);
  else if (undye) checkKeys(table, ['id', 'npc', 'menu', 'kind', 'name', 'help', 'money'], where);
  else checkKeys(table, ['id', 'npc', 'menu', 'kind', 'name', 'help', 'rate', 'money', 'ingredients', 'result'], where);
  if (table.id === undefined) throw new RecipeError(`${where}: falta 'id' (${FIRST_ID} a ${LAST_ID})`);
  const id = readInt(table, 'id', FIRST_ID, LAST_ID, -1, where);
  const npc = readInt(table, 'npc', 0, 999, GOBLIN_NPC, where);
  // Botón del selector del NPC en cuya guía aparece; 0 = en todos.
  const menu = readInt(table, 'menu', 1, STATION_MENU_ITEMS, 0, where);
  const name = readName(table.name, where);
  const help = readHelp(table.help, where);
  if (!dye && !undye && table.rate === undefined) throw new RecipeError(`${where}: falta 'rate' (0 a 100)`);
  const rate = (dye || undye) ? 100 : readInt(table, 'rate', 0, 100, -1, where);
  const money = readInt(table, 'money', 0, MAX_MONEY, 0, where);
  const ratePerLevel = readInt(table, 'rate_per_level', 0, 100, 0, where);
  const rateLuck = readInt(table, 'rate_luck', 0, 100, 0, where);
  if (dye && table.glow === undefined) throw new RecipeError(`${where}: falta 'glow' (el color, de 1 a ${GLOW_MAX})`);
  const glow = dye ? readInt(table, 'glow', 1, GLOW_MAX, 0, where) : 0;
  if (undye) return { id, npc, menu, kind, name, help, rate, money, ingredients: [], ratePerLevel: 0, rateLuck: 0, glow: 0, result: null };
  const list = table.ingredients;
  if (!Array.isArray(list) || list.length < 1 || list.length > MAX_INGREDIENTS) {
    throw new RecipeError(`${where}: 'ingredients' es una lista de 1 a ${MAX_INGREDIENTS} ingredientes`);
  }
  const ingredients = list.map((ing, n) => readIngredient(ing, `${where}: ingrediente ${n + 1}`));
  const total = ingredients.reduce((sum, ing) => sum + ing.count, 0);
  // add_skill y dye: el item que se modifica ocupa un lugar más.
  const slots = (addSkill || dye) ? CHAOS_BOX_SLOTS - 1 : CHAOS_BOX_SLOTS;
  if (total > slots) throw new RecipeError(`${where}: los ingredientes suman ${total} items y el chaos box tiene lugar para ${slots}`);
  const common = { id, npc, menu, kind, name, help, rate, money, ingredients, glow };
  if (addSkill) return { ...common, ratePerLevel, rateLuck, result: null };
  if (dye) return { ...common, ratePerLevel: 0, rateLuck: 0, result: null };
  if (!plain(table.result)) throw new RecipeError(`${where}: falta 'result' = { item = [sección, índice], level = N }`);
  checkKeys(table.result, ['item', 'level'], `${where}: result`);
  const [section, index] = readPair(table.result, 'item', true, 0, 511, null, `${where}: result`);
  const level = readInt(table.result, 'level', 0, 15, 0, `${where}: result`);
  return { ...common, ratePerLevel: 0, rateLuck: 0, result: { section, index, level } };
}

function checkUnique(recipes) {
  const seen = new Map();
  for (const r of recipes) {
    if (seen.has(r.id)) throw new RecipeError(`la receta ${r.id} está dos veces (${seen.get(r.id)} y ${r.where})`);
    seen.set(r.id, r.where);
  }
}

// Bloque de comentarios del principio (con la línea en blanco que lo cierra).
function header(content) {
  const all = String(content || '').replace(/\r\n/g, '\n').split('\n');
  const kept = [];
  for (const line of all) {
    if (!line.trimStart().startsWith('#') && line.trim() !== '') break;
    kept.push(line.trimEnd());
  }
  while (kept.length && kept[kept.length - 1] === '') kept.pop();
  return kept.length ? `${kept.join('\n')}\n\n` : DEFAULT_HEADER;
}

// Texto del archivo -> { header, recipes }. Sin archivo (o vacío) no hay recetas.
function parse(content) {
  let doc;
  try {
    doc = TOML.parse(String(content || ''));
  } catch (err) {
    throw new RecipeError(`Recipes.toml: ${err.message}`);
  }
  for (const key of Object.keys(doc)) {
    if (key !== 'recipe') throw new RecipeError(`Recipes.toml: sección desconocida '${key}' (vale [[recipe]])`);
  }
  if (doc.recipe !== undefined && !Array.isArray(doc.recipe)) throw new RecipeError("Recipes.toml: 'recipe' va como [[recipe]]");
  const recipes = (doc.recipe || []).map((table, n) => {
    const where = `receta ${n + 1}`;
    return { ...readRecipe(table, where), where };
  });
  checkUnique(recipes);
  return { header: header(content), recipes: recipes.map(({ where, ...r }) => r) };
}

// Lo que manda el panel al guardar: misma forma que devuelve parse(), pero
// los idiomas vacíos usan el inglés y las ayudas vacías se descartan.
function validate(body) {
  const list = body && Array.isArray(body.recipes) ? body.recipes : null;
  if (!list) throw new RecipeError('falta la lista de recetas');
  const recipes = list.map((r, n) => {
    const where = `receta ${n + 1}${r && r.id !== undefined ? ` (id ${r.id})` : ''}`;
    if (!plain(r)) throw new RecipeError(`${where}: no es una receta`);
    const name = plain(r.name) ? Object.fromEntries(LANGUAGES.map((l) => [l, String(r.name[l] || '').trim()])) : r.name;
    let help;
    if (plain(r.help)) {
      help = {};
      for (const l of LANGUAGES) help[l] = (Array.isArray(r.help[l]) ? r.help[l] : []).map((s) => String(s).trim()).filter(Boolean);
    }
    const ingredients = Array.isArray(r.ingredients) ? r.ingredients.map((ing) => (plain(ing) ? {
      item: [ing.section, ing.index], count: ing.count, level: [ing.minLevel, ing.maxLevel]
    } : ing)) : r.ingredients;
    const addSkill = r.kind === 'add_skill';
    const dye = r.kind === 'dye';
    const undye = r.kind === 'undye';
    const result = plain(r.result) ? { item: [r.result.section, r.result.index], level: r.result.level } : r.result;
    const table = { id: r.id, name, money: r.money };
    if (!dye && !undye) table.rate = r.rate;
    if (!undye) table.ingredients = ingredients;
    if (r.npc !== undefined && r.npc !== GOBLIN_NPC) table.npc = r.npc;
    if (r.menu) table.menu = r.menu;
    if (r.kind !== undefined && r.kind !== 'create') table.kind = r.kind;
    if (addSkill) {
      table.rate_per_level = r.ratePerLevel === undefined ? 0 : r.ratePerLevel;
      table.rate_luck = r.rateLuck === undefined ? 0 : r.rateLuck;
    } else if (dye) {
      table.glow = r.glow;
    } else if (!undye) {
      table.result = result;
    }
    if (help) table.help = help;
    return { ...readRecipe(table, where), where };
  });
  checkUnique(recipes);
  return recipes.map(({ where, ...r }) => r);
}

// Data/ChaosMix/Npcs.toml -> [{ index, name }] de los NPC de mezclas.  El panel
// sólo los lista (para elegir el `npc` de una receta); el archivo se edita a mano.
function parseStations(content) {
  let doc;
  try {
    doc = TOML.parse(String(content || ''));
  } catch (err) {
    throw new RecipeError(`Npcs.toml: ${err.message}`);
  }
  const list = Array.isArray(doc.npc) ? doc.npc : [];
  const text = (name, fallback) => (typeof name === 'string' ? name : (plain(name) && typeof name.Eng === 'string' ? name.Eng : fallback));
  return list.filter((s) => plain(s) && intIn(s.index, 0, 999)).map((s) => ({
    index: s.index,
    name: text(s.name, `NPC ${s.index}`),
    menu: (Array.isArray(s.menu) ? s.menu : []).slice(0, STATION_MENU_ITEMS).map((m, k) => text(plain(m) ? m.name : null, `${k + 1}`))
  }));
}

// La misma regla que el server: una receta la ofrece el Chaos Goblin o un NPC
// de Npcs.toml.
function checkNpcs(recipes, stations) {
  const known = new Set([GOBLIN_NPC, ...stations.map((s) => s.index)]);
  for (const r of recipes) {
    if (!known.has(r.npc)) throw new RecipeError(`receta ${r.id}: 'npc' = ${r.npc} no es el Chaos Goblin (${GOBLIN_NPC}) ni un NPC de Npcs.toml`);
    const station = stations.find((s) => s.index === r.npc);
    if (r.menu && (!station || r.menu > station.menu.length)) {
      throw new RecipeError(`receta ${r.id}: 'menu' = ${r.menu} no es un botón del menú de su NPC en Npcs.toml`);
    }
  }
}

//**********************************************//
//******************* Escritura ****************//
//**********************************************//

const str = (text) => `"${String(text).replace(/\\/g, '\\\\').replace(/"/g, '\\"')}"`;
const lines = (list) => `[${list.map(str).join(', ')}]`;

function nameText(name) {
  if (name.Spn === name.Eng && name.Por === name.Eng) return str(name.Eng);
  return `{ ${LANGUAGES.map((l) => `${l} = ${str(name[l])}`).join(', ')} }`;
}

// null si no hay ayuda en ningún idioma.
function helpText(help) {
  if (LANGUAGES.every((l) => !help[l].length)) return null;
  if (sameLines(help.Spn, help.Eng) && sameLines(help.Por, help.Eng)) return lines(help.Eng);
  const parts = [`Eng = ${lines(help.Eng)}`];
  for (const l of LANGUAGES.slice(1)) if (!sameLines(help[l], help.Eng)) parts.push(`${l} = ${lines(help[l])}`);
  return `{ ${parts.join(', ')} }`;
}

function ingredientText(ing) {
  let out = `{ item = [${ing.section}, ${ing.index}]`;
  if (ing.count !== 1) out += `, count = ${ing.count}`;
  if (ing.minLevel !== 0 || ing.maxLevel !== 15) out += `, level = [${ing.minLevel}, ${ing.maxLevel}]`;
  return `${out} }`;
}

function build(recipes, headerText = DEFAULT_HEADER) {
  let out = headerText;
  [...recipes].sort((a, b) => a.id - b.id).forEach((r, n) => {
    if (n > 0) out += '\n';
    out += '[[recipe]]\n';
    out += `id = ${r.id}\n`;
    if (r.npc !== GOBLIN_NPC) out += `npc = ${r.npc}\n`;
    if (r.menu) out += `menu = ${r.menu}\n`;
    if (r.kind !== 'create') out += `kind = ${str(r.kind)}\n`;
    out += `name = ${nameText(r.name)}\n`;
    const help = helpText(r.help);
    if (help) out += `help = ${help}\n`;
    const fixed = r.kind === 'dye' || r.kind === 'undye';   // siempre salen
    if (!fixed) out += `rate = ${r.rate}\n`;
    if (r.kind === 'add_skill') {
      if (r.ratePerLevel) out += `rate_per_level = ${r.ratePerLevel}\n`;
      if (r.rateLuck) out += `rate_luck = ${r.rateLuck}\n`;
    }
    if (r.kind === 'dye') out += `glow = ${r.glow}\n`;
    if (r.money || r.kind === 'undye') out += `money = ${r.money}\n`;
    if (r.kind !== 'undye') {
      out += 'ingredients = [\n';
      for (const ing of r.ingredients) out += `  ${ingredientText(ing)},\n`;
      out += ']\n';
    }
    if (r.result) out += `result = { item = [${r.result.section}, ${r.result.index}]${r.result.level ? `, level = ${r.result.level}` : ''} }\n`;
  });
  return out;
}

module.exports = {
  RECIPES_FILE,
  FIRST_ID,
  LAST_ID,
  LANGUAGES,
  TEXT_BYTES,
  HELP_LINES,
  MAX_INGREDIENTS,
  DEFAULT_HEADER,
  GOBLIN_NPC,
  KINDS,
  GLOW_MAX,
  RecipeError,
  STATIONS_FILE,
  parse,
  validate,
  parseStations,
  checkNpcs,
  build
};
