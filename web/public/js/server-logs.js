(function () {
  // Logs del server en vivo y consola de recarga (editor/server.js: /api/logs).
  const root = document.getElementById('server-logs');
  if (!root) return;

  const T = (s, p) => window.MuText.t(s, p);
  const API = '/admin/server-editor/api/logs';
  const MAX_CHARS = 400000;   // lo que se guarda en pantalla; lo viejo se descarta

  const select = document.getElementById('logs-file');
  const filter = document.getElementById('logs-filter');
  const follow = document.getElementById('logs-follow');
  const textBox = document.getElementById('logs-text');
  const status = document.getElementById('logs-status');

  let file = '';
  let offset = -1;
  let content = '';
  let busy = false;

  async function api(url, init) {
    const response = await fetch(url, init);
    const data = await response.json().catch(() => ({}));
    if (!response.ok) throw new Error(data.error || T('Error del servidor'));
    return data;
  }

  function render() {
    const needle = filter.value.trim().toLowerCase();
    const lines = needle
      ? content.split('\n').filter((line) => line.toLowerCase().includes(needle))
      : null;
    textBox.textContent = lines ? lines.join('\n') : content;
    if (follow.checked) textBox.scrollTop = textBox.scrollHeight;
  }

  function size(bytes) {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
    return `${(bytes / 1024 / 1024).toFixed(1)} MB`;
  }

  async function loadFiles() {
    const data = await api(API);
    const current = select.value;
    select.textContent = '';
    for (const entry of data.files) {
      const option = document.createElement('option');
      option.value = entry.file;
      option.textContent = `${entry.file} (${size(entry.size)}, ${new Date(entry.modified).toLocaleString()})`;
      select.appendChild(option);
    }
    if (!data.files.length) {
      status.textContent = T('Todavía no hay archivos de log.');
      return;
    }
    // El más reciente al abrir; después, el que estaba elegido.
    const keep = data.files.some((entry) => entry.file === current) ? current : data.files[0].file;
    select.value = keep;
    if (keep !== file) open(keep);
  }

  function open(name) {
    file = name;
    offset = -1;
    content = '';
    render();
    poll();
  }

  async function poll() {
    if (!file || busy) return;
    busy = true;
    try {
      const query = `file=${encodeURIComponent(file)}${offset >= 0 ? `&offset=${offset}` : ''}`;
      const data = await api(`${API}/read?${query}`);
      if (data.reset) content = '';
      if (data.skipped) content += `\n[${T('se saltearon líneas: el archivo creció muy rápido')}]\n`;
      if (data.text) {
        content += data.text;
        if (content.length > MAX_CHARS) content = content.slice(content.length - MAX_CHARS);
      }
      offset = data.offset;
      status.textContent = `${file} · ${size(data.size)} · ${new Date().toLocaleTimeString()}`;
      if (data.text || data.reset || data.skipped) render();
    } catch (err) {
      status.textContent = `${T('Error')}: ${err.message}`;
    } finally {
      busy = false;
    }
  }

  select.addEventListener('change', () => open(select.value));
  filter.addEventListener('input', render);
  follow.addEventListener('change', render);
  document.getElementById('logs-clear').addEventListener('click', () => { content = ''; render(); });

  loadFiles().catch((err) => { status.textContent = `${T('Error')}: ${err.message}`; });
  setInterval(poll, 2000);
  // Un archivo nuevo (cambio de día, otro server que arrancó): la lista se
  // refresca sola cada medio minuto.
  setInterval(() => loadFiles().catch(() => {}), 30000);

  // ── Consola de recarga ──
  const form = document.getElementById('reload-form');
  const input = document.getElementById('reload-target');
  const result = document.getElementById('reload-result');
  form.addEventListener('submit', async (event) => {
    event.preventDefault();
    const targets = input.value.toLowerCase().split(/[\s,]+/).filter(Boolean);
    if (!targets.length) return;
    for (const target of targets) {
      try {
        const data = await api('/admin/server-editor/api/reload', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ target })
        });
        result.textContent += `${new Date().toLocaleTimeString()}  ${target}: ${T('pedido enviado')} (${data.queued.join(', ')})\n`;
      } catch (err) {
        result.textContent += `${new Date().toLocaleTimeString()}  ${target}: ${err.message}\n`;
      }
    }
    input.value = '';
  });
})();
