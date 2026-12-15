# for: task CX-L1 (15 Dec 2026)
# The .cortex container (docs/cortex-dsp.md section 1). Also used for the reference bundles (.cxref) of the engine checks.
#   bytes 0..3   "CRTX"
#   bytes 4..7   uint32 LE  container version (1)
#   bytes 8..11  uint32 LE  header length L in bytes (UTF-8 JSON, padded with spaces so that 12 + L is a multiple of 16)
#   12..12+L     header JSON: everything about the model, plus "tensors": {name: {"shape": [...], "offset": n}} where offset
#                counts float32 values from the start of the blob, and "blob": {"floats": n, "crc32": c}
#   12+L..       blob: float32 little endian, row-major tensors, each starting on a multiple of 4 floats (16 bytes)
import json, struct, zlib
import numpy as np

MAGIC = b'CRTX'
VERSION = 1


def write(path, header, tensors):
    """header: dict (no 'tensors'/'blob' keys needed); tensors: ordered dict name -> array"""
    parts, meta, off = [], {}, 0
    for name, arr in tensors.items():
        a = np.ascontiguousarray(np.asarray(arr, np.float32))
        meta[name] = dict(shape=list(a.shape), offset=off)
        flat = a.ravel()
        pad = (-len(flat)) % 4
        parts.append(flat); parts.append(np.zeros(pad, np.float32))
        off += len(flat) + pad
    blob = np.concatenate(parts).astype('<f4').tobytes() if parts else b''
    h = dict(header)
    h['tensors'] = meta
    h['blob'] = dict(floats=off, crc32=zlib.crc32(blob) & 0xffffffff)
    js = json.dumps(h, indent=1, ensure_ascii=False).encode('utf-8')
    js += b' ' * ((-(12 + len(js))) % 16)
    with open(path, 'wb') as f:
        f.write(MAGIC + struct.pack('<II', VERSION, len(js)) + js + blob)
    return len(js) + 12 + len(blob)


def read(path):
    b = open(path, 'rb').read()
    if b[:4] != MAGIC:
        raise ValueError('not a .cortex file')
    ver, L = struct.unpack('<II', b[4:12])
    if ver != VERSION:
        raise ValueError('container version %d' % ver)
    h = json.loads(b[12:12 + L].decode('utf-8'))
    blob = b[12 + L:]
    if (zlib.crc32(blob) & 0xffffffff) != h['blob']['crc32'] or len(blob) != 4 * h['blob']['floats']:
        raise ValueError('blob damaged')
    data = np.frombuffer(blob, '<f4')
    T = {}
    for name, m in h['tensors'].items():
        n = int(np.prod(m['shape'])) if m['shape'] else 1
        T[name] = data[m['offset']:m['offset'] + n].reshape(m['shape'])
    return h, T
