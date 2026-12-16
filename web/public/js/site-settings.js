(() => {
  // Configuración > información del servidor: + suma una fila vacía (hasta
  // data-max) y × quita la suya.  Siempre queda al menos una para escribir.
  const table = document.querySelector('[data-site-info]');
  const add = document.querySelector('[data-add-row]');
  if (table && add) {
    const body = table.tBodies[0];
    const max = Number(table.dataset.max) || 12;
    const refresh = () => { add.disabled = body.rows.length >= max; };
    add.addEventListener('click', () => {
      if (body.rows.length >= max) return;
      const row = body.rows[0].cloneNode(true);
      row.querySelectorAll('input').forEach((input) => { input.value = ''; input.placeholder = ''; });
      body.appendChild(row);
      row.querySelector('input').focus();
      refresh();
    });
    body.addEventListener('click', (event) => {
      const button = event.target.closest('[data-remove-row]');
      if (!button) return;
      const row = button.closest('tr');
      if (body.rows.length > 1) row.remove();
      else row.querySelectorAll('input').forEach((input) => { input.value = ''; });
      refresh();
    });
    refresh();
  }
  const language = document.getElementById('site-language');
  language?.addEventListener('change', () => {
    const url = new URL(location.href);
    url.searchParams.set('previewLanguage', language.value);
    url.searchParams.set('previewTheme', document.querySelector('input[name="theme"]:checked').value);
    url.searchParams.delete('saved');
    location.assign(url);
  });
  const box = document.querySelector('[data-editor-status]');
  const button = document.getElementById('check-editor');
  if (!box || !button) return;
  button.addEventListener('click', async () => {
    button.disabled = true;
    let status = 'disconnected';
    try {
      const response = await fetch('/admin/settings/editor-status', { cache: 'no-store' });
      if (response.ok) status = (await response.json()).status;
    } catch { /* La falta de respuesta se muestra como desconexión. */ }
    if (!['connected', 'disconnected', 'disabled'].includes(status)) status = 'disconnected';
    box.querySelector('.status-dot').className = `status-dot ${status}`;
    box.querySelector('[data-status-label]').textContent = box.dataset[status];
    button.disabled = false;
  });
})();
