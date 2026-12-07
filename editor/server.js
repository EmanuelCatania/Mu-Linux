const express = require('express');
const rateLimit = require('express-rate-limit');
const fs = require('fs');
const fsp = fs.promises;
const path = require('path');
const { execFile } = require('child_process');

const app = express();

const PORT = Number(process.env.PORT || process.env.EDITOR_PORT || 8090);
const MU_ROOT = process.env.EDITOR_MU_ROOT || '/mu';
const BACKUP_DIR = process.env.EDITOR_BACKUP_DIR || path.join(MU_ROOT, '.editor-backups');
const MAX_BACKUPS = Math.max(0, Number.parseInt(process.env.EDITOR_MAX_BACKUPS || '5', 10) || 5);
const SNAPSHOT_DIR = path.join(BACKUP_DIR, '_snapshots');
const MAX_SNAPSHOTS = Math.max(0, Number.parseInt(process.env.EDITOR_MAX_SNAPSHOTS || '5', 10) || 5);

const ALLOWED_PREFIXES = [
  'Data/',
  'GameServer/DATA/',
  'GameServer/Data/'
];

function isEnabled() {
  const value = String(process.env.EDITOR_ENABLED || '0').toLowerCase();
  return value === '1' || value === 'true' || value === 'yes';
}

function execTar(args) {
  return new Promise((resolve, reject) => {
    execFile('tar', args, (err, stdout, stderr) => {
      if (err) {
        return reject(new Error(stderr || err.message));
      }
      return resolve(stdout);
    });
  });
}

function sanitizeLabel(label) {
  // Se recorta antes de las regex: una etiqueta enorme de guiones hacía
  // cuadrática la limpieza de los extremos.
  const raw = String(label || '').trim().slice(0, 200);
  if (!raw) return '';
  return raw.toLowerCase().replace(/[^a-z0-9_-]+/g, '-').replace(/^-+/, '').replace(/-+$/, '').slice(0, 40);
}

function normalizeRelativePath(input) {
  const raw = String(input || '').trim().replace(/\\/g, '/');
  if (!raw || raw.includes('\u0000')) {
    throw new Error('Invalid path');
  }

  const hasPrefix = ALLOWED_PREFIXES.some((prefix) => raw.startsWith(prefix));
  if (!hasPrefix) {
    throw new Error('Path not allowed');
  }
  // La clave privada del server (Data/Keys) no sale nunca por el editor.
  if (/^Data\/Keys(\/|$)/i.test(raw)) {
    throw new Error('Path not allowed');
  }

  const abs = path.resolve(MU_ROOT, raw);
  const muRootAbs = path.resolve(MU_ROOT) + path.sep;
  if (!abs.startsWith(muRootAbs)) {
    throw new Error('Path escapes root');
  }

  return { rel: raw, abs };
}

async function ensureBackup(filePath, relPath) {
  if (!MAX_BACKUPS) {
    return [];
  }

  try {
    await fsp.access(filePath, fs.constants.F_OK);
  } catch {
    return [];
  }

  const dir = path.join(BACKUP_DIR, relPath);
  await fsp.mkdir(dir, { recursive: true });

  const stamp = new Date().toISOString().replace(/[:.]/g, '-');
  const backupPath = path.join(dir, `${stamp}.bak`);
  await fsp.copyFile(filePath, backupPath);

  const files = await fsp.readdir(dir);
  const withStats = await Promise.all(
    files.map(async (name) => {
      const full = path.join(dir, name);
      const stat = await fsp.stat(full);
      return { name, full, mtime: stat.mtimeMs };
    })
  );

  withStats.sort((a, b) => b.mtime - a.mtime);
  const keep = withStats.slice(0, MAX_BACKUPS);
  const remove = withStats.slice(MAX_BACKUPS);

  await Promise.all(remove.map((entry) => fsp.unlink(entry.full)));

  return keep.map((entry) => entry.name);
}

async function listBackups(relPath) {
  const dir = path.join(BACKUP_DIR, relPath);
  try {
    const files = await fsp.readdir(dir);
    const withStats = await Promise.all(
      files.map(async (name) => {
        const full = path.join(dir, name);
        const stat = await fsp.stat(full);
        return { name, mtime: stat.mtimeMs, size: stat.size };
      })
    );
    withStats.sort((a, b) => b.mtime - a.mtime);
    return withStats.slice(0, MAX_BACKUPS);
  } catch {
    return [];
  }
}

