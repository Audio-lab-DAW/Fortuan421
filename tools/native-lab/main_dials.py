#!/usr/bin/env python3
"""Which dials change a device's sound the most (main_dials.cpp says how). For the table native/app/devices/main_dials.inc.

  python3 tools/native-lab/main_dials.py BUILD_DIR [inst:type | fx:type ...]

BUILD_DIR is a build of native/app on Linux with engine-lab/libthalamus.a in it. Prints one line per device, the strongest
dial first: "cutoff=9.1/8.4" is 9.1 dB over whole notes and 8.4 while a note is held (an effect has only the first number)."""
import glob, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# levels, tuning, dice, mix: never a main dial
NOT = {'gain', 'gs', 'out', 'level', 'lv', 'vol', 'lvl', 'mix', 'tune', 'fine', 'cpit', 'cfin', 'seed', 'tseed', 'voices', 'vox', 'maxv', 'ggn', 'gpan', 'pan', 'makeup', 'look'}


def dials(d):
    out = []
    for p in d['p']:
        s = p.get('s')
        if p['k'] in NOT or ':' in p['k'] or not s or len(s) < 3 or not all(isinstance(x, (int, float)) for x in s[:3]) or s[0] == s[1]:
            continue
        out.append([p['k'], s[0], s[1], s[2], 1 if len(s) > 4 and s[4] else 0])
    return out


def some(xs, n=4):  # spread over the list
    return [xs[i * len(xs) // n] for i in range(n)] if len(xs) > n else xs


def main():
    build = os.path.abspath(sys.argv[1])
    cat = json.load(open(f'{ROOT}/native/app/devices/catalog.json'))
    pre = json.load(open(f'{ROOT}/native/app/devices/inst_presets.json'))
    want, inp, jobs = sys.argv[2:], {'inst': {}, 'fx': {}}, []
    for d in cat['inst']:
        q = pre.get(d['type'], {})
        states = [q.get('new', {})] + [x['p'] for x in some(q.get('list', [])[1:], 3)]
        inp['inst'][d['type']] = {'params': dials(d), 'states': [dict(s, preset=d['type']) for s in states]}
    for d in cat['fx']:
        base = {p['k']: p['s'][2] for p in d['p'] if p.get('s') and len(p['s']) > 2}
        states = [dict(base, **x['v'], **({'mix': max(50, x['v'].get('mix', 50))} if 'mix' in base else {})) if 'mix' not in x['v'] else dict(base, **{**x['v'], 'mix': max(50, x['v']['mix'])}) for x in some(d['presets'])] or [base]
        inp['fx'][d['type']] = {'params': dials(d), 'states': states}
    os.makedirs(f'{build}/main_dials', exist_ok=True)
    json.dump(inp, open(f'{build}/main_dials/in.json', 'w'))
    exe, lib = f'{build}/main_dials/run', f'{build}/engine-lab'
    subprocess.check_call(['g++', '-O2', '-std=c++20', '-D_GLIBCXX_USE_CXX11_ABI=0', f'-I{ROOT}/native/engine/core', f'-I{ROOT}/native/third_party/llvm-libc', f'-I{ROOT}/native/third_party/llvm-libc/include',
                           '-DLIBC_NAMESPACE=__llvm_libc_al', '-mno-sse4.2', f'{ROOT}/tools/native-lab/main_dials.cpp', '-o', exe]
                          + glob.glob(f'{lib}/instruments/CMakeFiles/al_instruments.dir/*.o') + [f'{lib}/libthalamus.a']  # (the instruments register themselves)
                          + [os.path.join(r, f) for r, _, fs in [*os.walk(lib), *os.walk(f'{build}/cargo/release')] for f in fs if f in ('libal_fdlibm.a', 'librustfft_ffi.a')] + ['-lpthread', '-ldl', '-lm'])
    for kind in ('inst', 'fx'):
        for t in inp[kind]:
            if (not want or f'{kind}:{t}' in want) and t != 'vst3':
                jobs.append((kind, t))
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        for (kind, t), r in zip(jobs, ex.map(lambda j: subprocess.run([exe, f'{build}/main_dials/in.json', *j], capture_output=True, text=True), jobs)):
            print(kind, r.stdout.strip() or f'{t} FAILED {r.returncode} {r.stderr[-200:]}', flush=True)


main()
