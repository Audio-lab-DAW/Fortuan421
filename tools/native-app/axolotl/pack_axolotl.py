#!/usr/bin/env python3
"""Packs the wireframe axolotl for the native app: native/app/res/axolotl.mesh (drawn live by frame/axolotl.cpp).

  python3 tools/native-app/axolotl/pack_axolotl.py SRC_DIR native/app/res/axolotl.mesh

SRC_DIR holds the working files of the splash thread (Ilja, 23 Dec 2026), kept in the project files under
axolotl/splash-pro/ (tools/ and mesh/): wf.py, wf2.py, q900.obj (the body in tidy squares, Instant Meshes),
fine22_hand*.obj / fine22_foot*.obj (hands and feet with fingers and toes), handc.npy, lpA.json (gill stalks, eyes),
hi_fin_top.npz / hi_fin_bottom.npz (the see-through fins in full detail). wf2.Model joins them and straightens the hands.

The file (little endian, positions as int16 = model units * 24000, the model sits in about -1..1 around its turning centre):
  "AXO1", u16 verts, tris, edges, fins, gills
  verts * 3 i16
  tris * 3 u16                       every face as triangles (for the fill and the depth picture)
  edges * (v0, v1, triA, triB) u16   the lines; triB = 0xffff at an open border
  edges * u8 (+ pad to even)         the size of the squares beside the line (model units * 4000): small ones draw fainter
  fins: u16 n, n * 3 i16             the outline of each fin, a closed line in space
  gills: u16 kind (0 stalk, 1 barb), u16 n, n * 3 i16
  2 eyes: centre 3 i16, facing 3 i16, radius i16
"""
import sys, struct, numpy as np, cv2
src, out = sys.argv[1], sys.argv[2]
sys.path.insert(0, src)
import wf2
from scipy.spatial import cKDTree

M = wf2.Model(src + '/q900.obj')
S = 24000.0
norm = lambda P: (np.asarray(P, np.float64) - M.ctr) / M.R

verts, tris, edges = [], [], {}
for _, V, F in M.items:
    base = sum(len(v) for v in verts)
    verts.append(norm(V))
    for f in F:
        t0 = len(tris)
        for i in range(1, len(f) - 1): tris.append((base + f[0], base + f[i], base + f[i + 1]))
        P = V[f]; n = np.zeros(3)
        for i in range(len(f)): n += np.cross(P[i], P[(i + 1) % len(f)])
        size = np.sqrt(np.linalg.norm(n) / 2) / M.R
        for a, b in zip(f, f[1:] + f[:1]):
            edges.setdefault((min(a, b) + base, max(a, b) + base), []).append((t0, size))
verts = np.vstack(verts)
assert np.abs(verts).max() * S < 32767 and len(tris) < 65535 and len(verts) < 65535

def fin_outline(V, T, res=0.00025):
    # the fin is a thin sheet over the animal's length and height: its outline there, then back into space
    lo = V[:, 1:].min(0) - 4 * res
    px = lambda P: np.round((P - lo) / res * 16).astype(np.int32)
    wh = np.ceil((V[:, 1:].max(0) - lo) / res).astype(int) + 4
    m = np.zeros((wh[1], wh[0]), np.uint8)
    for k in range(0, len(T), 4000): cv2.fillPoly(m, list(px(V[T[k:k + 4000]][:, :, 1:])), 255, cv2.LINE_8, 4)
    m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    cs, _ = cv2.findContours(m, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    c = max(cs, key=cv2.contourArea)
    c = cv2.approxPolyDP(c, 1.2, True).reshape(-1, 2).astype(np.float64)
    c = wf2.chaikin(c, 1)
    yz = c * res + lo
    tree = cKDTree(V[:, 1:])
    _, idx = tree.query(yz, k=6)
    x = V[idx, 0].mean(1)
    for _ in range(3): x = (np.roll(x, 1) + 2 * x + np.roll(x, -1)) / 4
    return norm(np.c_[x, yz])

fins = [fin_outline(V, T) for V, T in M.fins]
gills = [(0 if kind == 'stalk' else 1, norm(P)) for kind, P in M.gill_lines(7)]
eyes = [(norm(c), n, r / M.R) for (c, r), n in zip(M.eyes, M.eyen)]

i16 = lambda a: np.round(np.asarray(a) * S).astype('<i2').tobytes()
o = [b'AXO1', struct.pack('<5H', len(verts), len(tris), len(edges), len(fins), len(gills)), i16(verts), np.asarray(tris, '<u2').tobytes()]
E = sorted(edges.items())
o.append(np.asarray([(a, b, f[0][0], f[1][0] if len(f) > 1 else 0xffff) for (a, b), f in E], '<u2').tobytes())
lod = bytes(min(255, int(round(np.mean([s for _, s in f]) * 4000))) for _, f in E)
o.append(lod + b'\0' * (len(lod) & 1))
for f in fins: o += [struct.pack('<H', len(f)), i16(f)]
for kind, P in gills: o += [struct.pack('<2H', kind, len(P)), i16(P)]
for c, n, r in eyes: o += [i16(c), i16(n), i16([r])]
open(out, 'wb').write(b''.join(o))
print('verts', len(verts), 'tris', len(tris), 'edges', len(E), 'fin points', [len(f) for f in fins], 'gill lines', len(gills), 'bytes', sum(map(len, o)))
print('edges with more than two faces', sum(1 for _, f in E if len(f) > 2), 'open', sum(1 for _, f in E if len(f) == 1))