async function listSnapshots() {
  try {
    const files = await fsp.readdir(SNAPSHOT_DIR);
    const withStats = await Promise.all(
      files.map(async (name) => {
        const full = path.join(SNAPSHOT_DIR, name);
        const stat = await fsp.stat(full);
        return { name, mtime: stat.mtimeMs, size: stat.size };
      })
    );
    withStats.sort((a, b) => b.mtime - a.mtime);
    return withStats.slice(0, MAX_SNAPSHOTS);
  } catch {
    return [];
  }
}

function resolveGameServerDataRel() {
  const preferred = [
    'GameServer/DATA',
    'GameServer/Data'
  ];
  for (const rel of preferred) {
    const full = path.join(MU_ROOT, rel);
    if (fs.existsSync(full)) {
      return rel;
    }
  }
  return 'GameServer/DATA';
}

async function createSnapshot(label) {
  if (!MAX_SNAPSHOTS) {
    return { name: null, snapshots: [] };
  }

  await fsp.mkdir(SNAPSHOT_DIR, { recursive: true });
  const stamp = new Date().toISOString().replace(/[:.]/g, '-');
  const safeLabel = sanitizeLabel(label);
  const name = safeLabel ? `snapshot-${stamp}-${safeLabel}.tgz` : `snapshot-${stamp}.tgz`;
  const snapshotPath = path.join(SNAPSHOT_DIR, name);
  const gameServerDataRel = resolveGameServerDataRel();

  await execTar(['-czf', snapshotPath, '-C', MU_ROOT, 'Data', gameServerDataRel]);

  const entries = await fsp.readdir(SNAPSHOT_DIR);
  const withStats = await Promise.all(
    entries
      .filter((entry) => entry.endsWith('.tgz'))
      .map(async (entry) => {
        const full = path.join(SNAPSHOT_DIR, entry);
        const stat = await fsp.stat(full);
        return { entry, full, mtime: stat.mtimeMs };
      })
  );
  withStats.sort((a, b) => b.mtime - a.mtime);
  const toDelete = withStats.slice(MAX_SNAPSHOTS);
  await Promise.all(toDelete.map((entry) => fsp.unlink(entry.full)));

  const snapshots = await listSnapshots();
  return { name, snapshots };
}

async function restoreSnapshot(name) {
  if (!name) {
    throw new Error('Snapshot is required');
  }

  const snapshotPath = path.resolve(SNAPSHOT_DIR, name);
  const snapshotRoot = path.resolve(SNAPSHOT_DIR) + path.sep;
  if (!snapshotPath.startsWith(snapshotRoot)) {
    throw new Error('Invalid snapshot path');
  }

  await execTar(['-xzf', snapshotPath, '-C', MU_ROOT]);
  return listSnapshots();
}

app.use(express.json({ limit: '5mb' }));

// Sólo lo llama el panel web (una única IP), así que el tope es amplio.
app.use(rateLimit({
  windowMs: 60 * 1000,
  max: 1200,
  standardHeaders: true,
  legacyHeaders: false
}));

app.get('/health', (req, res) => {
  res.json({
    enabled: isEnabled(),
    maxBackups: MAX_BACKUPS,
    maxSnapshots: MAX_SNAPSHOTS,
    allowedPrefixes: ALLOWED_PREFIXES
  });
});

app.use('/api', (req, res, next) => {
  if (!isEnabled()) {
    return res.status(503).json({ error: 'Editor API disabled' });
  }
  return next();
});

app.get('/api/status', (req, res) => {
  res.json({
    enabled: true,
    maxBackups: MAX_BACKUPS,
    maxSnapshots: MAX_SNAPSHOTS,
    allowedPrefixes: ALLOWED_PREFIXES
  });
});

