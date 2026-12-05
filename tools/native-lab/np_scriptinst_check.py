"""Task NP 20 (lane V, alengine 0.68): script instruments (XT-EX10, "kind instrument") in 421Brain, instrument "xsi". Any machine
with node.

    python3 tools/native-lab/np_scriptinst_check.py build/alengine build/albus [outdir]

The page's own compiler (xtScLex, xtScParser, xtScCompile from index.html) and the page's conversion (npXsiGen, npXsiInst from
tools/feature-lab/np/np20_block.js), run by node, turn the example instruments (tools/extension-lab/examples: bell, pluck) and a
few test scripts into the engine's "xsi" objects; albus renders clips of notes through them. The REFERENCE is the page's own
compiled kernel run by the page's own worklet class (xtSiHost, with a stand-in for the browser's AudioWorkletProcessor): the
engine must follow it for the bell (after the safety stage's 10 ms fade in, within 0.002), with a chord on beat 0 and a note
that starts inside a block. Also: no NaN, not silent, sane level, no click, a knob changes the sound as the page's kernel does,
the release ends after the tail, more notes than voices steal without a click, byte-identical twice (pluck: seeded noise), a
script that makes NaN silences that voice only, a far too loud script is held under -1 dB, a tampered program and an effect's
program are refused (silence), 'caps' answers scriptInst.
"""
import json, math, os, struct, subprocess, sys, tempfile

albus = sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
BLOCK = os.path.join(ROOT, "tools", "feature-lab", "np", "np20_block.js")
PAGE = os.path.join(ROOT, "index.html")
EX = os.path.join(ROOT, "tools", "extension-lab", "examples")
SR, BPM = 48000, 120
FPB = SR * 60 / BPM
BEATS = 6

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

def render(name, inst, notes):
    scene = {"sr": SR, "quantum": 128, "bpm": BPM, "frames": int(BEATS * FPB), "master": 1, "masterFx": [],
             "nodes": [{"id": "t", "kind": "midi", "inst": inst, "clips": [{"s": 0, "l": BEATS, "off": 0, "notes": notes}], "vol": 1, "pan": 0, "fx": []}],
             "inputs": {"@master": [{"from": "t"}]}}
    sp = os.path.join(out, name + ".json"); json.dump(scene, open(sp, "w"))
    w = os.path.join(out, name + ".wav")
    r = subprocess.run([albus, sp, w], capture_output=True, text=True)
    if r.returncode: check(False, name + ": renders", (r.stderr or r.stdout)[-300:]); return None, None, None
    L, R = wav(w); return L, R, open(w, "rb").read()

def nt(p, s, l, v=.8): return {"p": p, "s": s, "l": l, "v": v}
# a chord on beat 0 and a note that starts inside a block (beat 1.37 = frame 32880, 112 frames into its block)
NOTES = [nt(60, 0, 1), nt(64, 0, 1), nt(67, 0, 1), nt(72, 1.37, .5)]
MANY = [nt(48 + 2 * k, k * .1, 2) for k in range(12)]   # 12 notes held over each other, 4 voices

BELL = open(os.path.join(EX, "bell.alscript")).read()
PLUCK = open(os.path.join(EX, "pluck.alscript")).read()
FOUR = "name Sine\nkind instrument\nvoices 4\ntail 0.3\n\nnote:\n  ph = 0;\n\nsample:\n  ph = ph + freq / sr;  ph = ph - floor(ph);\n  a = clamp(age / 0.01, 0, 1) * (1 - clamp(rel / 0.3, 0, 1));\n  out0 = sin(2 * pi * ph) * 0.15 * a;\n"
NANS = "name Nan voice\nkind instrument\nvoices 8\ntail 0.2\n\nnote:\n  ph = 0;\n\nsample:\n  ph = ph + freq / sr;  ph = ph - floor(ph);\n  x = 0;\n  if (pitch == 64) { x = 0 / 0; }\n  out0 = sin(2 * pi * ph) * 0.2 + x;\n  out1 = sin(2 * pi * ph) * 0.2;\n"
LOUD = "name Too loud\nkind instrument\nvoices 4\ntail 0.2\n\nnote:\n  ph = 0;\n\nsample:\n  ph = ph + freq / sr;  ph = ph - floor(ph);\n  out0 = sin(2 * pi * ph) * 6;\n"
ITEMS = [["bell", BELL, {"level": 30}], ["bell2", BELL, {"level": 25, "bright": 6}], ["pluck", PLUCK, None], ["four", FOUR, None],
         ["nan", NANS, None], ["loud", LOUD, None]]

