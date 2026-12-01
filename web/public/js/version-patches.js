(function () {
  // Sección "Versión y parches" (lib/launcher-panel.js y editor/server.js).
  const root = document.getElementById('version-patches');
  if (!root) return;

  const API = '/admin/server-editor/api/version-patches';
  const T = (s, p) => window.MuText.t(s, p);
  const H = (...args) => window.MuText.html(...args);
  const esc = (v) => String(v == null ? '' : v)
    .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

  let state = null;
  let releases = [];
  let busy = false;
  let editingConfig = false;

  function size(bytes) {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
    return `${(bytes / 1024 / 1024).toFixed(1)} MB`;
  }

  function when(seconds) {
    if (!seconds) return '';
    return new Date(seconds * 1000).toLocaleString();
  }

  async function api(method, url, body, headers) {
    const init = { method, headers: headers || {} };
    if (body !== undefined) {
      if (headers && headers['Content-Type'] === 'application/octet-stream') init.body = body;
      else {
        init.headers['Content-Type'] = 'application/json';
        init.body = JSON.stringify(body);
      }
    }
    const response = await fetch(url, init);
    const data = await response.json().catch(() => ({}));
    if (!response.ok) throw new Error(data.error || T('Error del servidor'));
    return data;
  }

  // El último aviso sobrevive a los refrescos automáticos de la pantalla.
  let lastMessage = { text: '', type: '' };

  function showMessage() {
    const box = root.querySelector('.vp-message');
    if (!box) return;
    box.textContent = lastMessage.text;
    box.className = `vp-message alert${lastMessage.type === 'success' ? ' success' : ''}${lastMessage.text ? '' : ' hidden'}`;
  }

  function message(text, type) {
    lastMessage = { text: text || '', type: type || '' };
    showMessage();
  }

  // ── Estado ──────────────────────────────────────────────────────────────────
  function launcherTag() {
    const announce = state.announce || {};
    const saved = state.config.base && state.config.base.tag;
    const published = announce.base && announce.base.tag;
    if (saved && saved !== published) {
      return { tag: saved, from: T('Guardada: el server la publica en menos de un minuto (hasta entonces sigue la {v}).', { v: published || T('del launcher') }) };
    }
    if (published) return { tag: published, from: T('Publicada.') };
    return { tag: '', from: '' };
  }

  function patchState() {
    const s = state.status && state.status.patches;
    if (!s) return T('Sin publicaciones todavía.');
    const names = {
      idle: T('Esperando el primer parche.'),
      published: T('Publicado.'),
      unchanged: T('Sin cambios desde la última versión.'),
      error: T('Error al publicar.')
    };
    return `${names[s.state] || s.state}${s.time ? ` (${when(s.time)})` : ''}`;
  }

  function renderStatus() {
    const tag = launcherTag();
    const m = state.manifest;
    const checks = state.checks || [];
    return H`
      <div class="editor-grid">
        <div class="card-sub">
          <h3>Versión del cliente que instala el launcher</h3>
          <p><strong>${esc(tag.tag || T('La que trae el launcher'))}</strong></p>
          <p class="muted">${esc(tag.from || T('No hay ninguna elegida: el launcher usa la versión con la que se compiló.'))}</p>
        </div>
        <div class="card-sub">
          <h3>Parche publicado</h3>
          ${m ? H`<p><strong>${esc(m.version)}</strong> · ${esc(T('{n} archivos', { n: m.files }))}</p>
            <p class="muted">${esc(m.requires && m.requires.base ? T('Armado con el cliente {v}', { v: m.requires.base }) : '')}</p>`
            : H`<p class="muted">Todavía no se publicó ningún parche.</p>`}
          <p class="muted">${esc(patchState())}</p>
        </div>
        <div class="card-sub">
          <h3>Versión del cliente que exige el server</h3>
          <p><strong>${esc(state.serverVersion || '?')}</strong></p>
          <p class="muted">Sale de GameServerInfo - StartUp.dat (ServerVersion). Si no coincide con la del cliente, los jugadores ven «La versión no coincide».</p>
        </div>
      </div>
      ${checks.map((c) => `<div class="alert${c.level === 'error' ? '' : ' warning'}">${esc(T(c.text))}</div>`).join('')}
    `;
  }

  // ── Configuración del launcher ──────────────────────────────────────────────
  function releaseOptions(current) {
    const tags = releases.map((r) => r.tag);
    const options = [`<option value="">${esc(T('La que trae el launcher (no cambiar)'))}</option>`];
    if (current && !tags.includes(current)) options.push(`<option value="${esc(current)}" selected>${esc(current)}</option>`);
    for (const r of releases) {
      const label = r.prerelease ? `${r.tag} (${T('pre-release')})` : r.tag;
      options.push(`<option value="${esc(r.tag)}"${r.tag === current ? ' selected' : ''}>${esc(label)}</option>`);
    }
    return options.join('');
  }

  function renderConfig() {
    const c = state.config || {};
    const base = c.base || {};
    const pub = state.announce || {};
    const pubBase = pub.base || {};
    const lines = (list) => esc((list || []).join('\n'));
    return H`
      <div class="card-sub">
        <h3>Configuración del launcher</h3>
        <p class="muted">Lo que dejes vacío usa el valor configurado en el server (variables MU_LAUNCHER_*). Al guardar, el server lo firma y lo publica solo.</p>
        <form class="vp-config">
          <label for="vp-tag">Versión del cliente (base) que instala el launcher</label>
          <select id="vp-tag" name="baseTag">${releaseOptions(base.tag || '')}</select>
          <p class="muted">Tiene que ser la misma versión con la que armaste el parche (su main.exe). Al cambiarla, los jugadores bajan esa versión la próxima vez que abran el launcher.</p>

          <label for="vp-servers">ConnectServers (uno por línea, host:puerto)</label>
          <textarea id="vp-servers" name="connectServers" rows="2" placeholder="${lines(pub.connectServers) || 'mu.ejemplo.com:44405'}">${lines(c.connectServers)}</textarea>

          <label for="vp-news">Noticias del launcher</label>
          <textarea id="vp-news" name="news" rows="3" placeholder="${esc(pub.news || '')}">${esc(c.news || '')}</textarea>

          <label for="vp-web">Sitio web del server</label>
          <input id="vp-web" name="web" type="text" value="${esc(c.web || '')}" placeholder="${esc(pub.web || 'https://mu.ejemplo.com')}" />

          <details>
            <summary>Opciones avanzadas</summary>
            <label for="vp-urls">Direcciones de los parches (una por línea)</label>
            <textarea id="vp-urls" name="patchUrls" rows="2" placeholder="${lines(pub.patches && pub.patches.urls)}">${lines(c.patchUrls)}</textarea>
            <label for="vp-source">Origen de la base (dueño/repo de GitHub o URL)</label>
            <input id="vp-source" name="baseSource" type="text" value="${esc(base.source || '')}" placeholder="${esc(pubBase.source || 'EmanuelCatania/Mu-Linux')}" />
            <label for="vp-key">Clave pública de la base (64 hex)</label>
            <input id="vp-key" name="baseKey" type="text" value="${esc(base.key || '')}" placeholder="${esc(pubBase.key || '')}" />
          </details>

          <div class="actions">
            <button type="submit">Guardar</button>
          </div>
        </form>
      </div>
    `;
  }

  // ── Parches ─────────────────────────────────────────────────────────────────
  function folderPending(folder) {
    const s = state.status && state.status.patches;
    if (!s || !s.time) return true;
    return folder.mtime / 1000 > s.time;
  }

  function renderFolder(folder) {
    const pending = folderPending(folder);
    const files = folder.files.map((f) => H`
      <li>
        <span><code>${esc(f.path)}</code></span>
        <span class="meta">${esc(size(f.size))}</span>
        <button type="button" class="link-button" data-delete-file="${esc(f.path)}" data-folder="${esc(folder.name)}">Quitar</button>
      </li>`).join('');
    return H`
      <div class="card-sub vp-folder" data-folder="${esc(folder.name)}">
        <div class="row-between">
          <h4>${esc(folder.name)} <span class="muted">· ${esc(pending ? T('pendiente de publicar') : T('publicado'))}</span></h4>
          <button type="button" class="link-button" data-delete-folder="${esc(folder.name)}">Borrar parche</button>
        </div>
        <ul class="list">${files || H`<li><span class="muted">Carpeta vacía: subí archivos.</span></li>`}</ul>
        <div class="actions vp-upload">
          <label class="button-link">Subir zip (update.zip)
            <input type="file" accept=".zip" data-upload="zip" hidden />
          </label>
          <label class="button-link">Subir carpeta con la estructura del cliente
            <input type="file" webkitdirectory directory multiple data-upload="dir" hidden />
          </label>
          <label class="button-link">Subir archivos a la raíz (main.exe…)
            <input type="file" multiple data-upload="files" hidden />
          </label>
        </div>
        <div class="vp-progress muted"></div>
      </div>`;
  }

  function renderPatches() {
    const p = state.patches || { folders: [], ignored: [] };
    return H`
      <div class="card-sub">
        <div class="row-between">
          <h3>Parches</h3>
          <button type="button" class="vp-new">Nuevo parche</button>
        </div>
        <p class="muted">Cada parche es una carpeta con los archivos que cambian. Podés subir un zip con todo o una carpeta con la misma estructura que el cliente (main.exe en la raíz, Data/…). El primer parche tiene que traer el main.exe. Los .toml de Content/ no van en los parches. Cuando una carpeta deja de cambiar, el server la publica sola en menos de un minuto.</p>
        ${p.folders.length ? p.folders.slice().reverse().map(renderFolder).join('') : H`<p class="muted">No hay parches.</p>`}
        ${p.ignored && p.ignored.length ? `<div class="alert warning">${esc(T('Carpetas con nombre inválido (se ignoran): {list}', { list: p.ignored.join(', ') }))}</div>` : ''}
      </div>`;
  }

  function render() {
    if (!state) return;
    root.innerHTML = `<div class="vp-message alert hidden"></div>${renderStatus()}${renderConfig()}${renderPatches()}`;
    showMessage();
  }

  async function load() {
    if (busy || editingConfig) return;
    try {
      state = await api('GET', API);
      render();
    } catch (err) {
      root.innerHTML = `<div class="alert">${esc(err.message)}</div>`;
    }
  }

  async function loadReleases() {
    try {
      const source = (state && state.config.base && state.config.base.source) || '';
      const data = await api('GET', `${API}/releases${source ? `?source=${encodeURIComponent(source)}` : ''}`);
      releases = data.releases || [];
      if (!editingConfig) render();
    } catch {
      releases = [];
    }
  }

  // ── Subidas ─────────────────────────────────────────────────────────────────
  async function upload(folder, items, progress) {
    busy = true;
    try {
      let done = 0;
      for (const item of items) {
        progress.textContent = T('Subiendo {name} ({n} de {total})…', { name: item.path, n: done + 1, total: items.length });
        const query = new URLSearchParams({ folder, path: item.path });
        await api('PUT', `${API}/file?${query}`, item.file, { 'Content-Type': 'application/octet-stream' });
        done += 1;
      }
      message(T('Listo: {n} archivos subidos. El server los publica en menos de un minuto.', { n: done }), 'success');
    } finally {
      busy = false;
    }
  }

  function itemsFrom(input) {
    const files = Array.from(input.files || []);
    if (input.dataset.upload === 'zip') return files.slice(0, 1).map((file) => ({ file, path: 'update.zip' }));
    if (input.dataset.upload === 'dir') {
      // webkitRelativePath trae la carpeta elegida adelante: se saca.
      return files.map((file) => ({ file, path: file.webkitRelativePath.split('/').slice(1).join('/') || file.name }));
    }
    return files.map((file) => ({ file, path: file.name }));
  }

  root.addEventListener('change', async (event) => {
    const input = event.target;
    if (!input.matches('input[data-upload]')) return;
    const box = input.closest('.vp-folder');
    const items = itemsFrom(input).filter((i) => i.path);
    if (!box || !items.length) return;
    try {
      await upload(box.dataset.folder, items, box.querySelector('.vp-progress'));
    } catch (err) {
      message(err.message);
    }
    await load();
  });

  root.addEventListener('click', async (event) => {
    const target = event.target;
    try {
      if (target.matches('.vp-new')) {
        const data = await api('POST', `${API}/new`, {});
        message(T('Parche {name} creado: subí sus archivos.', { name: data.name }), 'success');
        await load();
      } else if (target.dataset.deleteFolder) {
        if (!window.confirm(T('¿Borrar el parche {name}? Si ya estaba publicado, sus archivos se quitan de la próxima versión.', { name: target.dataset.deleteFolder }))) return;
        await api('POST', `${API}/delete`, { folder: target.dataset.deleteFolder });
        await load();
      } else if (target.dataset.deleteFile) {
        await api('POST', `${API}/delete`, { folder: target.dataset.folder, path: target.dataset.deleteFile });
        await load();
      }
    } catch (err) {
      message(err.message);
    }
  });

  root.addEventListener('focusin', (event) => {
    if (event.target.closest('.vp-config')) editingConfig = true;
  });

  root.addEventListener('submit', async (event) => {
    if (!event.target.matches('.vp-config')) return;
    event.preventDefault();
    const form = new FormData(event.target);
    const body = Object.fromEntries(form.entries());
    try {
      await api('POST', `${API}/config`, body);
      editingConfig = false;
      await load();
      message(T('Configuración guardada. El server la publica en menos de un minuto.'), 'success');
    } catch (err) {
      message(err.message);
    }
  });

  load().then(loadReleases);
  // El estado de la publicación cambia solo (mu-patch watch): se refresca.
  setInterval(load, 15000);
}());
