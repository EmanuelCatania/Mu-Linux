const express = require('express');
const session = require('express-session');
const MySQLStore = require('express-mysql-session')(session);
const mysql = require('mysql2/promise');
const bcrypt = require('bcryptjs');
const helmet = require('helmet');
const rateLimit = require('express-rate-limit');
const sanitizeHtml = require('sanitize-html');
const fs = require('fs');
const path = require('path');
const { ensureSettings, readSettings, registerSettings, csrf: settingsCsrf } = require('./lib/site-settings');
const siteInfo = require('./lib/site-info');
const { translator, locales, registerCatalogs, resolveLanguage } = require('./lib/i18n');
const { getCountryInfo, isPrivateIp, displayGameIp, isGeoEnabled } = require('./lib/geo');
const { parseGameMaster, buildStaffIndex, lookupStaff } = require('./lib/game-master');
const translations = require('./lib/translations');
const customItems = require('./lib/custom-items');
const itemRows = require('./lib/item-rows');
const itemExtras = require('./lib/item-extras');
const noticeLimits = require('./lib/notices');
const starterItems = require('./lib/starter-items');
const accountPassword = require('./lib/account-password');
const accountSecurity = require('./lib/account-security');
const characterStats = require('./lib/character-stats');
const emailCodes = require('./lib/email-codes');
const mailer = require('./lib/mailer');
const spawns = require('./lib/spawns');
const mapsLib = require('./lib/maps');
const dropsLib = require('./lib/drops');
const gatesLib = require('./lib/gates');
const summonsLib = require('./lib/summons');
const launcherPanel = require('./lib/launcher-panel');
const chaosRecipes = require('./lib/chaos-recipes');
const skinsLib = require('./lib/skins');
const zonesLib = require('./lib/zones');
const muVersion = require('./lib/mu-version');
const adminMail = require('./lib/admin-mail');
const mapFoldersLib = require('./lib/map-folders');
const muGuard = require('./lib/mu-guard');
const playGateway = require('./lib/play-gateway');
const playTicket = require('./lib/play-ticket');

// Se pone en true cuando ensureSchema confirma que memb__pwd tiene 60 bytes.
let passwordColumnWide = false;
const {
  SOURCE_COOKIE,
  SOURCE_MAX_AGE_MS,
  SOURCE_CHANNELS,
  classifyVisit,
  encodeSource,
  decodeSource,
  sourceCapturedAt,
  sourceLabel,
  sourceTitle,
  ownHostList,
  readRequestCookie,
  shouldCaptureSource,
  cleanPath
} = require('./lib/acquisition');

const { guardAsync, errorPage } = require('./lib/async-routes');
const app = guardAsync(express());

const {
  DB_HOST = 'mysql',
  DB_PORT = '3306',
  DB_USER = 'admin',
  DB_PASS = 'asd123',
  DB_NAME = 'MuOnline97',
  WEB_PORT = '8080',
  SESSION_SECRET = 'change-me',
  TURNSTILE_SITE_KEY = '',
  TURNSTILE_SECRET_KEY = '',
  ADMIN_USER = 'admin',
  ADMIN_PASS = '123456',
  TRUST_PROXY = '0',
  TIMEZONE = '',
  ASSET_VERSION = '',
  EDITOR_ENABLED = '0',
  EDITOR_API_URL = 'http://mu-editor:8090',
  EDITOR_MAX_BACKUPS = '5',
  EDITOR_MAX_SNAPSHOTS = '5',
  DOWNLOADS_CONFIG_PATH = ''
} = process.env;

const trustProxyEnabled = String(TRUST_PROXY).toLowerCase() === '1' || String(TRUST_PROXY).toLowerCase() === 'true';
const resolvedTimeZone = TIMEZONE || process.env.TZ || '';
if (resolvedTimeZone) {
  process.env.TZ = resolvedTimeZone;
}
const resolvedAssetVersion = ASSET_VERSION || String(Date.now());
function envOn(value) {
  return /^(1|true|yes|on)$/i.test(String(value || '').trim());
}
const editorEnabled = String(EDITOR_ENABLED).toLowerCase() === '1' || String(EDITOR_ENABLED).toLowerCase() === 'true';
const geoEnabled = isGeoEnabled();
const acquisitionEnabled = envOn(process.env.ACQUISITION_TRACKING);
const rankingsResetsFirst = envOn(process.env.RANKINGS_RESETS_FIRST);
const editorMaxBackups = Number.parseInt(EDITOR_MAX_BACKUPS, 10) || 5;
const editorMaxSnapshots = Number.parseInt(EDITOR_MAX_SNAPSHOTS, 10) || 5;
const downloadsConfigPath = DOWNLOADS_CONFIG_PATH
  ? path.resolve(DOWNLOADS_CONFIG_PATH)
  : path.join(__dirname, 'config', 'downloads.json');

const pool = mysql.createPool({
  host: DB_HOST,
  port: Number(DB_PORT),
  user: DB_USER,
  password: DB_PASS,
  database: DB_NAME,
  waitForConnections: true,
  connectionLimit: 10,
  queueLimit: 0,
  // Los nombres y textos son utf8mb4 (0.97.40).
  charset: 'utf8mb4'
});

const sessionStore = new MySQLStore({}, pool);

// Versión web del cliente (lib/play-files.js).  Antes de helmet, que pondría su
// CSP (sin wasm ni hilos), y del tope por IP: al jugar se bajan miles de
// archivos.
const playFiles = require('./lib/play-files').router(process.env.MU_WEB_CLIENT_DIR);
if (playFiles) app.use('/jugar', playFiles);

// CSP: los scripts inline y los onclick de las vistas obligan a 'unsafe-inline'.
// Las noticias pueden traer imágenes de cualquier origen y videos de YouTube/Vimeo
// (los mismos hosts que permite sanitizeHtml), y el captcha es Turnstile. Sin
// upgrade-insecure-requests: el panel también corre por HTTP (LAN, Pterodactyl).
app.use(helmet({
  contentSecurityPolicy: {
    directives: {
      defaultSrc: ["'self'"],
      scriptSrc: ["'self'", "'unsafe-inline'", 'https://challenges.cloudflare.com'],
      scriptSrcAttr: ["'unsafe-inline'"],
      styleSrc: ["'self'", "'unsafe-inline'", 'https:'],
      imgSrc: ["'self'", 'data:', 'https:', 'http:'],
      fontSrc: ["'self'", 'data:', 'https:'],
      connectSrc: ["'self'", 'https://challenges.cloudflare.com'],
      frameSrc: ["'self'", 'https://challenges.cloudflare.com', 'https://www.youtube.com', 'https://youtube.com', 'https://youtu.be', 'https://player.vimeo.com'],
      upgradeInsecureRequests: null
    }
  }
}));
app.set('trust proxy', trustProxyEnabled ? 1 : false);
app.use(express.json({ limit: '1mb' }));
app.use(express.urlencoded({ extended: false }));
app.use(express.static(path.join(__dirname, 'public')));

// Parches del operador para el launcher (lib/updates.js), con su propio límite.
// Los publica mu-server en el volumen mu_patches, montado acá de sólo lectura.
if (process.env.MU_UPDATE_ENABLED === '1') {
  const updatesDir = process.env.UPDATES_DIR || path.join(__dirname, 'updates', 'published');
  const perMinute = Number.parseInt(process.env.UPDATES_RATE_LIMIT_PER_MINUTE || '120', 10) || 120;
  app.use('/updates', require('./lib/updates').updatesRouter(updatesDir, { perMinute }));
}

// Tope general por IP para todo lo dinámico (los estáticos quedan afuera).
// Detrás de un proxy hace falta TRUST_PROXY: si no, todos comparten la IP del proxy.
const WEB_RATE_LIMIT = Math.max(1, Number.parseInt(process.env.WEB_RATE_LIMIT_PER_MINUTE || '600', 10) || 600);
app.use(rateLimit({
  windowMs: 60 * 1000,
  max: WEB_RATE_LIMIT,
  standardHeaders: true,
  legacyHeaders: false
}));
app.set('views', path.join(__dirname, 'views'));
app.set('view engine', 'ejs');

// Versión de la hoja de estilos: cambia con el archivo, así un cambio de CSS no se
// queda en la caché del navegador ni del proxy.
let cssVersion = String(Date.now());
try {
  cssVersion = String(Math.floor(fs.statSync(path.join(__dirname, 'public', 'css', 'app.css')).mtimeMs));
} catch (err) {
  // Sin el archivo se usa la hora de arranque.
}

app.use((req, res, next) => {
  res.locals.cssVersion = cssVersion;
  res.locals.editorEnabled = editorEnabled;
  res.locals.adminMailEnabled = adminMailEnabled;
  res.locals.editorApiUrl = EDITOR_API_URL;
  res.locals.editorMaxBackups = editorMaxBackups;
  res.locals.editorMaxSnapshots = editorMaxSnapshots;
  next();
});

app.use(session({
  key: 'mu_web_session',
  secret: SESSION_SECRET,
  store: sessionStore,
  resave: false,
  saveUninitialized: false,
  cookie: {
    httpOnly: true,
    sameSite: 'lax',
    // 'auto': Secure cuando la petición llega por HTTPS (con TRUST_PROXY, también
    // detrás de un proxy); por HTTP plano la sesión sigue funcionando.
    secure: 'auto',
    maxAge: 1000 * 60 * 60 * 6
  }
}));

// A private address stored by the game server cannot be mapped to a country.
// When GeoIP is enabled, remember the public address seen on the website.
function clientPublicIp(req) {
  const header = String(req.headers['cf-connecting-ip'] || '').split(',')[0].trim();
  const raw = (header || String(req.ip || '')).replace(/^::ffff:/i, '');
  return isPrivateIp(raw) ? '' : raw;
}

const NO_GEO = Object.freeze({ countryCode: '', countryName: '', flagUrl: '', isUnknown: true });

function countryFor(gameIp, siteIp) {
  if (!geoEnabled) return NO_GEO;
  if (gameIp && !isPrivateIp(gameIp)) return getCountryInfo(gameIp);
  if (siteIp && !isPrivateIp(siteIp)) return getCountryInfo(siteIp);
  return getCountryInfo('');
}

function visibleGameIp(gameIp, siteIp) {
  if (!geoEnabled) return String(gameIp || '').replace(/^::ffff:/i, '').trim();
  return displayGameIp(gameIp, siteIp);
}

function rememberPublicIp(accountId, ip) {
  const id = String(accountId || '').slice(0, 10);
  if (!id || !ip) return Promise.resolve();
  return pool.query(
    `INSERT INTO web_public_ip (account_id, ip, seen_at) VALUES (?, ?, NOW())
     ON DUPLICATE KEY UPDATE ip = VALUES(ip), seen_at = NOW()`,
    [id, String(ip).slice(0, 45)]
  );
}

app.use((req, res, next) => {
  if (!geoEnabled) return next();
  const accountId = req.session && req.session.user && req.session.user.id;
  const ip = accountId ? clientPublicIp(req) : '';
  if (!accountId || !ip || req.session.publicIp === ip) return next();
  rememberPublicIp(accountId, ip).then(() => {
    req.session.publicIp = ip;
    next();
  }).catch(() => next());
});

// The session dies on logout and is never created for an anonymous visit.
// Keep the first external landing in its own cookie until registration.
function sourceFromRequest(req) {
  return decodeSource(readRequestCookie(req.headers.cookie, SOURCE_COOKIE));
}

function captureSource(req, res, next) {
  if (!acquisitionEnabled) return next();
  if (!shouldCaptureSource(req) || sourceFromRequest(req)) return next();
  const attr = classifyVisit({
    referer: req.get('referer') || '',
    query: req.query,
    landingPath: cleanPath(req.path),
    ownHosts: ownHostList(req.headers.host, req.headers['x-forwarded-host'])
  });
  if (!attr) return next();
  res.cookie(SOURCE_COOKIE, encodeSource(attr), {
    httpOnly: true,
    sameSite: 'lax',
    secure: req.secure === true,
    maxAge: SOURCE_MAX_AGE_MS,
    path: '/'
  });
  next();
}

app.use(captureSource);

function rememberAccountSource(executor, accountId, attr, allowDirect) {
  if (!acquisitionEnabled) return Promise.resolve();
  const id = String(accountId || '').slice(0, 10);
  if (!id || !attr || !SOURCE_CHANNELS.includes(attr.channel) || !attr.source) return Promise.resolve();
  if (!allowDirect && attr.channel === 'direct') return Promise.resolve();
  return executor.query(
    `INSERT IGNORE INTO web_account_source
      (account_id, channel, source, medium, campaign, landing_path, referrer_host, captured_at)
     VALUES (?, ?, ?, ?, ?, ?, ?, ?)`,
    [
      id,
      attr.channel,
      String(attr.source).slice(0, 64),
      String(attr.medium || '').slice(0, 32),
      String(attr.campaign || '').slice(0, 64),
      String(attr.landing_path || '/').slice(0, 255),
      String(attr.referrer_host || '').slice(0, 255),
      sourceCapturedAt(attr.ts)
    ]
  );
}

function presentSource(row, locale) {
  if (!row || !row.channel) return { label: '', title: '' };
  const attr = {
    channel: row.channel,
    source: row.source,
    medium: row.medium,
    campaign: row.campaign,
    landing_path: row.landing_path,
    referrer_host: row.referrer_host
  };
  const when = formatSourceWhen(row.captured_at, locale);
  return { label: sourceLabel(attr), title: sourceTitle(attr, when) };
}

function formatSourceWhen(value, locale) {
  if (!value) return '';
  const date = value instanceof Date ? value : new Date(value);
  if (Number.isNaN(date.getTime())) return '';
  const options = { year: 'numeric', month: 'short', day: 'numeric', hour: '2-digit', minute: '2-digit', hour12: false };
  if (resolvedTimeZone) options.timeZone = resolvedTimeZone;
  return date.toLocaleString(locale || 'en-US', options);
}

const authLimiter = rateLimit({
  windowMs: 60 * 1000,
  max: 10,
  standardHeaders: true,
  legacyHeaders: false
});

function requireUser(req, res, next) {
  if (!req.session.user) return res.redirect('/login');
  return next();
}

function requireAdmin(req, res, next) {
  if (!req.session.admin) return res.redirect('/admin/login');
  return next();
}

function requireAdminPasswordChange(req, res, next) {
  if (req.session.admin?.mustChange) return res.redirect('/admin/password');
  if (!res.locals.siteSettings.setup_complete && !['/admin/setup', '/admin/settings', '/admin/settings/editor-status'].includes(req.path)) return res.redirect('/admin/setup');
  return next();
}

function randomDigits(len) {
  let out = '';
  for (let i = 0; i < len; i++) {
    out += Math.floor(Math.random() * 10);
  }
  return out;
}

const CLASS_NAMES = {
  0: 'Dark Wizard',
  1: 'Soul Master',
  2: 'Grand Master',
  16: 'Dark Knight',
  17: 'Blade Knight',
  18: 'Blade Master',
  32: 'Fairy Elf',
  33: 'Muse Elf',
  34: 'High Elf',
  48: 'Magic Gladiator',
  49: 'Duel Master',
  64: 'Dark Lord',
  65: 'Lord Emperor',
  80: 'Summoner',
  81: 'Bloody Summoner',
  82: 'Dimension Master',
  96: 'Rage Fighter',
  97: 'Fist Master'
};

const CLASS_ICONS = {
  0: 'dw',
  1: 'dw',
  2: 'dw',
  16: 'dk',
  17: 'dk',
  18: 'dk',
  32: 'elf',
  33: 'elf',
  34: 'elf',
  48: 'mg',
  49: 'mg',
  64: 'dl',
  65: 'dl'
};

// El Dark Lord (64) existe desde la 0.99.
const ACTIVE_CLASSES = muVersion.atLeast(muVersion.MU_VERSION_099) ? [0, 1, 16, 17, 32, 33, 48, 64] : [0, 1, 16, 17, 32, 33, 48];

const MAP_NAMES = {
  0: 'Lorencia',
  1: 'Dungeon',
  2: 'Devias',
  3: 'Noria',
  4: 'Lost Tower',
  5: 'Exile',
  6: 'Stadium',
  7: 'Atlans',
  8: 'Tarkan',
  9: 'Devil Square 1',
  10: 'Icarus',
  11: 'Blood Castle 1',
  12: 'Blood Castle 2',
  13: 'Blood Castle 3',
  14: 'Blood Castle 4',
  15: 'Blood Castle 5',
  16: 'Blood Castle 6',
  17: 'Duel Arena'
};

function getClassName(value) {
  const id = Number(value);
  if (Number.isNaN(id)) return 'Desconocida';
  return CLASS_NAMES[id] || `Clase ${id}`;
}

function getClassIcon(value) {
  const id = Number(value);
  const key = CLASS_ICONS[id] || 'unknown';
  return `/assets/images/classes/${key}.svg`;
}

function getMapName(value) {
  const id = Number(value);
  if (Number.isNaN(id)) return 'Desconocido';
  return MAP_NAMES[id] || `Mapa ${id}`;
}

function makeExcerpt(text, maxLen = 220) {
  const clean = stripHtml(text || '').replace(/\r?\n/g, ' ').trim();
  if (clean.length <= maxLen) return clean;
  return `${clean.slice(0, maxLen)}...`;
}

function extractFirstImage(html) {
  const match = String(html || '').match(/<img[^>]+src=["']([^"']+)["']/i);
  return match ? match[1] : '';
}

async function editorRequest(method, endpoint, payload) {
  if (!editorEnabled) {
    const error = new Error('Editor disabled');
    error.status = 503;
    throw error;
  }

  const url = `${EDITOR_API_URL}${endpoint}`;
  const options = {
    method,
    headers: {
      'Content-Type': 'application/json'
    },
    signal: endpoint === '/api/status' ? AbortSignal.timeout(3000) : undefined
  };

  if (payload) {
    options.body = JSON.stringify(payload);
  }

  const response = await fetch(url, options);
  const data = await response.json().catch(() => ({}));
  if (!response.ok) {
    const error = new Error(data.error || 'Editor API error');
    error.status = response.status;
    throw error;
  }
  return data;
}

function loadEventConfig() {
  try {
    const configPath = path.join(__dirname, 'config', 'events.json');
    const raw = fs.readFileSync(configPath, 'utf8');
    const parsed = JSON.parse(raw);
    if (!parsed || !Array.isArray(parsed.events)) return { events: [] };
    return parsed;
  } catch {
    return { events: [] };
  }
}

const DEFAULT_DOWNLOADS_CONFIG = {
  clientUrl: '',
  clientSubtitle: '',
  patchUrl: '',
  patchSubtitle: ''
};

function sanitizeDownloadUrl(value) {
  const raw = String(value || '').trim();
  if (!raw) return '';
  if (raw.startsWith('/')) return raw;
  if (raw.startsWith('http://') || raw.startsWith('https://')) return raw;
  return '';
}

function sanitizeDownloadText(value, maxLen = 160) {
  const text = String(value || '').trim();
  if (!text) return '';
  return text.length > maxLen ? text.slice(0, maxLen) : text;
}

function loadDownloadsConfig() {
  try {
    const raw = fs.readFileSync(downloadsConfigPath, 'utf8');
    const parsed = JSON.parse(raw);
    return {
      clientUrl: sanitizeDownloadUrl(parsed?.clientUrl),
      clientSubtitle: sanitizeDownloadText(parsed?.clientSubtitle),
      patchUrl: sanitizeDownloadUrl(parsed?.patchUrl),
      patchSubtitle: sanitizeDownloadText(parsed?.patchSubtitle)
    };
  } catch {
    return { ...DEFAULT_DOWNLOADS_CONFIG };
  }
}

function saveDownloadsConfig(config) {
  const payload = {
    clientUrl: sanitizeDownloadUrl(config.clientUrl),
    clientSubtitle: sanitizeDownloadText(config.clientSubtitle),
    patchUrl: sanitizeDownloadUrl(config.patchUrl),
    patchSubtitle: sanitizeDownloadText(config.patchSubtitle)
  };
  fs.mkdirSync(path.dirname(downloadsConfigPath), { recursive: true });
  fs.writeFileSync(downloadsConfigPath, JSON.stringify(payload, null, 2));
  return payload;
}

function listDownloadFiles() {
  const downloadsDir = path.join(__dirname, 'public', 'downloads');

  const readDir = (dir) => {
    try {
      return fs.readdirSync(dir, { withFileTypes: true })
        .filter((entry) => entry.isFile())
        .map((entry) => {
          const filePath = path.join(dir, entry.name);
          const stat = fs.statSync(filePath);
          const sizeMb = stat.size / (1024 * 1024);
          return {
            name: entry.name,
            size: stat.size,
            sizeLabel: `${sizeMb >= 1 ? sizeMb.toFixed(2) : (stat.size / 1024).toFixed(1)} ${sizeMb >= 1 ? 'MB' : 'KB'}`
          };
        });
    } catch {
      return [];
    }
  };

  return {
    downloads: readDir(downloadsDir)
  };
}

function parseTimeString(value) {
  const parts = String(value || '').split(':').map((v) => Number(v));
  if (parts.length !== 2 || parts.some((v) => Number.isNaN(v))) return null;
  const [hour, minute] = parts;
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return null;
  return { hour, minute };
}

function getNextEventTime(times, now) {
  const validTimes = (times || []).map(parseTimeString).filter(Boolean);
  if (validTimes.length === 0) return null;

  const base = new Date(now);
  let next = null;

  for (const t of validTimes) {
    const candidate = new Date(base);
    candidate.setHours(t.hour, t.minute, 0, 0);
    if (candidate <= now) {
      candidate.setDate(candidate.getDate() + 1);
    }
    if (!next || candidate < next) {
      next = candidate;
    }
  }

  return next;
}

function stripHtml(input) {
  return sanitizeHtml(input || '', { allowedTags: [], allowedAttributes: {} });
}

function sanitizeNewsBody(body, allowHtml) {
  const raw = (body || '').trim();
  if (!allowHtml) {
    const escaped = sanitizeHtml(raw, { allowedTags: [], allowedAttributes: {} });
    return escaped.replace(/\r?\n/g, '<br>');
  }

  return sanitizeHtml(raw, {
    allowedTags: [
      'p', 'br', 'strong', 'em', 'u', 's',
      'ul', 'ol', 'li', 'blockquote', 'hr',
      'a', 'img',
      'h1', 'h2', 'h3', 'h4', 'h5', 'h6',
      'iframe'
    ],
    allowedAttributes: {
      a: ['href', 'title', 'target', 'rel', 'class'],
      p: ['class', 'style'],
      div: ['class'],
      img: ['src', 'alt', 'title', 'width', 'height', 'loading', 'class', 'style'],
      iframe: ['src', 'width', 'height', 'frameborder', 'allow', 'allowfullscreen', 'class']
    },
    allowedStyles: {
      p: {
        'text-align': [/^left$/, /^right$/, /^center$/, /^justify$/]
      },
      img: {
        display: [/^block$/, /^inline-block$/],
        margin: [/^0?\s*auto$/],
        'max-width': [/^\d+(%|px)$/],
        width: [/^\d+(%|px)$/],
        height: [/^\d+(%|px)$|^auto$/]
      }
    },
    allowedSchemes: ['http', 'https', 'mailto'],
    allowedSchemesByTag: {
      img: ['http', 'https'],
      iframe: ['http', 'https']
    },
    allowedIframeHostnames: ['www.youtube.com', 'youtube.com', 'youtu.be', 'player.vimeo.com'],
    transformTags: {
      a: (tagName, attribs) => ({
        tagName: 'a',
        attribs: {
          ...attribs,
          rel: 'noopener noreferrer',
          target: '_blank'
        }
      })
    }
  });
}

function validateAccountId(value) {
  return /^[A-Za-z0-9_]{4,10}$/.test(value);
}

function validatePassword(value) {
  return /^(.|\s){4,10}$/.test(value);
}

function validateCode(value) {
  return /^[0-9]{18}$/.test(value);
}

function validateName(value) {
  return /^[A-Za-z0-9_]{4,10}$/.test(value);
}

function validateEmail(value) {
  if (!value) return true;
  return value.length <= 50;
}

