"""Convierte un .glb exportado de un BMD de MU (huesos "B<n>_<nombre>", malla
"MuBody", nodo raíz "MuRoot") a .bmd v10 + sus texturas .OZJ / .OZT.

Uso:
    python glb2bmd.py Wing04.glb salida/ [--name Wing04]

Lo que espera del .glb (es lo que escriben los visores/exportadores de MU):
  - POSITION ya en el espacio del hueso (las inverseBindMatrices son la
    identidad); el hueso es JOINTS_0[0] (un hueso por vértice, como el BMD).
  - Los nodos de los huesos con traslación y rotación en el espacio de MU (Z
    arriba); el giro a Y arriba está sólo en el nodo raíz.
  - La V del UV invertida respecto del BMD.
  - Cada animación es una acción; el último cuadro repite el primero para
    cerrar el loop y se descarta.

Las texturas toman el nombre del material sin los prefijos del exportador;
"RZADD_" (malla aditiva) se vuelve la marca "_R" del nombre de la textura
("RZADD_NewingEl" -> "NewingEl_R.jpg").  Un sufijo "_R"/"_H"/... que ya
traiga el nombre se conserva, porque es el script de render del BMD.
"""
import argparse
import json
import math
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmdfile  # noqa: E402


class Glb:
    def __init__(self, path):
        data = open(path, 'rb').read()
        if data[:4] != b'glTF':
            raise ValueError('%s no es un .glb' % path)
        length = struct.unpack_from('<I', data, 12)[0]
        self.json = json.loads(data[20:20 + length])
        self.bin = data[20 + length + 8:]

    def accessor(self, index):
        a = self.json['accessors'][index]
        view = self.json['bufferViews'][a['bufferView']]
        n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        fmt = {5126: 'f', 5125: 'I', 5123: 'H', 5121: 'B'}[a['componentType']]
        size = struct.calcsize(fmt) * n
        stride = view.get('byteStride', size)
        off = view.get('byteOffset', 0) + a.get('byteOffset', 0)
        rows = [struct.unpack_from('<' + fmt * n, self.bin, off + k * stride) for k in range(a['count'])]
        return [r[0] for r in rows] if n == 1 else rows

    def image(self, index):
        img = self.json['images'][index]
        view = self.json['bufferViews'][img['bufferView']]
        off = view.get('byteOffset', 0)
        return img.get('mimeType', ''), self.bin[off:off + view['byteLength']]


def quat_to_euler(q):
    """Cuaternión (x, y, z, w) -> ángulos de MU en radianes (AngleMatrix:
    R = Rz(a[2]) * Ry(a[1]) * Rx(a[0]))."""
    x, y, z, w = q
    m00 = 1 - 2 * (y * y + z * z)
    m10 = 2 * (x * y + z * w)
    m20 = 2 * (x * z - y * w)
    m21 = 2 * (y * z + x * w)
    m22 = 1 - 2 * (x * x + y * y)
    pitch = math.asin(max(-1.0, min(1.0, -m20)))
    roll = math.atan2(m21, m22)
    yaw = math.atan2(m10, m00)
    return (roll, pitch, yaw)


def texture_name(material, mime):
    material = material or 'texture'
    prefixes = re.match(r'^((?:RZ[A-Z0-9]+_)*)', material).group(1)
    name = re.sub(r'[^A-Za-z0-9_\-]', '_', material[len(prefixes):])[:24]
    # RZADD = la malla se dibuja aditiva.  En el vanilla eso lo decide el tipo
    # de item (ItemObjectAttribute, BlendMesh); un modelo propio lo pide con
    # la marca "_R" en el nombre de la textura (BMD_DrawMesh, brightMesh), que
    # además lo dibuja de los dos lados.
    if 'RZADD_' in prefixes and not re.search(r'_[RHSN]{1,4}$', name):
        name += '_R'
    return name + ('.tga' if 'png' in mime else '.jpg')


