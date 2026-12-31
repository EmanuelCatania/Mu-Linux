(function () {
  const messageEl = document.getElementById('backupMessage');
  const selectEl = document.getElementById('backupSelect');
  const labelEl = document.getElementById('backupLabel');
  const createBtn = document.getElementById('createBackupBtn');
  const restoreBtn = document.getElementById('restoreBackupBtn');
  if (!messageEl || !selectEl || !labelEl || !createBtn || !restoreBtn) return;

  function setMessage(text, isError) {
    messageEl.textContent = window.MuText.t(text || '');
    messageEl.classList.toggle('muted', !isError);
    messageEl.classList.toggle('backup-error', Boolean(isError));
  }

  async function loadSnapshots() {
    try {
      const res = await fetch('/admin/server-editor/api/backups');
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || 'No se pudo cargar');
      const snapshots = data.snapshots || [];
      selectEl.innerHTML = '';
      if (snapshots.length === 0) {
        const option = document.createElement('option');
        option.value = '';
        option.textContent = window.MuText.t('No hay backups');
        selectEl.appendChild(option);
        restoreBtn.disabled = true;
        return;
      }
      snapshots.forEach((snap) => {
        const option = document.createElement('option');
        option.value = snap.name;
        const sizeKb = Math.round((snap.size || 0) / 1024);
        option.textContent = `${snap.name} (${sizeKb} KB)`;
        selectEl.appendChild(option);
      });
      restoreBtn.disabled = false;
    } catch (err) {
      setMessage(err.message, true);
    }
  }

  createBtn.addEventListener('click', async () => {
    setMessage('Creando backup...', false);
    try {
      const res = await fetch('/admin/server-editor/api/backups/create', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ label: labelEl.value })
      });
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || 'No se pudo crear');
      setMessage('Backup creado correctamente.', false);
      await loadSnapshots();
    } catch (err) {
      setMessage(err.message, true);
    }
  });

  restoreBtn.addEventListener('click', async () => {
    const name = selectEl.value;
    if (!name) return;
    if (!window.confirm(window.MuText.t('Restaurar el snapshot {name}? Esto sobrescribira los datos actuales.', { name }))) return;
    setMessage('Restaurando backup...', false);
    try {
      const res = await fetch('/admin/server-editor/api/backups/restore', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ name })
      });
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || 'No se pudo restaurar');
      setMessage('Backup restaurado. Reinicia el GameServer.', false);
      await loadSnapshots();
    } catch (err) {
      setMessage(err.message, true);
    }
  });

  loadSnapshots();
})();
