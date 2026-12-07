'use strict';

// Cartas del admin (0.98): el panel las escribe directo en la tabla FriendMail
// del DataServer, sin pasar por el GameServer ni por el editor.  Pueden traer
// un regalo (zen y una caja) que el jugador recibe con el botón de la carta
// (server: DataServer/Friend.cpp GDGiftRecv, GameServer/Friend.cpp DGGiftRecv).
//
// Lo que tiene que coincidir con el server (Common/FriendProtocol.h):
//   - Asunto hasta 64 bytes de UTF-8 (FRIEND_MAIL_SUBJECT_SIZE) y cuerpo
//     hasta 1000 (FRIEND_MAIL_BODY_SIZE).
//   - Remitente hasta 40 bytes (CHARACTER_NAME_BUFFER sin el NUL).
//   - Zen hasta 2.000.000.000 (MAX_MONEY).
//   - GiftSection 255 = sin ítem.
//
// La tabla la crea el DataServer de la 0.98 al arrancar; con una base de antes
// del regalo, `checkSchema` lo dice en vez de fallar el INSERT.

const MAX_SUBJECT_BYTES = 64;
const MAX_BODY_BYTES = 1000;
const MAX_SENDER_BYTES = 40;
const MAX_NAME_BYTES = 40;
const MAX_MONEY = 2000000000;
const MAX_RECIPIENTS = 500;
const NO_ITEM = 255;
const DEFAULT_SENDER = 'Admin';

// La Box of Luck y las cajas que salen de ella según el nivel
// (Data/EventItemBagManager.txt, 14,011): todas de 1x1.
const GIFT_ITEMS = [
  { key: 'box-luck', section: 14, index: 11, level: 0, name: 'Box of Luck' },
  { key: 'star-christmas', section: 14, index: 11, level: 1, name: 'Star of Christmas' },
  { key: 'heart-love', section: 14, index: 11, level: 3, name: 'Heart of Love' },
  { key: 'silver-medal', section: 14, index: 11, level: 5, name: 'Silver Medal' },
  { key: 'gold-medal', section: 14, index: 11, level: 6, name: 'Gold Medal' },
  { key: 'box-heaven', section: 14, index: 11, level: 7, name: 'Box of Heaven' },
  { key: 'box-kundun-1', section: 14, index: 11, level: 8, name: 'Box of Kundun +1' },
  { key: 'box-kundun-2', section: 14, index: 11, level: 9, name: 'Box of Kundun +2' },
  { key: 'box-kundun-3', section: 14, index: 11, level: 10, name: 'Box of Kundun +3' },
  { key: 'box-kundun-4', section: 14, index: 11, level: 11, name: 'Box of Kundun +4' },
  { key: 'box-kundun-5', section: 14, index: 11, level: 12, name: 'Box of Kundun +5' }
];

// La foto de la carta (FRIEND_MAIL_PHOTO): el CharSet de un personaje, que el
// DataServer guarda en FriendPhoto cada vez que lo graba, más el ángulo, el
// zoom y la pose.  Las poses van en el orden de kPoses del cliente
// (ui/FriendWindow.cpp): lo que viaja es el índice.
const PHOTO_CHARSET_SIZE = 11;
const PHOTO_POSES = [
  'Parado', 'Saludo', 'Aplauso', 'Gesto', 'Señalar', 'Incómodo', 'Llanto', 'Mirar',
  'Alentar', 'Pensar', 'Victoria', 'Sonrisa', 'Dormir', 'Frío', 'Otra vez', 'Respeto',
  'Saludo militar', 'Despedida', 'Caminar', 'Embestida', 'Sentado', 'Pose', 'Curación', 'Ataque'
];
// Zoom 0.8..1.1 en los bits 6-7 (0..3) y el ángulo / 6 en los bits 0-5.
const PHOTO_ZOOMS = [0.8, 0.9, 1.0, 1.1];
const PHOTO_DEFAULT_ZOOM = 2;

function photoDir(angle, zoom) {
  return ((zoom & 3) << 6) | (Math.floor(angle / 6) & 0x3f);
}

const bytes = (text) => Buffer.byteLength(text, 'utf8');

// Sin caracteres de control (salvo el salto de línea del cuerpo): el cliente
// los descarta al mostrarla.
// eslint-disable-next-line no-control-regex
const CONTROL = /[\u0000-\u0008\u000B-\u001F\u007F]/g;

function cleanLine(value) {
  return String(value ?? '').replace(/[\r\n\t]+/g, ' ').replace(CONTROL, '').trim().normalize('NFC');
}

function cleanBody(value) {
  return String(value ?? '').replace(/\r\n?/g, '\n').replace(/\t/g, ' ').replace(CONTROL, '').trim().normalize('NFC');
}