function formatDateTimeLocal(value) {
  if (!value) return '';
  const date = value instanceof Date ? value : new Date(value);
  if (Number.isNaN(date.getTime())) return '';
  const pad = (n) => String(n).padStart(2, '0');
  return `${date.getFullYear()}-${pad(date.getMonth() + 1)}-${pad(date.getDate())}T${pad(date.getHours())}:${pad(date.getMinutes())}:${pad(date.getSeconds())}`;
}

function parseDateTimeInput(raw) {
  const value = String(raw || '').trim();
  if (!value) return { ok: true, value: null };
  const match = value.match(/^(\d{4}-\d{2}-\d{2})T(\d{2}:\d{2})(?::(\d{2}))?$/);
  if (!match) return { ok: false, value: null };
  const [, datePart, timePart, seconds] = match;
  return { ok: true, value: `${datePart} ${timePart}:${seconds || '00'}` };
}

function parseIntField(raw, { min = 0, max = Number.MAX_SAFE_INTEGER } = {}) {
  if (raw === null || raw === undefined || raw === '') return { ok: false, value: null };
  const value = Number(raw);
  if (!Number.isFinite(value) || !Number.isInteger(value)) return { ok: false, value: null };
  if (value < min || value > max) return { ok: false, value: null };
  return { ok: true, value };
}

function normalizeHexInput(raw, expectedBytes) {
  let value = String(raw || '').trim();
  if (!value) {
    return { ok: true, buffer: Buffer.alloc(expectedBytes, 0xff) };
  }
  if (value.startsWith('0x') || value.startsWith('0X')) {
    value = value.slice(2);
  }
  value = value.replace(/\s+/g, '');
  if (!/^[0-9a-fA-F]*$/.test(value)) {
    return { ok: false, buffer: null, error: 'Hex invalido: solo 0-9 y A-F.' };
  }
  if (value.length % 2 !== 0) {
    return { ok: false, buffer: null, error: 'Hex invalido: longitud impar.' };
  }
  const maxLen = expectedBytes * 2;
  if (value.length > maxLen) {
    return { ok: false, buffer: null, error: `Hex invalido: maximo ${maxLen} caracteres.` };
  }
  if (value.length < maxLen) {
    value = value.padEnd(maxLen, 'F');
  }
  const buffer = Buffer.from(value, 'hex');
  if (buffer.length !== expectedBytes) {
    const padded = Buffer.alloc(expectedBytes, 0xff);
    buffer.copy(padded);
    return { ok: true, buffer: padded };
  }
  return { ok: true, buffer };
}

// Inventario guardado: 76 slots (equipo + bolsa) y, desde la 0.98, 32 más de
// la tienda personal.  El editor sólo muestra los 76 primeros.
const INVENTORY_EDIT_BYTES = 760;
const INVENTORY_BYTES = muVersion.atLeast(muVersion.MU_VERSION_098) ? 1080 : 760;

function bufferToHex(buffer, expectedBytes) {
  if (!buffer) return '';
  const hex = Buffer.from(buffer).toString('hex').toUpperCase();
  if (!expectedBytes) return hex;
  const targetLen = expectedBytes * 2;
  if (hex.length >= targetLen) return hex.slice(0, targetLen);
  return hex.padEnd(targetLen, 'F');
}

function buildOptionsFromMap(map) {
  return Object.entries(map)
    .map(([value, label]) => ({ value: Number(value), label }))
    .sort((a, b) => a.value - b.value);
}

let cachedItemDefs = null;
let cachedItemDefsMap = null;

function parseItemTxt(content) {
  const defs = [];
  let section = null;
  const lines = String(content || '').split(/\r?\n/);
  for (const rawLine of lines) {
    const line = rawLine.trim();
    if (!line || line.startsWith('//')) continue;
    if (line.toLowerCase() === 'end') {
      section = null;
      continue;
    }
    if (section === null && /^[0-9]+$/.test(line)) {
      section = Number(line);
      continue;
    }
    if (section === null) continue;
    const tokens = line.match(/"[^"]*"|\S+/g);
    if (!tokens || tokens.length < 9) continue;
    const index = Number(tokens[0]);
    const slot = Number(tokens[1]);
    const width = Number(tokens[3]);
    const height = Number(tokens[4]);
    const haveSerial = Number(tokens[5]);
    const name = String(tokens[8] || '').replace(/(^")|("$)/g, '');
    if (Number.isNaN(index) || Number.isNaN(width) || Number.isNaN(height)) continue;
    defs.push({
      section,
      index,
      slot: Number.isNaN(slot) ? -1 : slot,
      width: width || 1,
      height: height || 1,
      haveSerial: Number.isNaN(haveSerial) ? 0 : haveSerial,
      name
    });
  }
  return defs;
}

// La lista de items sale del mismo Data/Item/Item.txt que lee el server (por la
// API del editor), así los agregados (índices >= 32 por sección) y los que se
// suman después aparecen solos. Los .toml de Data/Items no definen items: sólo
// agregan datos (modelo, precio, tooltip...) a filas que ya están en Item.txt.
// Sin editor, o si la API falla, se usa la copia empaquetada (ITEM_TXT_PATH o
// data/item.txt), que sólo trae los vanilla.
const ITEM_DEFS_TTL_MS = 30 * 1000;
let cachedItemDefsAt = 0;
let cachedItemDefsSource = '';

function readLocalItemTxt() {
  const defaultPath = path.join(__dirname, 'data', 'item.txt');
  const itemPath = process.env.ITEM_TXT_PATH || defaultPath;
  try {
    return fs.readFileSync(itemPath, 'utf8');
  } catch {
    return '';
  }
}

async function getItemDefs() {
  if (cachedItemDefs && cachedItemDefsMap && Date.now() - cachedItemDefsAt < ITEM_DEFS_TTL_MS) {
    return { defs: cachedItemDefs, map: cachedItemDefsMap, source: cachedItemDefsSource };
  }
  let raw = '';
  let source = 'local';
  if (editorEnabled) {
    try {
      const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Item/Item.txt')}`);
      if (data && typeof data.content === 'string' && data.content.trim()) {
        raw = data.content;
        source = 'server';
      }
    } catch (err) {
      console.warn('[item-defs] No se pudo leer Data/Item/Item.txt del server:', err.message);
    }
  }
  if (!raw) raw = readLocalItemTxt();
  const defs = parseItemTxt(raw);
  // Si el server devolvió algo que no parsea, mejor la copia local que una lista vacía.
  if (!defs.length && source === 'server') {
    const fallback = parseItemTxt(readLocalItemTxt());
    if (fallback.length) {
      defs.push(...fallback);
      source = 'local';
    }
  }
  const map = new Map();
  for (const def of defs) {
    map.set(`${def.section}:${def.index}`, def);
  }
  cachedItemDefs = defs;
  cachedItemDefsMap = map;
  cachedItemDefsAt = Date.now();
  cachedItemDefsSource = source;
  return { defs, map, source };
}

function parseMapManager(content) {
  const lines = String(content || '').split(/\r?\n/);
  const maps = [];
  for (const rawLine of lines) {
    const line = rawLine.trim();
    if (!line || line.startsWith('//') || line.toLowerCase() === 'end') continue;
    const tokens = line.match(/"[^"]*"|\S+/g);
    if (!tokens || tokens.length < 9) continue;
    const id = Number(tokens[0]);
    if (Number.isNaN(id)) continue;
    const nameToken = tokens[tokens.length - 1];
    const name = String(nameToken || '').replace(/(^")|("$)/g, '');
    maps.push({ id, name });
  }
  return maps;
}

function parseMonsterTxt(content) {
  const lines = String(content || '').split(/\r?\n/);
  const monsters = [];
  for (const rawLine of lines) {
    const line = rawLine.trim();
    if (!line || line.startsWith('//')) continue;
    const tokens = line.match(/"[^"]*"|\S+/g);
    if (!tokens || tokens.length < 3) continue;
    const id = Number(tokens[0]);
    if (Number.isNaN(id)) continue;
    const nameToken = tokens.find((t) => t.startsWith('"') && t.endsWith('"')) || tokens[2];
    const name = String(nameToken || '').replace(/(^")|("$)/g, '');
    monsters.push({ id, name });
  }
  return monsters;
}

function isEmptyItem(bytes) {
  return bytes[0] === 0xff && (bytes[7] & 0x80) === 0x80 && (bytes[9] & 0xf0) === 0xf0;
}

function decodeItemBytes(bytes) {
  if (!bytes || bytes.length < 10) return { empty: true };
  if (isEmptyItem(bytes)) return { empty: true };
  const itemIndex = bytes[0] | ((bytes[9] & 0xf0) * 32) | ((bytes[7] & 0x80) * 2);
  const section = Math.floor(itemIndex / 32);
  const index = itemIndex % 32;
  const serial = (bytes[3] << 24) | (bytes[4] << 16) | (bytes[5] << 8) | bytes[6];
  return { empty: false, section, index, serial: serial >>> 0 };
}

async function fetchItemSerial() {
  const [rows] = await pool.query('CALL WZ_GetItemSerial()');
  if (Array.isArray(rows)) {
    if (Array.isArray(rows[0])) return rows[0][0]?.Result ?? -1;
    return rows[0]?.Result ?? -1;
  }
  return -1;
}

async function applySerialsIfNeeded(buffer) {
  const { map } = await getItemDefs();
  for (let offset = 0; offset + 10 <= buffer.length; offset += 10) {
    const chunk = buffer.subarray(offset, offset + 10);
    const item = decodeItemBytes(chunk);
    if (item.empty) continue;
    const def = map.get(`${item.section}:${item.index}`);
    if (!def || def.haveSerial === 0) continue;
    if (item.serial !== 0) continue;
    const serial = await fetchItemSerial();
    if (serial <= 0) continue;
    chunk[3] = (serial >>> 24) & 0xff;
    chunk[4] = (serial >>> 16) & 0xff;
    chunk[5] = (serial >>> 8) & 0xff;
    chunk[6] = serial & 0xff;
  }
}

async function fetchPlayersOnline() {
  try {
    const [rows] = await pool.query('SELECT COUNT(*) AS total FROM MEMB_STAT WHERE ConnectStat = 1');
    return rows?.[0]?.total ?? 0;
  } catch {
    return 0;
  }
}

async function ensureSchema() {
  await ensureSettings(pool);
  await siteInfo.ensureSiteInfo(pool);
  const conn = await pool.getConnection();
  try {
    await conn.query(`
      CREATE TABLE IF NOT EXISTS web_admin (
        id INT UNSIGNED NOT NULL AUTO_INCREMENT,
        username VARCHAR(32) NOT NULL UNIQUE,
        password_hash VARCHAR(255) NOT NULL,
        must_change_password TINYINT(1) NOT NULL DEFAULT 1,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        PRIMARY KEY (id)
      )
    `);

    await conn.query(`
      CREATE TABLE IF NOT EXISTS web_news (
        id INT UNSIGNED NOT NULL AUTO_INCREMENT,
        title VARCHAR(120) NOT NULL,
        body TEXT NOT NULL,
        body_is_html TINYINT(1) NOT NULL DEFAULT 0,
        hide_title TINYINT(1) NOT NULL DEFAULT 0,
        published TINYINT(1) NOT NULL DEFAULT 1,
        created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        updated_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
        PRIMARY KEY (id)
      )
    `);

    const [newsCols] = await conn.query(
      `SELECT COUNT(*) AS total
       FROM INFORMATION_SCHEMA.COLUMNS
       WHERE TABLE_SCHEMA = ?
         AND TABLE_NAME = 'web_news'
         AND COLUMN_NAME = 'body_is_html'`,
      [DB_NAME]
    );
    if (newsCols[0]?.total === 0) {
      await conn.query('ALTER TABLE web_news ADD COLUMN body_is_html TINYINT(1) NOT NULL DEFAULT 0');
    }

    const [hideCols] = await conn.query(
      `SELECT COUNT(*) AS total
       FROM INFORMATION_SCHEMA.COLUMNS
       WHERE TABLE_SCHEMA = ?
         AND TABLE_NAME = 'web_news'
         AND COLUMN_NAME = 'hide_title'`,
      [DB_NAME]
    );
    if (hideCols[0]?.total === 0) {
      await conn.query('ALTER TABLE web_news ADD COLUMN hide_title TINYINT(1) NOT NULL DEFAULT 0');
    }

    const [createdCols] = await conn.query(
      `SELECT COUNT(*) AS total
       FROM INFORMATION_SCHEMA.COLUMNS
       WHERE TABLE_SCHEMA = ?
         AND TABLE_NAME = 'MEMB_INFO'
         AND COLUMN_NAME = 'created_at'`,
      [DB_NAME]
    );
    if (createdCols[0]?.total === 0) {
      await conn.query('ALTER TABLE MEMB_INFO ADD COLUMN created_at DATETIME NULL');
      await conn.query('ALTER TABLE MEMB_INFO MODIFY created_at DATETIME NULL DEFAULT CURRENT_TIMESTAMP');
    }

    // Contraseñas con bcrypt: memb__pwd tiene que entrar el hash de 60 bytes
    // (Migrate-password-hash.sql). Agrandarla no toca lo guardado.
    try {
      const [pwdCols] = await conn.query(
        `SELECT CHARACTER_OCTET_LENGTH AS len
         FROM INFORMATION_SCHEMA.COLUMNS
         WHERE TABLE_SCHEMA = ?
           AND TABLE_NAME = 'MEMB_INFO'
           AND COLUMN_NAME = 'memb__pwd'`,
        [DB_NAME]
      );
      if (Number(pwdCols[0]?.len || 0) < accountPassword.HASH_LENGTH) {
        await conn.query('ALTER TABLE MEMB_INFO MODIFY memb__pwd VARBINARY(60) NOT NULL');
      }
      passwordColumnWide = true;
    } catch (err) {
      passwordColumnWide = false;
      console.error('No se pudo agrandar MEMB_INFO.memb__pwd; las contraseñas siguen en MD5:', err.message);
    }

    // Contraseña secundaria de la cuenta (la misma tabla que crea el JoinServer).
    await accountSecurity.ensureTable(conn);
    await emailCodes.ensureTables(conn);

    await conn.query(`
      CREATE TABLE IF NOT EXISTS web_public_ip (
        account_id VARCHAR(10) NOT NULL,
        ip VARCHAR(45) NOT NULL,
        seen_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        PRIMARY KEY (account_id)
      )
    `);

    await conn.query(playTicket.TABLE_SQL);

    await conn.query(`
      CREATE TABLE IF NOT EXISTS web_account_source (
        account_id VARCHAR(10) NOT NULL,
        channel VARCHAR(16) NOT NULL,
        source VARCHAR(64) NOT NULL,
        medium VARCHAR(32) NOT NULL DEFAULT '',
        campaign VARCHAR(64) NOT NULL DEFAULT '',
        landing_path VARCHAR(255) NOT NULL DEFAULT '',
        referrer_host VARCHAR(255) NOT NULL DEFAULT '',
        captured_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
        PRIMARY KEY (account_id),
        KEY idx_channel_source (channel, source)
      )
    `);

    await conn.query(`
      CREATE TABLE IF NOT EXISTS web_character_actions (
        account_id VARCHAR(10) NOT NULL,
        character_name VARCHAR(10) NOT NULL,
        action VARCHAR(32) NOT NULL,
        last_used DATETIME NOT NULL,
        PRIMARY KEY (account_id, character_name, action)
      )
    `);

    const [rows] = await conn.query('SELECT id FROM web_admin WHERE username = ? LIMIT 1', [ADMIN_USER]);
    if (rows.length === 0) {
      const hash = await bcrypt.hash(ADMIN_PASS, 10);
      await conn.query(
        'INSERT INTO web_admin (username, password_hash, must_change_password) VALUES (?, ?, 1)',
        [ADMIN_USER, hash]
      );
    }
  } finally {
    conn.release();
  }
}

async function verifyTurnstile(token, remoteIp) {
  if (!TURNSTILE_SECRET_KEY) return true;
  if (!token) return false;

  const formData = new URLSearchParams();
  formData.append('secret', TURNSTILE_SECRET_KEY);
  formData.append('response', token);
  if (remoteIp) formData.append('remoteip', remoteIp);

  const resp = await fetch('https://challenges.cloudflare.com/turnstile/v0/siteverify', {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: formData.toString()
  });
  const data = await resp.json();
  return data.success === true;
}

app.use((req, res, next) => {
  res.locals.turnstileSiteKey = TURNSTILE_SITE_KEY;
  res.locals.session = req.session;
  // Versión web del cliente publicada: el menú muestra "Jugar".
  res.locals.playEnabled = !!playFiles;
  // "play": el login o el registro se abrieron desde Jugar y vuelven al juego.
  const nextPage = (req.body && req.body.next) || req.query.next;
  res.locals.next = nextPage === 'play' && playFiles ? 'play' : '';
  res.locals.appName = 'MuLinux';
  res.locals.year = new Date().getFullYear();
  res.locals.timeZone = resolvedTimeZone;
  res.locals.assetsVersion = resolvedAssetVersion;
  res.locals.encodeURIComponent = encodeURIComponent;
  next();
});

// La misma configuración alimenta las vistas públicas, el admin y el editor.
app.use(async (req, res, next) => {
  try {
    const [settings, info] = await Promise.all([readSettings(pool), siteInfo.readSiteInfo(pool)]);
    res.locals.siteSettings = settings;
    res.locals.siteInfo = info;
    if (info.title) res.locals.appName = info.title;
    // El visitante elige su idioma sin modificar el predeterminado del servidor.
    const language = resolveLanguage(req, settings.language);
    res.locals.language = language;
    res.locals.currentQuery = req.query;
    res.locals.isAdminPage = req.path.startsWith('/admin');
    res.locals.locale = locales[language];
    res.locals.t = translator(language);
    const json = res.json.bind(res);
    res.json = (body) => json(body && typeof body.error === 'string' ? { ...body, error: res.locals.t(body.error) } : body);
    next();
  } catch (err) { next(err); }
});
// Versión de MU: si la base dice que el server es de otra línea (0.97 / 0.98),
// el panel lo avisa en las páginas de administración.  Se consulta cada minuto.
let serverVersionCache = { at: 0, value: null };
app.use(async (req, res, next) => {
  if (!res.locals.isAdminPage || !req.session.admin) return next();
  try {
    if (Date.now() - serverVersionCache.at > 60000) {
      serverVersionCache = { at: Date.now(), value: await muVersion.readServerVersion(pool) };
    }
    const server = serverVersionCache.value;
    if (server && server.version !== muVersion.MU_VERSION) {
      res.locals.muVersionWarning = res.locals.t('El server es de la versión {server} y este panel de la {panel}: actualizá las imágenes para que sean de la misma línea.')
        .replace('{server}', server.name)
        .replace('{panel}', muVersion.versionName(muVersion.MU_VERSION));
    }
  } catch { /* el aviso es opcional */ }
  next();
});

registerCatalogs(app);
registerSettings(app, { pool, requireAdmin, requirePassword: requireAdminPasswordChange, editorEnabled, editorRequest });
siteInfo.registerSiteInfo(app, { pool, requireAdmin, requirePassword: requireAdminPasswordChange, csrf: settingsCsrf });

const STAFF_CACHE_MS = 15000;
let staffCache = { at: 0, byName: new Map(), names: [] };

function gameMasterFileCandidates() {
  return [
    process.env.GAMEMASTER_PATH,
    '/opt/mu/Data/Util/GameMaster.txt',
    path.join(__dirname, '../opt_mu/Data/Util/GameMaster.txt')
  ].filter(Boolean);
}

async function readGameMasterText() {
  if (editorEnabled) {
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 2500);
    try {
      const response = await fetch(
        `${EDITOR_API_URL}/api/file?path=${encodeURIComponent('Data/Util/GameMaster.txt')}`,
        { signal: controller.signal }
      );
      const data = await response.json().catch(() => ({}));
      if (!response.ok) throw new Error(data.error || 'Editor API error');
      return data.content || '';
    } catch (err) {
      console.error('GameMaster.txt editor:', err.message);
    } finally {
      clearTimeout(timer);
    }
  }

  for (const candidate of gameMasterFileCandidates()) {
    try {
      if (fs.existsSync(candidate)) return fs.readFileSync(candidate, 'utf8');
    } catch (_) {
      // Try the next location.
    }
  }
  return '';
}

async function getStaffIndex() {
  const now = Date.now();
  if (now - staffCache.at < STAFF_CACHE_MS) return staffCache;
  try {
    const index = buildStaffIndex(parseGameMaster(await readGameMasterText()));
    staffCache = { at: now, ...index };
  } catch (err) {
    console.error('GameMaster.txt:', err.message);
    staffCache = staffCache.at
      ? { ...staffCache, at: now }
      : { at: now, byName: new Map(), names: [] };
  }
  return staffCache;
}

function invalidateStaffCache() {
  staffCache.at = 0;
}

function isCharacterPlaying(connectStat, activeName, name) {
  return Number(connectStat) === 1
    && String(activeName || '').toLowerCase() === String(name || '').toLowerCase();
}

async function fetchStaffRoster(staff) {
  const names = (staff?.names || []).map((name) => String(name).toLowerCase());
  if (names.length === 0) return [];
  const [rows] = await pool.query(
    `SELECT c.Name, c.cLevel, c.ResetCount, c.GrandResetCount, c.Class,
            COALESCE(ms.ConnectStat, 0) AS ConnectStat,
            ac.GameIDC
     FROM \`Character\` c
     LEFT JOIN MEMB_STAT ms ON ms.memb___id = c.AccountID
     LEFT JOIN AccountCharacter ac ON ac.Id = c.AccountID
     WHERE LOWER(c.Name) IN (${names.map(() => '?').join(',')})
     ORDER BY c.Name ASC`,
    names
  );
  return rows.map((row) => ({
    ...row,
    ClassName: getClassName(row.Class),
    ClassIcon: getClassIcon(row.Class),
    isOnline: isCharacterPlaying(row.ConnectStat, row.GameIDC, row.Name),
    staff: lookupStaff(staff, row.Name)
  })).sort((a, b) => {
    const rank = (entry) => (entry.staff?.role === 'admin' ? 0 : 1);
    return rank(a) - rank(b) || String(a.Name).localeCompare(String(b.Name));
  });
}

app.get('/', async (req, res) => {
  const [newsRows] = await pool.query('SELECT id, title, body, body_is_html, hide_title, created_at FROM web_news WHERE published = 1 ORDER BY created_at DESC LIMIT 5');
  const news = newsRows.map((row) => ({
    ...row,
    excerpt: makeExcerpt(row.body),
    featuredImage: row.body_is_html ? extractFirstImage(row.body) : ''
  }));
  const [ranking] = await pool.query(
    `SELECT Name, cLevel, ResetCount, GrandResetCount, Class
     FROM \`Character\`
     WHERE Class IN (${ACTIVE_CLASSES.map(() => '?').join(',')})
     ORDER BY GrandResetCount DESC, ResetCount DESC, cLevel DESC, Experience DESC
     LIMIT 10`,
    ACTIVE_CLASSES
  );
  const rankingView = ranking.map((row) => ({
    ...row,
    ClassName: getClassName(row.Class),
    ClassIcon: getClassIcon(row.Class)
  }));
  const playersOnline = await fetchPlayersOnline();
  const timeOptions = resolvedTimeZone
    ? { hour12: false, timeZone: resolvedTimeZone }
    : { hour12: false };
  const serverTime = new Date().toLocaleTimeString(res.locals.locale, timeOptions);
  const eventConfig = loadEventConfig();
  const now = new Date();
  const events = (eventConfig.events || []).map((ev) => {
    const nextAt = getNextEventTime(ev.times, now);
    if (!nextAt) return null;
    const diffSeconds = Math.max(0, Math.floor((nextAt.getTime() - now.getTime()) / 1000));
    return {
      name: ev.name,
      nextAt: nextAt.toISOString(),
      nextTime: nextAt.toLocaleTimeString('es-ES', {
        hour: '2-digit',
        minute: '2-digit',
        hour12: false,
        ...(resolvedTimeZone ? { timeZone: resolvedTimeZone } : {})
      }),
      remainingSeconds: diffSeconds
    };
  }).filter(Boolean);

  res.render('home', { news, ranking: rankingView, playersOnline, serverTime, events, page: 'home', pageTitle: `${res.locals.appName} - ${res.locals.t('Inicio')}` });
});

