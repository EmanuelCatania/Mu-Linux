'use strict';

// Contraseña secundaria de la cuenta (tabla MEMB_SECURITY, la misma que usa el
// JoinServer: Source/MuServer/JoinServer/AccountSecurity.cpp).
//
// Tres modos: 0 sin secundaria, 1 una contraseña propia (se guarda su hash
// bcrypt) y 2 una app autenticadora (se guarda el secreto TOTP en base32).
// Dentro del juego la secundaria desbloquea las acciones que mueven cosas de
// valor; acá protege el cambio de contraseña y, en modo app, el ingreso.

const crypto = require('crypto');
const bcrypt = require('bcryptjs');

const MODE_NONE = 0;
const MODE_PASSWORD = 1;
const MODE_APP = 2;

const SECRET_BYTES = 20;
const STEP_SECONDS = 30;
const DIGITS = 6;
const COST = 10;
const MAX_TRIES = 5;
const LOCK_MS = 5 * 60 * 1000;

const ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';

// --- TOTP (RFC 6238, HMAC-SHA1, 6 dígitos, pasos de 30 segundos) ------------

function encodeSecret(bytes) {
  let bits = 0;
  let value = 0;
  let out = '';
  for (const byte of bytes) {
    value = (value << 8) | byte;
    bits += 8;
    while (bits >= 5) {
      out += ALPHABET[(value >>> (bits - 5)) & 31];
      bits -= 5;
    }
  }
  if (bits > 0) out += ALPHABET[(value << (5 - bits)) & 31];
  return out;
}

function decodeSecret(text) {
  const clean = String(text || '').toUpperCase().replace(/[\s-]/g, '');
  if (!/^[A-Z2-7]+$/.test(clean)) return null;
  let bits = 0;
  let value = 0;
  const out = [];
  for (const char of clean) {
    value = (value << 5) | ALPHABET.indexOf(char);
    bits += 5;
    if (bits >= 8) {
      out.push((value >>> (bits - 8)) & 0xff);
      bits -= 8;
    }
  }
  return Buffer.from(out);
}

function newSecret() {
  return encodeSecret(crypto.randomBytes(SECRET_BYTES));
}

function codeAt(secret, step) {
  const counter = Buffer.alloc(8);
  counter.writeBigUInt64BE(BigInt(step));
  const mac = crypto.createHmac('sha1', secret).update(counter).digest();
  const offset = mac[19] & 0x0f;
  const bin = ((mac[offset] & 0x7f) << 24) | (mac[offset + 1] << 16) | (mac[offset + 2] << 8) | mac[offset + 3];
  return bin % 1000000;
}

// Paso que coincidió (posterior a lastStep), o 0.  Se aceptan el paso actual y
// sus dos vecinos, por el reloj corrido del teléfono.
function verifyCode(secretText, code, nowSeconds, lastStep = 0) {
  const secret = decodeSecret(secretText);
  const text = String(code || '').trim();
  if (!secret || secret.length !== SECRET_BYTES || !/^\d{6}$/.test(text)) return 0;
  const value = Number(text);
  const current = Math.floor(nowSeconds / STEP_SECONDS);
  let found = 0;
  for (let delta = -1; delta <= 1; delta += 1) {
    const step = current + delta;
    if (codeAt(secret, step) === value && step > lastStep && found === 0) found = step;
  }
  return found;
}

function otpauthUrl(account, secret, issuer = 'MU') {
  return `otpauth://totp/${encodeURIComponent(issuer)}:${encodeURIComponent(account)}?secret=${secret}&issuer=${encodeURIComponent(issuer)}`;
}

// --- Código QR (versiones 1 a 10, corrección L, modo byte) -------------------