def page(items):
    """xtScCompile (index.html) and npXsiInst (np20_block.js); the page's worklet (xtSiHost) on NOTES: [object, refL, refR] each"""
    js = r"""const fs=require('fs');const page=fs.readFileSync(process.argv[1],'utf8'),blk=fs.readFileSync(process.argv[2],'utf8');
const cut=(a,z)=>{const i=page.indexOf('\n'+a)+1,j=page.indexOf(z,i);if(i<1||j<0)throw new Error('not found: '+a);return page.slice(i,j)};
const line=a=>{let i=page.indexOf('\n'+a);if(i<0)throw new Error('not found: '+a);i++;return page.slice(i,page.indexOf('\n',i))};
const cfg=JSON.parse(fs.readFileSync(0,'utf8'));
const src=[line('const clamp='),cut('const XT_SC={','function xtScHost('),line('XT_SC.RES.push('),line('const xtScHash='),cut('function xtScGet(src){','/* the check of a device file'),
  cut('const xsiOK=','function xsiSend('),
  'const NP_XS={FN:["sin","cos","tan","tanh","atan","abs","sqrt","exp","log","floor","ceil","round","sign","min","max","pow","clamp","blend","db","noise"],OP:{"+":16,"-":17,"*":18,"/":19,"%":20,"<":21,">":22,"<=":23,">=":24,"==":25,"!=":26,"&&":27,"||":28}};',
  'let niSmpInst=I=>I,xsiReset=I=>0;',blk,';return{xtScGet,npXsiInst,xtSiHost,xsiVec,niSmpInst}'].join('\n');
const F=new Function(src)();const res=[],SR=48000,FPB=24000,N=6*FPB;
for(const[k,s,vals]of cfg.items){const r=F.xtScGet(s);if(!r.ok||!r.inst)throw new Error(k+': '+(r.errs||[]).join(' '));
  const I={preset:'xi_t_'+k,xs:s,xv:vals||{}};const o=F.niSmpInst(I);
  /* the page's worklet: registerProcessor, sampleRate and currentTime stand-ins */
  let Cls=null;const g=globalThis;g.sampleRate=SR;g.currentTime=0;g.registerProcessor=(n,c)=>{Cls=c};g.AudioWorkletProcessor=class{constructor(){this.port={postMessage(){},onmessage:null}}};
  new Function(r.kernel+';('+F.xtSiHost.toString()+')("t")')();
  const W=new Cls({processorOptions:{def:F.xsiVec(I,r)}});
  W.msg({n:cfg.notes.map(q=>[Math.round(q.s*FPB)/SR,Math.max(1,Math.round((q.s+q.l)*FPB)-Math.round(q.s*FPB))/SR,q.p,q.v,0])});
  const L=new Float32Array(N),R=new Float32Array(N);
  for(let i=0;i<N;i+=128){g.currentTime=i/SR;const o0=new Float32Array(128),o1=new Float32Array(128);W.process([],[[o0,o1]]);L.set(o0,i);R.set(o1,i)}
  res.push([o,k==='bell'||k==='bell2'?Array.from(L):[],k==='bell'||k==='bell2'?Array.from(R):[]])}
fs.writeFileSync(process.argv[3],JSON.stringify(res));process.exit(0)"""
    r = subprocess.run(["node", "-e", js, PAGE, BLOCK, os.path.join(out, "page.json")], input=json.dumps({"items": items, "notes": NOTES}), capture_output=True, text=True)
    if r.returncode: check(False, "xtScCompile, npXsiInst and xtSiHost run in node", r.stderr[-800:]); return None
    return json.load(open(os.path.join(out, "page.json")))

def rms(x): return math.sqrt(sum(v * v for v in x) / max(1, len(x)))
def peak(x): return max((abs(v) for v in x), default=0)
def nan(x): return any(not math.isfinite(v) for v in x)
def jump(x):
    d = [abs(x[i] - x[i - 1]) for i in range(1, len(x))]
    return max(d) if d else 0
def seg(x, a, b): return x[int(a * FPB):int(b * FPB)]
def basic(name, L, R, jmax=.1):
    check(not nan(L) and not nan(R), name + ": no NaN")
    check(rms(L + R) > 1e-3, name + ": not silent", round(rms(L + R), 5))
    check(peak(L + R) < 1.0, name + ": sane level", round(peak(L + R), 3))
    check(jump(L) < jmax and jump(R) < jmax, name + ": no click", [round(jump(L), 4), round(jump(R), 4)])