app.get('/register', (req, res) => {
  res.render('register', { error: null, page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
});

app.post('/register', authLimiter, async (req, res) => {
  const { account, password, confirm, email, name } = req.body;
  const protection = ['password', 'app'].includes(req.body.protection) ? req.body.protection : 'none';
  const secondary = String(req.body.secondary || '');

  if (!account || !password || !confirm || !email) {
    return res.render('register', { error: 'Completa todos los campos.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
  }

  if (!/^[a-zA-Z0-9]{4,10}$/.test(account)) {
    return res.render('register', { error: 'El usuario debe tener 4-10 caracteres alfanumericos.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
  }

  if (password.length < 6 || password !== confirm) {
    return res.render('register', { error: 'La contrasena debe tener al menos 6 caracteres y coincidir.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
  }

  if (protection === 'password' && !accountSecurity.validSecondary(secondary)) {
    return res.render('register', { error: 'La contraseña secundaria lleva de 4 a 10 caracteres, sin espacios ni comillas.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
  }

  const turnstileToken = req.body['cf-turnstile-response'];
  const turnstileOk = await verifyTurnstile(turnstileToken, req.ip);
  if (!turnstileOk) {
    return res.render('register', { error: 'Captcha invalido. Intenta nuevamente.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
  }

  const conn = await pool.getConnection();
  try {
    await conn.beginTransaction();
    const [existing] = await conn.query('SELECT memb___id FROM MEMB_INFO WHERE memb___id = ? LIMIT 1', [account]);
    if (existing.length > 0) {
      await conn.rollback();
      return res.render('register', { error: 'La cuenta ya existe.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
    }

    const membName = name && name.trim().length > 0 ? name.trim().slice(0, 10) : account;
    const sno = randomDigits(18);

    const storedPassword = await accountPassword.make(password, passwordColumnWide);
    await conn.query(
      `INSERT INTO MEMB_INFO
       (memb___id, memb__pwd, memb_name, mail_addr, sno__numb, AccountLevel, AccountExpireDate, bloc_code, Bloc_Expire, created_at)
       VALUES (?, ${storedPassword.sql}, ?, ?, ?, 0, NOW(), '0', '1900-01-01 00:00:00', NOW())`,
      [account, storedPassword.value, membName, email, sno]
    );

    await conn.query(
      'INSERT INTO MEMB_STAT (memb___id, ConnectStat) VALUES (?, 0)',
      [account]
    );

    await conn.query(
      'INSERT INTO AccountCharacter (Id) VALUES (?)',
      [account]
    );

    // Fila de seguridad: la secundaria elegida, o ninguna.  Con "app" la
    // cuenta nace sin protección y se activa al confirmar el primer código.
    if (protection === 'password') await accountSecurity.setPassword(conn, account, secondary, req.ip);
    else await accountSecurity.save(conn, account, accountSecurity.MODE_NONE, '', req.ip);

    await rememberAccountSource(conn, account, sourceFromRequest(req), true);

    await conn.commit();
    if (protection === 'app') {
      req.session.user = { id: account };
      return res.redirect('/account/security/app');
    }
    return res.redirect(res.locals.next ? '/login?next=play' : '/login');
  } catch (err) {
    await conn.rollback();
    return res.render('register', { error: 'Error al crear la cuenta.', page: 'register', pageTitle: `${res.locals.appName} - ${res.locals.t('Registro')}` });
  } finally {
    conn.release();
  }
});

// Verifica la contraseña de la cuenta del juego y, si estaba guardada con el
// formato viejo, la reemplaza por el hash bcrypt.
async function checkAccountPassword(db, accountId, password) {
  const [rows] = await db.query(
    `SELECT memb___id, memb__pwd, ${accountPassword.MD5_MATCH_SQL} AS md5Match FROM MEMB_INFO WHERE memb___id = ? LIMIT 1`,
    [String(password ?? ''), accountId]
  );
  if (rows.length === 0) return null;
  const result = await accountPassword.verify(rows[0].memb__pwd, password, rows[0].md5Match);
  if (!result.ok) return null;
  if (result.legacy && passwordColumnWide) {
    try {
      const storedPassword = await accountPassword.make(password, true);
      await db.query('UPDATE MEMB_INFO SET memb__pwd = ? WHERE memb___id = ?', [storedPassword.value, rows[0].memb___id]);
    } catch {
      // Sigue entrando con la contraseña vieja; se reintenta la próxima vez.
    }
  }
  return rows[0].memb___id;
}

app.get('/login', (req, res) => {
  res.render('login', { error: null, page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Ingresar')}` });
});

app.post('/login', authLimiter, async (req, res) => {
  const { account, password } = req.body;
  if (!account || !password) {
    return res.render('login', { error: 'Completa usuario y contrasena.', page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Ingresar')}` });
  }

  const accountId = await checkAccountPassword(pool, account, password);

  if (!accountId) {
    return res.render('login', { error: 'Credenciales invalidas.', page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Ingresar')}` });
  }

  try {
    await rememberAccountSource(pool, accountId, sourceFromRequest(req), false);
  } catch {
    // A missing source must not block the login.
  }

  // Con app autenticadora falta el código antes de abrir la sesión.
  if ((await accountSecurity.getMode(pool, accountId)) === accountSecurity.MODE_APP) {
    req.session.pendingLogin = { id: accountId, next: res.locals.next, at: Date.now() };
    return res.render('login_code', { error: null, page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Ingresar')}` });
  }

  req.session.user = { id: account };
  return res.redirect(res.locals.next ? '/jugar/' : '/account');
});

app.post('/login/code', authLimiter, async (req, res) => {
  const pending = req.session.pendingLogin;
  const pageTitle = `${res.locals.appName} - ${res.locals.t('Ingresar')}`;
  if (!pending || Date.now() - Number(pending.at || 0) > 5 * 60 * 1000) {
    delete req.session.pendingLogin;
    return res.redirect('/login');
  }
  const result = await accountSecurity.check(pool, pending.id, String(req.body.code || ''));
  if (result !== 'ok') {
    const error = result === 'locked' ? 'Demasiados intentos. Probá de nuevo en unos minutos.' : 'Código incorrecto.';
    return res.render('login_code', { error, page: 'login', pageTitle });
  }
  delete req.session.pendingLogin;
  req.session.user = { id: pending.id };
  return res.redirect(pending.next ? '/jugar/' : '/account');
});

// Recuperar la contraseña con la secundaria (o el código de la app).
app.get('/recover', (req, res) => {
  res.render('recover', { error: null, page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Recuperar contraseña')}` });
});

app.post('/recover', authLimiter, async (req, res) => {
  const account = String(req.body.account || '');
  const secondary = String(req.body.secondary || '');
  const password = String(req.body.password || '');
  const confirm = String(req.body.confirm || '');
  const pageTitle = `${res.locals.appName} - ${res.locals.t('Recuperar contraseña')}`;
  const fail = (error) => res.render('recover', { error, page: 'login', pageTitle });

  if (!/^[a-zA-Z0-9]{1,10}$/.test(account) || !secondary || !password) return fail('Completa todos los campos.');
  if (password.length < 6 || password.length > 10 || password !== confirm) {
    return fail('La contrasena debe tener entre 6 y 10 caracteres y coincidir.');
  }
  if (!(await verifyTurnstile(req.body['cf-turnstile-response'], req.ip))) return fail('Captcha invalido. Intenta nuevamente.');

  const [rows] = await pool.query('SELECT memb___id FROM MEMB_INFO WHERE memb___id = ? LIMIT 1', [account]);
  // La misma respuesta si la cuenta no existe o no tiene secundaria: no se
  // puede usar para averiguar cuentas.
  const generic = 'No se pudo recuperar la contraseña: revisá la cuenta y la secundaria.';
  if (rows.length === 0) return fail(generic);
  const accountId = rows[0].memb___id;
  if ((await accountSecurity.getMode(pool, accountId)) === accountSecurity.MODE_NONE) return fail(generic);
  const result = await accountSecurity.check(pool, accountId, secondary);
  if (result === 'locked') return fail('Demasiados intentos. Probá de nuevo en unos minutos.');
  if (result !== 'ok') return fail(generic);

  const storedPassword = await accountPassword.make(password, passwordColumnWide);
  await pool.query(`UPDATE MEMB_INFO SET memb__pwd = ${storedPassword.sql} WHERE memb___id = ?`, [storedPassword.value, accountId]);
  return res.render('login', { error: null, notice: 'Contraseña cambiada. Ya podés ingresar.', page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Ingresar')}` });
});

// Jugar en el navegador.  Con sesión va directo al juego; sin sesión pregunta
// si tiene cuenta (ingresar o registrarse) y después vuelve acá.
app.get('/play', (req, res) => {
  if (!playFiles) return res.redirect('/');
  if (req.session.user) return res.redirect('/jugar/');
  return res.render('play', { page: 'play', pageTitle: `${res.locals.appName} - ${res.locals.t('Jugar')}` });
});

// Pase de un solo uso para que la página del juego entre con la cuenta de la
// sesión (lib/play-ticket.js).  La cookie es SameSite=Lax: otro sitio no puede
// pedirlo con la sesión del jugador.
app.post('/play/ticket', authLimiter, async (req, res) => {
  res.setHeader('Cache-Control', 'no-store');
  if (!playFiles || !req.session.user) return res.status(401).json({ error: 'no-session' });
  try {
    const result = await playTicket.issue(pool, req.session.user.id);
    if (!result) return res.status(401).json({ error: 'no-account' });
    return res.json(result);
  } catch {
    return res.status(500).json({ error: 'failed' });
  }
});

app.get('/logout', (req, res) => {
  req.session.destroy(() => res.redirect('/'));
});

app.get('/account', requireUser, async (req, res) => {
  const [rows] = await pool.query('SELECT memb___id, memb_name, mail_addr, AccountLevel FROM MEMB_INFO WHERE memb___id = ? LIMIT 1', [req.session.user.id]);
  const [chars] = await pool.query(
    'SELECT Name, cLevel, Class, MapNumber, LevelUpPoint, Strength, Dexterity, Vitality, Energy FROM `Character` WHERE AccountID = ? ORDER BY Name',
    [req.session.user.id]
  );
  const [warehouseRows] = await pool.query('SELECT pw FROM warehouse WHERE AccountID = ? LIMIT 1', [req.session.user.id]);
  const securityMode = await accountSecurity.getMode(pool, req.session.user.id);
  const staff = await getStaffIndex();
  const characters = chars.map((row) => ({
    ...row,
    ClassName: getClassName(row.Class),
    ClassIcon: getClassIcon(row.Class),
    MapName: getMapName(row.MapNumber),
    staff: lookupStaff(staff, row.Name)
  }));
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;
  res.render('account', {
    account: rows[0],
    securityMode,
    removalHoursLeft: hoursLeft(await accountSecurity.pendingRemoval(pool, req.session.user.id)),
    backupCodes: securityMode ? await accountSecurity.backupCount(pool, req.session.user.id) : 0,
    mailEnabled: mailer.configured(),
    verifiedEmail: await emailCodes.verifiedEmail(pool, req.session.user.id),
    pendingEmail: (await emailCodes.pending(pool, req.session.user.id, emailCodes.PURPOSE_EMAIL))?.email || '',
    warehouseLocked: Number(warehouseRows[0]?.pw) > 0,
    characters,
    notice,
    error,
    page: 'account',
    pageTitle: `${res.locals.appName} - ${res.locals.t('Cuenta')}`
  });
});

app.post('/account/password', requireUser, authLimiter, async (req, res) => {
  const current = String(req.body.current || '');
  const password = String(req.body.password || '');
  const confirm = String(req.body.confirm || '');
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);

  if (!current || !password || !confirm) return fail('Completa todos los campos.');
  if (password.length < 6 || password.length > 10 || password !== confirm) {
    return fail('La contrasena debe tener entre 6 y 10 caracteres y coincidir.');
  }
  if (password === current) return fail('La nueva contrasena debe ser distinta de la actual.');

  const turnstileToken = req.body['cf-turnstile-response'];
  const turnstileOk = await verifyTurnstile(turnstileToken, req.ip);
  if (!turnstileOk) return fail('Captcha invalido. Intenta nuevamente.');

  const accountId = req.session.user.id;
  if (!(await checkAccountPassword(pool, accountId, current))) return fail('La contrasena actual es incorrecta.');

  // Con secundaria, cambiar la contraseña también la pide.
  const secondaryResult = await accountSecurity.check(pool, accountId, String(req.body.secondary || ''));
  if (secondaryResult === 'locked') return fail('Demasiados intentos. Probá de nuevo en unos minutos.');
  if (secondaryResult !== 'ok') return fail('La contraseña secundaria o el código es incorrecto.');

  const storedPassword = await accountPassword.make(password, passwordColumnWide);
  const [result] = await pool.query(
    `UPDATE MEMB_INFO SET memb__pwd = ${storedPassword.sql} WHERE memb___id = ?`,
    [storedPassword.value, accountId]
  );
  if (!result || result.affectedRows === 0) return fail('No se pudo cambiar la contrasena.');
  return res.redirect(`/account?ok=${encodeURIComponent('Contrasena actualizada.')}`);
});

// --- Protección de la cuenta: contraseña secundaria o app autenticadora ----

// Para cambiar la protección hacen falta la contraseña de la cuenta y, si ya
// hay una secundaria, también esa.  Devuelve el mensaje de error o null.
async function authorizeSecurityChange(req) {
  const accountId = req.session.user.id;
  if (!(await checkAccountPassword(pool, accountId, String(req.body.current || '')))) return 'La contrasena actual es incorrecta.';
  const result = await accountSecurity.check(pool, accountId, String(req.body.existing || ''));
  if (result === 'locked') return 'Demasiados intentos. Probá de nuevo en unos minutos.';
  if (result !== 'ok') return 'La contraseña secundaria o el código es incorrecto.';
  return null;
}

function groupSecret(secret) {
  return String(secret).replace(/(.{4})/g, '$1 ').trim();
}

app.get('/account/security/app', requireUser, async (req, res) => {
  // El secreto se guarda en la sesión hasta que se confirma con un código.
  if (!req.session.totpSetup || req.query.new) req.session.totpSetup = { secret: accountSecurity.newSecret() };
  const secret = req.session.totpSetup.secret;
  const url = accountSecurity.otpauthUrl(req.session.user.id, secret, res.locals.appName);
  res.render('security_app', {
    error: req.query.err ? decodeURIComponent(String(req.query.err)) : null,
    qr: accountSecurity.qrSvg(url),
    secret: groupSecret(secret),
    securityMode: await accountSecurity.getMode(pool, req.session.user.id),
    page: 'account',
    pageTitle: `${res.locals.appName} - ${res.locals.t('App autenticadora')}`
  });
});

app.post('/account/security/app', requireUser, authLimiter, async (req, res) => {
  const fail = (message) => res.redirect(`/account/security/app?err=${encodeURIComponent(message)}`);
  const setup = req.session.totpSetup;
  if (!setup) return res.redirect('/account/security/app');
  const denied = await authorizeSecurityChange(req);
  if (denied) return fail(denied);
  if (!accountSecurity.verifyCode(setup.secret, String(req.body.code || ''), Math.floor(Date.now() / 1000))) {
    return fail('Código incorrecto.');
  }
  await accountSecurity.setApp(pool, req.session.user.id, setup.secret, req.ip);
  delete req.session.totpSetup;
  return showNewBackupCodes(req, res, 'App autenticadora activada.');
});

app.post('/account/security/password', requireUser, authLimiter, async (req, res) => {
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);
  const secondary = String(req.body.secondary || '');
  if (!accountSecurity.validSecondary(secondary) || secondary !== String(req.body.confirm || '')) {
    return fail('La contraseña secundaria lleva de 4 a 10 caracteres, sin espacios ni comillas.');
  }
  const denied = await authorizeSecurityChange(req);
  if (denied) return fail(denied);
  await accountSecurity.setPassword(pool, req.session.user.id, secondary, req.ip);
  return showNewBackupCodes(req, res, 'Contraseña secundaria guardada.');
});

app.post('/account/security/remove', requireUser, authLimiter, async (req, res) => {
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);
  const denied = await authorizeSecurityChange(req);
  if (denied) return fail(denied);
  await accountSecurity.clear(pool, req.session.user.id);
  return res.redirect(`/account?ok=${encodeURIComponent('Protección quitada.')}`);
});

// --- Email de la cuenta ------------------------------------------------------
//
// Se verifica con un código que se manda a esa dirección.  Con el email
// verificado, quitar la protección con un código de respaldo pide además un
// código que llega ahí.

async function sendEmailCode(res, to, code, purposeText) {
  const t = res.locals.t;
  await mailer.send({
    to,
    subject: `${res.locals.appName} - ${t('Código de verificación')}`,
    text: `${t(purposeText)}\n\n${t('Tu código')}: ${code}\n\n${t('Vence en 10 minutos. Si no lo pediste, no hagas nada: sin el código no cambia nada en tu cuenta.')}\n`
  });
}

app.post('/account/email', requireUser, authLimiter, async (req, res) => {
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);
  if (!mailer.configured()) return fail('El envío de mails no está configurado en este server.');
  const email = String(req.body.email || '').trim();
  if (!emailCodes.validEmail(email)) return fail('El email no es valido.');
  const denied = await authorizeSecurityChange(req);
  if (denied) return fail(denied);
  const code = await emailCodes.issue(pool, req.session.user.id, emailCodes.PURPOSE_EMAIL, email);
  if (!code) return fail('Esperá un minuto antes de pedir otro código.');
  try {
    await sendEmailCode(res, email, code, 'Usá este código para confirmar el email de tu cuenta.');
  } catch (err) {
    console.warn('[mail] No se pudo enviar:', err.message);
    return fail('No se pudo enviar el mail. Probá de nuevo más tarde.');
  }
  return res.redirect(`/account?ok=${encodeURIComponent('Te mandamos un código al email. Escribilo para confirmarlo.')}`);
});

app.post('/account/email/verify', requireUser, authLimiter, async (req, res) => {
  const done = await emailCodes.redeem(pool, req.session.user.id, emailCodes.PURPOSE_EMAIL, String(req.body.code || ''));
  if (!done) return res.redirect(`/account?err=${encodeURIComponent('Código incorrecto o vencido.')}`);
  await emailCodes.setVerified(pool, req.session.user.id, done.email);
  return res.redirect(`/account?ok=${encodeURIComponent('Email confirmado.')}`);
});

app.post('/account/security/removal/cancel', requireUser, async (req, res) => {
  await accountSecurity.cancelRemoval(pool, req.session.user.id);
  return res.redirect(`/account?ok=${encodeURIComponent('Pedido cancelado: la protección sigue activa.')}`);
});

// Los pedidos vencidos se cumplen solos, aunque nadie entre a la web.
setInterval(() => {
  accountSecurity.applyDueRemovals(pool).catch((err) => console.warn('[security] No se pudieron cumplir los pedidos vencidos:', err.message));
}, 60 * 1000).unref();

// --- Perdí el teléfono (o me olvidé la secundaria) --------------------------
//
// Quita la protección de la cuenta con la contraseña y un código de respaldo.
// Si la cuenta tiene el email verificado y hay mail, además con un código que
// se manda ahí.  El código de respaldo se gasta recién al final.

function recoverProtectionPage(res, values) {
  return res.render('recover_protection', {
    error: null, step: 'start', sentTo: '', hoursLeft: null, waitHours: accountSecurity.removalHours(), page: 'login',
    pageTitle: `${res.locals.appName} - ${res.locals.t('Perdí el teléfono')}`,
    ...values
  });
}

app.get('/recover/protection', (req, res) => {
  delete req.session.pendingUnlock;
  return recoverProtectionPage(res, {});
});

function hoursLeft(seconds) {
  return seconds === null ? null : Math.max(1, Math.ceil(seconds / 3600));
}

async function finishUnlock(req, res, accountId, backup, viaEmail) {
  // Otro pedido pudo gastar el código de respaldo mientras tanto.
  if ((await accountSecurity.useBackup(pool, accountId, backup)) !== 'ok') {
    return recoverProtectionPage(res, { error: 'No se pudo quitar la protección: revisá los datos.' });
  }
  delete req.session.pendingUnlock;
  // Sin el código del mail no se quita en el momento: queda pedido y vence.
  if (!viaEmail && accountSecurity.removalHours() > 0) {
    await accountSecurity.requestRemoval(pool, accountId);
    return recoverProtectionPage(res, { step: 'wait', hoursLeft: hoursLeft(await accountSecurity.pendingRemoval(pool, accountId)) });
  }
  await accountSecurity.clear(pool, accountId);
  return res.render('login', { error: null, notice: 'Protección quitada. Ingresá y activá una nueva.', page: 'login', pageTitle: `${res.locals.appName} - ${res.locals.t('Ingresar')}` });
}

app.post('/recover/protection', authLimiter, async (req, res) => {
  const account = String(req.body.account || '');
  const backup = String(req.body.backup || '');
  const fail = (error) => recoverProtectionPage(res, { error });
  if (!/^[a-zA-Z0-9]{1,10}$/.test(account) || !req.body.password || !backup) return fail('Completa todos los campos.');
  if (!(await verifyTurnstile(req.body['cf-turnstile-response'], req.ip))) return fail('Captcha invalido. Intenta nuevamente.');

  // La misma respuesta para cualquier dato equivocado.
  const generic = 'No se pudo quitar la protección: revisá los datos.';
  const accountId = await checkAccountPassword(pool, account, String(req.body.password));
  if (!accountId) return fail(generic);
  if ((await accountSecurity.getMode(pool, accountId)) === accountSecurity.MODE_NONE) return fail(generic);
  const result = await accountSecurity.hasBackup(pool, accountId, backup);
  if (result === 'locked') return fail('Demasiados intentos. Probá de nuevo en unos minutos.');
  if (result !== 'ok') return fail(generic);

  const email = mailer.configured() ? await emailCodes.verifiedEmail(pool, accountId) : '';
  if (!email) {
    // Con un pedido en curso no hace falta gastar otro código de respaldo.
    const waiting = await accountSecurity.pendingRemoval(pool, accountId);
    if (waiting !== null) return recoverProtectionPage(res, { step: 'wait', hoursLeft: hoursLeft(waiting) });
    return finishUnlock(req, res, accountId, backup, false);
  }

  const code = await emailCodes.issue(pool, accountId, emailCodes.PURPOSE_UNLOCK, email);
  if (code) {
    try {
      await sendEmailCode(res, email, code, 'Alguien pidió quitar la protección de tu cuenta con un código de respaldo. Usá este código para confirmarlo.');
    } catch (err) {
      console.warn('[mail] No se pudo enviar:', err.message);
      return fail('No se pudo enviar el mail. Probá de nuevo más tarde.');
    }
  }
  req.session.pendingUnlock = { id: accountId, backup, at: Date.now() };
  return recoverProtectionPage(res, { step: 'code', sentTo: emailCodes.maskEmail(email) });
});

app.post('/recover/protection/code', authLimiter, async (req, res) => {
  const pending = req.session.pendingUnlock;
  if (!pending || Date.now() - Number(pending.at || 0) > emailCodes.TTL_MS) {
    delete req.session.pendingUnlock;
    return res.redirect('/recover/protection');
  }
  const done = await emailCodes.redeem(pool, pending.id, emailCodes.PURPOSE_UNLOCK, String(req.body.code || ''));
  if (!done) {
    const email = await emailCodes.verifiedEmail(pool, pending.id);
    return recoverProtectionPage(res, { step: 'code', sentTo: emailCodes.maskEmail(email), error: 'Código incorrecto o vencido.' });
  }
  return finishUnlock(req, res, pending.id, pending.backup, true);
});

// Los códigos de respaldo se muestran una sola vez: quedan en la sesión hasta
// que se abre la página que los enseña.
async function showNewBackupCodes(req, res, notice) {
  req.session.backupCodes = { codes: await accountSecurity.newBackupCodes(pool, req.session.user.id), notice };
  return res.redirect('/account/security/codes');
}

app.get('/account/security/codes', requireUser, (req, res) => {
  const shown = req.session.backupCodes;
  if (!shown) return res.redirect('/account');
  delete req.session.backupCodes;
  res.setHeader('Cache-Control', 'no-store');
  return res.render('security_codes', {
    codes: shown.codes,
    notice: shown.notice || null,
    page: 'account',
    pageTitle: `${res.locals.appName} - ${res.locals.t('Códigos de respaldo')}`
  });
});

app.post('/account/security/codes', requireUser, authLimiter, async (req, res) => {
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);
  if ((await accountSecurity.getMode(pool, req.session.user.id)) === accountSecurity.MODE_NONE) return fail('La cuenta no tiene protección.');
  const denied = await authorizeSecurityChange(req);
  if (denied) return fail(denied);
  return showNewBackupCodes(req, res, 'Códigos de respaldo nuevos. Los anteriores ya no sirven.');
});

// Quita la clave del baúl (la de 4 dígitos que se pone dentro del juego), para
// quien se la olvidó.  Pide lo mismo que cambiar la protección.
app.post('/account/warehouse/unlock', requireUser, authLimiter, async (req, res) => {
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);
  const accountId = req.session.user.id;
  if (!(await ensureAccountOffline(accountId))) return fail('La cuenta esta en linea. Desconectate para continuar.');
  const denied = await authorizeSecurityChange(req);
  if (denied) return fail(denied);
  await pool.query('UPDATE warehouse SET pw = 0 WHERE AccountID = ?', [accountId]);
  return res.redirect(`/account?ok=${encodeURIComponent('Baúl desbloqueado.')}`);
});

// La base de cada clase, del archivo del server.  Se relee cada minuto.
let classBaseCache = { at: 0, table: null };
async function classBaseTable() {
  if (Date.now() - classBaseCache.at < 60 * 1000) return classBaseCache.table;
  let table = null;
  try {
    const parsed = characterStats.parseClassInfo(await readEditorFile('Data/Character/DefaultClassInfo.txt'));
    if (Object.keys(parsed).length > 0) table = parsed;
  } catch {
    // Sin el editor se usa la base del 0.97.
  }
  classBaseCache = { at: Date.now(), table };
  return table;
}

async function ensureAccountOffline(accountId) {
  const [rows] = await pool.query(
    'SELECT ConnectStat FROM MEMB_STAT WHERE memb___id = ? LIMIT 1',
    [accountId]
  );
  return rows[0]?.ConnectStat !== 1;
}

const ACTION_COOLDOWN_MINUTES = 30;

async function checkCooldown(accountId, charName, action, cooldownMinutes = ACTION_COOLDOWN_MINUTES) {
  const [rows] = await pool.query(
    'SELECT last_used FROM web_character_actions WHERE account_id = ? AND character_name = ? AND action = ? LIMIT 1',
    [accountId, charName, action]
  );
  if (rows.length === 0) {
    return { ok: true };
  }
  const lastUsed = new Date(rows[0].last_used);
  const diffSeconds = Math.floor((Date.now() - lastUsed.getTime()) / 1000);
  const cooldownSeconds = cooldownMinutes * 60;
  if (diffSeconds < 0) {
    return { ok: false, remainingSeconds: cooldownSeconds };
  }
  if (diffSeconds >= cooldownSeconds) {
    return { ok: true };
  }
  return { ok: false, remainingSeconds: cooldownSeconds - diffSeconds };
}

async function touchCooldown(accountId, charName, action) {
  await pool.query(
    'INSERT INTO web_character_actions (account_id, character_name, action, last_used) VALUES (?, ?, ?, NOW()) ON DUPLICATE KEY UPDATE last_used = NOW()',
    [accountId, charName, action]
  );
}

function formatCooldown(seconds) {
  const mins = Math.ceil(seconds / 60);
  return `Espera ${mins} minuto(s) para volver a usar esta accion.`;
}

app.post('/account/character/:name/clear-inventory', requireUser, async (req, res) => {
  const accountId = req.session.user.id;
  const charName = String(req.params.name || '');
  const offline = await ensureAccountOffline(accountId);
  if (!offline) return res.redirect('/account?err=La cuenta esta en linea. Desconectate para continuar.');

  const [rows] = await pool.query(
    'SELECT Name FROM `Character` WHERE AccountID = ? AND Name = ? LIMIT 1',
    [accountId, charName]
  );
  if (rows.length === 0) return res.redirect('/account?err=Personaje no encontrado.');

  const cd = await checkCooldown(accountId, charName, 'clear_inventory');
  if (!cd.ok) return res.redirect(`/account?err=${encodeURIComponent(formatCooldown(cd.remainingSeconds))}`);

  const emptyInv = Buffer.alloc(INVENTORY_BYTES, 0xFF);
  const [result] = await pool.query(
    'UPDATE `Character` SET Inventory = ? WHERE AccountID = ? AND Name = ?',
    [emptyInv, accountId, charName]
  );
  if (!result || result.affectedRows === 0) {
    return res.redirect('/account?err=No se pudo borrar el inventario. Intenta de nuevo.');
  }
  await touchCooldown(accountId, charName, 'clear_inventory');
  return res.redirect(`/account?ok=Inventario de ${encodeURIComponent(charName)} borrado. Cooldown: ${ACTION_COOLDOWN_MINUTES} min.`);
});

app.post('/account/character/:name/move-home', requireUser, async (req, res) => {
  const accountId = req.session.user.id;
  const charName = String(req.params.name || '');
  const offline = await ensureAccountOffline(accountId);
  if (!offline) return res.redirect('/account?err=La cuenta esta en linea. Desconectate para continuar.');

  const [rows] = await pool.query(
    'SELECT Name, Class FROM `Character` WHERE AccountID = ? AND Name = ? LIMIT 1',
    [accountId, charName]
  );
  if (rows.length === 0) return res.redirect('/account?err=Personaje no encontrado.');

  const cd = await checkCooldown(accountId, charName, 'move_home');
  if (!cd.ok) return res.redirect(`/account?err=${encodeURIComponent(formatCooldown(cd.remainingSeconds))}`);

  const classId = Number(rows[0].Class);
  const isElf = classId === 32 || classId === 33 || classId === 34;
  const target = isElf
    ? { map: 3, x: 174, y: 112 }
    : { map: 0, x: 137, y: 124 };

  const [result] = await pool.query(
    'UPDATE `Character` SET MapNumber = ?, MapPosX = ?, MapPosY = ? WHERE AccountID = ? AND Name = ?',
    [target.map, target.x, target.y, accountId, charName]
  );
  if (!result || result.affectedRows === 0) {
    return res.redirect('/account?err=No se pudo mover el personaje. Intenta de nuevo.');
  }
  await touchCooldown(accountId, charName, 'move_home');
  return res.redirect(`/account?ok=Personaje ${encodeURIComponent(charName)} movido a zona segura. Cooldown: ${ACTION_COOLDOWN_MINUTES} min.`);
});

app.post('/account/character/:name/reset-stats', requireUser, async (req, res) => {
  const accountId = req.session.user.id;
  const charName = String(req.params.name || '');
  const fail = (message) => res.redirect(`/account?err=${encodeURIComponent(message)}`);
  if (!(await ensureAccountOffline(accountId))) return fail('La cuenta esta en linea. Desconectate para continuar.');

  const [rows] = await pool.query(
    'SELECT Name, Class, LevelUpPoint, Strength, Dexterity, Vitality, Energy FROM `Character` WHERE AccountID = ? AND Name = ? LIMIT 1',
    [accountId, charName]
  );
  if (rows.length === 0) return fail('Personaje no encontrado.');

  const result = characterStats.redistribute(rows[0], await classBaseTable());
  if (!result) return fail('No se pudo redistribuir: clase desconocida.');
  if (result.returned === 0) return fail('Ese personaje no tiene puntos repartidos.');

  const cd = await checkCooldown(accountId, charName, 'reset_stats');
  if (!cd.ok) return fail(formatCooldown(cd.remainingSeconds));

  // El WHERE repite los valores leídos: si el personaje cambió entre la
  // lectura y la escritura no se pisa nada.
  const [update] = await pool.query(
    `UPDATE \`Character\` SET Strength = ?, Dexterity = ?, Vitality = ?, Energy = ?, LevelUpPoint = ?
     WHERE AccountID = ? AND Name = ? AND Strength = ? AND Dexterity = ? AND Vitality = ? AND Energy = ? AND LevelUpPoint = ?`,
    [result.strength, result.dexterity, result.vitality, result.energy, result.points,
      accountId, charName, rows[0].Strength, rows[0].Dexterity, rows[0].Vitality, rows[0].Energy, rows[0].LevelUpPoint]
  );
  if (!update || update.affectedRows === 0) return fail('No se pudieron redistribuir los puntos. Intenta de nuevo.');
  await touchCooldown(accountId, charName, 'reset_stats');
  return res.redirect(`/account?ok=${encodeURIComponent(`Puntos de ${charName} redistribuidos: ${result.returned} puntos libres para repartir.`)}`);
});

app.get('/rankings', async (req, res) => {
  const type = String(req.query.type || 'level').toLowerCase();
  let classFilter = String(req.query.class || '');
  const validTypes = new Set(['level', 'resets', 'gr', 'class', 'duels', 'guilds']);
  const selectedType = validTypes.has(type) ? type : 'level';

  const classOptions = [
    { value: '', label: 'Todas' },
    ...ACTIVE_CLASSES.map((id) => ({
      value: String(id),
      label: CLASS_NAMES[id] || `Clase ${id}`
    }))
  ];

  const staff = await getStaffIndex();
  const staffRoster = await fetchStaffRoster(staff);

  if (selectedType === 'guilds') {
    const [rows] = await pool.query(
      `SELECT G.G_Name AS GuildName,
              G.G_Score AS GuildScore,
              G.G_Master AS GuildMaster,
              COUNT(M.Name) AS Members,
              COALESCE(ms.ConnectStat, 0) AS ConnectStat,
              ac.GameIDC,
              ms.IP,
              wp.ip AS SiteIP
       FROM Guild G
       LEFT JOIN GuildMember M ON M.G_Name = G.G_Name
       LEFT JOIN \`Character\` c ON c.Name = G.G_Master
       LEFT JOIN MEMB_STAT ms ON ms.memb___id = c.AccountID
       LEFT JOIN web_public_ip wp ON wp.account_id = c.AccountID
       LEFT JOIN AccountCharacter ac ON ac.Id = c.AccountID
       GROUP BY G.G_Name, G.G_Score, G.G_Master, ms.ConnectStat, ms.IP, wp.ip, ac.GameIDC
       ORDER BY G.G_Score DESC, Members DESC, G.G_Name ASC
       LIMIT 100`
    );
    const viewRows = rows.map((row) => {
      const country = countryFor(row.IP, row.SiteIP);
      return {
        ...row,
        isOnline: isCharacterPlaying(row.ConnectStat, row.GameIDC, row.GuildMaster),
        countryCode: country.countryCode,
        countryName: country.countryName,
        countryFlag: country.flagUrl,
        isCountryUnknown: country.isUnknown,
        staff: lookupStaff(staff, row.GuildMaster)
      };
    });
    return res.render('rankings', {
      type: selectedType,
      classFilter,
      classOptions,
      rows: viewRows,
      staffRoster,
      geoEnabled,
      page: 'rankings',
      pageTitle: `${res.locals.appName} - ${res.locals.t('Rankings')}`
    });
  }

  if (selectedType === 'duels') {
    // La tabla la crea el DataServer: si todavía no corrió, no hay ranking.
    // Su colación puede no ser la de Character: los nombres se comparan en binario.
    let rows = [];
    try {
      [rows] = await pool.query(
        `SELECT r.Name, r.Score, r.Wins, r.Losses, c.Class,
                COALESCE(ms.ConnectStat, 0) AS ConnectStat,
                ac.GameIDC,
                ms.IP,
                wp.ip AS SiteIP
         FROM RankingDuel r
         JOIN \`Character\` c ON BINARY c.Name = BINARY r.Name
         LEFT JOIN MEMB_STAT ms ON ms.memb___id = c.AccountID
         LEFT JOIN web_public_ip wp ON wp.account_id = c.AccountID
         LEFT JOIN AccountCharacter ac ON ac.Id = c.AccountID
         ORDER BY r.Score DESC, r.Wins DESC, r.Losses ASC, r.Name ASC
         LIMIT ${Math.min(200, 100 + staff.names.length)}`
      );
    } catch (err) {
      if (err.code !== 'ER_NO_SUCH_TABLE') console.warn('[rankings] No se pudo leer el ranking de duelos:', err.message);
    }
    const viewRows = rows.map((row) => {
      const country = countryFor(row.IP, row.SiteIP);
      return {
        ...row,
        ClassName: getClassName(row.Class),
        ClassIcon: getClassIcon(row.Class),
        isOnline: isCharacterPlaying(row.ConnectStat, row.GameIDC, row.Name),
        countryCode: country.countryCode,
        countryName: country.countryName,
        countryFlag: country.flagUrl,
        isCountryUnknown: country.isUnknown,
        staff: lookupStaff(staff, row.Name)
      };
    }).filter((row) => !row.staff).slice(0, 100);
    return res.render('rankings', {
      type: selectedType,
      classFilter,
      classOptions,
      rows: viewRows,
      staffRoster,
      geoEnabled,
      page: 'rankings',
      pageTitle: `${res.locals.appName} - ${res.locals.t('Rankings')}`
    });
  }

  let orderBy = rankingsResetsFirst
    ? 'c.GrandResetCount DESC, c.ResetCount DESC, c.cLevel DESC, c.Experience DESC'
    : 'c.cLevel DESC, c.ResetCount DESC, c.GrandResetCount DESC, c.Experience DESC';
  if (selectedType === 'resets') {
    orderBy = 'c.ResetCount DESC, c.GrandResetCount DESC, c.cLevel DESC, c.Experience DESC';
  } else if (selectedType === 'gr') {
    orderBy = 'c.GrandResetCount DESC, c.ResetCount DESC, c.cLevel DESC, c.Experience DESC';
  }

  const params = [];
  let where = `WHERE c.Class IN (${ACTIVE_CLASSES.map(() => '?').join(',')})`;
  params.push(...ACTIVE_CLASSES);
  if (selectedType === 'class' && classFilter !== '') {
    const classId = Number(classFilter);
    if (!Number.isNaN(classId) && ACTIVE_CLASSES.includes(classId)) {
      where += ' AND c.Class = ?';
      params.push(classId);
    } else {
      classFilter = '';
    }
  }

  const fetchLimit = Math.min(200, 100 + staff.names.length);
  const [rows] = await pool.query(
    `SELECT c.Name, c.cLevel, c.ResetCount, c.GrandResetCount, c.Class,
            COALESCE(ms.ConnectStat, 0) AS ConnectStat,
            ac.GameIDC,
            ms.IP,
            wp.ip AS SiteIP
     FROM \`Character\` c
     LEFT JOIN MEMB_STAT ms ON ms.memb___id = c.AccountID
     LEFT JOIN web_public_ip wp ON wp.account_id = c.AccountID
     LEFT JOIN AccountCharacter ac ON ac.Id = c.AccountID
     ${where}
     ORDER BY ${orderBy}
     LIMIT ${fetchLimit}`,
    params
  );
  const viewRows = rows.map((row) => {
    const country = countryFor(row.IP, row.SiteIP);
    return {
      ...row,
      ClassName: getClassName(row.Class),
      ClassIcon: getClassIcon(row.Class),
      isOnline: isCharacterPlaying(row.ConnectStat, row.GameIDC, row.Name),
      countryCode: country.countryCode,
      countryName: country.countryName,
      countryFlag: country.flagUrl,
      isCountryUnknown: country.isUnknown,
      staff: lookupStaff(staff, row.Name)
    };
  }).filter((row) => !row.staff).slice(0, 100);
  res.render('rankings', {
    type: selectedType,
    classFilter,
    classOptions,
    rows: viewRows,
    staffRoster,
    geoEnabled,
    page: 'rankings',
    pageTitle: `${res.locals.appName} - ${res.locals.t('Rankings')}`
  });
});

app.get('/download', (req, res) => {
  const downloads = loadDownloadsConfig();
  res.render('download', { page: 'download', pageTitle: `${res.locals.appName} - ${res.locals.t('Descargas')}`, downloads });
});

app.get('/news', async (req, res) => {
  const [newsRows] = await pool.query('SELECT id, title, body, body_is_html, hide_title, created_at FROM web_news WHERE published = 1 ORDER BY created_at DESC LIMIT 50');
  const news = newsRows.map((row) => ({
    ...row,
    excerpt: makeExcerpt(row.body)
  }));
  res.render('news', { news, page: 'news', pageTitle: `${res.locals.appName} - ${res.locals.t('Noticias')}` });
});

app.get('/news/:id', async (req, res) => {
  const [rows] = await pool.query('SELECT id, title, body, body_is_html, hide_title, created_at FROM web_news WHERE published = 1 AND id = ? LIMIT 1', [req.params.id]);
  if (rows.length === 0) return res.redirect('/news');
  res.render('news_detail', { item: rows[0], page: 'news', pageTitle: `${res.locals.appName} - ${rows[0].title}` });
});

app.get('/admin/login', (req, res) => {
  res.render('admin_login', { error: null });
});

app.get('/admin', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.redirect('/admin/news');
});

app.post('/admin/login', authLimiter, async (req, res, next) => {
  const { username, password } = req.body;
  const turnstileToken = req.body['cf-turnstile-response'];
  const turnstileOk = await verifyTurnstile(turnstileToken, req.ip);
  if (!turnstileOk) return res.render('admin_login', { error: 'Captcha invalido. Intenta nuevamente.' });

  const [rows] = await pool.query('SELECT id, username, password_hash, must_change_password FROM web_admin WHERE username = ? LIMIT 1', [username]);
  if (rows.length === 0) return res.render('admin_login', { error: 'Credenciales invalidas.' });

  const ok = await bcrypt.compare(password || '', rows[0].password_hash);
  if (!ok) return res.render('admin_login', { error: 'Credenciales invalidas.' });

  req.session.admin = {
    id: rows[0].id,
    username: rows[0].username,
    mustChange: rows[0].must_change_password === 1
  };

  // Persistir antes de redirigir: la siguiente petición debe ver el login en MySQL.
  req.session.save((err) => {
    if (err) return next(err);
    res.redirect(req.session.admin.mustChange ? '/admin/password' : (res.locals.siteSettings.setup_complete ? '/admin/news' : '/admin/setup'));
  });
});

app.get('/admin/logout', (req, res) => {
  req.session.admin = null;
  res.redirect('/admin/login');
});

app.get('/admin/password', requireAdmin, (req, res) => {
  res.render('admin_password', { error: null });
});

app.post('/admin/password', requireAdmin, async (req, res, next) => {
  const { password, confirm } = req.body;
  if (!password || password.length < 8 || password !== confirm) {
    return res.render('admin_password', { error: 'Minimo 8 caracteres y deben coincidir.' });
  }

  const hash = await bcrypt.hash(password, 10);
  await pool.query('UPDATE web_admin SET password_hash = ?, must_change_password = 0 WHERE id = ?', [hash, req.session.admin.id]);
  req.session.admin.mustChange = false;
  req.session.save((err) => {
    if (err) return next(err);
    res.redirect(res.locals.siteSettings.setup_complete ? '/admin/news' : '/admin/setup');
  });
});

app.get('/admin/downloads', requireAdmin, requireAdminPasswordChange, (req, res) => {
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;
  const config = loadDownloadsConfig();
  const files = listDownloadFiles();
  res.render('admin_downloads', { config, files, notice, error });
});

app.post('/admin/downloads', requireAdmin, requireAdminPasswordChange, (req, res) => {
  const rawClient = String(req.body.client_url || '').trim();
  const rawPatch = String(req.body.patch_url || '').trim();
  const clientSubtitle = sanitizeDownloadText(req.body.client_subtitle);
  const patchSubtitle = sanitizeDownloadText(req.body.patch_subtitle);
  const clientUrl = sanitizeDownloadUrl(rawClient);
  const patchUrl = sanitizeDownloadUrl(rawPatch);

  if (rawClient && !clientUrl) {
    return res.redirect(`/admin/downloads?err=${encodeURIComponent('URL de cliente invalida. Usa http(s):// o una ruta /downloads/...')}`);
  }
  if (rawPatch && !patchUrl) {
    return res.redirect(`/admin/downloads?err=${encodeURIComponent('URL de parches invalida. Usa http(s):// o una ruta /downloads/...')}`);
  }
  saveDownloadsConfig({ clientUrl, clientSubtitle, patchUrl, patchSubtitle });
  return res.redirect(`/admin/downloads?ok=${encodeURIComponent('Links de descargas actualizados.')}`);
});

const ACCOUNT_SORTS = {
  user: 'I.memb___id',
  name: 'I.memb_name',
  email: 'I.mail_addr',
  level: 'I.AccountLevel',
  status: 'I.bloc_code',
  online: 'S.ConnectStat',
  ip: 'S.IP',
  source: `CASE
    WHEN src.channel = 'direct' THEN 'direct'
    WHEN src.channel = 'organic' THEN CONCAT(src.source, ' · organic')
    WHEN src.channel = 'campaign' AND src.campaign <> '' THEN CONCAT(src.source, ' · ', src.campaign)
    ELSE src.source
  END`,
  created: 'I.created_at',
  login: 'S.ConnectTM'
};

function accountOrderSql(sort, dir) {
  const column = ACCOUNT_SORTS[sort];
  const direction = dir === 'desc' ? 'DESC' : 'ASC';
  const nullsLast = sort === 'created' || sort === 'login' ? `${column} IS NULL ASC, ` : '';
  return `${nullsLast}${column} ${direction}, I.memb___id ASC`;
}

// AccountMachine la crea el JoinServer (0.97.59) al arrancar: con un server
// anterior, o antes de su primer arranque, la tabla no está y la lista de
// cuentas sale sin máquinas.  El "no está" se vuelve a consultar cada minuto.
let accountMachineState = { ready: false, checked: 0 };
async function accountMachineReady() {
  if (accountMachineState.ready) return true;
  const now = Date.now();
  if (now - accountMachineState.checked < 60000) return false;
  accountMachineState.checked = now;
  try {
    const [rows] = await pool.query(
      "SELECT 1 FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'AccountMachine'"
    );
    accountMachineState.ready = rows.length > 0;
  } catch {
    accountMachineState.ready = false;
  }
  return accountMachineState.ready;
}

app.get('/admin/accounts', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const q = String(req.query.q || '').trim();
  const machinesReady = await accountMachineReady();
  const src = acquisitionEnabled && SOURCE_CHANNELS.includes(req.query.src) ? req.query.src : '';
  const sort = Object.hasOwn(ACCOUNT_SORTS, req.query.sort) ? req.query.sort : 'user';
  const dir = String(req.query.dir || '').toLowerCase() === 'desc' ? 'desc' : 'asc';
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;
  const params = [];
  const clauses = [];
  if (q) {
    const like = `%${q}%`;
    // Con la tabla de máquinas también se busca por HWID: trae todas las
    // cuentas que alguna vez entraron desde ese equipo.
    const byMachine = machinesReady
      ? ' OR I.memb___id IN (SELECT memb___id FROM AccountMachine WHERE HardwareID LIKE ?)'
      : '';
    clauses.push(`(I.memb___id LIKE ? OR I.memb_name LIKE ? OR I.mail_addr LIKE ? OR S.IP LIKE ? OR wp.ip LIKE ?${byMachine})`);
    params.push(like, like, like, like, like);
    if (machinesReady) params.push(like);
  }
  if (src) {
    clauses.push('src.channel = ?');
    params.push(src);
  }
  const where = clauses.length ? `WHERE ${clauses.join(' AND ')}` : '';
  const [rows] = await pool.query(
    `SELECT I.memb___id, I.memb_name, I.mail_addr, I.AccountLevel, I.bloc_code, I.AccountExpireDate, I.created_at,
            S.ConnectStat, S.ConnectTM, S.IP, wp.ip AS SiteIP,
            src.channel, src.source, src.medium, src.campaign, src.landing_path, src.referrer_host, src.captured_at
     FROM MEMB_INFO I
     LEFT JOIN MEMB_STAT S ON S.memb___id = I.memb___id
     LEFT JOIN web_public_ip wp ON wp.account_id = I.memb___id
     LEFT JOIN web_account_source src ON src.account_id = I.memb___id
     ${where}
     ORDER BY ${accountOrderSql(sort, dir)}
     LIMIT 100`,
    params
  );
  const accounts = rows.map((row) => {
    const country = (row.IP || row.SiteIP) ? countryFor(row.IP, row.SiteIP) : null;
    const source = presentSource(row, res.locals.locale);
    return {
      ...row,
      characters: [],
      machines: [],
      displayIp: visibleGameIp(row.IP, row.SiteIP),
      countryName: country ? country.countryName : '',
      countryFlag: country ? country.flagUrl : '',
      sourceLabel: source.label,
      sourceTitle: source.title,
      createdLabel: formatSourceWhen(row.created_at, res.locals.locale),
      loginLabel: formatSourceWhen(row.ConnectTM, res.locals.locale)
    };
  });
  if (accounts.length > 0) {
    const [chars] = await pool.query(
      'SELECT AccountID, Name, cLevel, ResetCount, Class FROM `Character` WHERE AccountID IN (?) ORDER BY Name',
      [accounts.map((account) => account.memb___id)]
    );
    const byAccount = new Map();
    for (const char of chars) {
      const list = byAccount.get(char.AccountID) || [];
      list.push({ ...char, ClassName: getClassName(char.Class) });
      byAccount.set(char.AccountID, list);
    }
    for (const account of accounts) {
      account.characters = byAccount.get(account.memb___id) || [];
    }
    if (machinesReady) {
      // Máquinas de cada cuenta, la más reciente primero, con cuántas otras
      // cuentas entraron desde la misma.
      const [machines] = await pool.query(
        `SELECT M.memb___id, M.HardwareID, M.LastSeen, M.Logins,
                (SELECT COUNT(*) FROM AccountMachine O WHERE O.HardwareID = M.HardwareID) - 1 AS shared
         FROM AccountMachine M
         WHERE M.memb___id IN (?)
         ORDER BY M.LastSeen DESC`,
        [accounts.map((account) => account.memb___id)]
      );
      const machinesByAccount = new Map();
      for (const machine of machines) {
        const list = machinesByAccount.get(machine.memb___id) || [];
        list.push({
          id: machine.HardwareID,
          short: String(machine.HardwareID).slice(0, 8),
          shared: Number(machine.shared) || 0,
          logins: Number(machine.Logins) || 0,
          lastLabel: formatSourceWhen(machine.LastSeen, res.locals.locale)
        });
        machinesByAccount.set(machine.memb___id, list);
      }
      for (const account of accounts) {
        account.machines = machinesByAccount.get(account.memb___id) || [];
      }
    }
  }
  res.render('admin_accounts', {
    accounts,
    q,
    src,
    sort,
    dir,
    notice,
    error,
    sourceChannels: SOURCE_CHANNELS,
    acquisitionEnabled,
    geoEnabled
  });
});

// MU-Guard (paso 5b): avisos y bans que escribe mu-guard.  Levantar un ban
// de cuenta también le saca el bloqueo a la cuenta (lo puso mu-guard).
app.get('/admin/mu-guard', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const filters = muGuard.searchFilters(req.query.q);
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;
  const when = (value) => formatSourceWhen(value, res.locals.locale);
  try {
    const [bans] = await pool.query(
      `SELECT id, created_at, kind, value, reason, expires_at, lifted FROM MuGuardBan ${filters.bans.sql}
       ORDER BY lifted ASC, created_at DESC LIMIT ${muGuard.LIMIT}`,
      filters.bans.params
    );
    const [warnings] = await pool.query(
      `SELECT id, created_at, code, detail, account, character_name, machine, ip, build, number, voided
       FROM MuGuardWarning ${filters.warnings.sql} ORDER BY created_at DESC, id DESC LIMIT ${muGuard.LIMIT}`,
      filters.warnings.params
    );
    const now = new Date();
    res.render('admin_mu_guard', {
      q: filters.q,
      notice,
      error,
      missing: false,
      bans: bans.map((row) => ({
        ...row,
        status: muGuard.banStatus(row, now),
        createdLabel: when(row.created_at),
        expiresLabel: row.expires_at ? when(row.expires_at) : ''
      })),
      warnings: warnings.map((row) => ({ ...row, createdLabel: when(row.created_at) }))
    });
  } catch (err) {
    if (!muGuard.isMissingTable(err)) throw err;
    res.render('admin_mu_guard', { q: filters.q, notice, error, missing: true, bans: [], warnings: [] });
  }
});

app.post('/admin/mu-guard/bans/:id/lift', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const id = Number.parseInt(req.params.id, 10);
  const back = `/admin/mu-guard${req.body.q ? `?q=${encodeURIComponent(String(req.body.q))}&` : '?'}`;
  if (!Number.isInteger(id) || id <= 0) return res.redirect(`${back}err=${encodeURIComponent('Ban inválido.')}`);
  const [rows] = await pool.query('SELECT kind, value, lifted FROM MuGuardBan WHERE id = ? LIMIT 1', [id]);
  if (rows.length === 0) return res.redirect(`${back}err=${encodeURIComponent('Ban no encontrado.')}`);
  await pool.query('UPDATE MuGuardBan SET lifted = 1 WHERE id = ?', [id]);
  if (rows[0].kind === 'account') {
    await pool.query("UPDATE MEMB_INFO SET bloc_code = '0', Bloc_Expire = '1900-01-01 00:00:00' WHERE memb___id = ? AND bloc_code = '1'", [rows[0].value]);
  }
  return res.redirect(`${back}ok=${encodeURIComponent('Ban levantado. MU-Guard lo deja de aplicar en menos de 30 segundos.')}`);
});

app.post('/admin/mu-guard/warnings/:id/void', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const id = Number.parseInt(req.params.id, 10);
  const back = `/admin/mu-guard${req.body.q ? `?q=${encodeURIComponent(String(req.body.q))}&` : '?'}`;
  if (!Number.isInteger(id) || id <= 0) return res.redirect(`${back}err=${encodeURIComponent('Aviso inválido.')}`);
  const voided = req.body.voided === '0' ? 0 : 1;
  await pool.query('UPDATE MuGuardWarning SET voided = ? WHERE id = ?', [voided, id]);
  return res.redirect(`${back}ok=${encodeURIComponent(voided ? 'Aviso anulado: ya no cuenta.' : 'Aviso restaurado.')}`);
});

app.get('/admin/server-editor', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_server_editor');
});

// Logs del server en vivo y consola de recarga (editor: /api/logs).
app.get('/admin/server-editor/logs', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_logs', { title: 'Logs del server' });
});

app.get('/admin/server-editor/api/logs', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  try {
    return res.json(await editorRequest('GET', '/api/logs'));
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/logs/read', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  try {
    const params = new URLSearchParams({ file: String(req.query.file || '') });
    if (req.query.offset !== undefined) params.set('offset', String(req.query.offset));
    return res.json(await editorRequest('GET', `/api/logs/read?${params}`));
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/shops', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_shop_editor');
});

app.get('/admin/server-editor/spawns', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_monsterset_editor');
});

app.get('/admin/server-editor/gates', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_gate_editor');
});

app.get('/admin/server-editor/moves', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_move_editor');
});

app.get('/admin/server-editor/mapmanager', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_mapmanager_editor');
});

app.get('/admin/server-editor/map-folders', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_map_folder_editor');
});

app.get('/admin/server-editor/gms', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_gm_editor');
});

app.get('/admin/server-editor/notices', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_notice_editor');
});

app.get('/admin/server-editor/starter-items', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_starter_items_editor');
});

app.get('/admin/server-editor/texts', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_texts_editor');
});

app.get('/admin/server-editor/customitems', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_custom_items_editor');
});

app.get('/admin/server-editor/blacklist', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_blacklist_editor');
});

app.get('/admin/server-editor/rates', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_rates_editor');
});

