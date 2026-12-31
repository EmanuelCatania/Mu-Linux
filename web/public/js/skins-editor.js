(function () {
  const root = document.getElementById('skins-editor');
  if (!root) return;
  const T = (s, p) => window.MuText.t(s, p);
  const KIND_NAMES = { set: 'Set', wings: 'Alas', pet: 'Pet', weapon: 'Arma' };
  const CLASS_NAMES = { dw: 'DW', dk: 'DK', fe: 'FE', mg: 'MG' };

  const state = { skins: [], codes: [], kinds: [], classes: [], keyMax: 15 };
  const esc = (s) => String(s ?? '').replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

  function setMessage(text, type) {
    const box = root.querySelector('.editor-message');
    if (!box) return;
    box.textContent = text || '';
    box.classList.toggle('hidden', !text);
    box.classList.toggle('success', type === 'success');
    box.classList.toggle('error', type === 'error');
  }

  function skinRow(s, n) {
    const kinds = state.kinds.map((k) => `<option value="${k}"${k === s.kind ? ' selected' : ''}>${esc(T(KIND_NAMES[k] || k))}</option>`).join('');
    const classes = state.classes.map((c) => `<label class="inline"><input type="checkbox" data-s="${n}" data-class="${c}"${s.classes.includes(c) ? ' checked' : ''}> ${CLASS_NAMES[c] || c}</label>`).join(' ');
    return `<tr>
      <td><input type="text" data-s="${n}" data-field="key" value="${esc(s.key)}" maxlength="${state.keyMax}" placeholder="${esc(T('carpeta'))}"></td>
      <td><select data-s="${n}" data-field="kind">${kinds}</select></td>
      <td>${classes}</td>
      <td><label class="inline"><input type="checkbox" data-s="${n}" data-field="free"${s.free ? ' checked' : ''}> ${esc(T('Gratis'))}</label></td>
      <td><button type="button" class="btn-danger" data-action="del-skin" data-n="${n}">${esc(T('Eliminar'))}</button></td>
    </tr>`;
  }

  function codeCard(c, n) {
    const keys = state.skins.map((s) => s.key).filter(Boolean);
    const boxes = keys.length
      ? keys.map((k) => `<label class="inline"><input type="checkbox" data-c="${n}" data-skin="${esc(k)}"${c.skins.includes(k) ? ' checked' : ''}> ${esc(k)}</label>`).join(' ')
      : `<span class="muted">${esc(T('Primero agregá skins.'))}</span>`;
    return `<div class="card-sub">
      <div class="row-between">
        <label class="field">${esc(T('Código'))}
          <input type="text" data-c="${n}" data-field="code" value="${esc(c.code)}" maxlength="${state.keyMax}" placeholder="${esc(T('ej. navidad2026'))}">
        </label>
        <button type="button" class="btn-danger" data-action="del-code" data-n="${n}">${esc(T('Eliminar código'))}</button>
      </div>
      <p class="muted">${esc(T('Skins que desbloquea:'))}</p>
      <div>${boxes}</div>
    </div>`;
  }

  function render() {
    root.innerHTML = `
      <div class="editor-message alert hidden" role="alert"></div>
      <h3>${esc(T('Skins'))}</h3>
      <p class="muted">${esc(T('La clave es el nombre de la carpeta en Content/skin/ del cliente (1 a 15 letras: a-z, 0-9, _ y -). Los archivos de la skin se reparten con el menú de parches.'))}</p>
      <table class="table">
        <thead><tr>
          <th>${esc(T('Carpeta'))}</th><th>${esc(T('Tipo'))}</th><th>${esc(T('Clases (ninguna = todas)'))}</th><th></th><th></th>
        </tr></thead>
        <tbody>${state.skins.map(skinRow).join('')}</tbody>
      </table>
      <div class="spawn-actions"><button type="button" data-action="add-skin">${esc(T('Nueva skin'))}</button></div>
      <h3>${esc(T('Códigos'))}</h3>
      <p class="muted">${esc(T('Se canjean en el juego con /skin <código> o en la ventana de skins (K). Cada cuenta puede canjear un código una sola vez.'))}</p>
      ${state.codes.length ? state.codes.map(codeCard).join('') : `<p class="muted">${esc(T('Todavía no hay códigos.'))}</p>`}
      <div class="spawn-actions">
        <button type="button" data-action="add-code">${esc(T('Nuevo código'))}</button>
        <button type="button" data-action="save">${esc(T('Guardar'))}</button>
      </div>`;
  }

  root.addEventListener('change', (ev) => {
    const el = ev.target;
    if (el.dataset.s !== undefined) {
      const s = state.skins[Number(el.dataset.s)];
      if (el.dataset.class) {
        s.classes = state.classes.filter((c) => (c === el.dataset.class ? el.checked : s.classes.includes(c)));
      } else if (el.dataset.field === 'free') {
        s.free = el.checked;
      } else if (el.dataset.field === 'key') {
        // Cambia la clave también en los códigos que la desbloquean.
        const before = s.key;
        s.key = el.value.trim().toLowerCase();
        for (const c of state.codes) c.skins = c.skins.map((k) => (k === before ? s.key : k));
        render();
      } else if (el.dataset.field) {
        s[el.dataset.field] = el.value;
      }
    } else if (el.dataset.c !== undefined) {
      const c = state.codes[Number(el.dataset.c)];
      if (el.dataset.skin) {
        c.skins = el.checked ? [...c.skins, el.dataset.skin] : c.skins.filter((k) => k !== el.dataset.skin);
      } else if (el.dataset.field === 'code') {
        c.code = el.value.trim().toLowerCase();
        el.value = c.code;
      }
    }
  });

  async function save() {
    try {
      const res = await fetch('/admin/server-editor/api/skins', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ skins: state.skins, codes: state.codes })
      });
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || T('No se pudo guardar'));
      setMessage(T('Guardado. El servidor recarga las skins en unos segundos.'), 'success');
    } catch (err) {
      setMessage(err.message, 'error');
    }
  }

  root.addEventListener('click', (ev) => {
    const el = ev.target.closest('[data-action]');
    if (!el) return;
    const n = Number(el.dataset.n);
    switch (el.dataset.action) {
      case 'add-skin':
        state.skins.push({ key: '', kind: 'wings', classes: [], free: false });
        break;
      case 'del-skin': {
        const key = state.skins[n].key;
        if (!window.confirm(T('¿Eliminar esta skin? También se quita de los códigos.'))) return;
        state.skins.splice(n, 1);
        for (const c of state.codes) c.skins = c.skins.filter((k) => k !== key);
        break;
      }
      case 'add-code':
        state.codes.push({ code: '', skins: [] });
        break;
      case 'del-code':
        if (!window.confirm(T('¿Eliminar este código?'))) return;
        state.codes.splice(n, 1);
        break;
      case 'save':
        save();
        return;
      default:
        return;
    }
    render();
  });

  async function init() {
    root.innerHTML = '<div class="editor-message alert hidden" role="alert"></div>';
    try {
      const res = await fetch('/admin/server-editor/api/skins');
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || T('No se pudo cargar'));
      state.skins = data.skins;
      state.codes = data.codes;
      state.kinds = data.kinds;
      state.classes = data.classes;
      state.keyMax = data.keyMax;
      render();
    } catch (err) {
      setMessage(err.message, 'error');
    }
  }

  init();
})();
