'use strict';

// Título del sitio y la franja de información del inicio (rates, versión,
// nivel máximo...).  Los carga el admin en Configuración; se guardan en MySQL
// como el resto de las opciones de la web.  Los textos se muestran tal cual,
// sin traducir: son del server, no de la web.

const MAX_ITEMS = 12;
const LIMITS = { title: 40, label: 30, value: 30, detail: 60 };

// Lo que sugiere el formulario vacío.
const EXAMPLES = [
  { label: 'Versión', value: '0.97k', detail: 'Clásica, sin Dark Lord' },
  { label: 'Experiencia', value: '30x', detail: '' },
  { label: 'Drop', value: '30%', detail: '' },
  { label: 'Nivel máximo', value: '400', detail: '' },
  { label: 'Resets', value: '', detail: '' },
  { label: 'Puntos por nivel', value: '', detail: '' }
];

// Sin caracteres de control y recortado al largo de la columna.
function clean(value, max) {
  if (typeof value !== 'string') return '';
  return value.replace(/[\u0000-\u001f\u007f]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, max);
}

function asList(value) {
  if (Array.isArray(value)) return value;
  return value === undefined ? [] : [value];
}

// Del formulario: las filas con título y valor, hasta MAX_ITEMS.
function parseItems(body) {
  const labels = asList(body.info_label);
  const values = asList(body.info_value);
  const details = asList(body.info_detail);
  const items = [];
  for (let i = 0; i < labels.length && items.length < MAX_ITEMS; i += 1) {
    const item = { label: clean(labels[i], LIMITS.label), value: clean(values[i], LIMITS.value), detail: clean(details[i], LIMITS.detail) };
    if (item.label && item.value) items.push(item);
  }
  return items;
}

function parseStored(text) {
  try {
    const list = JSON.parse(text || '[]');
    if (!Array.isArray(list)) return [];
    return parseItems({ info_label: list.map((x) => x?.label), info_value: list.map((x) => x?.value), info_detail: list.map((x) => x?.detail) });
  } catch { return []; }
}

async function ensureSiteInfo(pool) {
  await pool.query(`CREATE TABLE IF NOT EXISTS web_site_info (
    id TINYINT UNSIGNED NOT NULL PRIMARY KEY,
    title VARCHAR(${LIMITS.title}) NOT NULL DEFAULT '',
    items TEXT NOT NULL
  ) DEFAULT CHARSET=utf8mb4`);
  await pool.query("INSERT IGNORE INTO web_site_info (id, title, items) VALUES (1, '', '[]')");
}

async function readSiteInfo(pool) {
  const [rows] = await pool.query('SELECT title, items FROM web_site_info WHERE id = 1');
  return { title: clean(rows[0]?.title, LIMITS.title), items: parseStored(rows[0]?.items) };
}

function registerSiteInfo(app, { pool, requireAdmin, requirePassword, csrf, validCsrf }) {
  app.post('/admin/settings/site', requireAdmin, requirePassword, async (req, res) => {
    const ok = typeof validCsrf === 'function'
      ? validCsrf(req, req.body.csrf)
      : Boolean(req.session.settingsCsrf && req.body.csrf === csrf(req));
    if (!ok) return res.sendStatus(403);
    const title = clean(req.body.site_title, LIMITS.title);
    const items = parseItems(req.body);
    await pool.query('UPDATE web_site_info SET title = ?, items = ? WHERE id = 1', [title, JSON.stringify(items)]);
    return res.redirect('/admin/settings?saved=1');
  });
}

module.exports = { MAX_ITEMS, LIMITS, EXAMPLES, clean, parseItems, parseStored, ensureSiteInfo, readSiteInfo, registerSiteInfo };
