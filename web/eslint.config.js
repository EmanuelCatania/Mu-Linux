// Sólo errores que rompen en ejecución: una variable que no existe no la ve
// nadie hasta que alguien abre esa página.
const globals = require('globals');

module.exports = [
  {
    files: ['server.js', 'lib/**/*.js', 'test/**/*.js'],
    languageOptions: { sourceType: 'commonjs', ecmaVersion: 2024, globals: globals.node },
    rules: { 'no-undef': 'error', 'no-dupe-keys': 'error', 'no-const-assign': 'error', 'no-unreachable': 'error' }
  }
];
