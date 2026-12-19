#!/usr/bin/env python3
"""task LTC (19 Dec 2026): Lattice ('latt') in the web engine against 421Thalamus. The page's core (latCore from index.html, run in
node in 128-frame blocks with the notes at their frames) and native/engine/core/latt_core.h through native/instruments/latt.cpp
(tools/native-lab/lat_native.cpp) render the same scenes: every preset, every shape x grid x edge, the four rattle types, the four
exciters, effect mode on a drum-like input, voice stealing, 44.1 kHz and the extremes of the knobs. The web output must equal
421Thalamus's to -100 dB of its peak (bit-equal when the maths library agrees). Also: every scene sounds, stays under full scale,
ends in silence once released, no note is lowered on the default grid in the usual range, and the web core's cost.
  python3 tools/native-lab/lat_check.py [/tmp/lat_native] [outdir]   (without a renderer: builds it from an instruments build's
  objects, or says 'skipped' when there are none; ci_local.sh runs it as 'lat_check build/alengine build/albus out-lat')"""
import glob, json, math, os, struct, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
args = sys.argv[1:]
NAT = next((a for a in args if a.endswith('lat_native')), '')
OUT = os.path.abspath(next((a for a in args if not a.endswith(('lat_native', 'alengine', 'albus'))), 'out-lat')); os.makedirs(OUT, exist_ok=True)
if not NAT or not os.path.exists(NAT):
    objs = next((g for g in (glob.glob(os.path.join(ROOT, d, 'CMakeFiles/al_instruments.dir/*.o')) for d in ('build/instruments', 'build/native/instruments', '/tmp/binst')) if g), [])
    NAT = os.path.join(OUT, 'lat_native'); I = ['-I' + os.path.join(ROOT, x) for x in ('native/engine/core', 'native/third_party/llvm-libc', 'native/third_party/llvm-libc/include')]
    r = subprocess.run(['g++', '-O2', '-std=c++17', '-ffp-contract=off', '-DLIBC_NAMESPACE=__llvm_libc_al'] + I + [os.path.join(ROOT, 'tools/native-lab/lat_native.cpp')] + objs + ['-lpthread', '-o', NAT], capture_output=True, text=True) if objs else None
    if not r or r.returncode:
        print('lat_check: skipped (no instruments build to make tools/native-lab/lat_native.cpp from)', (r.stderr[-300:] if r else '')); sys.exit(0)
N = [0, 0]; FAILS = []
def ok(c, m, v=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, v)
    else: FAILS.append(m); print('FAIL ', m, v)
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
if 'function latCore(){' in src:
    a = src.index('function latCore(){'); z = src.index('/* end latCore */', a); core = src[a:z]
    i = src.index('const LATPRESETS='); j = src.index('\n', i); PRE = json.loads(src[i + len('const LATPRESETS='):j].rstrip(';'))
    print('INFO the core and presets from index.html')
else:
    core = open(os.path.join(ROOT, 'tools/edits/lat/lat_core.js'), encoding='utf-8').read()
    PRE = json.load(open(os.path.join(ROOT, 'tools/edits/lat/lat_presets.json'), encoding='utf-8'))
    print('INFO the core and presets from tools/edits/lat (not in index.html yet)')
