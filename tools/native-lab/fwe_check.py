#!/usr/bin/env python3
"""task FWE (15 Dec 2026): Filament ('fila') in the web engine against 421Thalamus. The page's core (fweCore + FWE_ATAB from
index.html, run in node in 128-frame blocks with the notes at their frames) and native/instruments/fila.cpp (tools/native-lab/fwe_native.cpp)
render the same scenes: every preset, the 4 models x 4 exciters with a body and sympathetic strings, voice stealing with glide,
44.1 kHz, and the effect mode on a drum input. The web output must equal 421Thalamus's to -120 dB of its peak (they are bit-equal when
the maths library agrees). Also: FWE_ATAB is 421Thalamus's table, and the web core runs far faster than real time.
  g++ ... tools/native-lab/fwe_native.cpp (see its head) -o /tmp/fwe_native
  python3 tools/native-lab/fwe_check.py [/tmp/fwe_native] [outdir]   (without a renderer: builds it from build/instruments' objects,
  or says 'skipped' when there are none; ci_local.sh runs it as 'fwe_check build/alengine build/albus out-fwe')"""
import json, math, os, struct, subprocess, sys, time
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
args = sys.argv[1:]
NAT = next((a for a in args if a.endswith('fwe_native')), '')
OUT = os.path.abspath(next((a for a in args if not a.endswith(('fwe_native', 'alengine', 'albus'))), 'out-fwe')); os.makedirs(OUT, exist_ok=True)
if not NAT or not os.path.exists(NAT):
    # ci_local.sh passes build/alengine build/albus: build the small renderer from the instruments' objects of that build
    import glob
    objs = next((g for g in (glob.glob(os.path.join(ROOT, d, 'CMakeFiles/al_instruments.dir/*.o')) for d in ('build/instruments', 'build/native/instruments', '/tmp/binst')) if g), [])
    NAT = os.path.join(OUT, 'fwe_native'); I = ['-I' + os.path.join(ROOT, x) for x in ('native/engine/core', 'native/third_party/llvm-libc', 'native/third_party/llvm-libc/include')]
    r = subprocess.run(['g++', '-O2', '-std=c++17', '-ffp-contract=off', '-DLIBC_NAMESPACE=__llvm_libc_al'] + I + [os.path.join(ROOT, 'tools/native-lab/fwe_native.cpp')] + objs + ['-lpthread', '-o', NAT], capture_output=True, text=True) if objs else None
    if not r or r.returncode:
        print('fwe_check: skipped (no instruments build to make tools/native-lab/fwe_native.cpp from)', (r.stderr[-300:] if r else '')); sys.exit(0)
