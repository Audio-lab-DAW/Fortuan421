"""task CXS: build the Cortex model store's release files from tools/cortex-lab/store.json.
Copies each model's files (<id>.cortex, <id>-light.cortex, <id>.perf.cortex) into OUT and writes OUT/cortex-models.json:
  {"v":1,"tag":"cortex-models","models":[{"id","name","g","note","licence","arch","files":[{"name","role","size","sha256"}]}]}
role: full | light | perf. The licence line comes from each model's own header (NSynth models carry their CC BY 4.0 credit).
  python3 tools/cortex-lab/store_manifest.py OUT"""
import hashlib, json, os, shutil, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))


def header(p):
    b = open(p, 'rb').read(1 << 16)
    if b[:4] != b'CRTX':
        raise SystemExit(p + ': not a .cortex file')
    n = struct.unpack('<I', b[8:12])[0]
    return json.loads(b[12:12 + n].decode('utf-8'))


def main(out):
    st = json.load(open(os.path.join(HERE, 'store.json'), encoding='utf-8'))
    src = os.path.join(HERE, st['dir'])
    os.makedirs(out, exist_ok=True)
    M = []
    for m in st['models']:
        files = []
        for role, name in (('full', m['id'] + '.cortex'), ('light', m['id'] + '-light.cortex'), ('perf', m['id'] + '.perf.cortex')):
            p = os.path.join(src, name)
            if not os.path.exists(p):
                if role == 'light':
                    continue
                raise SystemExit('missing ' + p)
            data = open(p, 'rb').read()
            shutil.copyfile(p, os.path.join(out, name))
            files.append({'name': name, 'role': role, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
        h = header(os.path.join(src, m['id'] + '.cortex'))
        M.append({'id': m['id'], 'name': m['name'], 'g': m.get('g', 'Real instruments'), 'note': m.get('note', ''),
                  'licence': h.get('licence', ''), 'arch': h.get('arch', ''), 'version': h.get('version', ''), 'files': files})
    j = {'v': 1, 'tag': 'cortex-models', 'models': M}
    open(os.path.join(out, 'cortex-models.json'), 'w', encoding='utf-8').write(json.dumps(j, indent=1))
    print('cortex-models: %d models, %d files, %.1f MB' % (len(M), sum(len(m['files']) for m in M),
          sum(f['size'] for m in M for f in m['files']) / 1e6))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'out/cortex-models')