def caps():
    here = os.path.dirname(os.path.abspath(__file__)); sv = sys.argv[:]
    sys.argv = [sys.argv[0], sys.argv[1], albus, out]
    src = open(os.path.join(here, "engine_project_test.py")).read()
    g = {"__file__": os.path.join(here, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
    sys.argv = sv; E = g["Engine"](); E.cmd(cmd="open", rate=SR, buffer=128); c = E.cmd(cmd="caps")
    try: E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    except Exception:
        try: E.p.kill()
        except Exception: pass
    return c

c = caps()
check(c.get("ok") and c.get("scriptInst") is True and c.get("scriptDev") is True, "'caps' answers scriptInst (alengine 0.68)", c)
P = page(ITEMS)
if P:
    ent = {k[0]: p for k, p in zip(ITEMS, P)}
    o = ent["bell"][0]; prog = json.loads(o["c"])
    check(o["preset"] == "xsi" and o["_k0"] == 3 and o["_k1"] == 2.5 and o["_k2"] == 30 and o["_rs"] == 0 and prog["inst"] == 1 and prog["mono"] == 1
          and prog["voices"] == 8 and prog["tail"] == 2 and prog["pn"] == ["bright", "decay", "level"] and 44 in prog["s"],
          "the page's object: preset xsi, the knobs as numbers, the program (inst, mono, voices, tail, knob ids, op 44)", {k: o[k] for k in o if k != "c"})
    base = {}
    for k in ("bell", "bell2"):
        e, rL, rR = ent[k]
        L, R, b1 = render(k, e, NOTES)
        if L is None: continue
        base[k] = L
        basic(k, L, R, max(jump(rL), jump(rR)) + .02)
        a = int(.02 * SR); n = len(L) - 256
        dmax = max(max(abs(L[i] - rL[i]) for i in range(a, n)), max(abs(R[i] - rR[i]) for i in range(a, n)))
        check(dmax < .002, k + ": follows the page's own worklet and kernel (what the web engine plays) within 0.002 after 20 ms", dmax)
        st = int(1.37 * FPB)
        check(rms(L[st - 2000:st - 10]) * 1.5 < rms(L[st + 10:st + 2000]), k + ": the note inside a block starts on its frame",
              [round(rms(L[st - 2000:st - 10]), 4), round(rms(L[st + 10:st + 2000]), 4)])
    if "bell" in base and "bell2" in base:
        d = rms([x - y for x, y in zip(base["bell"], base["bell2"])])
        check(d > .01, "a knob (Level 25, Bright 6) changes the sound", round(d, 4))
    L, R, b1 = render("pluck", ent["pluck"][0], NOTES)
    if L is not None:
        basic("pluck", L, R, 2)   # a noise burst: no click limit
        _, _, b2 = render("pluck-again", ent["pluck"][0], NOTES)
        check(b1 == b2, "pluck (noise): byte-identical twice")
        check(rms(seg(L, 2.8, 6)) < 1e-6, "the release ends: silence after the last note's tail (0.4 s)", rms(seg(L, 2.8, 6)))
    L, R, _ = render("four", ent["four"][0], MANY)
    if L is not None:
        basic("four voices, 12 notes", L, R, 4 * .15 * 2 * math.pi * 466.2 / SR + .005)   # 4 sines up to 466 Hz move this much a sample
        L1, _, _ = render("four-one", ent["four"][0], MANY[:1])
        check(L1 is not None and rms(seg(L, .05, .09)) > 1e-3 and peak(seg(L, 1.2, 2)) < 4 * .15 * 1.001, "more notes than voices: at most 4 sound (the oldest fade out in 10 ms)", round(peak(seg(L, 1.2, 2)), 3))
    L, R, _ = render("nan", ent["nan"][0], NOTES)
    if L is not None:
        check(not nan(L) and not nan(R), "a voice that makes NaN: no NaN reaches the mix")
        Lr, _, _ = render("nan-ref", ent["nan"][0], [x for x in NOTES if x["p"] != 64])
        d = max(abs(x - y) for x, y in zip(L, Lr)) if Lr else 1
        check(d < 1e-6, "that voice is silent, the others play on", d)
    L, R, _ = render("loud", ent["loud"][0], NOTES)
    if L is not None:
        check(not nan(L) and peak(L + R) <= 10 ** (-1 / 20) + 1e-6, "a 6x script: the safety stage keeps it under -1 dB", round(peak(L + R), 4))
        check(rms(seg(L, .5, 1)) < 1e-3, "and its auto-mute silences it", round(rms(seg(L, .5, 1)), 6))
    bad = dict(ent["bell"][0]); c2 = json.loads(bad["c"]); c2["s"] = [5] + c2["s"] + [9]; bad["c"] = json.dumps(c2)
    L, R, _ = render("tampered", bad, NOTES)
    check(L is not None and peak(L + R) == 0, "a tampered program (in0 read in an instrument) is refused: silence")
    eff = dict(ent["bell"][0]); c3 = json.loads(eff["c"]); c3["inst"] = 0; eff["c"] = json.dumps(c3)
    L, R, _ = render("effect", eff, NOTES)
    check(L is not None and peak(L + R) == 0, "a program not marked as an instrument is refused: silence")
print("np_scriptinst_check: %d/%d" % (sum(results), len(results)))
if not all(results): print("FAIL np_scriptinst_check"); sys.exit(1)