app.get('/admin/server-editor/commands', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_config_editor', { title: 'CFG comandos', kind: 'command', reload: 'command' });
});

app.get('/admin/server-editor/skills', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_config_editor', { title: 'CFG skills', kind: 'skill', reload: 'skill' });
});

// Invocaciones de la elfa: monstruo de cada nivel del orbe y escalado
// (GameServerInfo - Skill.dat, ver lib/summons.js).
const SUMMON_SKILL_DAT = 'GameServer/Data/GameServerInfo - Skill.dat';

app.get('/admin/server-editor/summons', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_summon_editor');
});

app.get('/admin/server-editor/api/summons', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const [skill, monsters] = await Promise.all([
      readEditorFile(SUMMON_SKILL_DAT),
      readEditorFile('Data/Monster/Monster.txt')
    ]);
    return res.json({ ...summonsLib.parse(skill), monsters: summonsLib.parseMonsters(monsters) });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/summons', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const [skill, monsters] = await Promise.all([
      readEditorFile(SUMMON_SKILL_DAT),
      readEditorFile('Data/Monster/Monster.txt')
    ]);
    const ids = new Set(summonsLib.parseMonsters(monsters).map((m) => m.id));
    const state = summonsLib.validate(req.body, ids);
    const data = await editorRequest('POST', '/api/file', { path: SUMMON_SKILL_DAT, content: summonsLib.apply(skill, state) });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    const status = err instanceof summonsLib.SummonError ? 400 : (err.status || 502);
    return res.status(status).json({ error: err.message });
  }
});

