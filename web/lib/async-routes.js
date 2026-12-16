'use strict';

// Express 4 no mira la promesa que devuelve un handler async: si falla, queda
// como rechazo sin atender y Node cierra el proceso, con lo que un error en una
// página tiraba la web entera (502).  Esto manda el error a next(), como hace
// Express 5, y errorPage() responde 500 y lo deja en el log.

const METHODS = ['all', 'get', 'post', 'put', 'patch', 'delete', 'use'];

function wrap(handler) {
  // Los routers y los middlewares de error (4 parámetros) quedan como están.
  if (typeof handler !== 'function' || typeof handler.handle === 'function' || handler.length > 3) return handler;
  return function guarded(req, res, next) {
    const result = handler.call(this, req, res, next);
    if (result && typeof result.catch === 'function') result.catch(next);
    return result;
  };
}

function guardAsync(app) {
  for (const method of METHODS) {
    const original = app[method];
    app[method] = function route(...args) {
      // app.get('clave') lee una opción: no lleva handlers.
      return original.apply(this, args.map((arg) => (Array.isArray(arg) ? arg.map(wrap) : wrap(arg))));
    };
  }
  return app;
}

function errorPage(err, req, res, next) {
  const status = err.status || err.statusCode || 500;
  if (status >= 500) console.error('[web] %s %s:', req.method, req.path, err);
  if (res.headersSent) return next(err);
  res.status(status);
  if (!req.accepts('html')) return res.json({ error: status >= 500 ? 'Error interno' : err.message });
  const t = res.locals.t || ((text) => text);
  return res.type('html').send(`<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>${status}</title>` +
    `<body style="font-family:sans-serif;text-align:center;padding:15vh 1em"><h1>${status}</h1><p>${t('Algo salió mal. Probá de nuevo en unos minutos.')}</p><p><a href="/">${t('Inicio')}</a></p>`);
}

module.exports = { guardAsync, errorPage };