// "Pepe, Juan\nAna" -> ['Pepe', 'Juan', 'Ana'], sin repetidos (sin distinguir
// mayúsculas, como MySQL).
function parseNames(value) {
  const seen = new Set();
  const names = [];
  for (const raw of String(value ?? '').split(/[\s,;]+/)) {
    const name = raw.trim().normalize('NFC');
    if (!name) continue;
    const key = name.toLowerCase();
    if (seen.has(key)) continue;
    seen.add(key);
    names.push(name);
  }
  return names;
}

function giftItem(key) {
  if (!key) return null;
  return GIFT_ITEMS.find((item) => item.key === key) || undefined;
}

// Valida el formulario.  Devuelve { mail, errors }: `mail` sólo si no hay errores.
function validateMail(input) {
  const errors = [];
  const mode = input.mode === 'all' ? 'all' : 'list';
  const names = mode === 'list' ? parseNames(input.names) : [];
  const sender = cleanLine(input.sender) || cleanLine(input.photo) || DEFAULT_SENDER;
  const subject = cleanLine(input.subject);
  const body = cleanBody(input.body);

  if (mode === 'list' && names.length === 0) errors.push('Escribí al menos un personaje.');
  if (names.length > MAX_RECIPIENTS) errors.push(`Son ${names.length} personajes y el máximo por envío es ${MAX_RECIPIENTS}: usá "Todos".`);
  for (const name of names) {
    if (bytes(name) > MAX_NAME_BYTES) errors.push(`El nombre "${name}" es demasiado largo.`);
  }
  if (bytes(sender) > MAX_SENDER_BYTES) errors.push(`El remitente ocupa ${bytes(sender)} bytes y el máximo es ${MAX_SENDER_BYTES}.`);
  if (!subject) errors.push('El asunto es obligatorio.');
  else if (bytes(subject) > MAX_SUBJECT_BYTES) errors.push(`El asunto ocupa ${bytes(subject)} bytes y el máximo es ${MAX_SUBJECT_BYTES}.`);
  if (!body) errors.push('El mensaje es obligatorio.');
  else if (bytes(body) > MAX_BODY_BYTES) errors.push(`El mensaje ocupa ${bytes(body)} bytes y el máximo es ${MAX_BODY_BYTES}.`);

  const zenText = String(input.zen ?? '').replace(/[.,\s]/g, '');
  const zen = zenText === '' ? 0 : Number(zenText);
  if (!Number.isInteger(zen) || zen < 0 || zen > MAX_MONEY) errors.push(`El zen tiene que ser un número entre 0 y ${MAX_MONEY.toLocaleString('es-AR')}.`);

  const item = giftItem(input.item);
  if (item === undefined) errors.push('El ítem del regalo no es válido.');

  let photo = null;
  const photoName = cleanLine(input.photo);
  if (photoName) {
    const pose = Number(input.pose ?? 0);
    const angle = Number(input.angle ?? 0);
    const zoom = input.zoom === undefined || input.zoom === '' ? PHOTO_DEFAULT_ZOOM : Number(input.zoom);
    if (bytes(photoName) > MAX_NAME_BYTES) errors.push(`El nombre "${photoName}" es demasiado largo.`);
    if (!Number.isInteger(pose) || pose < 0 || pose >= PHOTO_POSES.length) errors.push('La acción de la foto no es válida.');
    if (!Number.isInteger(angle) || angle < 0 || angle >= 360) errors.push('El ángulo de la foto no es válido.');
    if (!Number.isInteger(zoom) || zoom < 0 || zoom >= PHOTO_ZOOMS.length) errors.push('El zoom de la foto no es válido.');
    photo = { name: photoName, pose, dir: photoDir(angle, zoom) };
  }

  if (errors.length) return { mail: null, errors };
  return {
    mail: {
      mode,
      names,
      sender,
      subject,
      body,
      zen,
      item: item || null,
      photo
    },
    errors
  };
}

async function hasGiftColumns(pool) {
  const [rows] = await pool.query(
    "SELECT COUNT(*) AS n FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'FriendMail' AND COLUMN_NAME IN ('GiftMoney', 'GiftSection', 'GiftIndex', 'GiftLevel', 'GiftClaimed')"
  );
  return Number(rows[0]?.n) === 5;
}

async function ensureLogTable(pool) {
  await pool.query(`CREATE TABLE IF NOT EXISTS web_admin_mail (
    id INT UNSIGNED NOT NULL AUTO_INCREMENT,
    admin VARCHAR(64) NOT NULL,
    recipients VARCHAR(255) NOT NULL,
    sent INT UNSIGNED NOT NULL,
    subject VARCHAR(64) NOT NULL,
    zen INT UNSIGNED NOT NULL DEFAULT 0,
    item VARCHAR(64) NULL,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id)
  ) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4`);
}

