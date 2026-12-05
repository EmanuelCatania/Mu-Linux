"""Lectura y escritura de .bmd de MU 0.97 (formato v10 sin cifrar, v12 cifrado).

Layout (render/BMD_Load.cpp, assets/model/BMDFileTypes.h):
  "BMD" version name[32] meshes bones actions
  por malla: header(10) + vértices(16) + normales(20) + uv(8) + triángulos(64) + textura[32]
  por acción: frames, lock (+ posiciones si lock)
  por hueso: dummy; si 0: name[32] parent + por acción posiciones[frames] y ángulos[frames]
"""
import struct

_KEY = bytes([0xD1, 0x73, 0x52, 0xF6, 0xD2, 0x9A, 0xCB, 0x27,
              0x3E, 0xAF, 0x59, 0x31, 0x37, 0xB3, 0xE7, 0xA2])


def _decrypt(data):
    out, key = bytearray(len(data)), 0x5E
    for i, src in enumerate(data):
        out[i] = ((src ^ _KEY[i & 15]) - key) & 0xFF
        key = (src + 0x3D) & 0xFF
    return bytes(out)


def _cstr(raw):
    return raw.split(b'\0', 1)[0].decode('latin-1')


def read(path):
    data = open(path, 'rb').read()
    if data[:3] != b'BMD':
        raise ValueError('%s no es un BMD' % path)
    if data[3] == 0x0C:
        size = struct.unpack_from('<i', data, 4)[0]
        data = data[:4] + _decrypt(data[8:8 + size])
    elif data[3] != 0x0A:
        raise ValueError('versión de BMD no soportada: %d' % data[3])
    name = _cstr(data[4:36])
    nm, nb, na = struct.unpack_from('<hhh', data, 36)
    p = 42
    meshes = []
    for _ in range(nm):
        nv, nn, nt, ntri, tex = struct.unpack_from('<5h', data, p); p += 10
        verts = [struct.unpack_from('<h2x3f', data, p + 16 * k) for k in range(nv)]; p += 16 * nv
        norms = [struct.unpack_from('<h2x3fh2x', data, p + 20 * k) for k in range(nn)]; p += 20 * nn
        uvs = [struct.unpack_from('<2f', data, p + 8 * k) for k in range(nt)]; p += 8 * nt
        tris = [data[p + 64 * k:p + 64 * (k + 1)] for k in range(ntri)]; p += 64 * ntri
        texname = _cstr(data[p:p + 32]); p += 32
        meshes.append(dict(texture_index=tex, vertices=[(v[0], v[1:4]) for v in verts],
                           normals=[(n[0], n[1:4], n[4]) for n in norms], uvs=uvs,
                           triangles=tris, texture=texname))
    actions = []
    for _ in range(na):
        frames, lock = struct.unpack_from('<hB', data, p); p += 3
        positions = None
        if lock:
            positions = [struct.unpack_from('<3f', data, p + 12 * k) for k in range(frames)]; p += 12 * frames
        actions.append(dict(frames=frames, lock=positions))
    bones = []
    for _ in range(nb):
        dummy = data[p]; p += 1
        if dummy:
            bones.append(None)
            continue
        bname = _cstr(data[p:p + 32]); parent = struct.unpack_from('<h', data, p + 32)[0]; p += 34
        keys = []
        for a in actions:
            f = a['frames']
            pos = [struct.unpack_from('<3f', data, p + 12 * k) for k in range(f)]; p += 12 * f
            ang = [struct.unpack_from('<3f', data, p + 12 * k) for k in range(f)]; p += 12 * f
            keys.append((pos, ang))
        bones.append(dict(name=bname, parent=parent, keys=keys))
    return dict(name=name, meshes=meshes, actions=actions, bones=bones)


def triangle(polygon, vertex, normal, uv):
    """Un triángulo de 64 bytes: Polygon, VertexIndex[4], NormalIndex[4], TexCoordIndex[4]."""
    pad = lambda xs: list(xs) + [0] * (4 - len(xs))
    raw = struct.pack('<b x 4h 4h 4h', polygon, *pad(vertex), *pad(normal), *pad(uv))
    return raw + bytes(64 - len(raw))


def write(path, model):
    out = bytearray(b'BMD\x0a')
    out += model['name'].encode('latin-1')[:31].ljust(32, b'\0')
    out += struct.pack('<hhh', len(model['meshes']), len(model['bones']), len(model['actions']))
    for m in model['meshes']:
        out += struct.pack('<5h', len(m['vertices']), len(m['normals']), len(m['uvs']),
                           len(m['triangles']), m['texture_index'])
        for node, pos in m['vertices']:
            out += struct.pack('<h2x3f', node, *pos)
        for node, nrm, bind in m['normals']:
            out += struct.pack('<h2x3fh2x', node, *nrm, bind)
        for uv in m['uvs']:
            out += struct.pack('<2f', *uv)
        for tri in m['triangles']:
            out += tri
        out += m['texture'].encode('latin-1')[:31].ljust(32, b'\0')
    for a in model['actions']:
        out += struct.pack('<hB', a['frames'], 1 if a['lock'] else 0)
        if a['lock']:
            for v in a['lock']:
                out += struct.pack('<3f', *v)
    for b in model['bones']:
        if b is None:
            out += b'\x01'
            continue
        out += b'\x00' + b['name'].encode('latin-1')[:31].ljust(32, b'\0') + struct.pack('<h', b['parent'])
        for pos, ang in b['keys']:
            for v in pos:
                out += struct.pack('<3f', *v)
            for v in ang:
                out += struct.pack('<3f', *v)
    open(path, 'wb').write(out)
