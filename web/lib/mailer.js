'use strict';

// Envío de mails por SMTP.  Sin SMTP_HOST y SMTP_FROM no hay mail: lo que
// depende de él (verificar el email, el código al perder el teléfono) queda
// apagado y la web sigue funcionando.
//
//   SMTP_HOST, SMTP_PORT (587), SMTP_SECURE (1 = TLS directo, puerto 465),
//   SMTP_USER, SMTP_PASS, SMTP_FROM ("Mu <no-reply@dominio>")

let transport = null;

function settings(env = process.env) {
  const host = String(env.SMTP_HOST || '').trim();
  const from = String(env.SMTP_FROM || '').trim();
  if (!host || !from) return null;
  const secure = env.SMTP_SECURE === '1';
  const port = Number(env.SMTP_PORT) || (secure ? 465 : 587);
  const user = String(env.SMTP_USER || '');
  return { host, port, secure, from, auth: user ? { user, pass: String(env.SMTP_PASS || '') } : undefined };
}

function configured() {
  return settings() !== null;
}

async function send({ to, subject, text }) {
  const config = settings();
  if (!config) throw new Error('SMTP sin configurar');
  if (!transport) {
    transport = require('nodemailer').createTransport({ host: config.host, port: config.port, secure: config.secure, auth: config.auth });
  }
  await transport.sendMail({ from: config.from, to, subject, text });
}

module.exports = { settings, configured, send };
