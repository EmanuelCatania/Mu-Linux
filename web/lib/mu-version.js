'use strict';

// Versión de MU que implementa este panel.  Es la misma escala que
// MuVersion.h del cliente y del server (MAYOR*10000 + MENOR*100);
// test/mu-version.test.js verifica que el valor por defecto coincida con el
// de server/Source/MuServer/Common/MuVersion.h.
//
// El GameServer escribe la suya en la tabla MuServerInfo al arrancar el
// DataServer; si no coinciden, el panel avisa (imágenes de líneas distintas).
const MU_VERSION_097 = 9700;
const MU_VERSION_098 = 9800;
const MU_VERSION_099 = 9900;

const DEFAULT_VERSION = MU_VERSION_098;

function parseVersion(value) {
  const n = Number(value);
  return Number.isInteger(n) && n >= MU_VERSION_097 ? n : DEFAULT_VERSION;
}

const MU_VERSION = parseVersion(process.env.MU_VERSION);

function atLeast(version) {
  return MU_VERSION >= version;
}

// 9800 -> "0.98", 10100 -> "1.01".
function versionName(version) {
  return `${Math.floor(version / 10000)}.${String(Math.floor(version / 100) % 100).padStart(2, '0')}`;
}

async function readServerVersion(pool) {
  try {
    const [rows] = await pool.query('SELECT MuVersion, MuVersionName FROM MuServerInfo WHERE Id = 1');
    if (!rows.length) return null;
    return { version: Number(rows[0].MuVersion), name: rows[0].MuVersionName };
  } catch {
    // Base de una versión anterior al DataServer que crea la tabla.
    return null;
  }
}

module.exports = {
  MU_VERSION_097,
  MU_VERSION_098,
  MU_VERSION_099,
  DEFAULT_VERSION,
  MU_VERSION,
  atLeast,
  versionName,
  parseVersion,
  readServerVersion
};