// Por versión: codewords de datos por bloque, bloques, codewords de corrección
// por bloque y posiciones de los patrones de alineación.
const QR_VERSIONS = {
  1: { data: [19], ecc: 7, align: [] },
  2: { data: [34], ecc: 10, align: [6, 18] },
  3: { data: [55], ecc: 15, align: [6, 22] },
  4: { data: [80], ecc: 20, align: [6, 26] },
  5: { data: [108], ecc: 26, align: [6, 30] },
  6: { data: [68, 68], ecc: 18, align: [6, 34] },
  7: { data: [78, 78], ecc: 20, align: [6, 22, 38] },
  8: { data: [97, 97], ecc: 24, align: [6, 24, 42] },
  9: { data: [116, 116], ecc: 30, align: [6, 26, 46] },
  10: { data: [68, 68, 69, 69], ecc: 18, align: [6, 28, 50] }
};

function gfMultiply(x, y) {
  let z = 0;
  for (let i = 7; i >= 0; i -= 1) {
    z = (z << 1) ^ ((z >>> 7) * 0x11d);
    z ^= ((y >>> i) & 1) * x;
  }
  return z & 0xff;
}

function rsDivisor(degree) {
  const result = new Array(degree).fill(0);
  result[degree - 1] = 1;
  let root = 1;
  for (let i = 0; i < degree; i += 1) {
    for (let j = 0; j < degree; j += 1) {
      result[j] = gfMultiply(result[j], root);
      if (j + 1 < degree) result[j] ^= result[j + 1];
    }
    root = gfMultiply(root, 2);
  }
  return result;
}

function rsRemainder(data, divisor) {
  const result = new Array(divisor.length).fill(0);
  for (const byte of data) {
    const factor = byte ^ result.shift();
    result.push(0);
    divisor.forEach((coefficient, i) => { result[i] ^= gfMultiply(coefficient, factor); });
  }
  return result;
}