// Versión y parches del launcher (lib/launcher-panel.js): qué base baja el
// launcher, launcher.json y las carpetas de Data/Patches.  Publicar lo hace
// `mu-patch watch` en el server; acá sólo se arman los archivos.
const UPDATES_ENABLED = process.env.MU_UPDATE_ENABLED === '1';
const DEFAULT_RELEASE_SOURCE = process.env.MU_LAUNCHER_BASE_SOURCE || 'EmanuelCatania/Mu-Linux';
const releaseCache = new Map();

async function readEditorFileOptional(rel) {
  try {
    return await readEditorFile(rel);
  } catch {
    return '';
  }
}

async function editorRaw(method, endpoint, init = {}) {
  if (!editorEnabled) {
    const error = new Error('Editor disabled');
    error.status = 503;
    throw error;
  }
  const response = await fetch(`${EDITOR_API_URL}${endpoint}`, { method, ...init });
  const data = await response.json().catch(() => ({}));
  if (!response.ok) {
    const error = new Error(data.error || 'Editor API error');
    error.status = response.status;
    throw error;
  }
  return data;
}

app.get('/admin/server-editor/version-patches', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_version_patches', { updatesEnabled: UPDATES_ENABLED });
});

app.get('/admin/server-editor/api/version-patches', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const [configText, statusText, manifestText, announceText, startup, patches] = await Promise.all([
      readEditorFileOptional(launcherPanel.CONFIG_PATH),
      readEditorFileOptional(`${launcherPanel.PUBLISHED}/status.json`),
      readEditorFileOptional(`${launcherPanel.PUBLISHED}/manifest.json`),
      readEditorFileOptional(`${launcherPanel.PUBLISHED}/launcher.json`),
      readEditorFileOptional(launcherPanel.STARTUP_DAT),
      editorRaw('GET', '/api/patches')
    ]);
    const config = launcherPanel.parseJson(configText);
    const status = launcherPanel.parseJson(statusText);
    const manifest = launcherPanel.parseJson(manifestText);
    const announce = launcherPanel.parseJson(announceText);
    return res.json({
      updatesEnabled: UPDATES_ENABLED,
      config: config || {},
      status,
      manifest: manifest ? {
        version: manifest.version || '',
        sequence: manifest.sequence || 0,
        requires: manifest.requires || {},
        files: Array.isArray(manifest.files) ? manifest.files.length : 0
      } : null,
      announce,
      serverVersion: launcherPanel.parseServerVersion(startup),
      patches,
      checks: launcherPanel.buildChecks({ updatesEnabled: UPDATES_ENABLED, config, configText, status, manifest, announce })
    });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/version-patches/config', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const config = launcherPanel.buildConfig(req.body);
    await editorRequest('POST', '/api/file', { path: launcherPanel.CONFIG_PATH, content: launcherPanel.serializeConfig(config) });
    return res.json({ ok: true, config });
  } catch (err) {
    const status = err instanceof launcherPanel.LauncherPanelError ? 400 : (err.status || 502);
    return res.status(status).json({ error: err.message });
  }
});

// Las versiones publicadas del cliente (Releases de GitHub), para el selector.
app.get('/admin/server-editor/api/version-patches/releases', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const source = String(req.query.source || DEFAULT_RELEASE_SOURCE).trim();
  if (!/^[A-Za-z0-9_.-]+\/[A-Za-z0-9_.-]+$/.test(source)) {
    return res.json({ source, releases: [] });
  }
  const cached = releaseCache.get(source);
  if (cached && Date.now() - cached.time < 10 * 60 * 1000) {
    return res.json({ source, releases: cached.releases });
  }
  try {
    const response = await fetch(`https://api.github.com/repos/${source}/releases?per_page=100`, {
      headers: { Accept: 'application/vnd.github+json', 'User-Agent': 'mu-linux-panel' },
      signal: AbortSignal.timeout(8000)
    });
    if (!response.ok) throw new Error(`GitHub respondió ${response.status}`);
    const releases = launcherPanel.summarizeReleases(await response.json());
    releaseCache.set(source, { time: Date.now(), releases });
    return res.json({ source, releases });
  } catch (err) {
    return res.json({ source, releases: [], error: err.message });
  }
});

app.post('/admin/server-editor/api/version-patches/new', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  try {
    return res.json(await editorRaw('POST', '/api/patches/new', {
      headers: { 'Content-Type': 'application/json' },
      body: '{}'
    }));
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/version-patches/delete', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  try {
    const { folder, path: file } = req.body || {};
    return res.json(await editorRaw('POST', '/api/patches/delete', {
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ folder, path: file || undefined })
    }));
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// Subida de un archivo: el cuerpo pasa tal cual al editor, sin cargarlo en
// memoria (un main.exe pesa decenas de MB).
app.put('/admin/server-editor/api/version-patches/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  try {
    const query = new URLSearchParams({ folder: String(req.query.folder || ''), path: String(req.query.path || '') });
    const headers = { 'Content-Type': 'application/octet-stream' };
    if (req.headers['content-length']) headers['Content-Length'] = req.headers['content-length'];
    return res.json(await editorRaw('PUT', `/api/patches/file?${query}`, { headers, body: req, duplex: 'half' }));
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// Un zip, rar, 7z o tar: el editor lo descomprime dentro de la carpeta del parche.
app.put('/admin/server-editor/api/version-patches/archive', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  try {
    const query = new URLSearchParams({
      folder: String(req.query.folder || ''),
      name: String(req.query.name || ''),
      dest: String(req.query.dest || '')
    });
    const headers = { 'Content-Type': 'application/octet-stream' };
    if (req.headers['content-length']) headers['Content-Length'] = req.headers['content-length'];
    return res.json(await editorRaw('PUT', `/api/patches/archive?${query}`, { headers, body: req, duplex: 'half' }));
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// Recetas del Chaos agregadas (Data/ChaosMix/Recipes.toml, ver
// lib/chaos-recipes.js). Sin el archivo no hay recetas: se crea al guardar.
async function readChaosRecipes() {
  const dir = chaosRecipes.RECIPES_FILE.split('/').slice(0, -1).join('/');
  const name = chaosRecipes.RECIPES_FILE.split('/').pop();
  const entries = (await listEditorDir(dir)) || [];
  if (!entries.some((e) => e.type === 'file' && e.name === name)) return '';
  return readEditorFile(chaosRecipes.RECIPES_FILE);
}

// Los NPC de mezclas (Data/ChaosMix/Npcs.toml): sólo para elegir el `npc` de
// una receta y revisarlo al guardar.  Sin el archivo sólo está el Chaos Goblin.
async function readChaosStations() {
  const dir = chaosRecipes.STATIONS_FILE.split('/').slice(0, -1).join('/');
  const name = chaosRecipes.STATIONS_FILE.split('/').pop();
  const entries = (await listEditorDir(dir)) || [];
  if (!entries.some((e) => e.type === 'file' && e.name === name)) return [];
  return chaosRecipes.parseStations(await readEditorFile(chaosRecipes.STATIONS_FILE));
}

app.get('/admin/server-editor/chaos-recipes', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_chaos_recipes_editor');
});

app.get('/admin/server-editor/api/chaos-recipes', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const [content, items, stations] = await Promise.all([readChaosRecipes(), readItemList(), readChaosStations()]);
    const { recipes } = chaosRecipes.parse(content);
    return res.json({
      recipes,
      stations: [{ index: chaosRecipes.GOBLIN_NPC, name: 'Chaos Goblin' }, ...stations],
      items: items.map((item) => ({ section: item.key[0], index: item.key[1], name: item.name })),
      limits: {
        firstId: chaosRecipes.FIRST_ID,
        lastId: chaosRecipes.LAST_ID,
        textBytes: chaosRecipes.TEXT_BYTES,
        helpLines: chaosRecipes.HELP_LINES,
        maxIngredients: chaosRecipes.MAX_INGREDIENTS
      }
    });
  } catch (err) {
    const status = err instanceof chaosRecipes.RecipeError ? 422 : (err.status || 502);
    return res.status(status).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/chaos-recipes', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const recipes = chaosRecipes.validate(req.body);
    chaosRecipes.checkNpcs(recipes, await readChaosStations());
    const current = await readChaosRecipes();
    // Si el archivo actual no se puede leer, se conserva igual su encabezado.
    let header = chaosRecipes.DEFAULT_HEADER;
    try {
      header = chaosRecipes.parse(current).header;
    } catch {
      header = chaosRecipes.DEFAULT_HEADER;
    }
    const content = chaosRecipes.build(recipes, header);
    const data = await editorRequest('POST', '/api/file', { path: chaosRecipes.RECIPES_FILE, content });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    const status = err instanceof chaosRecipes.RecipeError ? 400 : (err.status || 502);
    return res.status(status).json({ error: err.message });
  }
});

// Skins y códigos (Data/Skins/Skins.toml, ver lib/skins.js).  Sin el archivo
// no hay skins: se crea al guardar.  Los archivos de cada skin van por parches.
app.get('/admin/server-editor/skins', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_skins_editor');
});

app.get('/admin/server-editor/api/skins', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { skins, codes } = skinsLib.parse(await readEditorFileOptional(skinsLib.SKINS_FILE));
    return res.json({ skins, codes, kinds: skinsLib.KINDS, classes: skinsLib.CLASSES, keyMax: skinsLib.KEY_MAX });
  } catch (err) {
    const status = err instanceof skinsLib.SkinError ? 422 : (err.status || 502);
    return res.status(status).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/skins', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = skinsLib.validate(req.body);
    // Si el archivo actual no se puede leer, se conserva igual su encabezado.
    let header = skinsLib.DEFAULT_HEADER;
    try {
      header = skinsLib.parse(await readEditorFileOptional(skinsLib.SKINS_FILE)).header;
    } catch {
      header = skinsLib.DEFAULT_HEADER;
    }
    const saved = await editorRequest('POST', '/api/file', { path: skinsLib.SKINS_FILE, content: skinsLib.build(data, header) });
    // El server las vuelve a leer en unos segundos, sin reiniciar.
    await editorRequest('POST', '/api/reload', { target: 'skins' });
    return res.json({ ok: true, backups: saved.backups || [] });
  } catch (err) {
    const status = err instanceof skinsLib.SkinError ? 400 : (err.status || 502);
    return res.status(status).json({ error: err.message });
  }
});

app.get('/admin/server-editor/events', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_config_editor', { title: 'CFG eventos', kind: 'event', reload: 'event' });
});

app.get('/admin/server-editor/chaosmix', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_config_editor', { title: 'CFG chaos mix', kind: 'chaosmix', reload: 'chaosmix' });
});

app.get('/admin/server-editor/event-item-bag', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_event_item_bag_editor');
});

app.get('/admin/server-editor/customs', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_custom_editor');
});

app.get('/admin/server-editor/monsters', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_monster_editor');
});

app.get('/admin/server-editor/items', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_items_editor');
});

app.get('/admin/server-editor/reset-exp', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_reset_exp_editor');
});

app.get('/admin/server-editor/drop', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_drop_editor');
});

app.get('/admin/server-editor/api/status', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.json({ enabled: false });
  }
  try {
    const data = await editorRequest('GET', '/api/status');
    return res.json({ enabled: true, ...data });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/backups', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', '/api/backup/list');
    return res.json(data);
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/backups/create', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('POST', '/api/backup/create', { label: req.body?.label });
    return res.json(data);
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/backups/restore', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('POST', '/api/backup/restore', { name: req.body?.name });
    return res.json(data);
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

function normalizeShopFileName(value) {
  const name = String(value || '').trim();
  if (!name) return null;
  if (name.includes('/') || name.includes('\\') || name.includes('..')) return null;
  return name;
}

function normalizeEventBagFileName(value) {
  const name = String(value || '').trim();
  if (!name) return null;
  if (name.includes('/') || name.includes('\\') || name.includes('..')) return null;
  if (!name.toLowerCase().endsWith('.txt')) return null;
  return name;
}

app.get('/admin/server-editor/api/shops', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/list?path=${encodeURIComponent('Data/Shop')}`);
    const entries = Array.isArray(data.entries) ? data.entries : [];
    const files = entries
      .filter((entry) => entry.type === 'file' && entry.name.toLowerCase().endsWith('.txt'))
      .map((entry) => entry.name)
      .sort((a, b) => a.localeCompare(b));
    return res.json({ files });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/event-item-bag/list', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/list?path=${encodeURIComponent('Data/EventItemBag')}`);
    const entries = Array.isArray(data.entries) ? data.entries : [];
    const files = entries
      .filter((entry) => entry.type === 'file' && entry.name.toLowerCase().endsWith('.txt'))
      .map((entry) => entry.name)
      .sort();
    return res.json({ files });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/event-item-bag/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const name = normalizeEventBagFileName(req.query.name);
    if (!name) {
      return res.status(400).json({ error: 'Nombre invalido' });
    }
    const filePath = `Data/EventItemBag/${name}`;
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(filePath)}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/event-item-bag/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const name = normalizeEventBagFileName(req.body?.name);
    if (!name) {
      return res.status(400).json({ error: 'Nombre invalido' });
    }
    const content = String(req.body?.content ?? '');
    const filePath = `Data/EventItemBag/${name}`;
    const data = await editorRequest('POST', '/api/file', { path: filePath, content });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/event-item-bag/manager', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/EventItemBagManager.txt')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/event-item-bag/manager', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', {
      path: 'Data/EventItemBagManager.txt',
      content
    });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/shops/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const name = normalizeShopFileName(req.query?.name);
    if (!name) {
      return res.status(400).json({ error: 'Nombre de archivo invalido.' });
    }
    const pathValue = `Data/Shop/${name}`;
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(pathValue)}`);
    return res.json({ name, content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/shops/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const name = normalizeShopFileName(req.body?.name);
    if (!name) {
      return res.status(400).json({ error: 'Nombre de archivo invalido.' });
    }
    const content = String(req.body?.content ?? '');
    const pathValue = `Data/Shop/${name}`;
    const data = await editorRequest('POST', '/api/file', {
      path: pathValue,
      content
    });
    return res.json({ ok: true, name, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/map-defs', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const maps = parseMapManager((await readMapManager()).content);
    return res.json({ maps });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/monster-defs', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Monster/Monster.txt')}`);
    const monsters = parseMonsterTxt(data.content || '');
    return res.json({ monsters });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// Spawns: el GameServer usa los TOML por mapa si hay alguno (Data/Maps/NN-Nombre
// o el de las invasiones) y si no, MonsterSetBase.txt. El editor siempre recibe
// y manda el texto del .txt; con los TOML el panel convierte en los dos sentidos.
const MONSTER_SET_TXT = 'Data/Monster/MonsterSetBase.txt';

async function listEditorDir(rel) {
  try {
    const data = await editorRequest('GET', `/api/list?path=${encodeURIComponent(rel)}`);
    return Array.isArray(data.entries) ? data.entries : [];
  } catch (err) {
    return null; // la carpeta no existe
  }
}

// Qué archivos TOML usa el GameServer hoy, con el mismo criterio que él.
async function findSpawnTomlFiles() {
  const files = [];
  const folders = new Map();
  for (const entry of (await listEditorDir(spawns.MAPS_DIR)) || []) {
    const map = spawns.folderMap(entry.name);
    if (entry.type !== 'dir' || map < 0) continue;
    const inside = (await listEditorDir(`${spawns.MAPS_DIR}/${entry.name}`)) || [];
    if (!inside.some((f) => f.type === 'file' && f.name === 'Spawns.toml')) continue;
    if (folders.has(map)) {
      throw new spawns.SpawnError(`Dos carpetas para el mapa ${map}: '${folders.get(map)}' y '${entry.name}'`);
    }
    folders.set(map, entry.name);
    files.push({ path: `${spawns.MAPS_DIR}/${entry.name}/Spawns.toml`, map });
  }
  const invasionsDir = spawns.INVASIONS_FILE.slice(0, spawns.INVASIONS_FILE.lastIndexOf('/'));
  const invasions = (await listEditorDir(invasionsDir)) || [];
  if (invasions.some((f) => f.type === 'file' && f.name === 'Spawns.toml')) {
    files.push({ path: spawns.INVASIONS_FILE, map: null });
  }
  return { files, folders };
}