async function hasPhotoTable(pool) {
  const [rows] = await pool.query(
    "SELECT COUNT(*) AS n FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'FriendPhoto'"
  );
  return Number(rows[0]?.n) === 1;
}

// Los personajes que ya tienen foto (los que se grabaron con el server nuevo).
async function photoCharacters(pool) {
  if (!(await hasPhotoTable(pool))) return [];
  const [rows] = await pool.query('SELECT Name FROM FriendPhoto ORDER BY Name LIMIT 1000');
  return rows.map((row) => String(row.Name));
}

// Los 13 bytes de la foto, o null si el personaje no tiene CharSet guardado.
async function buildPhoto(pool, photo) {
  if (!photo || !(await hasPhotoTable(pool))) return null;
  const [rows] = await pool.query('SELECT CharSet FROM FriendPhoto WHERE Name = ? LIMIT 1', [photo.name]);
  const charSet = rows[0] && Buffer.from(rows[0].CharSet);
  if (!charSet || charSet.length !== PHOTO_CHARSET_SIZE) return null;
  return Buffer.concat([charSet, Buffer.from([photo.dir, photo.pose])]);
}

// Los nombres tal como están guardados y los que no existen.
async function resolveNames(pool, names) {
  if (names.length === 0) return { found: [], missing: [] };
  const [rows] = await pool.query('SELECT Name FROM `Character` WHERE Name IN (?)', [names]);
  const byKey = new Map(rows.map((row) => [String(row.Name).toLowerCase(), String(row.Name)]));
  const found = [];
  const missing = [];
  for (const name of names) {
    const stored = byKey.get(name.toLowerCase());
    if (stored) found.push(stored);
    else missing.push(name);
  }
  return { found, missing };
}

// Manda la carta.  Devuelve { sent, missing }.  Con nombres que no existen no
// manda nada: así el admin corrige y reenvía sin duplicar a los otros.
async function sendMail(pool, mail, admin) {
  let photo = null;
  if (mail.photo) {
    photo = await buildPhoto(pool, mail.photo);
    if (!photo) return { sent: 0, missing: [], noPhoto: mail.photo.name };
  }
  let where = '';
  const params = [];
  let missing = [];
  let recipients = 'Todos los personajes';
  if (mail.mode === 'list') {
    const resolved = await resolveNames(pool, mail.names);
    missing = resolved.missing;
    if (missing.length) return { sent: 0, missing };
    where = ' WHERE Name IN (?)';
    params.push(resolved.found);
    recipients = resolved.found.join(', ');
    if (recipients.length > 255) recipients = recipients.slice(0, 252) + '...';
  }
  const item = mail.item;
  const [result] = await pool.query(
    'INSERT INTO FriendMail (Recipient, Sender, Subject, Body, Photo, SentAt, IsRead, GiftMoney, GiftSection, GiftIndex, GiftLevel, GiftClaimed) ' +
      'SELECT Name, ?, ?, ?, ?, NOW(), 0, ?, ?, ?, ?, 0 FROM `Character`' + where,
    [
      mail.sender,
      mail.subject,
      Buffer.from(mail.body, 'utf8'),
      photo,
      mail.zen,
      item ? item.section : NO_ITEM,
      item ? item.index : 0,
      item ? item.level : 0,
      ...params
    ]
  );
  const sent = Number(result.affectedRows) || 0;
  await ensureLogTable(pool);
  await pool.query('INSERT INTO web_admin_mail (admin, recipients, sent, subject, zen, item) VALUES (?, ?, ?, ?, ?, ?)', [
    String(admin || '').slice(0, 64),
    recipients,
    sent,
    mail.subject,
    mail.zen,
    item ? item.name : null
  ]);
  return { sent, missing };
}

async function recentSends(pool, limit = 20) {
  await ensureLogTable(pool);
  const [rows] = await pool.query(
    'SELECT id, admin, recipients, sent, subject, zen, item, created_at FROM web_admin_mail ORDER BY id DESC LIMIT ?',
    [limit]
  );
  return rows;
}

module.exports = {
  MAX_SUBJECT_BYTES,
  MAX_BODY_BYTES,
  MAX_SENDER_BYTES,
  MAX_MONEY,
  MAX_RECIPIENTS,
  NO_ITEM,
  DEFAULT_SENDER,
  GIFT_ITEMS,
  PHOTO_POSES,
  PHOTO_ZOOMS,
  PHOTO_DEFAULT_ZOOM,
  photoDir,
  photoCharacters,
  parseNames,
  giftItem,
  validateMail,
  hasGiftColumns,
  resolveNames,
  sendMail,
  recentSends
};