// Matriz de módulos (true = oscuro) del texto, o null si no entra.
function qrMatrix(text) {
  const raw = Buffer.from(String(text), 'utf8');
  let version = 0;
  for (let v = 1; v <= 10; v += 1) {
    const capacity = QR_VERSIONS[v].data.reduce((a, b) => a + b, 0);
    // Cabecera: 4 bits de modo y el largo (8 bits hasta la versión 9, 16 en la 10).
    const header = v < 10 ? 12 : 20;
    if (raw.length * 8 + header <= capacity * 8) { version = v; break; }
  }
  if (!version) return null;

  const spec = QR_VERSIONS[version];
  const size = version * 4 + 17;
  const capacity = spec.data.reduce((a, b) => a + b, 0);

  const bits = [];
  const put = (value, count) => { for (let i = count - 1; i >= 0; i -= 1) bits.push((value >>> i) & 1); };
  put(4, 4);
  put(raw.length, version < 10 ? 8 : 16);
  for (const byte of raw) put(byte, 8);
  put(0, Math.min(4, capacity * 8 - bits.length));
  while (bits.length % 8) bits.push(0);
  const codewords = [];
  for (let i = 0; i < bits.length; i += 8) codewords.push(parseInt(bits.slice(i, i + 8).join(''), 2));
  for (let pad = 0xec; codewords.length < capacity; pad ^= 0xec ^ 0x11) codewords.push(pad);

  // Bloques con su corrección, intercalados.
  const divisor = rsDivisor(spec.ecc);
  const blocks = [];
  let at = 0;
  for (const length of spec.data) {
    const data = codewords.slice(at, at + length);
    at += length;
    blocks.push({ data, ecc: rsRemainder(data, divisor) });
  }
  const stream = [];
  const longest = Math.max(...spec.data);
  for (let i = 0; i < longest; i += 1) for (const block of blocks) if (i < block.data.length) stream.push(block.data[i]);
  for (let i = 0; i < spec.ecc; i += 1) for (const block of blocks) stream.push(block.ecc[i]);

  const modules = Array.from({ length: size }, () => new Array(size).fill(false));
  const fixed = Array.from({ length: size }, () => new Array(size).fill(false));
  const set = (x, y, dark) => { modules[y][x] = Boolean(dark); fixed[y][x] = true; };

  for (let i = 0; i < size; i += 1) { set(6, i, i % 2 === 0); set(i, 6, i % 2 === 0); }
  const finder = (cx, cy) => {
    for (let dy = -4; dy <= 4; dy += 1) {
      for (let dx = -4; dx <= 4; dx += 1) {
        const x = cx + dx;
        const y = cy + dy;
        if (x < 0 || x >= size || y < 0 || y >= size) continue;
        const distance = Math.max(Math.abs(dx), Math.abs(dy));
        set(x, y, distance !== 2 && distance !== 4);
      }
    }
  };
  finder(3, 3); finder(size - 4, 3); finder(3, size - 4);
  const last = spec.align.length - 1;
  spec.align.forEach((cy, i) => spec.align.forEach((cx, j) => {
    if ((i === 0 && j === 0) || (i === 0 && j === last) || (i === last && j === 0)) return;
    for (let dy = -2; dy <= 2; dy += 1) for (let dx = -2; dx <= 2; dx += 1) set(cx + dx, cy + dy, Math.max(Math.abs(dx), Math.abs(dy)) !== 1);
  }));

  const format = (mask) => {
    const data = (1 << 3) | mask;
    let rem = data;
    for (let i = 0; i < 10; i += 1) rem = (rem << 1) ^ ((rem >>> 9) * 0x537);
    const value = ((data << 10) | rem) ^ 0x5412;
    const bit = (i) => ((value >>> i) & 1) !== 0;
    for (let i = 0; i <= 5; i += 1) set(8, i, bit(i));
    set(8, 7, bit(6)); set(8, 8, bit(7)); set(7, 8, bit(8));
    for (let i = 9; i < 15; i += 1) set(14 - i, 8, bit(i));
    for (let i = 0; i < 8; i += 1) set(size - 1 - i, 8, bit(i));
    for (let i = 8; i < 15; i += 1) set(8, size - 15 + i, bit(i));
    set(8, size - 8, true);
  };
  format(0);
  if (version >= 7) {
    let rem = version;
    for (let i = 0; i < 12; i += 1) rem = (rem << 1) ^ ((rem >>> 11) * 0x1f25);
    const value = (version << 12) | rem;
    for (let i = 0; i < 18; i += 1) {
      const dark = ((value >>> i) & 1) !== 0;
      const a = size - 11 + (i % 3);
      const b = Math.floor(i / 3);
      set(a, b, dark);
      set(b, a, dark);
    }
  }

  let bitAt = 0;
  for (let right = size - 1; right >= 1; right -= 2) {
    if (right === 6) right = 5;
    for (let vert = 0; vert < size; vert += 1) {
      for (let j = 0; j < 2; j += 1) {
        const x = right - j;
        const upward = ((right + 1) & 2) === 0;
        const y = upward ? size - 1 - vert : vert;
        if (fixed[y][x] || bitAt >= stream.length * 8) continue;
        modules[y][x] = ((stream[bitAt >>> 3] >>> (7 - (bitAt & 7))) & 1) !== 0;
        bitAt += 1;
      }
    }
  }

  const masks = [
    (x, y) => (x + y) % 2 === 0, (x, y) => y % 2 === 0, (x) => x % 3 === 0, (x, y) => (x + y) % 3 === 0,
    (x, y) => (Math.floor(x / 3) + Math.floor(y / 2)) % 2 === 0, (x, y) => ((x * y) % 2) + ((x * y) % 3) === 0,
    (x, y) => (((x * y) % 2) + ((x * y) % 3)) % 2 === 0, (x, y) => (((x + y) % 2) + ((x * y) % 3)) % 2 === 0
  ];
  const apply = (mask) => {
    for (let y = 0; y < size; y += 1) for (let x = 0; x < size; x += 1) if (!fixed[y][x] && masks[mask](x, y)) modules[y][x] = !modules[y][x];
  };
  const penalty = () => {
    let total = 0;
    for (let line = 0; line < size; line += 1) {
      for (let axis = 0; axis < 2; axis += 1) {
        let run = 1;
        for (let i = 1; i < size; i += 1) {
          const now = axis ? modules[i][line] : modules[line][i];
          const before = axis ? modules[i - 1][line] : modules[line][i - 1];
          if (now !== before) { run = 1; continue; }
          run += 1;
          if (run === 5) total += 3; else if (run > 5) total += 1;
        }
      }
    }
    for (let y = 0; y + 1 < size; y += 1) {
      for (let x = 0; x + 1 < size; x += 1) {
        const color = modules[y][x];
        if (color === modules[y][x + 1] && color === modules[y + 1][x] && color === modules[y + 1][x + 1]) total += 3;
      }
    }
    return total;
  };
  let best = 0;
  let bestPenalty = -1;
  for (let mask = 0; mask < 8; mask += 1) {
    apply(mask); format(mask);
    const value = penalty();
    if (bestPenalty < 0 || value < bestPenalty) { bestPenalty = value; best = mask; }
    apply(mask);
  }
  apply(best); format(best);
  return modules;
}

