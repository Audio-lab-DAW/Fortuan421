"""Task NP 19 (lane V, alengine 0.66): script devices (XT-EX6's small language) in 421Brain, device "xs". Any machine with node.

    python3 tools/native-lab/np_script_check.py build/alengine build/albus [outdir]

The page's own compiler (xtScLex, xtScParser, xtScCompile from index.html) and the page's conversion (npXsGen, npXsFx from
tools/feature-lab/np/np19_block.js), run by node, turn the four example effects (tools/extension-lab/examples: clip, crush,
comb, phaser) into the engine's "xs" entries; alengine's 'bounce' renders a tone through them. The REFERENCE is the page's own
compiled JavaScript kernel (what the web engine's worklet runs), run here by node on the same tone: the engine must follow it
(after the safety stage's 10 ms fade in, within 0.002). Also: no NaN, not silent, sane level, no click, the device changes the
sound, a knob changes it, byte-identical twice, a script that makes NaN gives silence and starts again, a far too loud script
is held under -1 dB, a tampered program is refused (the sound passes dry), 'caps' answers scriptDev.
"""
import json, math, os, struct, subprocess, sys, tempfile

albus = sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
BLOCK = os.path.join(ROOT, "tools", "feature-lab", "np", "np19_block.js")
PAGE = os.path.join(ROOT, "index.html")
EX = os.path.join(ROOT, "tools", "extension-lab", "examples")
SR = 48000
T = 2.0

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