async function readEditorFile(rel) {
  const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(rel)}`);
  return data.content || '';
}

// Reglas de los mapas: el GameServer usa los Data/Maps/NN-Nombre/Map.toml si hay
// alguno y si no, MapManager.txt. El editor siempre recibe y manda el texto del
// .txt; con los TOML el panel convierte en los dos sentidos.
const MAP_MANAGER_TXT = 'Data/MapManager.txt';

// Todas las carpetas de mapa por número (tengan lo que tengan) y los Map.toml
// que hay, con el mismo criterio que el GameServer.
async function findMapTomlFiles() {
  const folders = new Map();
  const files = [];
  for (const entry of (await listEditorDir(spawns.MAPS_DIR)) || []) {
    const map = spawns.folderMap(entry.name);
    if (entry.type !== 'dir' || map < 0) continue;
    const inside = (await listEditorDir(`${spawns.MAPS_DIR}/${entry.name}`)) || [];
    if (inside.some((f) => f.type === 'file' && f.name === mapsLib.MAP_FILE)) {
      if (files.some((f) => f.map === map)) {
        throw new mapsLib.MapError(`Dos carpetas para el mapa ${map}: '${folders.get(map)}' y '${entry.name}'`);
      }
      files.push({ path: `${spawns.MAPS_DIR}/${entry.name}/${mapsLib.MAP_FILE}`, map });
      folders.set(map, entry.name);
    } else if (!folders.has(map)) {
      folders.set(map, entry.name);
    }
  }
  return { files, folders };
}

// { format: 'txt' | 'toml', content } con el texto de MapManager.txt.
async function readMapManager() {
  const { files } = await findMapTomlFiles();
  if (!files.length) {
    return { format: 'txt', content: await readEditorFile(MAP_MANAGER_TXT) };
  }
  const loaded = await Promise.all(files.map(async (f) => ({ ...f, content: await readEditorFile(f.path) })));
  return { format: 'toml', files: files.map((f) => f.path), content: mapsLib.buildLegacy(mapsLib.parseToml(loaded)) };
}

// Escribe un Map.toml por mapa y borra el de los mapas que ya no están.
async function writeMapToml(maps, files, folders) {
  const out = mapsLib.buildToml(maps, { folders });
  let backups = [];
  for (const [path, content] of Object.entries(out)) {
    const data = await editorRequest('POST', '/api/file', { path, content });
    backups = backups.concat(data.backups || []);
  }
  for (const f of files) {
    if (!out[f.path]) {
      const data = await editorRequest('POST', '/api/delete', { path: f.path });
      backups = backups.concat(data.backups || []);
    }
  }
  return { files: Object.keys(out), backups };
}

function mapErrorStatus(err) {
  return err instanceof mapsLib.MapError ? 400 : (err.status || 502);
}

// Drops especiales: el GameServer usa Data/Items/Drops.toml y los
// Data/Maps/NN-Nombre/Drops.toml si hay alguno y si no, ItemDrop.txt. El editor
// siempre recibe y manda el texto del .txt; con los TOML el panel convierte en
// los dos sentidos.
const ITEM_DROP_TXT = 'Data/Item/ItemDrop.txt';

async function findDropTomlFiles() {
  const folders = new Map();
  const files = [];
  const globalDir = dropsLib.GLOBAL_FILE.slice(0, dropsLib.GLOBAL_FILE.lastIndexOf('/'));
  if (((await listEditorDir(globalDir)) || []).some((f) => f.type === 'file' && f.name === dropsLib.DROP_FILE)) {
    files.push({ path: dropsLib.GLOBAL_FILE, map: -1 });
  }
  for (const entry of (await listEditorDir(spawns.MAPS_DIR)) || []) {
    const map = spawns.folderMap(entry.name);
    if (entry.type !== 'dir' || map < 0) continue;
    const inside = (await listEditorDir(`${spawns.MAPS_DIR}/${entry.name}`)) || [];
    if (inside.some((f) => f.type === 'file' && f.name === dropsLib.DROP_FILE)) {
      if (files.some((f) => f.map === map)) {
        throw new dropsLib.DropError(`Dos carpetas para el mapa ${map}: '${folders.get(map)}' y '${entry.name}'`);
      }
      files.push({ path: `${spawns.MAPS_DIR}/${entry.name}/${dropsLib.DROP_FILE}`, map });
      folders.set(map, entry.name);
    } else if (!folders.has(map)) {
      folders.set(map, entry.name);
    }
  }
  return { files, folders };
}

// Nombre de cada mapa (de los Map.toml o de MapManager.txt), para las carpetas
// nuevas.
async function mapNameLookup() {
  const maps = parseMapManager((await readMapManager().catch(() => ({ content: '' }))).content);
  const names = new Map(maps.map((m) => [m.id, m.name]));
  return (id) => names.get(id);
}

// Escribe los Drops.toml y borra los que quedaron sin drops.
async function writeDropToml(drops, files, folders) {
  const out = dropsLib.buildToml(drops, { mapName: await mapNameLookup(), folders });
  let backups = [];
  for (const [path, content] of Object.entries(out)) {
    const data = await editorRequest('POST', '/api/file', { path, content });
    backups = backups.concat(data.backups || []);
  }
  for (const f of files) {
    if (!out[f.path]) {
      const data = await editorRequest('POST', '/api/delete', { path: f.path });
      backups = backups.concat(data.backups || []);
    }
  }
  return { files: Object.keys(out), backups };
}

function dropErrorStatus(err) {
  return err instanceof dropsLib.DropError ? 400 : (err.status || 502);
}

// Gates: el GameServer usa los Data/Maps/NN-Nombre/Gates.toml si hay alguno y si
// no, Gate.txt. El editor siempre recibe y manda el texto del .txt; con los TOML
// el panel convierte en los dos sentidos.
const GATE_TXT = 'Data/Move/Gate.txt';

async function findGateTomlFiles() {
  const folders = new Map();
  const files = [];
  for (const entry of (await listEditorDir(spawns.MAPS_DIR)) || []) {
    const map = spawns.folderMap(entry.name);
    if (entry.type !== 'dir' || map < 0) continue;
    const inside = (await listEditorDir(`${spawns.MAPS_DIR}/${entry.name}`)) || [];
    if (inside.some((f) => f.type === 'file' && f.name === gatesLib.GATE_FILE)) {
      if (files.some((f) => f.map === map)) {
        throw new gatesLib.GateError(`Dos carpetas para el mapa ${map}: '${folders.get(map)}' y '${entry.name}'`);
      }
      files.push({ path: `${spawns.MAPS_DIR}/${entry.name}/${gatesLib.GATE_FILE}`, map });
      folders.set(map, entry.name);
    } else if (!folders.has(map)) {
      folders.set(map, entry.name);
    }
  }
  return { files, folders };
}

// { format: 'txt' | 'toml', content } con el texto de Gate.txt.
async function readGates() {
  const { files } = await findGateTomlFiles();
  if (!files.length) {
    return { format: 'txt', content: await readEditorFile(GATE_TXT) };
  }
  const loaded = await Promise.all(files.map(async (f) => ({ ...f, content: await readEditorFile(f.path) })));
  return { format: 'toml', files: files.map((f) => f.path), content: gatesLib.buildLegacy(gatesLib.parseToml(loaded)) };
}

// Escribe los Gates.toml y borra los de los mapas que quedaron sin gates.
async function writeGateToml(gates, files, folders) {
  const out = gatesLib.buildToml(gates, { mapName: await mapNameLookup(), folders });
  let backups = [];
  for (const [path, content] of Object.entries(out)) {
    const data = await editorRequest('POST', '/api/file', { path, content });
    backups = backups.concat(data.backups || []);
  }
  for (const f of files) {
    if (!out[f.path]) {
      const data = await editorRequest('POST', '/api/delete', { path: f.path });
      backups = backups.concat(data.backups || []);
    }
  }
  return { files: Object.keys(out), backups };
}

function gateErrorStatus(err) {
  return err instanceof gatesLib.GateError ? 400 : (err.status || 502);
}

// Zonas (zonas seguras, sin PK y NPCs que mueven): el GameServer usa los
// Data/Maps/NN-Nombre/Zones.toml si hay alguno y si no, los .txt de
// Data/Custom. El editor carga y guarda cada lista por separado con el texto de
// su .txt; con los TOML el panel convierte en los dos sentidos.
async function findZoneTomlFiles() {
  const folders = new Map();
  const files = [];
  for (const entry of (await listEditorDir(spawns.MAPS_DIR)) || []) {
    const map = spawns.folderMap(entry.name);
    if (entry.type !== 'dir' || map < 0) continue;
    const inside = (await listEditorDir(`${spawns.MAPS_DIR}/${entry.name}`)) || [];
    if (inside.some((f) => f.type === 'file' && f.name === zonesLib.ZONE_FILE)) {
      if (files.some((f) => f.map === map)) {
        throw new zonesLib.ZoneError(`Dos carpetas para el mapa ${map}: '${folders.get(map)}' y '${entry.name}'`);
      }
      files.push({ path: `${spawns.MAPS_DIR}/${entry.name}/${zonesLib.ZONE_FILE}`, map });
      folders.set(map, entry.name);
    } else if (!folders.has(map)) {
      folders.set(map, entry.name);
    }
  }
  return { files, folders };
}

async function readZoneToml(files) {
  const loaded = await Promise.all(files.map(async (f) => ({ ...f, content: await readEditorFile(f.path) })));
  return zonesLib.parseToml(loaded);
}

// Escribe los Zones.toml con `data` y borra los de los mapas que quedaron vacíos.
async function writeZoneToml(data, files, folders) {
  const out = zonesLib.buildToml(data, { mapName: await mapNameLookup(), folders });
  let backups = [];
  for (const [path, content] of Object.entries(out)) {
    const result = await editorRequest('POST', '/api/file', { path, content });
    backups = backups.concat(result.backups || []);
  }
  for (const f of files) {
    if (!out[f.path]) {
      const result = await editorRequest('POST', '/api/delete', { path: f.path });
      backups = backups.concat(result.backups || []);
    }
  }
  return { files: Object.keys(out), backups };
}

function zoneErrorStatus(err) {
  return err instanceof zonesLib.ZoneError ? 400 : (err.status || 502);
}

// Editor por carpeta de mapa (lib/map-folders.js), sobre el editor del server.
const mapFolders = mapFoldersLib.create({
  list: listEditorDir,
  read: readEditorFile,
  write: (path, content) => editorRequest('POST', '/api/file', { path, content }),
  remove: (path) => editorRequest('POST', '/api/delete', { path })
}, { names: () => spawnNames() });

function mapFolderRoute(handler) {
  return async (req, res) => {
    if (!editorEnabled) {
      return res.status(503).json({ error: 'Editor disabled' });
    }
    try {
      return res.json(await handler(req));
    } catch (err) {
      return res.status(mapFoldersLib.errorStatus(err)).json({ error: err.message });
    }
  };
}

app.get('/admin/server-editor/api/map-folders', requireAdmin, requireAdminPasswordChange,
  mapFolderRoute(() => mapFolders.summary()));

app.get('/admin/server-editor/api/map-folders/file', requireAdmin, requireAdminPasswordChange,
  mapFolderRoute((req) => mapFolders.read(String(req.query.folder || ''), String(req.query.kind || ''))));

// { folder, kind, content, check } — con check sólo valida.
app.post('/admin/server-editor/api/map-folders/file', requireAdmin, requireAdminPasswordChange,
  mapFolderRoute((req) => mapFolders.save(String(req.body?.folder || ''), String(req.body?.kind || ''), req.body?.content, !!req.body?.check)));

// Modo visual del Spawns.toml: { folder, content } -> { entries } y
// { folder, entries } -> { content }. No escriben nada.
app.post('/admin/server-editor/api/map-folders/spawns/parse', requireAdmin, requireAdminPasswordChange,
  mapFolderRoute((req) => mapFolders.spawnEntries(String(req.body?.folder || ''), req.body?.content)));

app.post('/admin/server-editor/api/map-folders/spawns/build', requireAdmin, requireAdminPasswordChange,
  mapFolderRoute((req) => mapFolders.spawnText(String(req.body?.folder || ''), req.body?.entries)));

app.post('/admin/server-editor/api/map-folders/delete', requireAdmin, requireAdminPasswordChange,
  mapFolderRoute((req) => mapFolders.remove(String(req.body?.folder || ''), String(req.body?.kind || ''))));

async function spawnNames() {
  const [maps, monsters] = await Promise.all([
    readMapManager().then((m) => parseMapManager(m.content)).catch(() => []),
    readEditorFile('Data/Monster/Monster.txt').then(parseMonsterTxt).catch(() => [])
  ]);
  const mapNames = new Map(maps.map((m) => [m.id, m.name]));
  const monsterNames = new Map(monsters.map((m) => [m.id, m.name]));
  return { mapName: (id) => mapNames.get(id), monsterName: (id) => monsterNames.get(id) };
}

async function writeSpawnToml(entries, folders) {
  const { mapName } = await spawnNames();
  const files = spawns.buildToml(entries, { mapName, folders });
  let backups = [];
  for (const [path, content] of Object.entries(files)) {
    const data = await editorRequest('POST', '/api/file', { path, content });
    backups = backups.concat(data.backups || []);
  }
  return { files: Object.keys(files), backups };
}

function spawnErrorStatus(err) {
  return err instanceof spawns.SpawnError ? 400 : (err.status || 502);
}

app.get('/admin/server-editor/api/monster-set', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files } = await findSpawnTomlFiles();
    if (!files.length) {
      return res.json({ format: 'txt', content: await readEditorFile(MONSTER_SET_TXT) });
    }
    const loaded = await Promise.all(files.map(async (f) => ({ ...f, content: await readEditorFile(f.path) })));
    const { monsterName } = await spawnNames();
    const content = spawns.buildLegacy(spawns.parseToml(loaded), monsterName);
    return res.json({ format: 'toml', files: files.map((f) => f.path), content });
  } catch (err) {
    return res.status(spawnErrorStatus(err)).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/monster-set', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const { files, folders } = await findSpawnTomlFiles();
    if (!files.length) {
      const data = await editorRequest('POST', '/api/file', { path: MONSTER_SET_TXT, content });
      return res.json({ ok: true, format: 'txt', backups: data.backups || [] });
    }
    const written = await writeSpawnToml(spawns.parseLegacy(content), folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(spawnErrorStatus(err)).json({ error: err.message });
  }
});

// Pasa MonsterSetBase.txt a los TOML por mapa. No borra el .txt (queda como
// respaldo); desde ahí el GameServer usa los TOML.
app.post('/admin/server-editor/api/monster-set/convert', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files, folders } = await findSpawnTomlFiles();
    if (files.length) {
      return res.status(409).json({ error: 'Los spawns ya están en formato por mapa.' });
    }
    const written = await writeSpawnToml(spawns.parseLegacy(await readEditorFile(MONSTER_SET_TXT)), folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(spawnErrorStatus(err)).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/terrain', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const map = Number(req.query?.map);
    if (Number.isNaN(map) || map < 0) {
      return res.status(400).json({ error: 'Mapa invalido.' });
    }
    const fileName = `Data/Terrain/Terrain${map + 1}.att`;
    const data = await editorRequest('GET', `/api/binary?path=${encodeURIComponent(fileName)}`);
    return res.json({ map, ...data });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/gates', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    return res.json(await readGates());
  } catch (err) {
    return res.status(gateErrorStatus(err)).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/gates', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const { files, folders } = await findGateTomlFiles();
    if (!files.length) {
      const data = await editorRequest('POST', '/api/file', { path: GATE_TXT, content });
      return res.json({ ok: true, format: 'txt', backups: data.backups || [] });
    }
    const written = await writeGateToml(gatesLib.parseLegacy(content), files, folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(gateErrorStatus(err)).json({ error: err.message });
  }
});

// Pasa Gate.txt a un Gates.toml por mapa. No borra el .txt (queda como
// respaldo); desde ahí el GameServer usa los TOML.
app.post('/admin/server-editor/api/gates/convert', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files, folders } = await findGateTomlFiles();
    if (files.length) {
      return res.status(409).json({ error: 'Las gates ya están en formato por mapa.' });
    }
    const written = await writeGateToml(gatesLib.parseLegacy(await readEditorFile(GATE_TXT)), [], folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(gateErrorStatus(err)).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/moves', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Move/Move.txt')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/moves', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', {
      path: 'Data/Move/Move.txt',
      content
    });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/mapmanager', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    return res.json(await readMapManager());
  } catch (err) {
    return res.status(mapErrorStatus(err)).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/mapmanager', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const { files, folders } = await findMapTomlFiles();
    if (!files.length) {
      const data = await editorRequest('POST', '/api/file', { path: MAP_MANAGER_TXT, content });
      return res.json({ ok: true, format: 'txt', backups: data.backups || [] });
    }
    // El .txt no trae la música: se conserva la de los Map.toml actuales.
    const current = await Promise.all(files.map(async (f) => ({ ...f, content: await readEditorFile(f.path) })));
    const maps = mapsLib.keepMusic(mapsLib.parseLegacy(content), mapsLib.parseToml(current));
    const written = await writeMapToml(maps, files, folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(mapErrorStatus(err)).json({ error: err.message });
  }
});

// Pasa MapManager.txt a un Map.toml por mapa. No borra el .txt (queda como
// respaldo); desde ahí el GameServer usa los TOML.
app.post('/admin/server-editor/api/mapmanager/convert', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files, folders } = await findMapTomlFiles();
    if (files.length) {
      return res.status(409).json({ error: 'Las reglas de los mapas ya están en formato por mapa.' });
    }
    const written = await writeMapToml(mapsLib.parseLegacy(await readEditorFile(MAP_MANAGER_TXT)), [], folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(mapErrorStatus(err)).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/gamemaster', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Util/GameMaster.txt')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/gamemaster', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', {
      path: 'Data/Util/GameMaster.txt',
      content
    });
    invalidateStaffCache();
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/notices', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Util/Notice.txt')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/notices', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    // Un aviso de más de 127 bytes hace fallar la carga del archivo en el server.
    const errors = noticeLimits.validateNoticeContent(content);
    if (errors.length > 0) {
      return res.status(400).json({ error: errors.join('. ') });
    }
    const data = await editorRequest('POST', '/api/file', {
      path: 'Data/Util/Notice.txt',
      content
    });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// ── Ítems iniciales (Data/Util/StarterItems.toml) ────────────────────────────
// Packs de ítems por clase que recibe un personaje la primera vez que entra al
// juego.  El formato y los límites están en lib/starter-items.js.
// El Dark Lord entra en la 0.99; antes no se ofrece.
const starterClasses = starterItems.CLASSES.filter((entry) => entry !== 'DL' || muVersion.atLeast(muVersion.MU_VERSION_099));

app.get('/admin/server-editor/api/starter-items', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    let content = '';
    try {
      const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(starterItems.FILE)}`);
      content = data.content || '';
    } catch (err) {
      // Un server que todavía no tiene el archivo arranca sin packs.
      if (err.status !== 404) throw err;
    }
    return res.json({
      packs: starterItems.parseStarterItems(content),
      classes: starterClasses,
      maxPacks: starterItems.MAX_PACKS,
      maxItems: starterItems.MAX_PACK_ITEMS,
      maxName: starterItems.MAX_NAME_LENGTH
    });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/starter-items', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  let content;
  try {
    content = starterItems.buildStarterItems(req.body?.packs);
  } catch (err) {
    return res.status(400).json({ error: err.message });
  }
  try {
    const data = await editorRequest('POST', '/api/file', { path: starterItems.FILE, content });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// ── Traducciones del server (Data/Text/<idioma>/*.txt) ───────────────────────
// Los nombres de referencia salen de los datos del server; la traducción es
// opcional y pisa al nombre que trae el cliente. Las reglas de validación están en
// lib/translations.js.
const TEXT_REFERENCE_FILES = {
  items: 'Data/Item/Item.txt',
  monsters: 'Data/Monster/Monster.txt',
  skills: 'Data/Skill/Skill.txt',
  client: 'Data/Text/Eng/Client.txt',
  // El texto original de cada fila del Text.bmd, por idioma
  // (server/tools/gen_globaltext_reference.py).  El server no lo lee.
  globaltext: (lang) => `Data/Text/Reference/${lang}/GlobalText.txt`
};

async function readTextBundle(lang, table) {
  // Un archivo de traducciones que todavía no existe se trata como vacío: se crea al guardar.
  let current = { content: '' };
  try {
    current = await editorRequest('GET', `/api/file?path=${encodeURIComponent(translations.pathFor(lang, table))}`);
  } catch (err) {
    if (!/ENOENT/.test(String(err.message))) throw err;
  }
  return {
    parsed: translations.parseTranslations(current.content, table),
    reference: table === 'tooltips' ? await readTooltipReference() : await readFileReference(table, lang)
  };
}

async function readFileReference(table, lang) {
  const file = TEXT_REFERENCE_FILES[table];
  const path = typeof file === 'function' ? file(lang) : file;
  let reference;
  try {
    reference = await editorRequest('GET', `/api/file?path=${encodeURIComponent(path)}`);
  } catch (err) {
    // La referencia de GlobalText es un archivo nuevo: en una instalación que ya
    // existe no está hasta copiarlo al volumen.  Sin ella se editan las filas
    // que ya tienen traducción.
    if (table === 'globaltext' && /ENOENT/.test(String(err.message))) return [];
    throw err;
  }
  return translations.parseReference(reference.content, table);
}

// Datos extra de los items (Fase 5): Data/Items/NN-nombre.toml, uno por sección.
// Si no hay ninguno (server sin convertir con `mu-data import-items`), el panel
// sigue con los archivos de antes.
async function readItemSections() {
  const names = await editorFileNames(itemExtras.ITEMS_DIR);
  const out = {};
  for (const name of names) {
    const section = itemExtras.fileSection(name);
    if (section < 0) continue;
    const path = `${itemExtras.ITEMS_DIR}/${name}`;
    const text = await readEditorFile(path);
    out[section] = { path, text, items: itemExtras.parseSection(text, name) };
  }
  return out;
}

async function writeItemSection(sections, section, text) {
  const path = sections[section]?.path || itemExtras.sectionPath(section);
  return editorRequest('POST', '/api/file', { path, content: text });
}

function itemNameMap(items) {
  return Object.fromEntries(items.map((item) => [item.key.join(','), item.name]));
}

// Lo que el editor de items custom muestra como "JSON del item" y "JSON del pet",
// armado desde el TOML de la sección.
function extrasToJson(kind, key, item) {
  if (!item) return null;
  if (kind === 'pets') return item.pet ? { item: `${key[0]},${key[1]}`, ...item.pet } : null;
  const out = { item: `${key[0]},${key[1]}` };
  for (const field of ['inventory', 'effects', 'tooltip']) {
    if (item[field] !== undefined) out[field] = item[field];
  }
  return Object.keys(out).length > 1 ? out : null;
}

// Las líneas de tooltip originales salen de los items custom: una entrada
// por línea, con el nombre del item para reconocerla.
async function readTooltipReference() {
  const sections = await readItemSections();
  if (Object.keys(sections).length) {
    const items = await readItemList();
    const nameOf = new Map(items.map((item) => [item.key.join(','), item.name]));
    const out = [];
    for (const section of Object.keys(sections).map(Number).sort((a, b) => a - b)) {
      for (const [index, item] of Object.entries(sections[section].items)) {
        const lines = Array.isArray(item.tooltip) ? item.tooltip : [];
        lines.slice(0, customItems.MAX_TOOLTIP_LINES).forEach((line, n) => {
          const text = typeof line === 'string' ? line : line?.text;
          if (typeof text === 'string' && text !== '') out.push({ key: [section, Number(index), n], name: text, label: nameOf.get(`${section},${index}`) || '' });
        });
      }
    }
    return out;
  }
  const [names, items] = await Promise.all([editorFileNames(customItems.KINDS.items), readItemList()]);
  const nameOf = new Map(items.map((item) => [item.key.join(','), item.name]));
  const out = [];
  for (const file of names.sort()) {
    const key = customItems.keyFromFileName(file);
    if (!key) continue;
    let parsed;
    try {
      const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(customItems.pathFor('items', key))}`);
      parsed = customItems.parseJsonFile(data.content);
    } catch (err) {
      continue;
    }
    const lines = Array.isArray(parsed?.data?.tooltip) ? parsed.data.tooltip : [];
    lines.slice(0, customItems.MAX_TOOLTIP_LINES).forEach((line, n) => {
      const text = typeof line === 'string' ? line : line?.text;
      if (typeof text === 'string' && text !== '') out.push({ key: [key[0], key[1], n], name: text, label: nameOf.get(key.join(',')) || '' });
    });
  }
  return out;
}

app.get('/admin/server-editor/api/texts', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const lang = String(req.query.lang || '');
  const table = String(req.query.table || '');
  if (!translations.isLang(lang) || !translations.isTable(table)) {
    return res.status(400).json({ error: 'Idioma o tabla inválidos' });
  }
  try {
    const { parsed, reference } = await readTextBundle(lang, table);
    return res.json({
      lang,
      table,
      maxBytes: translations.maxBytesFor(table),
      reference,
      translations: parsed.entries.map((entry) => ({ key: entry.key, name: entry.name })),
      errors: parsed.errors
    });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/texts', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const lang = String(req.body?.lang || '');
  const table = String(req.body?.table || '');
  const edits = req.body?.edits;
  if (!translations.isLang(lang) || !translations.isTable(table) || !Array.isArray(edits) || edits.length > 5000) {
    return res.status(400).json({ error: 'Pedido inválido' });
  }
  try {
    const { parsed, reference } = await readTextBundle(lang, table);
    // En Client.txt los %d/%s tienen que ser los del inglés. El inglés mismo no
    // tiene contra qué compararse acá: su referencia es el propio archivo.  En
    // GlobalText.txt, los de la fila original del Text.bmd de ese idioma.
    const byKey = new Map(reference.map((entry) => [entry.key.join('	'), entry.name]));
    const checkFormat = (table === 'client' && lang !== 'Eng') || table === 'globaltext';
    const referenceFor = checkFormat ? (key) => byKey.get(key.join('	')) : undefined;
    const result = translations.applyEdits(parsed, edits, table, { referenceFor });
    if (result.errors) {
      return res.status(400).json({ error: 'Hay textos inválidos', errors: result.errors });
    }
    const content = translations.serializeTranslations(parsed, result.entries, { table, lang });
    const data = await editorRequest('POST', '/api/file', { path: translations.pathFor(lang, table), content });
    return res.json({ ok: true, count: result.entries.length, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// ── Items custom (Data/Custom/Items y Data/Custom/Pets) ──────────────────────
// Un JSON por item, con efectos, pose de inventario y tooltip (items) o con el
// movimiento y las habilidades (pets). Las reglas están en lib/custom-items.js.
async function editorFileNames(directory) {
  try {
    const data = await editorRequest('GET', `/api/list?path=${encodeURIComponent(directory)}`);
    return (data.entries || []).filter((entry) => entry.type === 'file').map((entry) => entry.name);
  } catch (err) {
    // Una carpeta que todavía no existe es una lista vacía.
    if (/ENOENT|no such file|Not a directory/i.test(String(err.message))) return [];
    throw err;
  }
}

async function readItemList() {
  const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Item/Item.txt')}`);
  return customItems.parseItemList(data.content);
}

function customKey(value) {
  const key = String(value || '').split(',').map((n) => Number(n));
  return customItems.validKey(key) ? key : null;
}

app.get('/admin/server-editor/api/custom-items', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const sections = await readItemSections();
    let files;
    if (Object.keys(sections).length) {
      files = { items: [], pets: [] };
      for (const section of Object.keys(sections).map(Number).sort((a, b) => a - b)) {
        for (const index of Object.keys(sections[section].items).map(Number).sort((a, b) => a - b)) {
          const key = [section, index];
          if (extrasToJson('items', key, sections[section].items[index])) files.items.push(key);
          if (extrasToJson('pets', key, sections[section].items[index])) files.pets.push(key);
        }
      }
    } else {
      const [itemFiles, petFiles] = await Promise.all([editorFileNames(customItems.KINDS.items), editorFileNames(customItems.KINDS.pets)]);
      const keys = (names) => names.map(customItems.keyFromFileName).filter(Boolean);
      files = { items: keys(itemFiles), pets: keys(petFiles) };
    }
    const items = await readItemList();
    return res.json({
      items,
      files,
      storage: Object.keys(sections).length ? 'toml' : 'json',
      colors: customItems.TOOLTIP_COLORS,
      maxTooltipLines: customItems.MAX_TOOLTIP_LINES,
      layouts: Array.from({ length: 16 }, (_, section) => itemRows.statColumns(section)),
      prefix: itemRows.PREFIX,
      maxNameBytes: itemRows.MAX_NAME_BYTES
    });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/custom-items/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const kind = String(req.query.kind || '');
  const key = customKey(req.query.key);
  if (!customItems.isKind(kind) || !key) {
    return res.status(400).json({ error: 'Pedido inválido' });
  }
  try {
    const sections = await readItemSections();
    if (Object.keys(sections).length) {
      const data = extrasToJson(kind, key, sections[key[0]]?.items[key[1]]);
      return data ? res.json({ exists: true, header: [], data, hasInnerComments: false }) : res.json({ exists: false });
    }
    let content;
    try {
      content = (await editorRequest('GET', `/api/file?path=${encodeURIComponent(customItems.pathFor(kind, key))}`)).content;
    } catch (err) {
      if (/ENOENT|no such file/i.test(String(err.message))) return res.json({ exists: false });
      throw err;
    }
    const parsed = customItems.parseJsonFile(content);
    if (parsed.error) {
      return res.json({ exists: true, error: parsed.error, raw: content });
    }
    return res.json({ exists: true, header: parsed.header, data: parsed.data, hasInnerComments: parsed.hasInnerComments });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/custom-items/file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const kind = String(req.body?.kind || '');
  const key = customKey(req.body?.key);
  const data = req.body?.data;
  if (!customItems.isKind(kind) || !key || data === null || typeof data !== 'object' || Array.isArray(data)) {
    return res.status(400).json({ error: 'Pedido inválido' });
  }
  try {
    // El archivo se llama como su item: la clave "item" no puede discrepar del nombre.
    const body = { ...data, item: `${key[0]},${key[1]}` };
    let errors;
    if (kind === 'pets') {
      const item = (await readItemList()).find((entry) => entry.key[0] === key[0] && entry.key[1] === key[1]);
      if (!item) return res.status(400).json({ error: 'El item no existe en Item.txt' });
      errors = customItems.validatePetJson(body, { itemSlot: item.slot });
    } else {
      errors = customItems.validateItemJson(body);
    }
    if (errors.length > 0) {
      return res.status(400).json({ error: 'El archivo tiene errores', errors });
    }
    const sections = await readItemSections();
    if (Object.keys(sections).length) {
      const item = { ...(sections[key[0]]?.items[key[1]] || {}) };
      if (kind === 'pets') {
        const { item: _ignored, ...pet } = body;
        item.pet = pet;
      } else {
        for (const field of ['inventory', 'effects', 'tooltip']) {
          if (body[field] !== undefined) item[field] = body[field];
          else delete item[field];
        }
      }
      const names = itemNameMap(await readItemList());
      const text = itemExtras.replaceItem(sections[key[0]]?.text || '', key[0], key[1], item, names[key.join(',')] || '');
      itemExtras.parseSection(text, itemExtras.sectionFileName(key[0]));
      const saved = await writeItemSection(sections, key[0], text);
      return res.json({ ok: true, backups: saved.backups || [] });
    }
    const header = Array.isArray(req.body?.header) ? req.body.header.map(String) : [];
    const saved = await editorRequest('POST', '/api/file', {
      path: customItems.pathFor(kind, key),
      content: customItems.serializeJsonFile(header, body)
    });
    return res.json({ ok: true, backups: saved.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

// Fila de Item.txt: los datos del item y sus columnas custom (comportamiento, carpeta,
// modelo, brillo, modelo puesto y gate).
async function readItemFile() {
  const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Item/Item.txt')}`);
  return { content: data.content, file: itemRows.parseItemFile(data.content) };
}

app.get('/admin/server-editor/api/custom-items/row', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const key = customKey(req.query.key);
  if (!key) {
    return res.status(400).json({ error: 'Pedido inválido' });
  }
  try {
    const { file } = await readItemFile();
    const row = itemRows.findRow(file, key);
    if (!row) return res.status(404).json({ error: 'El item no existe en Item.txt' });
    return res.json({ row: itemRows.rowModel(key[0], row), nextFree: itemRows.nextFreeIndex(file, key[0]) });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/custom-items/row', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const mode = String(req.body?.mode || '');
  const row = req.body?.row;
  if ((mode !== 'add' && mode !== 'edit') || row === null || typeof row !== 'object') {
    return res.status(400).json({ error: 'Pedido inválido' });
  }
  try {
    const { content } = await readItemFile();
    const result = mode === 'add' ? itemRows.addRow(content, row) : itemRows.replaceRow(content, row);
    if (result.errors) {
      return res.status(400).json({ error: 'La fila tiene errores', errors: result.errors });
    }
    const saved = await editorRequest('POST', '/api/file', { path: 'Data/Item/Item.txt', content: result.content });
    return res.json({ ok: true, backups: saved.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/custom-items/delete', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const kind = String(req.body?.kind || '');
  const key = customKey(req.body?.key);
  if (!customItems.isKind(kind) || !key) {
    return res.status(400).json({ error: 'Pedido inválido' });
  }
  try {
    const sections = await readItemSections();
    if (Object.keys(sections).length) {
      const current = sections[key[0]]?.items[key[1]];
      if (!current) return res.json({ ok: true, backups: [] });
      const item = { ...current };
      if (kind === 'pets') delete item.pet;
      else for (const field of ['inventory', 'effects', 'tooltip']) delete item[field];
      const text = itemExtras.replaceItem(sections[key[0]].text, key[0], key[1], item);
      const saved = await writeItemSection(sections, key[0], text);
      return res.json({ ok: true, backups: saved.backups || [] });
    }
    const data = await editorRequest('POST', '/api/delete', { path: customItems.pathFor(kind, key) });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/blacklist', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Util/Blacklist.dat')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/blacklist', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', {
      path: 'Data/Util/Blacklist.dat',
      content
    });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/common', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('GameServer/Data/GameServerInfo - Common.dat')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/common', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', {
      path: 'GameServer/Data/GameServerInfo - Common.dat',
      content
    });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

function getConfigFilePath(kind) {
  switch (String(kind || '').toLowerCase()) {
    case 'command':
      return 'GameServer/Data/GameServerInfo - Command.dat';
    case 'skill':
      return 'GameServer/Data/GameServerInfo - Skill.dat';
    case 'event':
      return 'GameServer/Data/GameServerInfo - Event.dat';
    case 'chaosmix':
      return 'GameServer/Data/GameServerInfo - ChaosMix.dat';
    default:
      return null;
  }
}

function getCustomFilePath(kind) {
  switch (String(kind || '').toLowerCase()) {
    case 'safezone':
      return 'Data/Custom/CustomSafeZone.txt';
    case 'pkfree':
      return 'Data/Custom/CustomPkFree.txt';
    case 'npcmove':
      return 'Data/Custom/CustomNpcMove.txt';
    default:
      return null;
  }
}

app.get('/admin/server-editor/api/config', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const path = getConfigFilePath(req.query?.kind);
  if (!path) {
    return res.status(400).json({ error: 'Config invalida.' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(path)}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/config', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const path = getConfigFilePath(req.query?.kind);
  if (!path) {
    return res.status(400).json({ error: 'Config invalida.' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', { path, content });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/custom', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const kind = String(req.query.kind || '').toLowerCase();
    const filePath = getCustomFilePath(kind);
    if (!filePath) {
      return res.status(400).json({ error: 'Tipo de custom invalido' });
    }
    const { files } = await findZoneTomlFiles();
    if (!files.length) {
      const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(filePath)}`);
      return res.json({ format: 'txt', content: data.content || '' });
    }
    const zones = await readZoneToml(files);
    return res.json({ format: 'toml', content: zonesLib.buildLegacy(kind, zones[kind]) });
  } catch (err) {
    return res.status(zoneErrorStatus(err)).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/custom', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const kind = String(req.query.kind || '').toLowerCase();
    const filePath = getCustomFilePath(kind);
    if (!filePath) {
      return res.status(400).json({ error: 'Tipo de custom invalido' });
    }
    const content = String(req.body?.content ?? '');
    const { files, folders } = await findZoneTomlFiles();
    if (!files.length) {
      const data = await editorRequest('POST', '/api/file', { path: filePath, content });
      return res.json({ ok: true, format: 'txt', backups: data.backups || [] });
    }
    // Sólo cambia la lista de `kind`; las otras dos quedan como están.
    const zones = await readZoneToml(files);
    zones[kind] = zonesLib.parseLegacy(kind, content);
    const written = await writeZoneToml(zones, files, folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(zoneErrorStatus(err)).json({ error: err.message });
  }
});

// Pasa los tres .txt de Data/Custom a un Zones.toml por mapa. No borra los .txt
// (quedan como respaldo); desde ahí el GameServer usa los TOML.
app.post('/admin/server-editor/api/custom/convert', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files, folders } = await findZoneTomlFiles();
    if (files.length) {
      return res.status(409).json({ error: 'Las zonas ya están en formato por mapa.' });
    }
    const zones = {};
    for (const kind of zonesLib.KINDS) {
      const text = await readEditorFile(getCustomFilePath(kind)).catch(() => '');
      zones[kind] = zonesLib.parseLegacy(kind, text);
    }
    const written = await writeZoneToml(zones, [], folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(zoneErrorStatus(err)).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/monster-file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Monster/Monster.txt')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/monster-file', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', {
      path: 'Data/Monster/Monster.txt',
      content
    });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

function getItemBasePath(kind) {
  switch (String(kind || '').toLowerCase()) {
    case 'item':
      return 'Data/Item/Item.txt';
    case 'value':
      return 'Data/Item/ItemValue.txt';
    case 'stack':
      return 'Data/Item/ItemStack.txt';
    default:
      return null;
  }
}

app.get('/admin/server-editor/api/items-base', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const path = getItemBasePath(req.query?.kind);
  if (!path) {
    return res.status(400).json({ error: 'Tipo invalido.' });
  }
  try {
    const kind = String(req.query.kind).toLowerCase();
    if (kind !== 'item') {
      // Con Data/Items el precio y el apilado viven en el TOML de cada sección;
      // el editor sigue viendo la tabla de siempre.
      const sections = await readItemSections();
      if (Object.keys(sections).length) {
        const items = Object.fromEntries(Object.entries(sections).map(([section, data]) => [section, data.items]));
        return res.json({ format: 'toml', content: itemExtras.buildRows(kind, items, itemNameMap(await readItemList())) });
      }
    }
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(path)}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/items-base', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const path = getItemBasePath(req.query?.kind);
  if (!path) {
    return res.status(400).json({ error: 'Tipo invalido.' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const kind = String(req.query.kind).toLowerCase();
    if (kind !== 'item') {
      const sections = await readItemSections();
      if (Object.keys(sections).length) {
        const files = Object.fromEntries(Object.entries(sections).map(([section, data]) => [section, data.text]));
        const changed = itemExtras.applyRows(kind, itemExtras.parseRows(kind, content), files, itemNameMap(await readItemList()));
        const backups = [];
        for (const [section, text] of Object.entries(changed)) {
          const saved = await writeItemSection(sections, Number(section), text);
          backups.push(...(saved.backups || []));
        }
        return res.json({ ok: true, backups });
      }
    }
    const data = await editorRequest('POST', '/api/file', { path, content });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/drop', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files } = await findDropTomlFiles();
    if (!files.length) {
      return res.json({ format: 'txt', content: await readEditorFile(ITEM_DROP_TXT) });
    }
    const loaded = await Promise.all(files.map(async (f) => ({ ...f, content: await readEditorFile(f.path) })));
    return res.json({ format: 'toml', files: files.map((f) => f.path), content: dropsLib.buildLegacy(dropsLib.parseToml(loaded)) });
  } catch (err) {
    return res.status(dropErrorStatus(err)).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/drop', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const { files, folders } = await findDropTomlFiles();
    if (!files.length) {
      const data = await editorRequest('POST', '/api/file', { path: ITEM_DROP_TXT, content });
      return res.json({ ok: true, format: 'txt', backups: data.backups || [] });
    }
    const written = await writeDropToml(dropsLib.parseLegacy(content), files, folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(dropErrorStatus(err)).json({ error: err.message });
  }
});

// Pasa ItemDrop.txt a Items/Drops.toml y un Drops.toml por mapa. No borra el
// .txt (queda como respaldo); desde ahí el GameServer usa los TOML.
app.post('/admin/server-editor/api/drop/convert', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const { files, folders } = await findDropTomlFiles();
    if (files.length) {
      return res.status(409).json({ error: 'Los drops ya están en formato por mapa.' });
    }
    const written = await writeDropToml(dropsLib.parseLegacy(await readEditorFile(ITEM_DROP_TXT)), [], folders);
    return res.json({ ok: true, format: 'toml', ...written });
  } catch (err) {
    return res.status(dropErrorStatus(err)).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/item-option-rate', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent('Data/Item/ItemOptionRate.txt')}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

function getResetExpPath(kind) {
  switch (String(kind || '').toLowerCase()) {
    case 'reset':
      return 'Data/Util/ResetTable.txt';
    case 'experience':
      return 'Data/Util/ExperienceTable.txt';
    default:
      return null;
  }
}

app.get('/admin/server-editor/api/reset-exp', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const path = getResetExpPath(req.query?.kind);
  if (!path) {
    return res.status(400).json({ error: 'Tipo invalido.' });
  }
  try {
    const data = await editorRequest('GET', `/api/file?path=${encodeURIComponent(path)}`);
    return res.json({ content: data.content || '' });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.post('/admin/server-editor/api/reset-exp', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const path = getResetExpPath(req.query?.kind);
  if (!path) {
    return res.status(400).json({ error: 'Tipo invalido.' });
  }
  try {
    const content = String(req.body?.content ?? '');
    const data = await editorRequest('POST', '/api/file', { path, content });
    return res.json({ ok: true, backups: data.backups || [] });
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/server-editor/api/characters', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  const account = String(req.query?.account || '').trim();
  if (!account) {
    return res.status(400).json({ error: 'Cuenta requerida.' });
  }
  try {
    const [rows] = await pool.query(
      'SELECT Name FROM `Character` WHERE AccountID = ? ORDER BY Name ASC',
      [account]
    );
    const characters = rows.map((row) => row.Name);
    return res.json({ characters });
  } catch (err) {
    return res.status(500).json({ error: 'No se pudieron cargar los personajes.' });
  }
});

app.get('/admin/server-editor/api/accounts', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const q = String(req.query?.q || '').trim();
    let rows;
    if (q) {
      const like = `%${q}%`;
      [rows] = await pool.query(
        'SELECT memb___id FROM MEMB_INFO WHERE memb___id LIKE ? ORDER BY memb___id ASC LIMIT 200',
        [like]
      );
    } else {
      [rows] = await pool.query(
        'SELECT memb___id FROM MEMB_INFO ORDER BY memb___id ASC LIMIT 200'
      );
    }
    const accounts = rows.map((row) => row.memb___id);
    return res.json({ accounts });
  } catch (err) {
    return res.status(500).json({ error: 'No se pudieron cargar las cuentas.' });
  }
});

app.post('/admin/server-editor/api/reload', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!editorEnabled) {
    return res.status(503).json({ error: 'Editor disabled' });
  }
  try {
    const target = String(req.body?.target || '').toLowerCase();
    const data = await editorRequest('POST', '/api/reload', { target });
    return res.json(data);
  } catch (err) {
    return res.status(err.status || 502).json({ error: err.message });
  }
});

app.get('/admin/accounts/new', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_account_new', {
    error: null,
    form: {
      account: '',
      name: '',
      email: '',
      code: '',
      accountLevel: 0,
      accountExpire: '',
      blocked: false,
      blockExpire: ''
    }
  });
});

app.post('/admin/accounts/new', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const account = String(req.body.account || '').trim();
  const password = String(req.body.password || '');
  const confirm = String(req.body.confirm || '');
  const name = String(req.body.name || '').trim();
  const email = String(req.body.email || '').trim();
  const code = String(req.body.code || '').trim();
  const accountLevelField = parseIntField(req.body.account_level, { min: 0, max: 3 });
  const blocked = req.body.blocked === '1' || req.body.blocked === 'on';
  const accountExpire = parseDateTimeInput(req.body.account_expire);
  const blockExpire = parseDateTimeInput(req.body.block_expire);

  const form = {
    account,
    name,
    email,
    code,
    accountLevel: accountLevelField.ok ? accountLevelField.value : 0,
    accountExpire: accountExpire.ok ? (accountExpire.value ? String(req.body.account_expire || '') : '') : String(req.body.account_expire || ''),
    blocked,
    blockExpire: blockExpire.ok ? (blockExpire.value ? String(req.body.block_expire || '') : '') : String(req.body.block_expire || '')
  };

  if (!validateAccountId(account)) {
    return res.render('admin_account_new', { error: 'El usuario debe tener 4-10 caracteres (letras, numeros o _).', form });
  }
  if (!validatePassword(password) || password !== confirm) {
    return res.render('admin_account_new', { error: 'La contrasena debe tener 4-10 caracteres y coincidir.', form });
  }
  if (!validateName(name)) {
    return res.render('admin_account_new', { error: 'El nombre debe tener 4-10 caracteres (letras, numeros o _).', form });
  }
  if (!validateCode(code)) {
    return res.render('admin_account_new', { error: 'El codigo debe tener 18 numeros.', form });
  }
  if (!validateEmail(email)) {
    return res.render('admin_account_new', { error: 'El email no es valido.', form });
  }
  if (!accountLevelField.ok) {
    return res.render('admin_account_new', { error: 'Account Level invalido (0-3).', form });
  }
  if (!accountExpire.ok) {
    return res.render('admin_account_new', { error: 'Fecha de expiracion invalida.', form });
  }
  if (blocked && !blockExpire.ok) {
    return res.render('admin_account_new', { error: 'Fecha de bloqueo invalida.', form });
  }
  if (blocked && !blockExpire.value) {
    return res.render('admin_account_new', { error: 'Debes indicar fecha de bloqueo.', form });
  }

  const conn = await pool.getConnection();
  try {
    await conn.beginTransaction();
    const [existing] = await conn.query('SELECT memb___id FROM MEMB_INFO WHERE memb___id = ? LIMIT 1', [account]);
    if (existing.length > 0) {
      await conn.rollback();
      return res.render('admin_account_new', { error: 'La cuenta ya existe.', form });
    }

    const accountExpireValue = accountExpire.value ? accountExpire.value : new Date();
    const blockExpireValue = blocked ? blockExpire.value : '1900-01-01 00:00:00';

    const storedPassword = await accountPassword.make(password, passwordColumnWide);
    await conn.query(
      `INSERT INTO MEMB_INFO
       (memb___id, memb__pwd, memb_name, mail_addr, sno__numb, AccountLevel, AccountExpireDate, bloc_code, Bloc_Expire)
       VALUES (?, ${storedPassword.sql}, ?, ?, ?, ?, ?, ?, ?)`,
      [account, storedPassword.value, name, email || null, code, accountLevelField.value, accountExpireValue, blocked ? 1 : 0, blockExpireValue]
    );

    await conn.query(
      'INSERT INTO MEMB_STAT (memb___id, ConnectStat) VALUES (?, 0) ON DUPLICATE KEY UPDATE ConnectStat = VALUES(ConnectStat)',
      [account]
    );

    await conn.query(
      'INSERT INTO AccountCharacter (Id) VALUES (?) ON DUPLICATE KEY UPDATE Id = VALUES(Id)',
      [account]
    );

    await conn.commit();
    return res.redirect(`/admin/accounts/${encodeURIComponent(account)}?ok=${encodeURIComponent('Cuenta creada')}`);
  } catch {
    await conn.rollback();
    return res.render('admin_account_new', { error: 'No se pudo crear la cuenta.', form });
  } finally {
    conn.release();
  }
});

app.get('/admin/accounts/:id', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;

  const [rows] = await pool.query(
    'SELECT memb___id, memb_name, mail_addr, sno__numb, AccountLevel, AccountExpireDate, bloc_code, Bloc_Expire FROM MEMB_INFO WHERE memb___id = ? LIMIT 1',
    [accountId]
  );
  if (rows.length === 0) {
    return res.redirect('/admin/accounts?err=Cuenta no encontrada.');
  }

  const [chars] = await pool.query(
    'SELECT Name, cLevel, ResetCount, GrandResetCount, Class, CtlCode, MapNumber FROM `Character` WHERE AccountID = ? ORDER BY Name',
    [accountId]
  );
  const characters = chars.map((row) => ({
    ...row,
    ClassName: getClassName(row.Class),
    MapName: getMapName(row.MapNumber)
  }));

  const [warehouseRows] = await pool.query(
    'SELECT Money, pw, Items FROM warehouse WHERE AccountID = ? LIMIT 1',
    [accountId]
  );
  const warehouse = warehouseRows[0]
    ? {
        Money: warehouseRows[0].Money ?? 0,
        pw: warehouseRows[0].pw ?? 0,
        itemsBytes: warehouseRows[0].Items ? warehouseRows[0].Items.length : 0
      }
    : null;

  const account = {
    ...rows[0],
    AccountExpireLocal: formatDateTimeLocal(rows[0].AccountExpireDate),
    BlocExpireLocal: formatDateTimeLocal(rows[0].Bloc_Expire),
    blocked: String(rows[0].bloc_code) === '1'
  };

  const [statRows] = await pool.query(
    `SELECT S.ConnectStat, S.ServerName, S.IP, S.ConnectTM, S.DisConnectTM, wp.ip AS SiteIP
     FROM MEMB_STAT S
     LEFT JOIN web_public_ip wp ON wp.account_id = S.memb___id
     WHERE S.memb___id = ? LIMIT 1`,
    [accountId]
  );
  const stat = statRows[0]
    ? {
        ...statRows[0],
        displayIp: visibleGameIp(statRows[0].IP, statRows[0].SiteIP),
        ConnectLocal: formatDateTimeLocal(statRows[0].ConnectTM),
        DisconnectLocal: formatDateTimeLocal(statRows[0].DisConnectTM)
      }
    : null;

  const [sourceRows] = await pool.query(
    'SELECT channel, source, medium, campaign, landing_path, referrer_host, captured_at FROM web_account_source WHERE account_id = ? LIMIT 1',
    [accountId]
  );
  const source = presentSource(sourceRows[0], res.locals.locale);

  res.render('admin_account_edit', { account, stat, characters, warehouse, notice, error, source, acquisitionEnabled });
});

app.post('/admin/accounts/:id', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const password = String(req.body.password || '');
  const confirm = String(req.body.confirm || '');
  const name = String(req.body.name || '').trim();
  const email = String(req.body.email || '').trim();
  const code = String(req.body.code || '').trim();
  const accountLevelField = parseIntField(req.body.account_level, { min: 0, max: 3 });
  const blocked = req.body.blocked === '1' || req.body.blocked === 'on';
  const accountExpire = parseDateTimeInput(req.body.account_expire);
  const blockExpire = parseDateTimeInput(req.body.block_expire);

  const [rows] = await pool.query(
    'SELECT memb___id, memb_name, mail_addr, sno__numb, AccountLevel, AccountExpireDate, bloc_code, Bloc_Expire FROM MEMB_INFO WHERE memb___id = ? LIMIT 1',
    [accountId]
  );
  if (rows.length === 0) {
    return res.redirect('/admin/accounts?err=Cuenta no encontrada.');
  }

  const offline = await ensureAccountOffline(accountId);
  if (!offline) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('La cuenta esta en linea. Desconectala para editar.')}`);
  }

  if (!validateName(name)) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Nombre invalido (4-10, letras/numeros/_).')}`);
  }
  if (!validateCode(code)) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Codigo invalido (18 numeros).')}`);
  }
  if (!validateEmail(email)) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Email invalido.')}`);
  }
  if (!accountLevelField.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Account Level invalido (0-3).')}`);
  }
  if (password) {
    if (!validatePassword(password) || password !== confirm) {
      return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Contrasena invalida o no coincide.')}`);
    }
  }
  if (!accountExpire.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Fecha de expiracion invalida.')}`);
  }
  if (blocked && !blockExpire.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Fecha de bloqueo invalida.')}`);
  }
  if (blocked && !blockExpire.value) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Debes indicar fecha de bloqueo.')}`);
  }

  const fields = [
    'memb_name = ?',
    'mail_addr = ?',
    'sno__numb = ?',
    'AccountLevel = ?',
    'AccountExpireDate = ?',
    'bloc_code = ?',
    'Bloc_Expire = ?'
  ];
  const params = [
    name,
    email || null,
    code,
    accountLevelField.value,
    accountExpire.value ? accountExpire.value : rows[0].AccountExpireDate,
    blocked ? 1 : 0,
    blocked ? blockExpire.value : '1900-01-01 00:00:00'
  ];

  if (password) {
    const storedPassword = await accountPassword.make(password, passwordColumnWide);
    fields.push(`memb__pwd = ${storedPassword.sql}`);
    params.push(storedPassword.value);
  }

  params.push(accountId);

  await pool.query(`UPDATE MEMB_INFO SET ${fields.join(', ')} WHERE memb___id = ?`, params);

  return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?ok=${encodeURIComponent('Cuenta actualizada')}`);
});

app.get('/admin/accounts/:id/characters/:name', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const charName = String(req.params.name || '').trim();
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;

  const [rows] = await pool.query(
    `SELECT Name, AccountID, cLevel, ResetCount, GrandResetCount, Class, CtlCode,
            LevelUpPoint, Strength, Dexterity, Vitality, Energy, Money, MapNumber, MapPosX, MapPosY, MapDir
     FROM \`Character\`
     WHERE AccountID = ? AND Name = ?
     LIMIT 1`,
    [accountId, charName]
  );
  if (rows.length === 0) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Personaje no encontrado.')}`);
  }

  const character = {
    ...rows[0],
    cLevel: rows[0].cLevel ?? 1,
    ResetCount: rows[0].ResetCount ?? 0,
    GrandResetCount: rows[0].GrandResetCount ?? 0,
    Class: rows[0].Class ?? 0,
    CtlCode: rows[0].CtlCode ?? 0,
    LevelUpPoint: rows[0].LevelUpPoint ?? 0,
    Strength: rows[0].Strength ?? 0,
    Dexterity: rows[0].Dexterity ?? 0,
    Vitality: rows[0].Vitality ?? 0,
    Energy: rows[0].Energy ?? 0,
    Money: rows[0].Money ?? 0,
    MapNumber: rows[0].MapNumber ?? 0,
    MapPosX: rows[0].MapPosX ?? 0,
    MapPosY: rows[0].MapPosY ?? 0,
    MapDir: rows[0].MapDir ?? 0
  };
  const classOptions = buildOptionsFromMap(CLASS_NAMES);
  const mapOptions = buildOptionsFromMap(MAP_NAMES);
  const typeOptions = [
    { value: 0, label: 'Player' },
    { value: 1, label: 'Banned' },
    { value: 32, label: 'GameMaster' }
  ];

  if (!CLASS_NAMES[character.Class]) {
    classOptions.unshift({ value: character.Class, label: `Clase ${character.Class}` });
  }
  if (!MAP_NAMES[character.MapNumber]) {
    mapOptions.unshift({ value: character.MapNumber, label: `Mapa ${character.MapNumber}` });
  }

  res.render('admin_character_edit', {
    accountId,
    character,
    classOptions,
    mapOptions,
    typeOptions,
    notice,
    error
  });
});

app.get('/admin/accounts/:id/characters/:name/inventory', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const charName = String(req.params.name || '').trim();
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;

  const [rows] = await pool.query(
    'SELECT Inventory FROM `Character` WHERE AccountID = ? AND Name = ? LIMIT 1',
    [accountId, charName]
  );
  if (rows.length === 0) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Personaje no encontrado.')}`);
  }

  const inventoryHex = bufferToHex(rows[0].Inventory, INVENTORY_EDIT_BYTES);
  const offline = await ensureAccountOffline(accountId);

  res.render('admin_inventory_edit', {
    accountId,
    charName,
    inventoryHex,
    offline,
    notice,
    error
  });
});

app.post('/admin/accounts/:id/characters/:name/inventory', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const charName = String(req.params.name || '').trim();

  const offline = await ensureAccountOffline(accountId);
  if (!offline) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/characters/${encodeURIComponent(charName)}/inventory?err=${encodeURIComponent('La cuenta esta en linea. Desconectala para editar.')}`);
  }

  const [rows] = await pool.query(
    'SELECT Name, Inventory FROM `Character` WHERE AccountID = ? AND Name = ? LIMIT 1',
    [accountId, charName]
  );
  if (rows.length === 0) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Personaje no encontrado.')}`);
  }

  const parsed = normalizeHexInput(req.body.inventory_hex, INVENTORY_EDIT_BYTES);
  if (!parsed.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/characters/${encodeURIComponent(charName)}/inventory?err=${encodeURIComponent(parsed.error || 'Hex invalido.')}`);
  }

  await applySerialsIfNeeded(parsed.buffer);

  // La tienda personal (0.98) no se edita acá: se conserva lo guardado.
  let inventory = parsed.buffer;
  if (INVENTORY_BYTES > INVENTORY_EDIT_BYTES) {
    const tail = Buffer.alloc(INVENTORY_BYTES - INVENTORY_EDIT_BYTES, 0xFF);
    const saved = rows[0].Inventory ? Buffer.from(rows[0].Inventory) : null;
    if (saved && saved.length > INVENTORY_EDIT_BYTES) saved.copy(tail, 0, INVENTORY_EDIT_BYTES, Math.min(saved.length, INVENTORY_BYTES));
    inventory = Buffer.concat([parsed.buffer, tail]);
  }

  await pool.query(
    'UPDATE `Character` SET Inventory = ? WHERE AccountID = ? AND Name = ?',
    [inventory, accountId, charName]
  );

  return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/characters/${encodeURIComponent(charName)}/inventory?ok=${encodeURIComponent('Inventario actualizado')}`);
});