# PNG -> TGA de 32 bits (lo que lee el cliente como .OZT), sin dependencias.
def png_to_tga(png):
    if png[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('imagen PNG inválida')
    p, idat, width = 8, b'', 0
    while p < len(png):
        length, kind = struct.unpack_from('>I4s', png, p)
        body = png[p + 8:p + 8 + length]
        if kind == b'IHDR':
            width, height, depth, color, _, _, interlace = struct.unpack('>IIBBBBB', body)
            if depth != 8 or color not in (2, 6) or interlace:
                raise ValueError('PNG no soportado (8 bits RGB/RGBA sin entrelazar)')
        elif kind == b'IDAT':
            idat += body
        p += 12 + length
    bpp = 4 if color == 6 else 3
    raw = zlib.decompress(idat)
    stride = width * bpp
    rows, prev, i = [], bytearray(stride), 0
    for _ in range(height):
        f = raw[i]; line = bytearray(raw[i + 1:i + 1 + stride]); i += 1 + stride
        for k in range(stride):
            a = line[k - bpp] if k >= bpp else 0
            b = prev[k]
            c = prev[k - bpp] if k >= bpp else 0
            if f == 1: line[k] = (line[k] + a) & 0xFF
            elif f == 2: line[k] = (line[k] + b) & 0xFF
            elif f == 3: line[k] = (line[k] + ((a + b) >> 1)) & 0xFF
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[k] = (line[k] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 0xFF
        rows.append(line); prev = line
    out = bytearray(struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, width, height, 32, 8))
    for line in reversed(rows):                     # origen abajo, como los TGA de MU
        for k in range(width):
            r, g, b_ = line[k * bpp], line[k * bpp + 1], line[k * bpp + 2]
            alpha = line[k * bpp + 3] if bpp == 4 else 255
            out += bytes((b_, g, r, alpha))
    return bytes(out)


def convert(path, outdir, name):
    glb = Glb(path)
    j = glb.json
    skin = j['skins'][0]
    joints = skin['joints']
    joint_of_node = {node: i for i, node in enumerate(joints)}
    parent_of = {}
    for i, node in enumerate(j['nodes']):
        for child in node.get('children', []):
            parent_of[child] = i

    for m in glb.accessor(skin['inverseBindMatrices']) if 'inverseBindMatrices' in skin else []:
        if any(abs(m[k] - (1.0 if k in (0, 5, 10, 15) else 0.0)) > 1e-4 for k in range(16)):
            raise ValueError('las inverseBindMatrices no son la identidad: no es un .glb exportado de un BMD')

    # Mallas: una por primitiva.
    meshes, textures = [], {}
    for mesh in j['meshes']:
        for prim in mesh['primitives']:
            attr = prim['attributes']
            pos = glb.accessor(attr['POSITION'])
            nrm = glb.accessor(attr['NORMAL'])
            uvs = glb.accessor(attr['TEXCOORD_0'])
            jnt = glb.accessor(attr['JOINTS_0'])
            idx = glb.accessor(prim['indices'])
            vmap, nmap, tmap = {}, {}, {}
            verts, norms, coords = [], [], []
            vi, ni, ti = [], [], []
            for k in range(len(pos)):
                node = jnt[k][0]
                key = (node,) + tuple(round(c, 5) for c in pos[k])
                if key not in vmap:
                    vmap[key] = len(verts); verts.append((node, pos[k]))
                vi.append(vmap[key])
                nkey = (node,) + tuple(round(c, 5) for c in nrm[k])
                if nkey not in nmap:
                    nmap[nkey] = len(norms); norms.append((node, nrm[k], vmap[key]))
                ni.append(nmap[nkey])
                uv = (uvs[k][0], 1.0 - uvs[k][1])
                tkey = tuple(round(c, 6) for c in uv)
                if tkey not in tmap:
                    tmap[tkey] = len(coords); coords.append(uv)
                ti.append(tmap[tkey])
            tris = []
            for t in range(0, len(idx), 3):
                a, b, c = idx[t], idx[t + 1], idx[t + 2]
                tris.append(bmdfile.triangle(3, (vi[a], vi[b], vi[c]), (ni[a], ni[b], ni[c]), (ti[a], ti[b], ti[c])))
            material = j['materials'][prim['material']] if 'material' in prim else {}
            texture = 'texture.jpg'
            base = material.get('pbrMetallicRoughness', {}).get('baseColorTexture')
            if base is not None:
                image = j['textures'][base['index']]['source']
                mime, data = glb.image(image)
                texture = texture_name(material.get('name'), mime)
                textures[texture] = (mime, data)
            meshes.append(dict(texture_index=len(meshes), vertices=verts, normals=norms,
                               uvs=coords, triangles=tris, texture=texture))

    # Acciones: una por animación, con los cuadros de sus claves.
    actions, channels = [], []
    for anim in j.get('animations', []):
        per = {}
        frames = 0
        for ch in anim['channels']:
            node = ch['target']['node']
            if node not in joint_of_node:
                continue
            sampler = anim['samplers'][ch['sampler']]
            values = glb.accessor(sampler['output'])
            per.setdefault(node, {})[ch['target']['path']] = values
            frames = max(frames, len(values))
        # El último cuadro repite el primero para cerrar el loop.
        if frames > 1 and all(v[0] == v[-1] for node in per.values() for v in node.values() if len(v) == frames):
            frames -= 1
        actions.append(dict(frames=max(frames, 1), lock=None))
        channels.append(per)
    if not actions:
        actions = [dict(frames=1, lock=None)]
        channels = [{}]

    bones = []
    for i, node in enumerate(joints):
        n = j['nodes'][node]
        bname = re.sub(r'^B\d+_', '', n.get('name', 'Bone%d' % i))
        parent = joint_of_node.get(parent_of.get(node, -1), -1)
        keys = []
        for a, per in zip(actions, channels):
            tr = per.get(node, {}).get('translation')
            rot = per.get(node, {}).get('rotation')
            pos, ang = [], []
            for f in range(a['frames']):
                t = tr[min(f, len(tr) - 1)] if tr else n.get('translation', [0, 0, 0])
                q = rot[min(f, len(rot) - 1)] if rot else n.get('rotation', [0, 0, 0, 1])
                pos.append(tuple(t))
                ang.append(quat_to_euler(q))
            keys.append((pos, ang))
        bones.append(dict(name=bname, parent=parent, keys=keys))

    os.makedirs(outdir, exist_ok=True)
    model = dict(name=name, meshes=meshes, actions=actions, bones=bones)
    bmdfile.write(os.path.join(outdir, name + '.bmd'), model)
    for texture, (mime, data) in textures.items():
        stem = os.path.splitext(texture)[0]
        if 'png' in mime:
            open(os.path.join(outdir, stem + '.OZT'), 'wb').write(b'\0\0\0\0' + png_to_tga(data))
        else:
            open(os.path.join(outdir, stem + '.OZJ'), 'wb').write(data[:24] + data)
    return model


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('glb')
    ap.add_argument('outdir')
    ap.add_argument('--name', help='nombre del .bmd (por defecto, el del .glb)')
    args = ap.parse_args()
    name = args.name or os.path.splitext(os.path.basename(args.glb))[0]
    model = convert(args.glb, args.outdir, name)
    print('%s.bmd: %d mallas, %d huesos, acciones %s, texturas %s' % (
        name, len(model['meshes']), len(model['bones']), [a['frames'] for a in model['actions']],
        [m['texture'] for m in model['meshes']]))


if __name__ == '__main__':
    main()