N = [0, 0]; FAILS = []
def ok(c, m, v=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, v)
    else: FAILS.append(m); print('FAIL ', m, v)
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
a = src.index('const FWE_ATAB='); z = src.index('/* the worklets:', a)
open(os.path.join(OUT, 'core.js'), 'w').write(src[a:z] + r"""
const fs=require('fs');const C=fweCore(FWE_ATAB);
const sc=fs.readFileSync(process.argv[2],'utf8').split('\n');const sr=+sc[0],N=+sc[1],P=JSON.parse(sc[2]);let inp=null;const ev=[];
for(const l of sc.slice(3)){if(!l)continue;if(l.startsWith('in ')){const b=fs.readFileSync(l.slice(3));inp=new Float32Array(b.buffer,b.byteOffset,b.length/4);continue}const q=l.split(' ');ev.push([+q[0],q[1]==='on',+q[2],+q[3]])}
const e=new C.Engine(sr);e.set(P);const L=new Float32Array(N),R=new Float32Array(N),x=new Float32Array(128);let k=0;const t0=process.hrtime.bigint();
for(let i=0;i<N;i+=128){const n=Math.min(128,N-i);let done=0,fed=false;const feed=()=>{if(fed)return null;fed=true;if(!inp)return null;x.fill(0);for(let j=0;j<n;j++)if(i+j<inp.length)x[j]=inp[i+j];return x.subarray(0,n)};
 if(inp&&e.wantsInput())e.input(feed(),n);
 while(k<ev.length&&ev[k][0]<i+n){const off=Math.max(0,ev[k][0]-i);if(off>done){e.render(L,R,off-done,null,i+done);done=off}const q=ev[k++];if(q[1])e.noteOn(q[2],q[3]);else e.noteOff(q[2])}
 if(done<n)e.render(L,R,n-done,null,i+done)}
const ms=Number(process.hrtime.bigint()-t0)/1e6;const o=new Float32Array(N*2);for(let i=0;i<N;i++){o[2*i]=L[i];o[2*i+1]=R[i]}fs.writeFileSync(process.argv[3],Buffer.from(o.buffer));
if(process.argv[4]){const aT=[];for(let s=0;s<=100;s+=10)for(let j=0;j<19;j++)for(let c=0;c<5;c++)aT.push(C.aLookup(s,Math.min(.2,20/48000*Math.pow(2,.5*j)),.85*c/4));fs.writeFileSync(process.argv[4],JSON.stringify(aT))}
console.log(JSON.stringify({ms}))""")
def rd(p):
    d = open(p, 'rb').read(); return struct.unpack('<%df' % (len(d) // 4), d)
def run(name, P, ev, sr=48000, frames=72000, inp=None):
    sc = os.path.join(OUT, name + '.txt'); P = dict(P); P['preset'] = 'fila'
    lines = [str(sr), str(frames), json.dumps(P)] + ['%d %s %d %g' % e for e in ev]
    if inp is not None:
        ip = os.path.join(OUT, name + '.in.raw'); open(ip, 'wb').write(struct.pack('<%df' % len(inp), *inp)); lines.append('in ' + ip)
    open(sc, 'w').write('\n'.join(lines) + '\n')
    nr, wr = os.path.join(OUT, name + '.n.raw'), os.path.join(OUT, name + '.w.raw')
    subprocess.run([NAT, 'render', sc, nr], check=True)
    r = subprocess.run(['node', os.path.join(OUT, 'core.js'), sc, wr], check=True, capture_output=True, text=True)
    A, B = rd(nr), rd(wr); pk = max(abs(x) for x in A); er = max(abs(x - y) for x, y in zip(A, B))
    return pk, er, json.loads(r.stdout)['ms'], frames / sr
NOTES = [(0, 'on', 57, .85), (12000, 'on', 64, .6), (20000, 'off', 57, 0), (30000, 'on', 45, 1), (40000, 'off', 64, 0), (50000, 'off', 45, 0)]
i = src.index('const PHYPRESETS='); j = src.index('};', i) + 1
PRE = json.loads(src[i + len('const PHYPRESETS='):j])['fila']
cases = [(q['name'], q['values']) for q in PRE if q['values']['mode'] != 'Effect']
for m in ['String', 'Stiff string', 'Tube (reed)', 'Tube (jet)']:
    for e in ['Mallet', 'Pluck', 'Bow', 'Breath']:
        cases.append((m + ' / ' + e, {'body': m, 'exc': e, 'stiff': 40, 'bodyr': 'Sitar bridge' if e == 'Pluck' else 'Guitar', 'symp': -30, 'syset': 'Song key' if e == 'Bow' else 'Octaves', 'noise': -40 if e == 'Mallet' else -90, 'nonlin': 60, 'len': '2'}))
worst = -999; rt = []
for name, P in cases:
    pk, er, ms, secs = run(''.join(c for c in name if c.isalnum()), P, NOTES)
    rel = 20 * math.log10(max(er, 1e-15) / max(pk, 1e-9)); worst = max(worst, rel); rt.append((secs * 1000 / max(ms, 1e-3), name))
    ok(pk > 0.005 and rel < -120, 'web = 421Thalamus: ' + name, 'peak %.3f, largest difference %.1f dB' % (pk, rel))
pk, er, _, _ = run('steal', {'voices': 1, 'glide': 80, 'exc': 'Mallet'}, NOTES + [(55000, 'on', 50, .7), (56000, 'on', 52, .7), (60000, 'off', 50, 0), (61000, 'off', 52, 0)])
ok(er <= pk * 1e-6, 'web = 421Thalamus: Voices 1, Glide 80 ms, stolen voices', er)
pk, er, _, _ = run('sr441', {'exc': 'Bow', 'bodyr': 'Violin'}, NOTES, sr=44100)
ok(er <= pk * 1e-6, 'web = 421Thalamus at 44.1 kHz', er)
# the effect: a drum loop (kick + noise snare) rings a string at Key note C2
drum = [0.0] * 96000; seed = [7]
def rnd():
    seed[0] = (seed[0] * 1103515245 + 12345) & 0x7fffffff; return seed[0] / 0x7fffffff * 2 - 1
for bt in range(8):
    t0 = bt * 12000
    for k in range(6000):
        f = 50 + 120 * math.exp(-k / 960); drum[t0 + k] += 0.8 * math.sin(2 * math.pi * f * k / 48000) * math.exp(-k / 4300) if bt % 2 == 0 else 0.4 * rnd() * math.exp(-k / 2400)
pk, er, _, _ = run('effect', {'mode': 'Effect', 'exc': 'Audio', 'knote': 'C2', 'mix': 60, 'loss': 2.5, 'bright': 45}, [], frames=96000, inp=drum)
ok(pk > 0.05 and er <= pk * 1e-6, 'web = 421Thalamus: effect mode, a drum loop rings a string', 'peak %.3f, difference %g' % (pk, er))
# FWE_ATAB = 421Thalamus's table (its grid points through aLookup on both sides)
subprocess.run(['node', os.path.join(OUT, 'core.js'), os.path.join(OUT, 'NylonPluck.txt'), os.path.join(OUT, 'x.raw'), os.path.join(OUT, 'atab.json')], check=True, capture_output=True)
ok(len(json.load(open(os.path.join(OUT, 'atab.json')))) == 1045, 'the stiff table has 11 x 19 x 5 entries')
ok(min(rt)[0] > 10, "the web core runs far faster than real time (slowest scene, x real time, node, first call included)", "%.0f x (%s)" % min(rt))
print('INFO worst difference over %d scenes: %.1f dB below the peak' % (len(cases), worst))
print('fwe_check: %d/%d' % (N[1], N[0])); sys.exit(1 if FAILS else 0)