app.post('/admin/accounts/:id/characters/:name', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const charName = String(req.params.name || '').trim();

  const offline = await ensureAccountOffline(accountId);
  if (!offline) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/characters/${encodeURIComponent(charName)}?err=${encodeURIComponent('La cuenta esta en linea. Desconectala para editar.')}`);
  }

  const [rows] = await pool.query(
    'SELECT Name FROM `Character` WHERE AccountID = ? AND Name = ? LIMIT 1',
    [accountId, charName]
  );
  if (rows.length === 0) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}?err=${encodeURIComponent('Personaje no encontrado.')}`);
  }

  const level = parseIntField(req.body.level, { min: 1, max: 2147483647 });
  const reset = parseIntField(req.body.reset, { min: 0, max: 2147483647 });
  const grandReset = parseIntField(req.body.grand_reset, { min: 0, max: 2147483647 });
  const classId = parseIntField(req.body.class_id, { min: 0, max: 255 });
  const ctlCode = parseIntField(req.body.ctl_code, { min: 0, max: 255 });
  const points = parseIntField(req.body.points, { min: 0, max: 2147483647 });
  const strength = parseIntField(req.body.strength, { min: 0, max: 2147483647 });
  const dexterity = parseIntField(req.body.dexterity, { min: 0, max: 2147483647 });
  const vitality = parseIntField(req.body.vitality, { min: 0, max: 2147483647 });
  const energy = parseIntField(req.body.energy, { min: 0, max: 2147483647 });
  const money = parseIntField(req.body.money, { min: 0, max: 2147483647 });
  const mapNumber = parseIntField(req.body.map_number, { min: 0, max: 255 });
  const posX = parseIntField(req.body.pos_x, { min: 0, max: 255 });
  const posY = parseIntField(req.body.pos_y, { min: 0, max: 255 });
  const mapDir = parseIntField(req.body.map_dir, { min: 0, max: 255 });

  if (!level.ok || !reset.ok || !grandReset.ok || !classId.ok || !ctlCode.ok || !points.ok || !strength.ok || !dexterity.ok || !vitality.ok || !energy.ok || !money.ok || !mapNumber.ok || !posX.ok || !posY.ok || !mapDir.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/characters/${encodeURIComponent(charName)}?err=${encodeURIComponent('Hay valores invalidos.')}`);
  }

  await pool.query(
    `UPDATE \`Character\`
     SET cLevel = ?, ResetCount = ?, GrandResetCount = ?, Class = ?, CtlCode = ?,
         LevelUpPoint = ?, Strength = ?, Dexterity = ?, Vitality = ?, Energy = ?,
         Money = ?, MapNumber = ?, MapPosX = ?, MapPosY = ?, MapDir = ?
     WHERE AccountID = ? AND Name = ?`,
    [
      level.value,
      reset.value,
      grandReset.value,
      classId.value,
      ctlCode.value,
      points.value,
      strength.value,
      dexterity.value,
      vitality.value,
      energy.value,
      money.value,
      mapNumber.value,
      posX.value,
      posY.value,
      mapDir.value,
      accountId,
      charName
    ]
  );

  return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/characters/${encodeURIComponent(charName)}?ok=${encodeURIComponent('Personaje actualizado')}`);
});

app.get('/admin/accounts/:id/warehouse', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;

  const [rows] = await pool.query(
    'SELECT Money, pw, Items FROM warehouse WHERE AccountID = ? LIMIT 1',
    [accountId]
  );

  const warehouse = rows[0]
    ? {
        Money: rows[0].Money ?? 0,
        pw: rows[0].pw ?? 0,
        ItemsHex: bufferToHex(rows[0].Items, 1200)
      }
    : {
        Money: 0,
        pw: 0,
        ItemsHex: ''
      };

  res.render('admin_warehouse_edit', { accountId, warehouse, notice, error });
});

app.get('/admin/accounts/:id/warehouse/editor', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const notice = req.query.ok ? { type: 'success', text: decodeURIComponent(String(req.query.ok)) } : null;
  const error = req.query.err ? { type: 'danger', text: decodeURIComponent(String(req.query.err)) } : null;

  const [rows] = await pool.query(
    'SELECT Items FROM warehouse WHERE AccountID = ? LIMIT 1',
    [accountId]
  );

  const itemsHex = rows[0] ? bufferToHex(rows[0].Items, 1200) : bufferToHex(Buffer.alloc(1200, 0xff), 1200);
  const offline = await ensureAccountOffline(accountId);

  res.render('admin_warehouse_graphic', {
    accountId,
    itemsHex,
    offline,
    notice,
    error
  });
});

app.post('/admin/accounts/:id/warehouse/editor', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();

  const offline = await ensureAccountOffline(accountId);
  if (!offline) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse/editor?err=${encodeURIComponent('La cuenta esta en linea. Desconectala para editar.')}`);
  }

  const parsed = normalizeHexInput(req.body.items_hex, 1200);
  if (!parsed.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse/editor?err=${encodeURIComponent(parsed.error || 'Hex invalido.')}`);
  }

  await applySerialsIfNeeded(parsed.buffer);

  await pool.query(
    `INSERT INTO warehouse (AccountID, Items, Money, pw)
     VALUES (?, ?, 0, 0)
     ON DUPLICATE KEY UPDATE Items = VALUES(Items)`,
    [accountId, parsed.buffer]
  );

  return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse/editor?ok=${encodeURIComponent('Baul actualizado')}`);
});

