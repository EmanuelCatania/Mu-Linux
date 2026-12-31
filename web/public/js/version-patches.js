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
  let busy = false;        // una subida en curso o escribiendo la subcarpeta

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
    const manifestHtml = m
      ? H`<p><strong>${m.version}</strong> · ${T('{n} archivos', { n: m.files })}</p>
        <p class="muted">${m.requires && m.requires.base ? T('Armado con el cliente {v}', { v: m.requires.base }) : ''}</p>`
      : H`<p class="muted">Todavía no se publicó ningún parche.</p>`;
    const checksHtml = checks.map((c) => H`
      <div class="alert${c.level === 'error' ? '' : ' warning'}">${c.key ? T(c.key, c.params) : T(c.text)}</div>
    `).join('');
    return H`
      <div class="editor-grid">
        <div class="card-sub">
          <h3>Versión del cliente que instala el launcher</h3>
          <p><strong>${tag.tag || T('La que trae el launcher')}</strong></p>
          <p class="muted">${tag.from || T('No hay ninguna elegida: el launcher usa la versión con la que se compiló.')}</p>
        </div>
        <div class="card-sub">
          <h3>Parche publicado</h3>
          ${window.MuText.raw(manifestHtml)}
          <p class="muted">${patchState()}</p>
        </div>
        <div class="card-sub">
          <h3>Versión del cliente que exige el server</h3>
          <p><strong>${state.serverVersion || '?'}</strong></p>
          <p class="muted">Sale de GameServerInfo - StartUp.dat (ServerVersion). Si no coincide con la del cliente, los jugadores ven «La versión no coincide».</p>
        </div>
      </div>
      ${window.MuText.raw(checksHtml)}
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
    const lines = (list) => (list || []).join('\n');
    return H`
      <div class="card-sub">
        <h3>Configuración del launcher</h3>
        <p class="muted">Lo que dejes vacío usa el valor configurado en el server (variables MU_LAUNCHER_*). Al guardar, el server lo firma y lo publica solo.</p>
        <form class="vp-config">
          <label for="vp-tag">Versión del cliente (base) que instala el launcher</label>
          <select id="vp-tag" name="baseTag">${window.MuText.raw(releaseOptions(base.tag || ''))}</select>
          <p class="muted">Tiene que ser la misma versión con la que armaste el parche (su main.exe). Al cambiarla, los jugadores bajan esa versión la próxima vez que abran el launcher.</p>

          <label for="vp-servers">ConnectServers (uno por línea, host:puerto)</label>
          <textarea id="vp-servers" name="connectServers" rows="2" placeholder="${lines(pub.connectServers) || 'mu.ejemplo.com:44405'}">${lines(c.connectServers)}</textarea>

          <label for="vp-news">Noticias del launcher</label>
          <textarea id="vp-news" name="news" rows="3" placeholder="${pub.news || ''}">${c.news || ''}</textarea>

          <label for="vp-web">Sitio web del server</label>
          <input id="vp-web" name="web" type="text" value="${c.web || ''}" placeholder="${pub.web || 'https://mu.ejemplo.com'}" />

          <details>
            <summary>Opciones avanzadas</summary>
            <label for="vp-urls">Direcciones de los parches (una por línea)</label>
            <textarea id="vp-urls" name="patchUrls" rows="2" placeholder="${lines(pub.patches && pub.patches.urls)}">${lines(c.patchUrls)}</textarea>
            <label for="vp-source">Origen de la base (dueño/repo de GitHub o URL)</label>
            <input id="vp-source" name="baseSource" type="text" value="${base.source || ''}" placeholder="${pubBase.source || 'owner/repo'}" />
            <label for="vp-key">Clave pública de la base (64 hex)</label>
            <input id="vp-key" name="baseKey" type="text" value="${base.key || ''}" placeholder="${pubBase.key || ''}" />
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
    // Los .toml de Content no van en el parche: el server los reparte desde
    // Data/ClientContent.  Cada carpeta de set o de item trae el suyo, así que
    // se marcan para que no pasen sin verse.
    const isToml = (f) => /\.toml$/i.test(f.path);
    const hasToml = folder.files.some(isToml);
    const files = folder.files.map((f) => H`
      <li>
        <span><code>${f.path}</code>${isToml(f) ? window.MuText.raw(H` <strong class="vp-toml">no va en el parche</strong>`) : ''}</span>
        <span class="meta">${size(f.size)}</span>
        <button type="button" class="link-button" data-delete-file="${f.path}" data-folder="${folder.name}">Quitar</button>
      </li>`).join('');
    const hasTomlHtml = hasToml
      ? H`<p class="alert warning">Los .toml marcados no se publican con el parche: copialos a Data/ClientContent del server, con la misma ruta sin "Content/", y quitalos de acá.</p>`
      : '';
    const filesHtml = files || H`<li><span class="muted">Carpeta vacía: subí archivos.</span></li>`;
    return H`
      <div class="card-sub vp-folder" data-folder="${folder.name}">
        <div class="row-between">
          <h4>${folder.name} <span class="muted">· ${!folder.files.length ? T('vacío') : pending ? T('pendiente de publicar') : T('publicado')}</span></h4>
          <button type="button" class="link-button" data-delete-folder="${folder.name}">Borrar parche</button>
        </div>
        ${window.MuText.raw(hasTomlHtml)}
        <ul class="list">${window.MuText.raw(filesHtml)}</ul>
        <div class="vp-drop">
          <p>Arrastrá acá archivos, carpetas o comprimidos (.zip, .rar, .7z, .tar.gz). Los comprimidos se descomprimen en el parche.</p>
          <div class="actions">
            <label class="vp-pick">Elegir archivos o comprimidos
              <input type="file" multiple data-upload="files" hidden />
            </label>
            <label class="vp-pick">Elegir una carpeta
              <input type="file" webkitdirectory directory multiple data-upload="dir" hidden />
            </label>
          </div>
          <label>Subcarpeta del cliente donde van (opcional)
            <input type="text" class="vp-dest" placeholder="Vacío: la raíz del cliente (donde está main.exe). Ej: Data/Item" />
          </label>
        </div>
        <div class="vp-progress muted"></div>
      </div>`;
  }

  function renderPatches() {
    const p = state.patches || { folders: [], ignored: [] };
    const foldersHtml = p.folders.length
      ? p.folders.slice().reverse().map(renderFolder).join('')
      : H`<p class="muted">No hay parches.</p>`;
    const ignoredHtml = p.ignored && p.ignored.length
      ? H`<div class="alert warning">${T('Carpetas con nombre inválido (se ignoran): {list}', { list: p.ignored.join(', ') })}</div>`
      : '';
    return H`
      <div class="card-sub">
        <div class="row-between">
          <h3>Parches</h3>
          <button type="button" class="vp-new">Nuevo parche</button>
        </div>
        <p class="muted">Cada parche es una carpeta con los archivos que cambian, con la misma estructura que el cliente (main.exe en la raíz, Data/…). Podés subir comprimidos (zip, rar, 7z), carpetas o archivos sueltos, todo junto o de a partes. El primer parche tiene que traer el main.exe. Los .toml de Content/ no van en los parches. Cuando una carpeta deja de cambiar, el server la publica sola en menos de un minuto.</p>
        ${window.MuText.raw(foldersHtml)}
        ${window.MuText.raw(ignoredHtml)}
      </div>`;
  }

  // Tres partes: el estado y los parches se refrescan solos; el formulario de
  // configuración sólo se dibuja al cargar y al guardar, así un refresco no
  // borra lo que se está escribiendo.
  function part(name) {
    let el = root.querySelector(`.vp-part-${name}`);
    if (!el) {
      root.innerHTML = '<div class="vp-message alert hidden" role="alert"></div><div class="vp-part-status"></div>'
        + '<div class="vp-part-config"></div><div class="vp-part-patches"></div>';
      el = root.querySelector(`.vp-part-${name}`);
    }
    return el;
  }

  function render({ config = false } = {}) {
    if (!state) return;
    part('status').innerHTML = renderStatus();
    part('patches').innerHTML = renderPatches();
    if (config || !part('config').innerHTML) part('config').innerHTML = renderConfig();
    showMessage();
  }

  // auto: el refresco periódico, que se saltea durante una subida o mientras se
  // escribe la subcarpeta.  Lo que hace el usuario recarga siempre.
  async function load({ config = false, auto = false } = {}) {
    if (auto && busy) return;
    try {
      state = await api('GET', API);
      render({ config });
    } catch (err) {
      message(err.message);
    }
  }

  async function loadReleases() {
    try {
      const source = (state && state.config.base && state.config.base.source) || '';
      const data = await api('GET', `${API}/releases${source ? `?source=${encodeURIComponent(source)}` : ''}`);
      releases = data.releases || [];
      // Sólo si no se está escribiendo en el formulario.
      if (!part('config').contains(document.activeElement)) render({ config: true });
    } catch {
      releases = [];
    }
  }

  // ── Subidas ─────────────────────────────────────────────────────────────────
  const ARCHIVE = /\.(zip|rar|7z|tar|tgz|tar\.gz|tar\.bz2|tar\.xz)$/i;
  // Carpetas que ya son del cliente: si el usuario sube "Data", va como Data/…;
  // cualquier otra carpeta de arriba se toma como envoltorio y se saca.
  const CLIENT_ROOTS = ['data', 'content', 'launcher', 'system', 'user', 'music'];

  function cleanDest(value) {
    const text = String(value || '').replace(/\\/g, '/').trim();
    // Bucle y no /^\/+|\/+$/, que es cuadrática con muchas barras seguidas.
    let start = 0;
    let end = text.length;
    while (start < end && text[start] === '/') start++;
    while (end > start && text[end - 1] === '/') end--;
    return text.slice(start, end).trim();
  }

  function joinPath(dest, rel) {
    return dest ? `${dest}/${rel}` : rel;
  }

  // Ruta dentro de una carpeta elegida o arrastrada: "MiParche/Data/x" -> "Data/x".
  function folderRelative(parts) {
    if (parts.length > 1 && !CLIENT_ROOTS.includes(parts[0].toLowerCase())) return parts.slice(1).join('/');
    return parts.join('/');
  }

  async function upload(folder, items, dest, progress) {
    busy = true;
    const skipped = [];
    let files = 0;
    try {
      let n = 0;
      for (const item of items) {
        n += 1;
        progress.textContent = T('Subiendo {name} ({n} de {total})…', { name: item.archive ? item.file.name : item.path, n, total: items.length });
        if (item.archive) {
          progress.textContent = T('Subiendo y descomprimiendo {name} ({n} de {total})…', { name: item.file.name, n, total: items.length });
          const query = new URLSearchParams({ folder, name: item.file.name, dest });
          const data = await api('PUT', `${API}/archive?${query}`, item.file, { 'Content-Type': 'application/octet-stream' });
          files += (data.files || []).length;
          skipped.push(...(data.skipped || []));
        } else {
          const query = new URLSearchParams({ folder, path: item.path });
          await api('PUT', `${API}/file?${query}`, item.file, { 'Content-Type': 'application/octet-stream' });
          files += 1;
        }
      }
      let text = T('Listo: {n} archivos en el parche. El server los publica en menos de un minuto.', { n: files });
      if (skipped.length) text += ` ${T('Se descartaron {n} (enlaces o rutas no válidas): {list}', { n: skipped.length, list: skipped.slice(0, 5).join(', ') })}`;
      message(text, 'success');
    } finally {
      busy = false;
      progress.textContent = '';
    }
  }

  // Archivos elegidos sueltos: los comprimidos se descomprimen, el resto va a dest.
  function looseItems(files, dest) {
    return files.map((file) => (ARCHIVE.test(file.name)
      ? { file, archive: true }
      : { file, path: joinPath(dest, file.name) }));
  }

  function folderItems(files, dest) {
    return files
      .map((file) => ({ file, path: joinPath(dest, folderRelative(file.webkitRelativePath.split('/'))) }))
      .filter((i) => i.path);
  }

  // Lo que se arrastra puede traer carpetas: se recorren con la API de entradas.
  function readEntry(entry, prefix) {
    return new Promise((resolve) => {
      if (entry.isFile) {
        entry.file((file) => resolve([{ file, parts: [...prefix, entry.name] }]), () => resolve([]));
        return;
      }
      const reader = entry.createReader();
      const all = [];
      const next = () => reader.readEntries(async (batch) => {
        if (!batch.length) {
          const nested = await Promise.all(all.map((e) => readEntry(e, [...prefix, entry.name])));
          resolve(nested.flat());
          return;
        }
        all.push(...batch);
        next();
      }, () => resolve([]));
      next();
    });
  }

  async function droppedItems(dataTransfer, dest) {
    const entries = Array.from(dataTransfer.items || [])
      .map((item) => (item.webkitGetAsEntry ? item.webkitGetAsEntry() : null))
      .filter(Boolean);
    if (!entries.length) return looseItems(Array.from(dataTransfer.files || []), dest);
    const items = [];
    for (const entry of entries) {
      if (entry.isFile) {
        const [one] = await readEntry(entry, []);
        if (one) items.push(...looseItems([one.file], dest));
      } else {
        for (const found of await readEntry(entry, [])) {
          const rel = folderRelative(found.parts);
          if (rel) items.push({ file: found.file, path: joinPath(dest, rel) });
        }
      }
    }
    return items;
  }

  async function runUpload(box, items) {
    if (!box || !items.length) return;
    try {
      await upload(box.dataset.folder, items, cleanDest(box.querySelector('.vp-dest').value), box.querySelector('.vp-progress'));
    } catch (err) {
      message(err.message);
    }
    await load();
  }

  root.addEventListener('change', async (event) => {
    const input = event.target;
    if (!input.matches('input[data-upload]')) return;
    const box = input.closest('.vp-folder');
    const dest = cleanDest(box.querySelector('.vp-dest').value);
    const files = Array.from(input.files || []);
    await runUpload(box, input.dataset.upload === 'dir' ? folderItems(files, dest) : looseItems(files, dest));
  });

  root.addEventListener('dragover', (event) => {
    const drop = event.target.closest('.vp-drop');
    if (!drop) return;
    event.preventDefault();
    drop.classList.add('vp-over');
  });

  root.addEventListener('dragleave', (event) => {
    const drop = event.target.closest('.vp-drop');
    if (drop && !drop.contains(event.relatedTarget)) drop.classList.remove('vp-over');
  });

  root.addEventListener('drop', async (event) => {
    const drop = event.target.closest('.vp-drop');
    if (!drop) return;
    event.preventDefault();
    drop.classList.remove('vp-over');
    const box = drop.closest('.vp-folder');
    await runUpload(box, await droppedItems(event.dataTransfer, cleanDest(box.querySelector('.vp-dest').value)));
  });

  // Escribir en la subcarpeta no tiene que cortarse con el refresco automático.
  root.addEventListener('focusin', (event) => {
    if (event.target.matches('.vp-dest')) busy = true;
  });
  root.addEventListener('focusout', (event) => {
    if (event.target.matches('.vp-dest')) busy = false;
  });

  root.addEventListener('click', async (event) => {
    const target = event.target;
    try {
      if (target.matches('.vp-new')) {
        const data = await api('POST', `${API}/new`, {});
        message(data.reused
          ? T('El parche {name} todavía está vacío: subí ahí sus archivos.', { name: data.name })
          : T('Parche {name} creado: subí sus archivos.', { name: data.name }), 'success');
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

  root.addEventListener('submit', async (event) => {
    if (!event.target.matches('.vp-config')) return;
    event.preventDefault();
    const form = new FormData(event.target);
    const body = Object.fromEntries(form.entries());
    try {
      await api('POST', `${API}/config`, body);
      await load({ config: true });
      message(T('Configuración guardada. El server la publica en menos de un minuto.'), 'success');
    } catch (err) {
      message(err.message);
    }
  });

  load({ config: true }).then(loadReleases);
  // El estado de la publicación cambia solo (mu-patch watch): se refresca.
  setInterval(() => load({ auto: true }), 15000);
}());
