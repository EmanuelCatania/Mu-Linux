'use strict';

// Sección "Versión y parches" del panel (docs/parches-del-launcher.md).
//
// - Data/Launcher.json: lo que el operador cambia para el launcher (qué base
//   baja, a qué ConnectServer se conecta, noticias, web).  Lo relee
//   `mu-patch watch --config` en cada pasada (client/tools/mu-patch/
//   OperatorConfig.h) y lo publica firmado en launcher.json.  Un campo vacío
//   deja el valor de las variables MU_LAUNCHER_* del server.
// - Data/Patches/published/: lo que mu-patch publicó (manifest.json,
//   launcher.json) y su estado (status.json).
// - GameServerInfo - StartUp.dat: la versión del cliente que exige el server.
//
// Las reglas de validación son las del launcher (update/Announce.cpp): un valor
// que el launcher rechazaría no se guarda.

const CONFIG_PATH = 'Data/Launcher.json';
const PUBLISHED = 'Data/Patches/published';
const STARTUP_DAT = 'GameServer/Data/GameServerInfo - StartUp.dat';

const MAX_SERVERS = 8;
const MAX_URLS = 8;
const MAX_NEWS = 2000;

class LauncherPanelError extends Error {}

function fail(message) {
  throw new LauncherPanelError(message);
}

function listFrom(value) {
  if (Array.isArray(value)) return value;
  return String(value || '').split(/[\r\n,]+/);
}

function cleanList(value) {
  return listFrom(value).map((v) => String(v).trim()).filter(Boolean);
}

// "host:puerto" como ParseHostPort: nombre o IPv4 y puerto 1..65535.
function validHostPort(text) {
  const m = /^([A-Za-z0-9.-]{1,253}):(\d{1,5})$/.exec(text);
  if (!m) return false;
  const port = Number(m[2]);
  return port >= 1 && port <= 65535 && !m[1].startsWith('.') && !m[1].endsWith('.');
}

function validUrl(text) {
  try {
    const url = new URL(text);
    return url.protocol === 'https:' || url.protocol === 'http:';
  } catch {
    return false;
  }
}

// Lo que manda el formulario -> objeto de Data/Launcher.json.  Sólo se guardan
// los campos con valor.
function buildConfig(input) {
  const body = input || {};
  const config = {};

  const servers = cleanList(body.connectServers);
  if (servers.length > MAX_SERVERS) fail(`Hasta ${MAX_SERVERS} ConnectServers.`);
  for (const s of servers) {
    if (!validHostPort(s)) fail(`ConnectServer no válido: ${s} (tiene que ser host:puerto).`);
  }
  if (servers.length) config.connectServers = servers;

  const urls = cleanList(body.patchUrls);
  if (urls.length > MAX_URLS) fail(`Hasta ${MAX_URLS} direcciones de parches.`);
  for (const u of urls) {
    if (!validUrl(u)) fail(`Dirección de parches no válida: ${u}`);
  }
  if (urls.length) config.patchUrls = urls;

  const base = {};
  const source = String(body.baseSource || '').trim();
  if (source) {
    if (!/^[A-Za-z0-9_.-]+\/[A-Za-z0-9_.-]+$/.test(source) && !validUrl(source)) {
      fail('El origen de la base tiene que ser dueño/repo o una URL.');
    }
    base.source = source;
  }
  const tag = String(body.baseTag || '').trim();
  if (tag) {
    if (!/^\d+(\.\d+){1,3}$/.test(tag)) fail(`Versión de la base no válida: ${tag} (por ejemplo 0.97.50).`);
    base.tag = tag;
  }
  const key = String(body.baseKey || '').trim().toLowerCase();
  if (key) {
    if (!/^[0-9a-f]{64}$/.test(key)) fail('La clave de la base tiene que tener 64 caracteres hexadecimales.');
    base.key = key;
  }
  if (Object.keys(base).length) config.base = base;

  const news = String(body.news || '').replace(/\r\n/g, '\n').trim();
  if (news.length > MAX_NEWS) fail(`Las noticias pueden tener hasta ${MAX_NEWS} caracteres.`);
  if (news) config.news = news;

  const web = String(body.web || '').trim();
  if (web) {
    if (!validUrl(web)) fail(`Dirección web no válida: ${web}`);
    config.web = web;
  }
  return config;
}