app.get('/admin/item-defs.json', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const { defs, source } = await getItemDefs();
  res.json({ items: defs, source });
});

app.post('/admin/accounts/:id/warehouse', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const accountId = String(req.params.id || '').trim();
  const action = String(req.body.action || 'save').toLowerCase();

  const offline = await ensureAccountOffline(accountId);
  if (!offline) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse?err=${encodeURIComponent('La cuenta esta en linea. Desconectala para editar.')}`);
  }

  const money = parseIntField(req.body.money, { min: 0, max: 2147483647 });
  const pw = parseIntField(req.body.pw, { min: 0, max: 65535 });
  if (!money.ok || !pw.ok) {
    return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse?err=${encodeURIComponent('Zen o password invalidos.')}`);
  }

  let itemsBuffer = null;
  let finalMoney = money.value;
  let finalPw = pw.value;

  if (action === 'clear') {
    itemsBuffer = Buffer.alloc(1200, 0xff);
    finalMoney = 0;
  } else {
    const parsed = normalizeHexInput(req.body.items_hex, 1200);
    if (!parsed.ok) {
      return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse?err=${encodeURIComponent(parsed.error || 'Hex invalido.')}`);
    }
    itemsBuffer = parsed.buffer;
  }

  await pool.query(
    `INSERT INTO warehouse (AccountID, Items, Money, pw)
     VALUES (?, ?, ?, ?)
     ON DUPLICATE KEY UPDATE Items = VALUES(Items), Money = VALUES(Money), pw = VALUES(pw)`,
    [accountId, itemsBuffer, finalMoney, finalPw]
  );

  const message = action === 'clear' ? 'Baul vaciado' : 'Baul actualizado';
  return res.redirect(`/admin/accounts/${encodeURIComponent(accountId)}/warehouse?ok=${encodeURIComponent(message)}`);
});

// Cartas del admin (0.98): van directo a FriendMail, con un regalo opcional
// (zen y una caja).  No hace falta el editor ni el GameServer: el jugador las
// ve al entrar al mundo.  lib/admin-mail.js.
const adminMailEnabled = muVersion.atLeast(muVersion.MU_VERSION_098);

async function renderAdminMail(res, { form = {}, notice = null, errors = [] } = {}) {
  let ready = true;
  let sends = [];
  let photoCharacters = [];
  try {
    ready = await adminMail.hasGiftColumns(pool);
    sends = await adminMail.recentSends(pool);
    photoCharacters = await adminMail.photoCharacters(pool);
  } catch (err) {
    console.error('Error en las cartas del admin:', err);
    ready = false;
  }
  res.render('admin_mail', {
    form,
    notice,
    errors,
    ready,
    sends,
    giftItems: adminMail.GIFT_ITEMS,
    photoCharacters,
    photoPoses: adminMail.PHOTO_POSES,
    photoZooms: adminMail.PHOTO_ZOOMS,
    photoDefaultZoom: adminMail.PHOTO_DEFAULT_ZOOM,
    limits: {
      subject: adminMail.MAX_SUBJECT_BYTES,
      body: adminMail.MAX_BODY_BYTES,
      zen: adminMail.MAX_MONEY,
      recipients: adminMail.MAX_RECIPIENTS
    },
    defaultSender: adminMail.DEFAULT_SENDER
  });
}

app.get('/admin/mail', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!adminMailEnabled) return res.redirect('/admin/news');
  await renderAdminMail(res);
});

app.post('/admin/mail', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  if (!adminMailEnabled) return res.redirect('/admin/news');
  const form = {
    mode: req.body.mode === 'all' ? 'all' : 'list',
    names: String(req.body.names || ''),
    sender: String(req.body.sender || ''),
    subject: String(req.body.subject || ''),
    body: String(req.body.body || ''),
    zen: String(req.body.zen || ''),
    item: String(req.body.item || ''),
    photo: String(req.body.photo || ''),
    pose: String(req.body.pose || '0'),
    angle: String(req.body.angle || '0'),
    zoom: String(req.body.zoom ?? '')
  };
  const { mail, errors } = adminMail.validateMail(form);
  if (errors.length) return renderAdminMail(res, { form, errors });
  if (form.mode === 'all' && req.body.confirm_all !== '1') {
    return renderAdminMail(res, { form, errors: ['Para mandarla a todos los personajes tildá la confirmación.'] });
  }
  try {
    if (!(await adminMail.hasGiftColumns(pool))) {
      return renderAdminMail(res, { form, errors: ['La tabla de cartas no está lista: arrancá una vez el DataServer de la 0.98.'] });
    }
    const result = await adminMail.sendMail(pool, mail, req.session.admin && req.session.admin.username);
    if (result.noPhoto) {
      return renderAdminMail(res, { form, errors: [`${result.noPhoto} todavía no tiene foto: entrá al juego con ese personaje y salí para que se grabe. No se mandó ninguna carta.`] });
    }
    if (result.missing.length) {
      return renderAdminMail(res, { form, errors: [`No existen estos personajes: ${result.missing.join(', ')}. No se mandó ninguna carta.`] });
    }
    return renderAdminMail(res, { notice: `Carta enviada a ${result.sent} personaje(s).` });
  } catch (err) {
    console.error('Error mandando la carta del admin:', err);
    return renderAdminMail(res, { form, errors: ['No se pudo mandar la carta.'] });
  }
});

app.get('/admin/news', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const [news] = await pool.query('SELECT id, title, published, created_at FROM web_news ORDER BY created_at DESC');
  res.render('admin_news', { news });
});

app.get('/admin/news/new', requireAdmin, requireAdminPasswordChange, (req, res) => {
  res.render('admin_news_form', { item: null, error: null });
});

app.post('/admin/news/new', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const { title, body, published, allow_html, hide_title } = req.body;
  if (!title || !body) return res.render('admin_news_form', { item: null, error: 'Titulo y contenido son obligatorios.' });
  const allowHtml = allow_html === '1' || allow_html === 'on';
  const safeBody = sanitizeNewsBody(body, allowHtml);
  const hideTitle = hide_title === '1' || hide_title === 'on';
  await pool.query(
    'INSERT INTO web_news (title, body, body_is_html, hide_title, published) VALUES (?, ?, ?, ?, ?)',
    [title, safeBody, allowHtml ? 1 : 0, hideTitle ? 1 : 0, published ? 1 : 0]
  );
  res.redirect('/admin/news');
});

app.get('/admin/news/:id/edit', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const [rows] = await pool.query('SELECT id, title, body, body_is_html, hide_title, published FROM web_news WHERE id = ? LIMIT 1', [req.params.id]);
  if (rows.length === 0) return res.redirect('/admin/news');
  const item = rows[0];
  if (!item.body_is_html) {
    const withNewLines = String(item.body || '').replace(new RegExp('<br\\s*/?>', 'gi'), '\n');
    item.body = stripHtml(withNewLines);
  }
  res.render('admin_news_form', { item, error: null });
});

app.post('/admin/news/:id/edit', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  const { title, body, published, allow_html, hide_title } = req.body;
  if (!title || !body) {
    return res.render('admin_news_form', {
      item: {
        id: req.params.id,
        title,
        body,
        published,
        body_is_html: allow_html === '1' || allow_html === 'on' ? 1 : 0,
        hide_title: hide_title === '1' || hide_title === 'on' ? 1 : 0
      },
      error: 'Titulo y contenido son obligatorios.'
    });
  }
  const allowHtml = allow_html === '1' || allow_html === 'on';
  const safeBody = sanitizeNewsBody(body, allowHtml);
  const hideTitle = hide_title === '1' || hide_title === 'on';
  await pool.query(
    'UPDATE web_news SET title = ?, body = ?, body_is_html = ?, hide_title = ?, published = ? WHERE id = ?',
    [title, safeBody, allowHtml ? 1 : 0, hideTitle ? 1 : 0, published ? 1 : 0, req.params.id]
  );
  res.redirect('/admin/news');
});

app.post('/admin/news/:id/delete', requireAdmin, requireAdminPasswordChange, async (req, res) => {
  await pool.query('DELETE FROM web_news WHERE id = ?', [req.params.id]);
  res.redirect('/admin/news');
});

app.use(errorPage);

ensureSchema()
  .then(() => {
    const server = app.listen(Number(WEB_PORT), () => {
      console.log(`mu-web listening on ${WEB_PORT}`);
    });
    // Versión web del cliente: WebSocket del navegador <-> TCP del server.
    playGateway.attach(server, { trustProxy: trustProxyEnabled });
  })
  .catch((err) => {
    console.error('Failed to start mu-web', err);
    process.exit(1);
  });
