'use strict';

// Hash de los códigos de un solo uso (respaldo y email).  Es scrypt y no un
// SHA directo para que quien se lleve la base no pueda probar los seis dígitos
// de un código en un instante.  La sal sale de la cuenta, así el código se
// puede buscar por su hash.

const crypto = require('crypto');

const OPTIONS = { N: 4096, r: 8, p: 1 };

function hashSecretCode(scope, code) {
  return crypto.scryptSync(String(code), `mu-code:${scope}`, 32, OPTIONS).toString('hex');
}

module.exports = { hashSecretCode };