function serializeConfig(config) {
  return `${JSON.stringify(config, null, 2)}\n`;
}

function parseJson(text) {
  if (text == null || text === '') return null;
  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
}

// ServerVersion=0.97.40 de GameServerInfo - StartUp.dat.
function parseServerVersion(text) {
  const m = /^\s*ServerVersion\s*=\s*([^\s;#]+)/mi.exec(String(text || ''));
  return m ? m[1] : '';
}

// Lo que el launcher termina usando: lo publicado en launcher.json manda; si
// no hay, lo del archivo de configuración (todavía sin publicar).
function effectiveBaseTag(published, config) {
  return (published && published.base && published.base.tag) || (config && config.base && config.base.tag) || '';
}

// Avisos para el operador.  level: "error" (los jugadores no pueden entrar o
// actualizar) o "warn".  key es el texto con {marcadores} que traduce el panel
// (locales/*.json) y params sus valores; text es el mismo texto ya armado.
function check(level, key, params = {}) {
  const text = key.replace(/\{(\w+)\}/g, (m, name) => (name in params ? String(params[name]) : m));
  return { level, key, params, text };
}

function buildChecks({ updatesEnabled, config, configText, status, manifest, announce }) {
  const checks = [];
  if (!updatesEnabled) {
    checks.push(check('warn', 'Los parches están desactivados en el server (MU_UPDATE_ENABLED=0): el launcher no recibe parches ni esta configuración.'));
  }
  if (configText && !config) {
    checks.push(check('error', 'Data/Launcher.json no es un JSON válido: se sigue publicando la configuración anterior.'));
  }
  if (status && status.config && status.config.state === 'error') {
    checks.push(check('error', 'La configuración del launcher tiene un error: {message}', { message: status.config.message }));
  }
  if (status && status.launcher && status.launcher.state === 'error') {
    checks.push(check('error', 'No se pudo publicar launcher.json: {message}', { message: status.launcher.message }));
  }
  if (status && status.patches && status.patches.state === 'error') {
    checks.push(check('error', 'La última publicación de parches falló: {message}', { message: status.patches.message }));
  }
  const requires = manifest && manifest.requires && manifest.requires.base;
  const tag = effectiveBaseTag(announce, config);
  if (requires && tag && requires !== tag) {
    checks.push(check('error', 'El parche publicado se armó con el cliente {requires}, pero el launcher baja la base {tag}: los jugadores no van a poder instalarlo. Subí un parche con el main.exe de la {tag} o cambiá la base a la {requires}.', { requires, tag }));
  }
  return checks;
}

// Release de GitHub -> lo que muestra el selector de versión.
function summarizeReleases(list) {
  if (!Array.isArray(list)) return [];
  return list
    .filter((r) => r && typeof r.tag_name === 'string' && !r.draft)
    .map((r) => ({ tag: r.tag_name, name: r.name || r.tag_name, prerelease: !!r.prerelease, published: r.published_at || '' }))
    // Por versión y no por fecha: hay varias líneas (0.97, 0.98...) publicadas a la vez.
    .sort((a, b) => b.tag.localeCompare(a.tag, 'en', { numeric: true }));
}

module.exports = {
  CONFIG_PATH,
  PUBLISHED,
  STARTUP_DAT,
  LauncherPanelError,
  buildConfig,
  serializeConfig,
  parseJson,
  parseServerVersion,
  effectiveBaseTag,
  buildChecks,
  summarizeReleases
};
