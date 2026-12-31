(function () {
  const RAW = Symbol('MuText.raw');
  const escapeHtml = (value) => String(value == null ? '' : value)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');

  window.MuText = {
    catalog: {},
    t(value, params = {}) {
      if (value == null) return '';
      const text = String(value);
      const key = text.replace(/\s+/g, ' ').trim();
      const translated = Object.hasOwn(this.catalog, key) ? this.catalog[key] : text;
      return translated.replace(/\{(\w+)\}/g, (match, key) => Object.hasOwn(params, key) ? String(params[key]) : match);
    },
    // Opt-in only for HTML fragments built by trusted helpers, never for server data.
    raw(value) {
      return { [RAW]: String(value == null ? '' : value) };
    },
    // Sólo traduce fragmentos estáticos de las plantillas. Los valores interpolados
    // se escapan por defecto; los fragmentos HTML confiables deben usar MuText.raw().
    html(strings, ...values) {
      return strings.map((part, i) => part
        .replace(/>([^<>]+)</g, (whole, text) => {
          const key = text.replace(/\s+/g, ' ').trim();
          return Object.hasOwn(this.catalog, key) ? '>' + escapeHtml(this.catalog[key]) + '<' : whole;
        })
        .replace(/((?:placeholder|title|aria-label)=")([^"]*)(")/g, (whole, a, key, b) => Object.hasOwn(this.catalog, key) ? a + escapeHtml(this.catalog[key]) + b : whole)
        + (i < values.length ? (values[i] && typeof values[i] === 'object' && Object.hasOwn(values[i], RAW) ? values[i][RAW] : escapeHtml(values[i])) : '')).join('');
    }
  };
})();