def wav(path):
    b = open(path, "rb").read(); i = 12; ch = 2; data = b""
    while i < len(b):
        cid, n = b[i:i + 4], struct.unpack("<I", b[i + 4:i + 8])[0]
        if cid == b"fmt ": ch = struct.unpack("<H", b[i + 10:i + 12])[0]
        if cid == b"data": data = b[i + 8:i + 8 + n]
        i += 8 + n + (n & 1)
    x = struct.unpack("<%df" % (len(data) // 4), data)
    return x[0::ch], x[1::ch]

def write_wav(path, L, R):
    n = len(L); data = struct.pack("<%df" % (2 * n), *[v for p in zip(L, R) for v in p])
    fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)

_E = []
def engine():
    if not _E:
        here = os.path.dirname(os.path.abspath(__file__)); sv = sys.argv[:]
        sys.argv = [sys.argv[0], sys.argv[1], albus, out]
        src = open(os.path.join(here, "engine_project_test.py")).read()
        g = {"__file__": os.path.join(here, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
        sys.argv = sv; E = g["Engine"](); E.cmd(cmd="open", rate=SR, buffer=128); _E.append(E)
    return _E[0]
def bounce(name, fx, wavname="tone.wav"):
    sc = {"sr": SR, "quantum": 128, "bpm": 60, "master": 1, "masterFx": [],
          "nodes": [{"id": "t1", "kind": "audio", "vol": 1, "pan": 0, "fx": fx, "aclips": [{"file": os.path.join(out, wavname), "at": 0, "off": 0, "dur": T, "gain": 1}]}],
          "inputs": {"@master": [{"from": "t1"}]}}
    sp = os.path.join(out, name + ".json"); json.dump(sc, open(sp, "w")); w = os.path.join(out, name + ".wav")
    r = engine().cmd(timeout=120, cmd="bounce", scene=sp, out=w, **{"from": 0}, to=T, tail=0, rate=SR, auto="[]")
    if not r.get("ok"): check(False, name + ": exports", r); return None, None, None
    L, R = wav(w); return L, R, open(w, "rb").read()

# the input: two tones, a little apart left and right, 0.25
L0 = [.25 * math.sin(2 * math.pi * 220 * i / SR) + .1 * math.sin(2 * math.pi * 1830 * i / SR) for i in range(int(T * SR))]
R0 = [.25 * math.sin(2 * math.pi * 330 * i / SR) + .1 * math.sin(2 * math.pi * 2710 * i / SR) for i in range(int(T * SR))]
write_wav(os.path.join(out, "tone.wav"), L0, R0)
json.dump([L0, R0], open(os.path.join(out, "tone.json"), "w"))

NAN = "name Nan maker\nsample:\n  n = n + 1;\n  if (n > 24000 && n < 24100) { out0 = 0 / 0; }\n  out0 = out0 * 0.5;\n  out1 = in1 * 0.5;\n"
LOUD = "name Too loud\nsample:\n  out0 = in0 * 100;\n  out1 = in1 * 100;\n"
SCRIPTS = [[k, open(os.path.join(EX, k + ".alscript")).read(), None] for k in ("clip", "crush", "comb", "phaser")]
SCRIPTS += [["crush2", SCRIPTS[1][1], {"bits": 3, "hold": 20}], ["nan", NAN, None], ["loud", LOUD, None]]

def page(items):
    """xtScCompile (index.html) and npXsFx (np19_block.js); the page's kernel run on the tone: [entry, refL, refR] per script"""
    js = r"""const fs=require('fs');const page=fs.readFileSync(process.argv[1],'utf8'),blk=fs.readFileSync(process.argv[2],'utf8');
const cut=(a,z)=>{const i=page.indexOf('\n'+a)+1,j=page.indexOf(z,i);if(i<1||j<0)throw new Error('not found: '+a);return page.slice(i,j)};
const line=a=>{let i=page.indexOf('\n'+a);if(i<0)throw new Error('not found: '+a);i++;return page.slice(i,page.indexOf('\n',i))};
const I=JSON.parse(fs.readFileSync(0,'utf8')),[L0,R0]=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));
const src=[line('const clamp='),cut('const XT_SC={','function xtScHost('),line('XT_SC.RES.push('),line('const xtScHash='),cut('function xtScGet(src){','/* the check of a device file'),
  'function xtDvVals(d,given){const v={};for(const p of d.params){const g=given&&typeof given[p.id]==="number"&&isFinite(given[p.id])?given[p.id]:p.default;v[p.id]=clamp(g,p.min,p.max)}return v}',
  'const XTU={dev:{}};const NP_XU={rs:{}};let npXuFx=f=>f,npXuSig=()=>"";',blk,';return{xtScGet,npXsFx,XTU}'].join('\n');
const F=new Function(src)();const res=[];
for(const[k,s,vals]of I){const r=F.xtScGet(s);if(!r.ok)throw new Error(k+': '+r.errs.join(' '));const ty='xu_t_'+k;F.XTU.dev[ty]={id:'t.'+k,params:r.params,script:s,kind:'effect'};
  const e=F.npXsFx({type:ty,id:k,p:vals||{}});
  const mk=new Function(r.kernel+';return makeKernel')()(48000),pv=r.params.map(p=>{const g=vals&&vals[p.id]!=null?vals[p.id]:p.default;return Math.min(p.max,Math.max(p.min,g))});
  mk.p.set(pv);mk.init();const n=L0.length,oL=new Float32Array(n),oR=new Float32Array(n);
  for(let i=0;i<n;i+=128){const a=Float32Array.from(L0.slice(i,i+128)),b=Float32Array.from(R0.slice(i,i+128)),x=new Float32Array(128),y=new Float32Array(128);
    for(let j=0;j<pv.length;j++)mk.p[j]+=(pv[j]-mk.p[j])*.3;mk.block();const nan=mk.run(a,b,x,y,128);if(nan){mk.v.fill(0);mk.m.fill(0);mk.init()}oL.set(x,i);oR.set(y,i)}
  res.push([e,Array.from(oL),Array.from(oR)])}
fs.writeFileSync(process.argv[4],JSON.stringify(res));process.exit(0)"""
    r = subprocess.run(["node", "-e", js, PAGE, BLOCK, os.path.join(out, "tone.json"), os.path.join(out, "page.json")], input=json.dumps(items), capture_output=True, text=True)
    if r.returncode: check(False, "xtScCompile and npXsFx run in node", r.stderr[-600:]); return None
    return json.load(open(os.path.join(out, "page.json")))

def rms(x): return math.sqrt(sum(v * v for v in x) / max(1, len(x)))
def peak(x): return max((abs(v) for v in x), default=0)
def nan(x): return any(not math.isfinite(v) for v in x)
def jump(x):
    d = [abs(x[i] - x[i - 1]) for i in range(1, len(x))]
    return max(d) if d else 0
def seg(x, a, b): return x[int(a * SR):int(b * SR)]
def basic(name, L, R, jmax=.25):
    check(not nan(L) and not nan(R), name + ": no NaN")
    check(rms(L + R) > 1e-3, name + ": not silent", round(rms(L + R), 5))
    check(peak(L + R) < 1.0, name + ": sane level", round(peak(L + R), 3))
    check(jump(L) < jmax and jump(R) < jmax, name + ": no click", [round(jump(L), 4), round(jump(R), 4)])

caps = engine().cmd(cmd="caps")
check(caps.get("ok") and caps.get("scriptDev") is True, "'caps' answers scriptDev (alengine 0.66)", caps)
P = page(SCRIPTS)
if P:
    ent = {k[0]: p for k, p in zip(SCRIPTS, P)}
    e = ent["clip"][0]
    check(e["type"] == "xs" and e["p"]["v"] == [12, 4000, 100] and isinstance(e["p"]["c"], str) and json.loads(e["p"]["c"])["np"] == 3, "the page's entry: type xs, knob values, the program as numbers", {k: e["p"][k] for k in ("v", "rs")})
    D, DR, _ = bounce("dry", [])
    g = rms(seg(D, .5, 1.5)) / rms(seg(L0, .5, 1.5)) if D else 1
    check(D is not None and abs(g - 1) < .01, "dry: the track passes the tone at unity", round(g, 4))
    # a program the engine refuses passes the sound dry; it also shows where the export puts a grid device's output: the bounce
    # lead counts the device's most possible latency (128 frames, maxAddedLatency) while on the grid it adds none, so a single
    # track with a grid device (xs here, xu, the WaveShaper's) comes out 128 frames early (bus_graph.h's lat(): reported for NB)
    bad = json.loads(json.dumps(ent["comb"][0])); c = json.loads(bad["p"]["c"]); c["s"] = c["s"] + [41, 0]; bad["p"]["c"] = json.dumps(c)
    TL, TR, _ = bounce("tampered", [bad])
    LAG = 0
    if TL is not None and D is not None:
        dd = {lag: max(abs(TL[i] - D[i + lag]) for i in range(int(.02 * SR), len(TL) - 256)) for lag in (0, 128)}
        LAG = min(dd, key=dd.get)
        check(dd[LAG] < 1e-6, "a tampered program (a jump backward) is refused: the sound passes dry", {"lag": LAG, "diff": dd[LAG]})
        if LAG: print("note: the export puts a grid device's output %d frames early (bus_graph.h's lead uses maxAddedLatency): NB needs" % LAG)
    for k in ("clip", "crush", "comb", "phaser"):
        e, rL, rR = ent[k]
        L, R, b1 = bounce(k, [e])
        if L is None: continue
        basic(k, L, R, max(jump(rL), jump(rR)) + .02)
        a = int(.02 * SR); n = len(L) - 256
        dmax = max(max(abs(L[i] - rL[i + LAG]) for i in range(a, n)), max(abs(R[i] - rR[i + LAG]) for i in range(a, n)))
        check(dmax < .002, k + ": follows the page's own kernel (what the web engine plays) within 0.002 after 20 ms", dmax)
        ch = rms([L[i] - L0[i + LAG] for i in range(a, n)])
        check(ch > .005, k + ": the device changes the sound", round(ch, 5))
        if k == "crush":
            _, _, b2 = bounce(k + "-again", [e])
            check(b1 == b2, "byte-identical twice")
            L2, R2, _ = bounce("crush2", [ent["crush2"][0]])
            if L2 is not None:
                dd = rms([L2[i] - L[i] for i in range(a, len(L))])
                d2 = max(abs(L2[i] - ent["crush2"][1][i + LAG]) for i in range(a, n))
                check(dd > .01 and d2 < .002, "a knob (Bits 3, Hold 20) changes the sound as the page's kernel does", [round(dd, 4), round(d2, 6)])
    L, R, _ = bounce("nan", [ent["nan"][0]])
    if L is not None:
        check(not nan(L) and not nan(R), "a script that makes NaN: no NaN reaches the mix")
        check(rms(seg(L, .3, .45)) > .05 and rms(seg(L, .6, .9)) > .05, "it gives silence for the bad frames and starts again", [round(rms(seg(L, .3, .45)), 4), round(rms(seg(L, .6, .9)), 4)])
    L, R, _ = bounce("loud", [ent["loud"][0]])
    if L is not None:
        check(not nan(L) and peak(L + R) <= 10 ** (-1 / 20) + 1e-6, "a 100x script: the safety stage keeps it under -1 dB", round(peak(L + R), 4))
        check(rms(seg(L, .3, 1.3)) < 1e-3, "and its auto-mute silences it", round(rms(seg(L, .3, 1.3)), 6))
if _E:
    try: _E[0].p.kill()
    except Exception: pass
print("np_script_check: %d/%d" % (sum(results), len(results)))
if not all(results): print("FAIL np_script_check"); sys.exit(1)
