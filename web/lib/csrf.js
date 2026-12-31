'use strict';

const crypto = require('crypto');

const SESSION_KEY = 'settingsCsrf';
const SAFE_METHODS = new Set(['GET', 'HEAD', 'OPTIONS']);

function newToken() {
  return crypto.randomBytes(32).toString('hex');
}

function csrf(req) {
  if (!req.session) throw new Error('session middleware is required for CSRF tokens');
  if (!req.session[SESSION_KEY]) req.session[SESSION_KEY] = newToken();
  return req.session[SESSION_KEY];
}

function valid(req, supplied) {
  const expected = req.session && req.session[SESSION_KEY];
  if (typeof expected !== 'string' || typeof supplied !== 'string' || !expected || !supplied) return false;
  const a = Buffer.from(expected);
  const b = Buffer.from(supplied);
  return a.length === b.length && crypto.timingSafeEqual(a, b);
}

function suppliedToken(req) {
  const header = req.get ? req.get('x-csrf-token') : '';
  if (typeof header === 'string' && header) return header;
  return req.body && typeof req.body.csrf === 'string' ? req.body.csrf : '';
}

function isAdminPath(req) {
  const pathname = String(req.path || '').toLowerCase();
  return pathname === '/admin' || pathname.startsWith('/admin/');
}

function middleware() {
  return function adminCsrf(req, res, next) {
    if (!isAdminPath(req)) return next();
    if (SAFE_METHODS.has(req.method)) {
      res.locals.csrfToken = csrf(req);
      return next();
    }
    if (!valid(req, suppliedToken(req))) {
      const message = 'CSRF token inválido. Recargá la página e intentá de nuevo.';
      const text = res.locals.t ? res.locals.t(message) : message;
      const pathname = String(req.path || '').toLowerCase();
      if (pathname.startsWith('/admin/server-editor/api/') || (req.is && req.is('application/json'))) {
        return res.status(403).json({ error: text });
      }
      return res.status(403).type('text/plain').send(text);
    }
    res.locals.csrfToken = req.session[SESSION_KEY];
    return next();
  };
}

module.exports = { SESSION_KEY, newToken, csrf, valid, suppliedToken, isAdminPath, middleware };