app.get('/api/file', async (req, res) => {
  try {
    const { abs, rel } = normalizeRelativePath(req.query.path);
    const content = await fsp.readFile(abs, 'utf8');
    res.json({ path: rel, content });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.get('/api/binary', async (req, res) => {
  try {
    const { abs, rel } = normalizeRelativePath(req.query.path);
    const data = await fsp.readFile(abs);
    res.json({
      path: rel,
      base64: data.toString('base64'),
      size: data.length
    });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.get('/api/list', async (req, res) => {
  try {
    const { abs, rel } = normalizeRelativePath(req.query.path);
    const stat = await fsp.stat(abs);
    if (!stat.isDirectory()) {
      throw new Error('Not a directory');
    }
    const entries = await fsp.readdir(abs, { withFileTypes: true });
    const data = entries.map((entry) => ({
      name: entry.name,
      type: entry.isDirectory() ? 'dir' : 'file'
    }));
    res.json({ path: rel, entries: data });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.post('/api/file', async (req, res) => {
  try {
    const { path: relPath, content } = req.body || {};
    const { abs, rel } = normalizeRelativePath(relPath);
    // Si el contenido no cambia no se escribe ni se respalda. El panel guarda
    // datos por mapa reescribiendo todos los archivos del mismo tipo (los
    // Spawns.toml de todos los mapas, por ejemplo); sin esto cada guardado
    // sumaba una copia idéntica de cada mapa y, con EDITOR_MAX_BACKUPS
    // copias por archivo, borraba las versiones anteriores de los que no
    // se tocaron.
    const text = String(content ?? '');
    const current = await fsp.readFile(abs, 'utf8').catch(() => null);
    if (current === text) {
      return res.json({ ok: true, path: rel, unchanged: true, backups: await listBackups(rel) });
    }
    await ensureBackup(abs, rel);
    // Los archivos nuevos (por ejemplo Data/Text/<idioma>/) pueden no tener su carpeta.
    await fsp.mkdir(path.dirname(abs), { recursive: true });
    await fsp.writeFile(abs, text, 'utf8');
    const backups = await listBackups(rel);
    res.json({ ok: true, path: rel, backups });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

// Borrar un archivo: solo los JSON de los items y pets custom, y con copia de
// respaldo antes. El resto del árbol de datos no se puede borrar desde el panel.
const DELETABLE = /^Data\/(Custom\/(Items|Pets)\/\d{2}_\d{3}\.json|Maps\/\d+-[A-Za-z0-9]+\/(Map|Drops|Gates|Zones)\.toml|Items\/Drops\.toml)$/;

app.post('/api/delete', async (req, res) => {
  try {
    const { path: relPath } = req.body || {};
    const { abs, rel } = normalizeRelativePath(relPath);
    if (!DELETABLE.test(rel)) {
      throw new Error('Path not deletable');
    }
    await ensureBackup(abs, rel);
    await fsp.unlink(abs);
    const backups = await listBackups(rel);
    res.json({ ok: true, path: rel, backups });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.get('/api/backups', async (req, res) => {
  try {
    const { rel } = normalizeRelativePath(req.query.path);
    const backups = await listBackups(rel);
    res.json({ path: rel, backups });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.post('/api/restore', async (req, res) => {
  try {
    const { path: relPath, backup } = req.body || {};
    const { abs, rel } = normalizeRelativePath(relPath);
    if (!backup) {
      throw new Error('Backup is required');
    }
    const backupPath = path.join(BACKUP_DIR, rel, backup);
    const backupAbs = path.resolve(backupPath);
    const backupRootAbs = path.resolve(BACKUP_DIR) + path.sep;
    if (!backupAbs.startsWith(backupRootAbs)) {
      throw new Error('Invalid backup path');
    }
    const content = await fsp.readFile(backupAbs, 'utf8');
    await ensureBackup(abs, rel);
    await fsp.writeFile(abs, content, 'utf8');
    const backups = await listBackups(rel);
    res.json({ ok: true, path: rel, backups });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.get('/api/backup/list', async (req, res) => {
  try {
    const snapshots = await listSnapshots();
    res.json({ snapshots });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.post('/api/backup/create', async (req, res) => {
  try {
    const { label } = req.body || {};
    const result = await createSnapshot(label);
    res.json({ ok: true, name: result.name, snapshots: result.snapshots });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.post('/api/backup/restore', async (req, res) => {
  try {
    const { name } = req.body || {};
    const snapshots = await restoreSnapshot(name);
    res.json({ ok: true, snapshots });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

// ── Parches del launcher (panel web, "Versión y parches") ────────────────────
// Data/Patches es el volumen mu_patches, el mismo que mu-server publica con
// `mu-patch watch` (docs/parches-del-launcher.md).  Acá sólo se arman las
// carpetas DDMMAAAA-N: publicarlas lo hace watch solo, en la pasada siguiente
// a que la carpeta deje de cambiar.  published/ es de mu-patch: no se toca.
const PATCHES_REL = 'Data/Patches';
const PATCH_FOLDER = /^(\d{2})(\d{2})(\d{4})-(\d{1,4})$/;
const MAX_UPLOAD = Math.max(1, Number.parseInt(process.env.EDITOR_MAX_UPLOAD_MB || '1024', 10) || 1024) * 1024 * 1024;

function patchesRoot() {
  return path.resolve(MU_ROOT, PATCHES_REL);
}

function patchFolder(name) {
  const folder = String(name || '');
  if (!PATCH_FOLDER.test(folder)) {
    throw new Error('Invalid patch folder');
  }
  return path.join(patchesRoot(), folder);
}

// Ruta de un archivo dentro de la carpeta de un parche: relativa, con '/' y
// sin '..', igual que la valida mu-patch (Update::IsSafeRelativePath).
function patchFile(folder, rel) {
  const raw = String(rel || '').replace(/\\/g, '/');
  const parts = raw.split('/');
  if (!raw || raw.length > 260 || raw.startsWith('/') || raw.includes('\u0000') ||
      parts.some((p) => !p || p === '.' || p === '..' || /[:*?"<>|]/.test(p)) ||
      parts[parts.length - 1].endsWith('.part')) {
    throw new Error('Invalid file path');
  }
  const base = patchFolder(folder);
  const abs = path.resolve(base, ...parts);
  if (!abs.startsWith(base + path.sep)) {
    throw new Error('Path escapes patch folder');
  }
  return { abs, rel: parts.join('/') };
}

async function listTree(dir, prefix = '') {
  const out = [];
  const entries = await fsp.readdir(dir, { withFileTypes: true });
  for (const entry of entries) {
    const full = path.join(dir, entry.name);
    const rel = prefix ? `${prefix}/${entry.name}` : entry.name;
    if (entry.isDirectory()) {
      out.push(...await listTree(full, rel));
    } else if (entry.isFile()) {
      const stat = await fsp.stat(full);
      out.push({ path: rel, size: stat.size, mtime: stat.mtimeMs });
    }
  }
  return out;
}

// Orden de mu-patch: por fecha y número, no alfabético.
function patchOrder(name) {
  const m = PATCH_FOLDER.exec(name);
  return m ? Number(`${m[3]}${m[2]}${m[1]}`) * 10000 + Number(m[4]) : 0;
}

app.get('/api/patches', async (req, res) => {
  try {
    const root = patchesRoot();
    await fsp.mkdir(root, { recursive: true });
    const entries = await fsp.readdir(root, { withFileTypes: true });
    const folders = [];
    const ignored = [];
    for (const entry of entries) {
      if (!entry.isDirectory() || entry.name === 'published') continue;
      if (!PATCH_FOLDER.test(entry.name)) {
        ignored.push(entry.name);
        continue;
      }
      const files = await listTree(path.join(root, entry.name));
      folders.push({
        name: entry.name,
        files,
        size: files.reduce((sum, f) => sum + f.size, 0),
        mtime: files.reduce((max, f) => Math.max(max, f.mtime), 0)
      });
    }
    folders.sort((a, b) => patchOrder(a.name) - patchOrder(b.name));
    res.json({ folders, ignored });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

// Carpeta nueva con la fecha de hoy y el número siguiente.  Si ya hay una
// vacía (otro clic, o una que se creó y nunca se usó) se devuelve esa: así no
// se acumulan carpetas sin archivos.
app.post('/api/patches/new', async (req, res) => {
  try {
    const root = patchesRoot();
    await fsp.mkdir(root, { recursive: true });
    const existing = (await fsp.readdir(root, { withFileTypes: true }))
      .filter((e) => e.isDirectory() && PATCH_FOLDER.test(e.name))
      .map((e) => e.name)
      .sort((a, b) => patchOrder(b) - patchOrder(a));
    for (const name of existing) {
      if (!(await listTree(path.join(root, name))).length) {
        return res.json({ ok: true, name, reused: true });
      }
    }
    const now = new Date();
    const day = `${String(now.getDate()).padStart(2, '0')}${String(now.getMonth() + 1).padStart(2, '0')}${now.getFullYear()}`;
    const used = (await fsp.readdir(root))
      .map((name) => PATCH_FOLDER.exec(name))
      .filter((m) => m && `${m[1]}${m[2]}${m[3]}` === day)
      .map((m) => Number(m[4]));
    const name = `${day}-${used.length ? Math.max(...used) + 1 : 1}`;
    await fsp.mkdir(path.join(root, name));
    res.json({ ok: true, name });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

// Sube un archivo crudo (el cuerpo del pedido) a <carpeta>/<ruta>.  Se escribe
// en un .part y se renombra al final: watch nunca ve un archivo a medias.
app.put('/api/patches/file', async (req, res) => {
  let tmp = '';
  try {
    const { abs, rel } = patchFile(req.query.folder, req.query.path);
    await fsp.access(patchFolder(req.query.folder));
    const declared = Number(req.headers['content-length'] || 0);
    if (declared > MAX_UPLOAD) {
      throw new Error('File too large');
    }
    await fsp.mkdir(path.dirname(abs), { recursive: true });
    tmp = `${abs}.part`;
    let size = 0;
    await new Promise((resolve, reject) => {
      const out = fs.createWriteStream(tmp);
      req.on('data', (chunk) => {
        size += chunk.length;
        if (size > MAX_UPLOAD) {
          req.destroy();
          reject(new Error('File too large'));
        }
      });
      req.on('error', reject);
      req.on('aborted', () => reject(new Error('Upload aborted')));
      out.on('error', reject);
      out.on('finish', resolve);
      req.pipe(out);
    });
    await fsp.rename(tmp, abs);
    tmp = '';
    res.json({ ok: true, folder: req.query.folder, path: rel, size });
  } catch (err) {
    if (tmp) await fsp.rm(tmp, { force: true }).catch(() => {});
    res.status(400).json({ error: err.message });
  }
});

// Sube un comprimido (zip, rar, 7z, tar…) y lo descomprime dentro de la carpeta
// del parche, opcionalmente bajo una subcarpeta (`dest`).  Lo lee bsdtar
// (libarchive), que no extrae rutas absolutas ni con '..'.  Se descomprime en
// un temporal fuera de Data/Patches (watch no lo ve), se descartan los enlaces,
// se controla el tamaño total y recién ahí se copia al parche.  Si el
// comprimido trae todo adentro de una sola carpeta que no es del cliente
// ("MiParche/Data/..."), esa carpeta se saca.
const ARCHIVE_TOOL = process.env.EDITOR_ARCHIVE_TOOL || 'bsdtar';
const ARCHIVE_NAME = /\.(zip|rar|7z|tar|tgz|tar\.gz|tar\.bz2|tar\.xz)$/i;
const MAX_EXTRACTED = Math.max(1, Number.parseInt(process.env.EDITOR_MAX_EXTRACT_MB || '4096', 10) || 4096) * 1024 * 1024;
const CLIENT_ROOTS = new Set(['data', 'content', 'launcher', 'system', 'user', 'music']);

function runArchiveTool(args) {
  return new Promise((resolve, reject) => {
    execFile(ARCHIVE_TOOL, args, { maxBuffer: 4 * 1024 * 1024 }, (err, stdout, stderr) => {
      if (err) return reject(new Error((stderr || err.message).toString().trim().split('\n')[0]));
      return resolve(stdout);
    });
  });
}

// Saca las barras del principio y del final.  Con un bucle y no con
// /^\/+|\/+$/: esa regex es cuadrática con muchas barras seguidas.
function trimSlashes(text) {
  let start = 0;
  let end = text.length;
  while (start < end && text[start] === '/') start++;
  while (end > start && text[end - 1] === '/') end--;
  return text.slice(start, end);
}

function patchSubfolder(dest) {
  const raw = trimSlashes(String(dest || '').replace(/\\/g, '/'));
  if (!raw) return '';
  // Misma validación que un archivo del parche.
  patchFile('01011970-1', `${raw}/x`);
  return raw;
}

async function collectExtracted(dir, prefix, out) {
  const entries = await fsp.readdir(dir, { withFileTypes: true });
  for (const entry of entries) {
    const full = path.join(dir, entry.name);
    const rel = prefix ? `${prefix}/${entry.name}` : entry.name;
    const stat = await fsp.lstat(full);
    if (stat.isSymbolicLink()) {
      out.skipped.push(rel);
    } else if (stat.isDirectory()) {
      await collectExtracted(full, rel, out);
    } else if (stat.isFile()) {
      out.size += stat.size;
      if (out.size > MAX_EXTRACTED) throw new Error('Extracted archive too large');
      out.files.push({ full, rel });
    }
  }
}

app.put('/api/patches/archive', async (req, res) => {
  let work = '';
  try {
    const folder = String(req.query.folder || '');
    await fsp.access(patchFolder(folder));
    const name = path.basename(String(req.query.name || ''));
    if (!ARCHIVE_NAME.test(name)) throw new Error('Unsupported archive type');
    const dest = patchSubfolder(req.query.dest);
    if (Number(req.headers['content-length'] || 0) > MAX_UPLOAD) throw new Error('File too large');

    work = await fsp.mkdtemp(path.join(require('os').tmpdir(), 'mu-patch-'));
    const archive = path.join(work, `upload${name.slice(name.search(ARCHIVE_NAME))}`);
    let size = 0;
    await new Promise((resolve, reject) => {
      const out = fs.createWriteStream(archive);
      req.on('data', (chunk) => {
        size += chunk.length;
        if (size > MAX_UPLOAD) {
          req.destroy();
          reject(new Error('File too large'));
        }
      });
      req.on('error', reject);
      req.on('aborted', () => reject(new Error('Upload aborted')));
      out.on('error', reject);
      out.on('finish', resolve);
      req.pipe(out);
    });

    const outDir = path.join(work, 'out');
    await fsp.mkdir(outDir);
    await runArchiveTool(['-x', '-f', archive, '-C', outDir]);

    // Una sola carpeta envolviendo todo y que no es del cliente: se saca.
    let base = outDir;
    for (;;) {
      const top = await fsp.readdir(base, { withFileTypes: true });
      if (top.length !== 1 || !top[0].isDirectory() || CLIENT_ROOTS.has(top[0].name.toLowerCase())) break;
      base = path.join(base, top[0].name);
    }

    const found = { files: [], skipped: [], size: 0 };
    await collectExtracted(base, '', found);
    if (!found.files.length) throw new Error('The archive has no files');

    const added = [];
    for (const file of found.files) {
      const rel = dest ? `${dest}/${file.rel}` : file.rel;
      let target;
      try {
        target = patchFile(folder, rel);
      } catch {
        found.skipped.push(rel);
        continue;
      }
      await fsp.mkdir(path.dirname(target.abs), { recursive: true });
      await fsp.copyFile(file.full, `${target.abs}.part`);
      await fsp.rename(`${target.abs}.part`, target.abs);
      added.push(target.rel);
    }
    res.json({ ok: true, folder, files: added, skipped: found.skipped });
  } catch (err) {
    res.status(400).json({ error: err.message });
  } finally {
    if (work) await fsp.rm(work, { recursive: true, force: true }).catch(() => {});
  }
});

app.post('/api/patches/delete', async (req, res) => {
  try {
    const { folder, path: rel } = req.body || {};
    if (rel) {
      const { abs } = patchFile(folder, rel);
      await fsp.rm(abs, { force: true });
    } else {
      await fsp.rm(patchFolder(folder), { recursive: true, force: true });
    }
    res.json({ ok: true });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

// ── Logs del server ─────────────────────────────────────────────────────────
// El volumen de logs del GameServer, montado de sólo lectura.  Ahí también
// quedan los del ConnectServer, JoinServer y DataServer, y los LOG_* del
// GameServer (chat, comandos, trade...): el entrypoint los enlaza a subcarpetas.
const LOG_DIR = process.env.EDITOR_LOG_DIR || path.join(MU_ROOT, 'GameServer', 'LOG');
const LOG_FIRST_BYTES = 64 * 1024;   // al abrir un archivo: el final
const LOG_MAX_BYTES = 256 * 1024;    // por pedido

function logPath(input) {
  const raw = String(input || '').trim().replace(/\\/g, '/');
  if (!raw || raw.includes('\u0000') || raw.split('/').some((part) => part === '..' || part === '')) {
    throw new Error('Invalid path');
  }
  if (!/\.(txt|log)$/i.test(raw)) throw new Error('Not a log file');
  const root = path.resolve(LOG_DIR);
  const abs = path.resolve(root, raw);
  if (!abs.startsWith(root + path.sep)) throw new Error('Path escapes root');
  return abs;
}

async function listLogs(dir, rel, depth, out) {
  let entries = [];
  try {
    entries = await fsp.readdir(dir, { withFileTypes: true });
  } catch {
    return;
  }
  for (const entry of entries) {
    const name = rel ? `${rel}/${entry.name}` : entry.name;
    const abs = path.join(dir, entry.name);
    let stat;
    try {
      stat = await fsp.stat(abs);
    } catch {
      continue;
    }
    // La traza de paquetes (mu-trace) es binaria.
    if (stat.isDirectory()) {
      if (depth > 0 && entry.name !== 'trace') await listLogs(abs, name, depth - 1, out);
    } else if (stat.isFile() && /\.(txt|log)$/i.test(entry.name)) {
      out.push({ file: name, size: stat.size, modified: stat.mtimeMs });
    }
  }
}

app.get('/api/logs', async (req, res) => {
  try {
    const files = [];
    await listLogs(path.resolve(LOG_DIR), '', 2, files);
    files.sort((a, b) => b.modified - a.modified);
    res.json({ files: files.slice(0, 300) });
  } catch (err) {
    res.status(500).json({ error: err.message });
  }
});

// Desde offset (lo que ya se leyó); sin offset, o si el archivo se achicó, el
// final del archivo.  Devuelve el nuevo offset para pedir lo que siga.
app.get('/api/logs/read', async (req, res) => {
  try {
    const abs = logPath(req.query.file);
    const stat = await fsp.stat(abs);
    const size = stat.size;
    let start = Number.parseInt(req.query.offset, 10);
    const fresh = !Number.isFinite(start) || start < 0 || start > size;
    if (fresh) start = Math.max(0, size - LOG_FIRST_BYTES);
    let skipped = false;
    if (size - start > LOG_MAX_BYTES) {
      start = size - LOG_MAX_BYTES;
      skipped = true;
    }
    const length = size - start;
    let text = '';
    if (length > 0) {
      const handle = await fsp.open(abs, 'r');
      try {
        const buffer = Buffer.alloc(length);
        await handle.read(buffer, 0, length, start);
        text = buffer.toString('utf8');
      } finally {
        await handle.close();
      }
    }
    // Al empezar por el medio, el primer renglón llega cortado.
    if ((fresh || skipped) && start > 0) {
      const cut = text.indexOf('\n');
      text = cut >= 0 ? text.slice(cut + 1) : '';
    }
    res.json({ size, offset: size, text, reset: fresh, skipped });
  } catch (err) {
    res.status(err.code === 'ENOENT' ? 404 : 400).json({ error: err.message });
  }
});

app.post('/api/reload', async (req, res) => {
  try {
    const target = String(req.body?.target || '').toLowerCase();
    const allowed = [
      'common',
      'shop',
      'monster',
      'spawns',
      'move',
      'gate',
      'quest',
      'util',
      'item',
      'skill',
      'event',
      'eventitembag',
      'chaosmix',
      'skins',
      'command',
      'custom',
      'character',
      'map',
      'mapmanager',
      'hack',
      'all'
    ];
    if (!allowed.includes(target)) {
      throw new Error('Unsupported reload target');
    }
    const { abs, rel } = normalizeRelativePath('Data/EditorReload.flag');
    let existing = '';
    try {
      existing = await fsp.readFile(abs, 'utf8');
    } catch {
      existing = '';
    }
    const tokens = existing
      .split(/[,\s]+/g)
      .map((value) => value.trim().toLowerCase())
      .filter(Boolean);
    if (!tokens.includes(target)) {
      tokens.push(target);
    }
    const content = tokens.join(',') + '\n';
    await fsp.writeFile(abs, content, 'utf8');
    res.json({ ok: true, target, path: rel, queued: tokens });
  } catch (err) {
    res.status(400).json({ error: err.message });
  }
});

app.listen(PORT, () => {
  console.log(`[mu-editor] listening on :${PORT} (enabled=${isEnabled()})`);
});
