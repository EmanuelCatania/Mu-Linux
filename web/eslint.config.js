// Sólo errores que rompen en ejecución: una variable que no existe no la ve
// nadie hasta que alguien abre esa página.
const globals = require('globals');

module.exports = [
  {
    files: ['server.js', 'lib/**/*.js', 'test/**/*.js'],
    // Los eslint-disable de reglas que no usamos (no-control-regex) son
    // documentación, no ruido.
    linterOptions: { reportUnusedDisableDirectives: 'off' },
    languageOptions: { sourceType: 'commonjs', ecmaVersion: 2024, globals: globals.node },
    rules: { 'no-undef': 'error', 'no-dupe-keys': 'error', 'no-const-assign': 'error', 'no-unreachable': 'error' }
  }
];