// El QR como SVG, con el borde blanco que piden los lectores.
function qrSvg(text, pixels = 220) {
  const modules = qrMatrix(text);
  if (!modules) return '';
  const border = 4;
  const size = modules.length + border * 2;
  let path = '';
  modules.forEach((row, y) => row.forEach((dark, x) => { if (dark) path += `M${x + border},${y + border}h1v1h-1z`; }));
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${size} ${size}" width="${pixels}" height="${pixels}" shape-rendering="crispEdges" role="img">`
    + `<rect width="${size}" height="${size}" fill="#fff"/><path d="${path}" fill="#000"/></svg>`;
}

// --- Reglas de los textos ---------------------------------------------------

// Lo mismo que acepta el JoinServer: imprimible, sin comillas ni barras.
function validSecondary(text) {
  return typeof text === 'string' && /^[\x21-\x7e]{4,10}$/.test(text) && !/['"\\`]/.test(text);
}

// --- Intentos fallidos ------------------------------------------------------

const tries = new Map();

function isLocked(account) {
  const entry = tries.get(String(account).toLowerCase());
  return Boolean(entry && entry.until > Date.now());
}

function noteFailure(account) {
  const key = String(account).toLowerCase();
  const entry = tries.get(key) || { count: 0, until: 0 };
  entry.count += 1;
  if (entry.count >= MAX_TRIES) { entry.count = 0; entry.until = Date.now() + LOCK_MS; }
  tries.set(key, entry);
}

function noteSuccess(account) {
  tries.delete(String(account).toLowerCase());
}

// --- Base -------------------------------------------------------------------

async function ensureTable(db) {
  await db.query(
    `CREATE TABLE IF NOT EXISTS MEMB_SECURITY (
       memb___id VARCHAR(10) NOT NULL,
       mode TINYINT NOT NULL DEFAULT 0,
       secret VARCHAR(64) NOT NULL DEFAULT '',
       totp_step BIGINT NOT NULL DEFAULT 0,
       reg_ip VARCHAR(45) NOT NULL DEFAULT '',
       created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
       PRIMARY KEY (memb___id),
       KEY IX_MEMB_SECURITY_ip (reg_ip, created_at)
     )`
  );
  await db.query(
    `CREATE TABLE IF NOT EXISTS MEMB_SECURITY_BACKUP (
       memb___id VARCHAR(10) NOT NULL,
       code_hash CHAR(64) NOT NULL,
       PRIMARY KEY (memb___id, code_hash)
     )`
  );
  await db.query(
    `CREATE TABLE IF NOT EXISTS MEMB_SECURITY_REMOVAL (
       memb___id VARCHAR(10) NOT NULL,
       requested_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
       due_at DATETIME NOT NULL,
       PRIMARY KEY (memb___id)
     )`
  );
}

async function load(db, account) {
  const [rows] = await db.query('SELECT mode, secret, totp_step FROM MEMB_SECURITY WHERE memb___id = ? LIMIT 1', [account]);
  if (rows.length === 0) return { mode: MODE_NONE, secret: '', step: 0 };
  return { mode: Number(rows[0].mode) || MODE_NONE, secret: String(rows[0].secret || ''), step: Number(rows[0].totp_step) || 0 };
}

async function getMode(db, account) {
  return (await load(db, account)).mode;
}

// 'ok', 'wrong' o 'locked'.  Una cuenta sin secundaria da 'ok'.
async function check(db, account, input) {
  if (isLocked(account)) return 'locked';
  const row = await load(db, account);
  if (row.mode === MODE_NONE) return 'ok';

  let valid = false;
  if (row.mode === MODE_PASSWORD) {
    valid = validSecondary(String(input || '')) && await bcrypt.compare(String(input), row.secret);
  } else if (row.mode === MODE_APP) {
    const step = verifyCode(row.secret, input, Math.floor(Date.now() / 1000), row.step);
    if (step) {
      await db.query('UPDATE MEMB_SECURITY SET totp_step = ? WHERE memb___id = ?', [step, account]);
      valid = true;
    }
  }
  if (!valid) { noteFailure(account); return 'wrong'; }
  noteSuccess(account);
  // Quien todavía tiene la protección no la perdió: el pedido de quitarla cae.
  await cancelRemoval(db, account);
  return 'ok';
}

// Guarda el modo y su secreto.  La IP y la fecha del alta no se tocan si la
// fila ya existe.
async function save(db, account, mode, secret, ip = '') {
  await db.query(
    `INSERT INTO MEMB_SECURITY (memb___id, mode, secret, totp_step, reg_ip) VALUES (?, ?, ?, 0, ?)
     ON DUPLICATE KEY UPDATE mode = VALUES(mode), secret = VALUES(secret), totp_step = 0`,
    [account, mode, secret, String(ip || '').slice(0, 45)]
  );
}

async function setPassword(db, account, secondary, ip = '') {
  await save(db, account, MODE_PASSWORD, await bcrypt.hash(secondary, COST), ip);
}

async function setApp(db, account, secret, ip = '') {
  await save(db, account, MODE_APP, secret, ip);
}

async function clear(db, account) {
  await db.query("UPDATE MEMB_SECURITY SET mode = 0, secret = '', totp_step = 0 WHERE memb___id = ?", [account]);
  await db.query('DELETE FROM MEMB_SECURITY_BACKUP WHERE memb___id = ?', [account]);
  await cancelRemoval(db, account);
}

// --- Quitar la protección con espera ----------------------------------------
//
// Sin un código por mail, el pedido de quitar la protección no se cumple en el
// momento: queda anotado y vence a los días.  Mientras tanto, usar bien la
// protección (en la web o en el juego) lo cancela, y el dueño de la cuenta lo
// ve al entrar.  La tabla es la misma que mira el JoinServer.

const REMOVAL_HOURS = 72;

function removalHours(env = process.env) {
  const hours = Number(env.PROTECTION_REMOVAL_HOURS);
  return Number.isFinite(hours) && hours >= 0 && hours <= 720 ? hours : REMOVAL_HOURS;
}

// Segundos que faltan para que se cumpla el pedido, o null si no hay.
async function pendingRemoval(db, account) {
  const [rows] = await db.query('SELECT TIMESTAMPDIFF(SECOND, NOW(), due_at) AS seconds FROM MEMB_SECURITY_REMOVAL WHERE memb___id = ? LIMIT 1', [account]);
  return rows.length === 0 ? null : Math.max(0, Number(rows[0].seconds) || 0);
}

// Un pedido que ya existe conserva su fecha: repetirlo no la adelanta ni la atrasa.
async function requestRemoval(db, account, hours = removalHours()) {
  await db.query(
    'INSERT IGNORE INTO MEMB_SECURITY_REMOVAL (memb___id, due_at) VALUES (?, DATE_ADD(NOW(), INTERVAL ? SECOND))',
    [account, Math.round(hours * 3600)]
  );
}

async function cancelRemoval(db, account) {
  await db.query('DELETE FROM MEMB_SECURITY_REMOVAL WHERE memb___id = ?', [account]);
}

// Cumple los pedidos vencidos.  Devuelve las cuentas que quedaron sin protección.
async function applyDueRemovals(db) {
  const [rows] = await db.query('SELECT memb___id FROM MEMB_SECURITY_REMOVAL WHERE due_at <= NOW() LIMIT 200');
  const done = [];
  for (const row of rows) {
    await clear(db, row.memb___id);
    done.push(String(row.memb___id));
  }
  return done;
}

// --- Códigos de respaldo ----------------------------------------------------
//
// Para quien pierde el teléfono o se olvida la secundaria: ocho códigos de un
// solo uso.  Sirven para una sola cosa, quitar la protección de la cuenta
// (/recover/protection), junto con la contraseña y, si la cuenta tiene el email
// verificado, un código que se manda ahí.  No reemplazan a la protección en
// ningún otro lado, ni en la web ni en el juego.  Se guarda sólo su hash; el
// código es aleatorio y largo, no hace falta bcrypt.

const BACKUP_COUNT = 8;
const BACKUP_ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';

function newBackupCode() {
  const bytes = crypto.randomBytes(10);
  let text = '';
  for (let i = 0; i < 10; i += 1) text += BACKUP_ALPHABET[bytes[i] % BACKUP_ALPHABET.length];
  return `${text.slice(0, 5)}-${text.slice(5)}`;
}

// El código como se guarda: sin guión ni espacios, en mayúsculas.  '' si no
// tiene la forma de un código de respaldo.
function normalizeBackup(input) {
  const text = String(input || '').toUpperCase().replace(/[\s-]/g, '');
  return /^[A-HJ-NP-Z2-9]{10}$/.test(text) ? text : '';
}

function hashBackup(account, code) {
  return crypto.createHash('sha256').update(`${String(account).toLowerCase()}:${code}`).digest('hex');
}

// Reemplaza los códigos de la cuenta y devuelve los nuevos, que no se pueden
// volver a leer.
async function newBackupCodes(db, account) {
  const codes = [];
  while (codes.length < BACKUP_COUNT) {
    const code = newBackupCode();
    if (!codes.includes(code)) codes.push(code);
  }
  await db.query('DELETE FROM MEMB_SECURITY_BACKUP WHERE memb___id = ?', [account]);
  await db.query('INSERT INTO MEMB_SECURITY_BACKUP (memb___id, code_hash) VALUES ?', [codes.map((code) => [account, hashBackup(account, normalizeBackup(code))])]);
  return codes;
}

async function backupCount(db, account) {
  const [rows] = await db.query('SELECT COUNT(*) AS total FROM MEMB_SECURITY_BACKUP WHERE memb___id = ?', [account]);
  return Number(rows[0]?.total) || 0;
}

// 'ok', 'wrong' o 'locked'.  El código usado se borra.
async function useBackup(db, account, input) {
  if (isLocked(account)) return 'locked';
  const code = normalizeBackup(input);
  let used = false;
  if (code) {
    const [result] = await db.query('DELETE FROM MEMB_SECURITY_BACKUP WHERE memb___id = ? AND code_hash = ?', [account, hashBackup(account, code)]);
    used = Boolean(result && result.affectedRows === 1);
  }
  if (!used) { noteFailure(account); return 'wrong'; }
  noteSuccess(account);
  return 'ok';
}

// Lo mismo que useBackup pero sin gastarlo: 'ok', 'wrong' o 'locked'.  Para
// los pasos previos a quitar la protección.
async function hasBackup(db, account, input) {
  if (isLocked(account)) return 'locked';
  const code = normalizeBackup(input);
  let found = false;
  if (code) {
    const [rows] = await db.query('SELECT 1 FROM MEMB_SECURITY_BACKUP WHERE memb___id = ? AND code_hash = ? LIMIT 1', [account, hashBackup(account, code)]);
    found = rows.length > 0;
  }
  if (!found) { noteFailure(account); return 'wrong'; }
  noteSuccess(account);
  return 'ok';
}

module.exports = {
  removalHours, pendingRemoval, requestRemoval, cancelRemoval, applyDueRemovals,
  MODE_NONE, MODE_PASSWORD, MODE_APP,
  encodeSecret, decodeSecret, newSecret, codeAt, verifyCode, otpauthUrl,
  qrMatrix, qrSvg, validSecondary,
  isLocked, ensureTable, load, getMode, check, save, setPassword, setApp, clear,
  BACKUP_COUNT, newBackupCode, normalizeBackup, newBackupCodes, backupCount, useBackup, hasBackup
};
