#!/usr/bin/env python3
"""task TPG (19 Dec 2026): Topograph ('topo') in the web engine against 421Thalamus. The page's core (tpgCore from index.html, run in
node in 128-frame blocks with the notes at their frames) and native/instruments/topo.cpp (tools/native-lab/tpg_native.cpp) render the
same scenes: every preset, every terrain with every orbit, the ripples (push, press, rain), Hi-Fi, the filter modes, Mono / Legato
with glide, voice stealing, 44.1 kHz and the extremes of the knobs. The web output must equal 421Thalamus's to -100 dB of its peak.
Also: every scene sounds, stays under full scale, ends in silence once released, and the web core runs faster than real time.
  python3 tools/native-lab/tpg_check.py [/tmp/tpg_native] [outdir]   (without a renderer: builds it from an instruments build's
  objects, or says 'skipped' when there are none; ci_local.sh runs it as 'tpg_check build/alengine build/albus out-tpg')"""
import glob, json, math, os, struct, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
args = sys.argv[1:]
NAT = next((a for a in args if a.endswith('tpg_native')), '')
OUT = os.path.abspath(next((a for a in args if not a.endswith(('tpg_native', 'alengine', 'albus'))), 'out-tpg')); os.makedirs(OUT, exist_ok=True)
if not NAT or not os.path.exists(NAT):
    objs = next((g for g in (glob.glob(os.path.join(ROOT, d, 'CMakeFiles/al_instruments.dir/*.o')) for d in ('build/instruments', 'build/native/instruments', '/tmp/binst')) if g), [])
    NAT = os.path.join(OUT, 'tpg_native'); I = ['-I' + os.path.join(ROOT, x) for x in ('native/engine/core', 'native/third_party/llvm-libc', 'native/third_party/llvm-libc/include')]
    r = subprocess.run(['g++', '-O2', '-std=c++17', '-ffp-contract=off', '-DLIBC_NAMESPACE=__llvm_libc_al'] + I + [os.path.join(ROOT, 'tools/native-lab/tpg_native.cpp')] + objs + ['-lpthread', '-o', NAT], capture_output=True, text=True) if objs else None
    if not r or r.returncode:
        print('tpg_check: skipped (no instruments build to make tools/native-lab/tpg_native.cpp from)', (r.stderr[-300:] if r else '')); sys.exit(0)
N = [0, 0]; FAILS = []
def ok(c, m, v=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, v)
    else: FAILS.append(m); print('FAIL ', m, v)
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
if 'function tpgCore(){' in src:
    a = src.index('function tpgCore(){'); z = src.index('/* end tpgCore */', a); core = src[a:z]
    i = src.index('const TPGPRESETS='); j = src.index('\n', i); PRE = json.loads(src[i + len('const TPGPRESETS='):j].rstrip(';'))
    print('INFO the core and presets from index.html')
else:
    core = open(os.path.join(ROOT, 'tools/edits/tpg/tpg_core.js'), encoding='utf-8').read()
    PRE = json.load(open(os.path.join(ROOT, 'tools/edits/tpg/tpg_presets.json'), encoding='utf-8'))
    print('INFO the core and presets from tools/edits/tpg (not in index.html yet)')
