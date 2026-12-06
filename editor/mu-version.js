'use strict';

// Versión de MU que implementa este editor: misma escala que MuVersion.h y que
// web/lib/mu-version.js (web/test/mu-version.test.js verifica que coincidan).
// Las secciones que dependen de la versión se gatean con atLeast().
const MU_VERSION_097 = 9700;
const MU_VERSION_098 = 9800;
const MU_VERSION_099 = 9900;

const DEFAULT_VERSION = MU_VERSION_098;

const parsed = Number(process.env.MU_VERSION);
const MU_VERSION = Number.isInteger(parsed) && parsed >= MU_VERSION_097 ? parsed : DEFAULT_VERSION;

function atLeast(version) {
  return MU_VERSION >= version;
}

module.exports = { MU_VERSION_097, MU_VERSION_098, MU_VERSION_099, DEFAULT_VERSION, MU_VERSION, atLeast };
