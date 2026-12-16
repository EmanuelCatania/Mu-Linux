'use strict';

// Códigos de un solo uso que se mandan al email de la cuenta: para verificar
// el email y, con él verificado, como paso extra al quitar la protección con
// un código de respaldo (quien perdió el teléfono).
//
// Seis dígitos, diez minutos, cinco intentos y un minuto entre envíos.  Se
// guarda el hash; el código viaja sólo en el mail.

const crypto = require('crypto');
const { hashSecretCode } = require('./code-hash');

const TTL_MS = 10 * 60 * 1000;
const RESEND_MS = 60 * 1000;
const MAX_TRIES = 5;

const PURPOSE_EMAIL = 'email';
const PURPOSE_UNLOCK = 'unlock';

function newCode() {
  return String(crypto.randomInt(0, 1000000)).padStart(6, '0');
}

function hashCode(account, purpose, code) {
  return hashSecretCode(`${purpose}:${String(account).toLowerCase()}`, code);
}

// Lo que acepta MEMB_INFO.mail_addr (50) con forma de dirección.
function validEmail(text) {
  return typeof text === 'string' && text.length <= 50 && /^[^\s@<>"',;]+@[^\s@<>"',;]+\.[^\s@<>"',;]{2,}$/.test(text);
}

// La dirección con el medio tapado, para mostrar a dónde se mandó.
function maskEmail(email) {
  const [name, domain] = String(email || '').split('@');
  if (!name || !domain) return '';
  return `${name.slice(0, 2)}${'*'.repeat(Math.max(1, name.length - 2))}@${domain}`;
}

async function ensureTables(db) {
  await db.query(
    `CREATE TABLE IF NOT EXISTS web_account_email (
       account_id VARCHAR(10) NOT NULL,
       email VARCHAR(50) NOT NULL,
       verified_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
       PRIMARY KEY (account_id)
     )`
  );
  await db.query(
    `CREATE TABLE IF NOT EXISTS web_email_codes (
       account_id VARCHAR(10) NOT NULL,
       purpose VARCHAR(12) NOT NULL,
       email VARCHAR(50) NOT NULL,
       code_hash CHAR(64) NOT NULL,
       tries TINYINT NOT NULL DEFAULT 0,
       sent_at DATETIME NOT NULL,
       PRIMARY KEY (account_id, purpose)
     )`
  );
}

// El email verificado de la cuenta, o ''.
async function verifiedEmail(db, account) {
  const [rows] = await db.query('SELECT email FROM web_account_email WHERE account_id = ? LIMIT 1', [account]);
  return rows.length ? String(rows[0].email) : '';
}

async function setVerified(db, account, email) {
  await db.query(
    'INSERT INTO web_account_email (account_id, email) VALUES (?, ?) ON DUPLICATE KEY UPDATE email = VALUES(email), verified_at = NOW()',
    [account, email]
  );
  await db.query('UPDATE MEMB_INFO SET mail_addr = ? WHERE memb___id = ?', [email, account]);
}

// Lo pendiente de ese propósito: { email } o null si no hay o ya venció.
async function pending(db, account, purpose, now = Date.now()) {
  const [rows] = await db.query('SELECT email, sent_at FROM web_email_codes WHERE account_id = ? AND purpose = ? LIMIT 1', [account, purpose]);
  if (rows.length === 0 || now - new Date(rows[0].sent_at).getTime() > TTL_MS) return null;
  return { email: String(rows[0].email) };
}

// Crea un código nuevo para mandar.  Devuelve el código, o null si todavía no
// pasó el minuto desde el anterior.
async function issue(db, account, purpose, email, now = Date.now()) {
  const [rows] = await db.query('SELECT sent_at FROM web_email_codes WHERE account_id = ? AND purpose = ? LIMIT 1', [account, purpose]);
  if (rows.length && now - new Date(rows[0].sent_at).getTime() < RESEND_MS) return null;
  const code = newCode();
  await db.query(
    `INSERT INTO web_email_codes (account_id, purpose, email, code_hash, tries, sent_at) VALUES (?, ?, ?, ?, 0, NOW())
     ON DUPLICATE KEY UPDATE email = VALUES(email), code_hash = VALUES(code_hash), tries = 0, sent_at = NOW()`,
    [account, purpose, email, hashCode(account, purpose, code)]
  );
  return code;
}

// { email } si el código es el pendiente; null si no.  Al acertar, o al quinto
// error, el código se borra.
async function redeem(db, account, purpose, input, now = Date.now()) {
  const [rows] = await db.query('SELECT email, code_hash, tries, sent_at FROM web_email_codes WHERE account_id = ? AND purpose = ? LIMIT 1', [account, purpose]);
  if (rows.length === 0) return null;
  const row = rows[0];
  const drop = () => db.query('DELETE FROM web_email_codes WHERE account_id = ? AND purpose = ?', [account, purpose]);
  if (now - new Date(row.sent_at).getTime() > TTL_MS) { await drop(); return null; }
  const code = String(input || '').replace(/\s/g, '');
  const expected = Buffer.from(String(row.code_hash), 'hex');
  const given = Buffer.from(hashCode(account, purpose, code), 'hex');
  if (/^[0-9]{6}$/.test(code) && expected.length === given.length && crypto.timingSafeEqual(expected, given)) {
    await drop();
    return { email: String(row.email) };
  }
  if (Number(row.tries) + 1 >= MAX_TRIES) await drop();
  else await db.query('UPDATE web_email_codes SET tries = tries + 1 WHERE account_id = ? AND purpose = ?', [account, purpose]);
  return null;
}

module.exports = {
  PURPOSE_EMAIL, PURPOSE_UNLOCK, TTL_MS, RESEND_MS, MAX_TRIES,
  newCode, hashCode, validEmail, maskEmail, ensureTables, verifiedEmail, setVerified, pending, issue, redeem
};