open(os.path.join(OUT, 'core.js'), 'w').write(core + r"""
const fs=require('fs');const C=tpgCore();
const sc=fs.readFileSync(process.argv[2],'utf8').split('\n');const sr=+sc[0],N=+sc[1],P=JSON.parse(sc[2]);const ev=[];
for(const l of sc.slice(3)){if(!l)continue;const q=l.split(' ');ev.push([+q[0],q[1]==='on',+q[2],+q[3]])}
const e=new C.Engine(sr);e.set(P);const L=new Float32Array(N),R=new Float32Array(N);let k=0;const t0=process.hrtime.bigint();
for(let i=0;i<N;i+=128){const n=Math.min(128,N-i);let done=0;
 while(k<ev.length&&ev[k][0]<i+n){const off=Math.max(0,ev[k][0]-i);if(off>done){e.render(L,R,off-done,null,i+done);done=off}const q=ev[k++];if(q[1])e.noteOn(q[2],q[3]);else e.noteOff(q[2])}
 if(done<n)e.render(L,R,n-done,null,i+done)}
const ms=Number(process.hrtime.bigint()-t0)/1e6;const o=new Float32Array(N*2);for(let i=0;i<N;i++){o[2*i]=L[i];o[2*i+1]=R[i]}fs.writeFileSync(process.argv[3],Buffer.from(o.buffer));
console.log(JSON.stringify({ms,voices:e.voices()}))""")
def rd(p):
    d = open(p, 'rb').read(); return struct.unpack('<%df' % (len(d) // 4), d)
def run(name, P, ev, sr=48000, frames=96000):
    sc = os.path.join(OUT, name + '.txt'); P = dict(P); P['preset'] = 'topo'
    open(sc, 'w').write('\n'.join([str(sr), str(frames), json.dumps(P)] + ['%d %s %d %g' % e for e in ev]) + '\n')
    nr, wr = os.path.join(OUT, name + '.n.raw'), os.path.join(OUT, name + '.w.raw')
    subprocess.run([NAT, 'render', sc, nr], check=True)
    r = subprocess.run(['node', os.path.join(OUT, 'core.js'), sc, wr], check=True, capture_output=True, text=True)
    A, B = rd(nr), rd(wr); pk = max(abs(x) for x in A); er = max(abs(x - y) for x, y in zip(A, B))
    tail = max(abs(x) for x in A[-2400:]); fin = all(math.isfinite(x) for x in A)
    return pk, er, json.loads(r.stdout), frames / sr, tail, fin
NOTES = [(0, 'on', 57, .85), (12000, 'on', 64, .6), (20000, 'off', 57, 0), (30000, 'on', 45, 1), (40000, 'off', 64, 0), (50000, 'off', 45, 0)]
TERR = ['Hills', 'Waves', 'Ridges', 'Crater', 'Saddle', 'Dunes', 'Plateaus', 'Organ', 'Noise', 'Fractal']
SHAPES = ['Ellipse', 'Lissajous', 'Rose', 'Epicycle', 'Attractor']
RAT = ['1:1', '1:2', '2:1', '2:3', '3:2', '3:4', '3:5', '4:5', '5:4', '5:7', '7:5']
cases = [(q['name'], q['values']) for q in PRE]
for i, ta in enumerate(TERR):
    for k, sh in enumerate(SHAPES):
        cases.append((ta + ' / ' + sh, {'ta': ta, 'tb': TERR[(i + 3) % 10], 'oshape': sh, 'ratio': RAT[(i + k) % 11], 'morph': 25 * (k % 4), 'det': 10 * i, 'tilt': 30 * k - 60,
                                       'sq': 20 * (i % 3), 'chaos': 12 * i, 'fmode': ['Low-pass', 'Band-pass', 'High-pass', 'Off'][(i + k) % 4], 'rip': 20 * (k % 3), 'rel': 300}))
cases.append(('ripples: push, press, rain', {'rip': 100, 'push': 100, 'press': 100, 'rain': 100, 'ten': 80, 'damp': 10, 'drift': 60}))
cases.append(('Hi-Fi', {'hifi': 'Hi-Fi', 'ta': 'Organ', 'det': 100, 'size': 100, 'rip': 40, 'push': 80}))
cases.append(('Hi-Fi attractor', {'hifi': 'Hi-Fi', 'oshape': 'Attractor', 'chaos': 100, 'ta': 'Fractal', 'det': 100}))
cases.append(('mod envelope', {'eatt': 200, 'edec': 400, 'esus': 30, 'esize': 80, 'emorph': 100, 'fenv': 60, 'tb': 'Plateaus', 'drive': 70}))
cases.append(('extremes high', {'size': 100, 'cx': 100, 'cy': 100, 'det': 100, 'rip': 100, 'ten': 100, 'damp': 100, 'res': 100, 'ktrk': 100, 'fenv': 100, 'drive': 100, 'esize': 100, 'emorph': 100, 'esus': 100, 'gain': 12, 'spread': 100, 'tune': 36, 'drift': 100}))
cases.append(('extremes low', {'size': 0.5, 'cx': -100, 'cy': -100, 'cut': 300, 'res': 0, 'att': 0, 'dec': 1, 'sus': 0, 'rel': 1, 'tune': -36, 'gain': -24, 'damp': 0, 'ten': 0}))
worst = -999; rt = []
for name, P in cases:
    pk, er, js, secs, tail, fin = run(''.join(c for c in name if c.isalnum()), P, NOTES)
    rel = 20 * math.log10(max(er, 1e-15) / max(pk, 1e-9)); worst = max(worst, rel); rt.append((secs * 1000 / max(js['ms'], 1e-3), name))
    ok(fin and pk > 0.0005 and pk <= 1.0 and rel < -100, 'web = 421Thalamus: ' + name, 'peak %.3f, largest difference %.1f dB' % (pk, rel))
quiet = []
for n, P in cases[:len(PRE)]:
    T = P.get('rel', 500) / 1000
    r = run('t' + ''.join(c for c in n if c.isalnum()), P, NOTES, frames=50000 + int((2.6 * T + 1) * 48000))
    if r[4] > 1e-4 or r[2]['voices']: quiet.append(n)
ok(not quiet, 'every preset is silent and its voices free within 2.6 x its release + 1 s of the last note off', ', '.join(quiet))
ST = NOTES + [(55000, 'on', 50, .7), (56000, 'on', 52, .7), (57000, 'on', 55, .7), (58000, 'on', 59, .7), (60000, 'off', 50, 0), (61000, 'off', 52, 0), (62000, 'off', 55, 0), (63000, 'off', 59, 0)]
for nm, P in [('poly 2 voices, stealing', {'voices': 2}), ('mono glide', {'vmode': 'Mono', 'glide': 80}), ('legato glide', {'vmode': 'Legato', 'glide': 120, 'oshape': 'Attractor'})]:
    pk, er, *_ = run(''.join(c for c in nm if c.isalnum()), P, ST)
    ok(pk > 0.003 and er <= pk * 1e-5, 'web = 421Thalamus: ' + nm, 'peak %.3f, difference %g' % (pk, er))
pk, er, *_ = run('sr441', {'ta': 'Dunes', 'rip': 50, 'hifi': 'Hi-Fi'}, NOTES, sr=44100)
ok(pk > 0.003 and er <= pk * 1e-5, 'web = 421Thalamus at 44.1 kHz', er)
ok(min(rt)[0] > 2, 'the web core runs faster than real time (slowest scene, x real time, node)', '%.0f x (%s)' % min(rt))
print('INFO worst difference over %d scenes: %.1f dB below the peak' % (len(cases), worst))
print('tpg_check: %d/%d' % (N[1], N[0])); sys.exit(1 if FAILS else 0)