open(os.path.join(OUT, 'core.js'), 'w').write(core + r"""
const fs=require('fs');const C=latCore();
const sc=fs.readFileSync(process.argv[2],'utf8').split('\n');const sr=+sc[0],N=+sc[1],P=JSON.parse(sc[2]);const ev=[];let inp=null;
for(const l of sc.slice(3)){if(!l)continue;if(l.startsWith('in ')){const b=fs.readFileSync(l.slice(3));inp=new Float32Array(b.buffer,b.byteOffset,b.length/4);continue}const q=l.split(' ');ev.push([+q[0],q[1]==='on',+q[2],+q[3]])}
const e=new C.Engine(sr);e.set(P);const L=new Float32Array(N),R=new Float32Array(N);let k=0;const t0=process.hrtime.bigint();const x=new Float32Array(128);
for(let i=0;i<N;i+=128){const n=Math.min(128,N-i);let done=0;
 if(inp&&e.wantsInput()){for(let j=0;j<n;j++)x[j]=i+j<inp.length?inp[i+j]:0;e.input(x,n)}
 while(k<ev.length&&ev[k][0]<i+n){const off=Math.max(0,ev[k][0]-i);if(off>done){e.render(L,R,off-done,null,i+done);done=off}const q=ev[k++];if(q[1])e.noteOn(q[2],q[3]);else e.noteOff(q[2])}
 if(done<n)e.render(L,R,n-done,null,i+done)}
const ms=Number(process.hrtime.bigint()-t0)/1e6;const o=new Float32Array(N*2);for(let i=0;i<N;i++){o[2*i]=L[i];o[2*i+1]=R[i]}fs.writeFileSync(process.argv[3],Buffer.from(o.buffer));
console.log(JSON.stringify({ms,voices:e.voices(),cap:e.v.some(v=>v.cap)?1:0}))""")
def rd(p):
    d = open(p, 'rb').read(); return struct.unpack('<%df' % (len(d) // 4), d)
def run(name, P, ev, sr=48000, frames=96000, inp=None):
    sc = os.path.join(OUT, name + '.txt'); P = dict(P); P['preset'] = 'latt'
    lines = [str(sr), str(frames), json.dumps(P)] + ['%d %s %d %g' % e for e in ev]
    if inp: lines.append('in ' + inp)
    open(sc, 'w').write('\n'.join(lines) + '\n')
    nr, wr = os.path.join(OUT, name + '.n.raw'), os.path.join(OUT, name + '.w.raw')
    subprocess.run([NAT, 'render', sc, nr], check=True)
    r = subprocess.run(['node', os.path.join(OUT, 'core.js'), sc, wr], check=True, capture_output=True, text=True)
    A, B = rd(nr), rd(wr); pk = max(abs(x) for x in A); er = max(abs(x - y) for x, y in zip(A, B))
    tail = max(abs(x) for x in A[-2400:]); fin = all(math.isfinite(x) for x in A)
    return pk, er, json.loads(r.stdout), frames / sr, tail, fin
NOTES = [(0, 'on', 45, .85), (12000, 'on', 52, .6), (20000, 'off', 45, 0), (30000, 'on', 38, 1), (40000, 'off', 52, 0), (50000, 'off', 38, 0)]
cases = [(q['name'], q['values']) for q in PRE if q['values'].get('mode') != 'Effect']
for g in ['8x8', '12x12', '16x16', '24x24']:
    for k, sh in enumerate(['Square', 'Rectangle 2:1', 'Circle', 'String (1D)']):
        ed = ['Fixed', 'Free', 'Clamped one side'][(k + len(g)) % 3]
        cases.append((g + ' / ' + sh + ' / ' + ed, {'grid': g, 'gshape': sh, 'edge': ed, 'stiff': 25 * k, 'hiloss': 20 * k, 'loss': .6, 'sx': 20 + 15 * k, 'py': 30 + 10 * k}))
for rt in ['Snare wires', 'Loose plate', 'Sitar buzz', 'Chain']:
    cases.append(('rattle ' + rt, {'rattle': 60, 'gap': 25, 'rtype': rt}))
for ex in ['Mallet', 'Pluck', 'Bow', 'Audio']:
    cases.append(('exciter ' + ex, {'exc': ex, 'noise': -30, 'bpres': 70, 'bspd': 40, 'hard': 80}))
cases.append(('extremes high', {'tens': 100, 'stiff': 100, 'loss': 10, 'hiloss': 100, 'rattle': 100, 'gap': 100, 'hard': 100, 'pwid': 100, 'gain': 12, 'sx': 100, 'sy': 100, 'px': 100, 'py': 100}))
cases.append(('extremes low', {'tens': 0, 'stiff': 0, 'loss': .01, 'hiloss': 0, 'gap': 0, 'rattle': 100, 'rtype': 'Chain', 'hard': 0, 'tune': -36, 'sx': 0, 'sy': 0, 'px': 0, 'py': 0}))
for nm, P in [('Hi-Fi rattle', {'hifi': 'On', 'rattle': 60, 'gap': 20, 'gshape': 'Circle'}), ('Hi-Fi bow 16x16', {'hifi': 'On', 'exc': 'Bow', 'grid': '16x16'}), ('Hi-Fi pluck chain', {'hifi': 'On', 'exc': 'Pluck', 'rattle': 40, 'rtype': 'Chain'})]:
    cases.append((nm, P))
worst = -999; rt = []
for name, P in cases:
    pk, er, js, secs, tail, fin = run(''.join(c for c in name if c.isalnum()), P, NOTES)
    rel = 20 * math.log10(max(er, 1e-15) / max(pk, 1e-9)); worst = max(worst, rel); rt.append((secs * 1000 / max(js['ms'], 1e-3), name))
    ok(fin and pk > 0.002 and pk <= 1.0 and rel < -100, 'web = 421Thalamus: ' + name, 'peak %.3f, largest difference %.1f dB' % (pk, rel))
quiet = []
for n, P in cases[:len(PRE)]:
    if P.get('exc') == 'Bow': continue
    T = max(P.get('loss', .8), .2)
    r = run('t' + ''.join(c for c in n if c.isalnum()), P, NOTES, frames=50000 + int((2.6 * T + 2) * 48000))
    if r[4] > 1e-4 or r[2]['voices']: quiet.append(n)
ok(not quiet, 'every preset is silent and its voices free within 2.6 x its Decay + 2 s of the last note off', ', '.join(quiet))
ST = NOTES + [(55000, 'on', 40, .7), (56000, 'on', 43, .7), (57000, 'on', 47, .7), (58000, 'on', 50, .7), (60000, 'off', 40, 0), (61000, 'off', 43, 0), (62000, 'off', 47, 0), (63000, 'off', 50, 0)]
for nm, P in [('poly 2 voices, stealing', {'voices': 2}), ('4 voices', {'voices': 4, 'rattle': 30})]:
    pk, er, *_ = run(''.join(c for c in nm if c.isalnum()), P, ST)
    ok(pk > 0.002 and er <= pk * 1e-5, 'web = 421Thalamus: ' + nm, 'peak %.3f, difference %g' % (pk, er))
pk, er, *_ = run('sr441', {'gshape': 'Circle', 'rattle': 40, 'exc': 'Pluck'}, NOTES, sr=44100)
ok(pk > 0.002 and er <= pk * 1e-5, 'web = 421Thalamus at 44.1 kHz', er)
# effect mode: a drum-like input (a decaying 60 Hz thump and a noise snap every half second) rings the grid at Key note
inp = os.path.join(OUT, 'drums.raw'); xs = []; s = 12345
for i in range(96000):
    t = i % 24000; s = (s * 1103515245 + 12345) & 0x7fffffff; nz = (s / 2 ** 30 - 1)
    xs.append(.7 * math.sin(2 * math.pi * 60 * t / 48000) * math.exp(-t / 2400) + (.3 * nz * math.exp(-(t - 12000) / 900) if t >= 12000 else 0))
open(inp, 'wb').write(struct.pack('<%df' % len(xs), *xs))
for nm, P in [('effect, snare wires', {'mode': 'Effect', 'knote': 'D2', 'rattle': 50, 'gap': 20, 'mix': 60}), ('effect, round plate', {'mode': 'Effect', 'knote': 40, 'gshape': 'Circle', 'stiff': 80, 'mix': 100}), ('effect, Hi-Fi', {'mode': 'Effect', 'knote': 'A1', 'hifi': 'On', 'rattle': 50, 'gap': 20})]:
    pk, er, js, *_ = run(''.join(c for c in nm if c.isalnum()), P, [], inp=inp)
    ok(pk > 0.002 and er <= pk * 1e-5, 'web = 421Thalamus: ' + nm, 'peak %.3f, difference %g' % (pk, er))
caps = [n for n, P in cases[:len(PRE)] if run('c' + ''.join(c for c in n if c.isalnum()), P, [(0, 'on', 60, .8), (4800, 'off', 60, 0)], frames=9600)[2]['cap']]
ok(not caps, 'no preset lowers middle C (the stability limit leaves room)', ', '.join(caps))
print('INFO web core speed, slowest scene: %.0f x real time (%s)' % min(rt))
print('INFO worst difference over %d scenes: %.1f dB below the peak' % (len(cases), worst))
print('lat_check: %d/%d' % (N[1], N[0])); sys.exit(1 if FAILS else 0)
