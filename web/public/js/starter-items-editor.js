(function () {
  const root = document.getElementById('starter-items-editor');
  if (!root) return;

  const t = (text, params) => window.MuText.t(text, params);
  const escapeHtml = (value) => String(value).replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

  const state = {
    packs: [],
    classes: [],
    selected: -1,
    names: new Map(), // "sección,índice" -> nombre
    maxPacks: 32,
    maxItems: 32,
    maxName: 60
  };

  function setMessage(text, type) {
    const box = root.querySelector('.editor-message');
    if (!box) return;
    if (!text) {
      box.textContent = '';
      box.classList.add('hidden');
      return;
    }
    box.textContent = text;
    box.classList.remove('hidden');
    box.classList.toggle('success', type === 'success');
    box.classList.toggle('error', type === 'error');
  }

  const itemName = (item) => state.names.get(`${item.section},${item.index}`) || '?';
  const itemLabel = (item) => `${item.section},${item.index} - ${itemName(item)}`;
  const current = () => state.packs[state.selected] || null;

  function buildLayout() {
    root.innerHTML = window.MuText.html`
      <div class="editor-message alert hidden"></div>
      <p class="muted">Un personaje recibe todos los packs de su clase, una sola vez, la primera vez que entra al juego. Los cambios valen para los personajes que todavía no entraron nunca.</p>
      <div class="spawn-toolbar">
        <div class="spawn-toolbar-group">
          <button type="button" id="starter-add-pack">Agregar pack</button>
          <button type="button" id="starter-save">Guardar</button>
        </div>
      </div>
      <div class="spawn-editor" style="grid-template-columns: 260px minmax(0, 1fr)">
        <div class="spawn-list">
          <h3>Packs</h3>
          <ul id="starter-pack-list" class="simple-list"></ul>
        </div>
        <div class="spawn-form" id="starter-pack-form"></div>
      </div>
      <datalist id="starter-item-options"></datalist>
    `;
  }

  function renderList() {
    const list = root.querySelector('#starter-pack-list');
    list.innerHTML = '';
    if (!state.packs.length) {
      const empty = document.createElement('li');
      empty.textContent = t('Sin packs: los personajes nuevos no reciben nada.');
      empty.classList.add('muted');
      list.appendChild(empty);
      return;
    }
    state.packs.forEach((pack, index) => {
      const item = document.createElement('li');
      const classes = pack.classes.length ? pack.classes.join(' ') : '-';
      item.textContent = `${pack.name || t('Pack sin nombre')} (${classes}) · ${pack.items.length}`;
      item.dataset.index = String(index);
      if (index === state.selected) item.classList.add('selected');
      list.appendChild(item);
    });
  }

  function itemRow(item, index) {
    const check = (field) => `<input type="checkbox" style="width: auto" data-field="${field}" ${item[field] ? 'checked' : ''} />`;
    const number = (field, max) => `<input type="number" data-field="${field}" min="0" max="${max}" value="${item[field]}" style="width: 4.5em" />`;
    return `<tr data-item="${index}">
      <td>${escapeHtml(itemLabel(item))}</td>
      <td>${number('level', 15)}</td>
      <td>${check('skill')}</td>
      <td>${check('luck')}</td>
      <td>${number('option', 7)}</td>
      <td>${number('excellent', 63)}</td>
      <td>${number('durability', 255)}</td>
      <td><button type="button" class="link-button" data-remove="${index}">${escapeHtml(t('Quitar'))}</button></td>
    </tr>`;
  }

  function renderForm() {
    const form = root.querySelector('#starter-pack-form');
    const pack = current();
    if (!pack) {
      form.innerHTML = '';
      return;
    }
    const classes = state.classes.map((entry) => `<label style="display: inline-flex; align-items: center; gap: 6px; margin-right: 16px"><input type="checkbox" style="width: auto" data-class="${entry}" ${pack.classes.includes(entry) ? 'checked' : ''} /> ${entry}</label>`).join('');
    const rows = pack.items.map(itemRow).join('');
    const warning = pack.classes.length ? '' : `<p class="muted">${escapeHtml(t('Ninguna clase marcada: no lo recibe nadie.'))}</p>`;
    const empty = pack.items.length ? '' : `<p class="muted">${escapeHtml(t('Este pack no tiene ítems.'))}</p>`;
    form.innerHTML = window.MuText.html`
      <label>Nombre del pack</label>
      <input type="text" id="starter-pack-name" maxlength="${state.maxName}" value="${escapeHtml(pack.name)}" />
      <label>Clases que lo reciben</label>
      <div>${classes}</div>
      ${warning}
      <h3>Ítems del pack</h3>
      <table class="table">
        <thead>
          <tr><th>Ítem</th><th>Nivel</th><th>Skill</th><th>Suerte</th><th>Opción</th><th>Excelente</th><th>Durabilidad</th><th></th></tr>
        </thead>
        <tbody id="starter-item-rows">${rows}</tbody>
      </table>
      ${empty}
      <p class="muted">Durabilidad 0 deja la que le toca al ítem. Excelente es la máscara de opciones (0 a 63).</p>
      <div class="spawn-toolbar-group" style="margin-top: 8px">
        <input type="text" id="starter-item-search" style="min-width: 320px" list="starter-item-options" placeholder="Buscar ítem..." />
        <button type="button" id="starter-add-item">Agregar ítem</button>
      </div>
      <div class="spawn-actions">
        <button type="button" id="starter-delete-pack" class="link-button">Eliminar pack</button>
      </div>
    `;
  }

  function render() {
    renderList();
    renderForm();
  }

  function clamp(value, max) {
    const number = Math.trunc(Number(value));
    if (!Number.isFinite(number) || number < 0) return 0;
    return number > max ? max : number;
  }

  function bindEvents() {
    root.querySelector('#starter-pack-list').addEventListener('click', (event) => {
      const item = event.target.closest('li[data-index]');
      if (!item) return;
      state.selected = Number(item.dataset.index);
      render();
    });

    root.querySelector('#starter-add-pack').addEventListener('click', () => {
      if (state.packs.length >= state.maxPacks) {
        setMessage(t('El server lee hasta {max} packs.', { max: state.maxPacks }), 'error');
        return;
      }
      state.packs.push({ name: t('Nuevo pack'), classes: state.classes.slice(), items: [] });
      state.selected = state.packs.length - 1;
      setMessage('');
      render();
    });

    const form = root.querySelector('#starter-pack-form');

    form.addEventListener('input', (event) => {
      const pack = current();
      if (!pack) return;
      const target = event.target;
      if (target.id === 'starter-pack-name') {
        pack.name = target.value;
        renderList();
      }
    });

    form.addEventListener('change', (event) => {
      const pack = current();
      if (!pack) return;
      const target = event.target;
      if (target.dataset.class) {
        // Se guardan en el orden de siempre, no en el de los clics.
        const marked = new Set(pack.classes);
        if (target.checked) marked.add(target.dataset.class); else marked.delete(target.dataset.class);
        pack.classes = state.classes.filter((entry) => marked.has(entry));
        render();
        return;
      }
      const row = target.closest('tr[data-item]');
      if (!row || !target.dataset.field) return;
      const item = pack.items[Number(row.dataset.item)];
      if (!item) return;
      if (target.type === 'checkbox') {
        item[target.dataset.field] = target.checked;
      } else {
        item[target.dataset.field] = clamp(target.value, Number(target.max));
        target.value = item[target.dataset.field];
      }
    });

    form.addEventListener('click', (event) => {
      const pack = current();
      if (!pack) return;
      const target = event.target;
      if (target.dataset.remove !== undefined) {
        pack.items.splice(Number(target.dataset.remove), 1);
        render();
        return;
      }
      if (target.id === 'starter-delete-pack') {
        state.packs.splice(state.selected, 1);
        state.selected = Math.min(state.selected, state.packs.length - 1);
        render();
        return;
      }
      if (target.id === 'starter-add-item') {
        if (pack.items.length >= state.maxItems) {
          setMessage(t('Un pack lleva hasta {max} ítems.', { max: state.maxItems }), 'error');
          return;
        }
        // La lista ofrece "sección,índice - nombre"; alcanza con los dos números.
        const match = String(root.querySelector('#starter-item-search').value).match(/^\s*(\d+)\s*,\s*(\d+)/);
        if (!match || !state.names.has(`${Number(match[1])},${Number(match[2])}`)) {
          setMessage(t('Elegí un ítem de la lista.'), 'error');
          return;
        }
        pack.items.push({ section: Number(match[1]), index: Number(match[2]), level: 0, skill: false, luck: false, option: 0, excellent: 0, durability: 0 });
        setMessage('');
        render();
      }
    });

    root.querySelector('#starter-save').addEventListener('click', async () => {
      try {
        const res = await fetch('/admin/server-editor/api/starter-items', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ packs: state.packs })
        });
        const data = await res.json();
        if (!res.ok) throw new Error(data.error || t('No se pudo guardar'));
        const reload = await fetch('/admin/server-editor/api/reload', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ target: 'util' })
        });
        if (!reload.ok) {
          setMessage(t('Guardado, pero no se pudo recargar en el server.'), 'error');
        } else {
          setMessage(t('Guardado y recargado en el servidor.'), 'success');
        }
      } catch (err) {
        setMessage(err.message, 'error');
      }
    });
  }

  async function loadInitialData() {
    const [packsRes, defsRes] = await Promise.all([
      fetch('/admin/server-editor/api/starter-items'),
      fetch('/admin/item-defs.json')
    ]);
    const data = await packsRes.json();
    if (!packsRes.ok) throw new Error(data.error || t('No se pudo cargar'));
    state.packs = data.packs || [];
    state.classes = data.classes || [];
    state.maxPacks = data.maxPacks || state.maxPacks;
    state.maxItems = data.maxItems || state.maxItems;
    state.maxName = data.maxName || state.maxName;
    const defs = defsRes.ok ? (await defsRes.json()).items || [] : [];
    const options = root.querySelector('#starter-item-options');
    for (const def of defs) {
      state.names.set(`${def.section},${def.index}`, def.name);
      const option = document.createElement('option');
      option.value = `${def.section},${def.index} - ${def.name}`;
      options.appendChild(option);
    }
  }

  async function init() {
    buildLayout();
    bindEvents();
    try {
      await loadInitialData();
      state.selected = state.packs.length ? 0 : -1;
      render();
    } catch (err) {
      setMessage(err.message, 'error');
    }
  }

  init();
})();
