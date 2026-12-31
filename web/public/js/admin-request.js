(function () {
  const meta = document.querySelector('meta[name="csrf-token"]');
  const token = meta ? meta.getAttribute('content') || '' : '';
  if (!token || typeof window.fetch !== 'function') return;

  const nativeFetch = window.fetch.bind(window);
  const safeMethods = new Set(['GET', 'HEAD', 'OPTIONS']);

  window.fetch = function adminFetch(input, init) {
    const request = typeof Request !== 'undefined' && input instanceof Request ? input : null;
    const method = String((init && init.method) || (request && request.method) || 'GET').toUpperCase();
    let url;
    try {
      url = new URL(request ? request.url : String(input), window.location.href);
    } catch (_err) {
      return nativeFetch(input, init);
    }
    if (safeMethods.has(method) || url.origin !== window.location.origin || !url.pathname.startsWith('/admin')) {
      return nativeFetch(input, init);
    }

    const headers = new Headers((init && init.headers) || (request && request.headers));
    if (!headers.has('X-CSRF-Token')) headers.set('X-CSRF-Token', token);
    return nativeFetch(input, Object.assign({}, init, { headers }));
  };
})();
