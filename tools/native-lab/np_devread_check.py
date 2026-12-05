"""Task NP 21 (lane V, alengine 0.69): the read-outs of user devices ("xu"), script devices ("xs") and script instruments ("xsi")
reach the page from 421Brain ({"ev":"xsg"} lines). Any machine with node.

    python3 tools/native-lab/np_devread_check.py build/alengine build/albus [outdir]

The page's own conversion (index.html's compiler, the blocks of NP 19, NP 20 and NP 21, run by node) makes the entries; the page
side must put sid and tp (_tp for an instrument) on them. A project with four tracks plays live on the null device: a script
effect (Soft clip, display drawn: tp 1), a far too loud script (not drawn), a user device (a gain block, not drawn at first) and
a script instrument (drawn). Checks: 'caps' answers devRead; lines arrive for the drawn devices with 512-frame snapshots about 15
times a second, the snapshots carry the device's sound (sane level, no NaN), the script's cost (cpu) and the instrument's voices
come through; a device not drawn sends no snapshots and a quiet one no lines at all; the loud script reports gain reduction, then
muted, then held after three trips, and Reset safety (rs) clears it; a tp turned on by the live knob path starts snapshots; at most
about 11 status lines a second per device; an export sends no lines; exports with tp 1 and tp 0 are byte-identical (a read-out
never changes the sound); the live sound has no NaN and is not silent.
"""
import json, math, os, struct, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
PAGE = os.path.join(ROOT, "index.html")
NPD = os.path.join(ROOT, "tools", "feature-lab", "np")
EX = os.path.join(ROOT, "tools", "extension-lab", "examples")
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base, wav_floats = g["Engine"], g["wav_floats"]

class Engine(Base):
    def __init__(self):
        self.ev = []; super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "xsg": self.ev.append((time.time(), m)); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR = 48000
def write_wav(path, L, R):
    n = len(L); data = struct.pack("<%df" % (2 * n), *[v for p in zip(L, R) for v in p])
    fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
T = 8.0
L0 = [.25 * math.sin(2 * math.pi * 220 * i / SR) + .1 * math.sin(2 * math.pi * 1830 * i / SR) for i in range(int(T * SR))]
TONE = os.path.join(out, "tone.wav"); write_wav(TONE, L0, L0)

LOUD = "name Too loud\nsample:\n  out0 = in0 * 100;\n  out1 = in1 * 100;\n"
FOUR = "name Sine\nkind instrument\nvoices 4\ntail 0.3\n\nnote:\n  ph = 0;\n\nsample:\n  ph = ph + freq / sr;  ph = ph - floor(ph);\n  a = clamp(age / 0.01, 0, 1) * (1 - clamp(rel / 0.3, 0, 1));\n  out0 = sin(2 * pi * ph) * 0.15 * a;\n"
CLIP = open(os.path.join(EX, "clip.alscript")).read()

def page():
    js = r"""const fs=require('fs');const page=fs.readFileSync(process.argv[1],'utf8'),D=process.argv[2];const b=n=>fs.readFileSync(D+'/'+n,'utf8');
const cut=(a,z)=>{const i=page.indexOf('\n'+a)+1,j=page.indexOf(z,i);if(i<1||j<0)throw new Error('not found: '+a);return page.slice(i,j)};
const line=a=>{let i=page.indexOf('\n'+a);if(i<0)throw new Error('not found: '+a);i++;return page.slice(i,page.indexOf('\n',i))};
const S=JSON.parse(fs.readFileSync(0,'utf8'));
const src=[line('const clamp='),cut('const XT_SC={','function xtScHost('),line('XT_SC.RES.push('),line('const xtScHash='),cut('function xtScGet(src){','/* the check of a device file'),
  cut('const xsiOK=','function xsiSend('),
  'function xtDvVals(d,given){const v={};for(const p of d.params){const g=given&&typeof given[p.id]==="number"&&isFinite(given[p.id])?given[p.id]:p.default;v[p.id]=clamp(g,p.min,p.max)}return v}',
  'const XTU={dev:{}};const NP_XU={rs:{}};let npXuFx=f=>f,npXuSig=()=>"",niSmpInst=I=>I,xsiReset=I=>0,xtuDraw=()=>0,xsiDraw=()=>0;const VIZX={};let NBE={on:false};function nbApi(){return null}',
  b('np19_block.js'),b('np20_block.js'),b('np21_block.js'),';return{xtScGet,npXuFx,niSmpInst,npSgTap,NP_SG,XTU}'].join('\n');
const F=new Function(src)();const res={};
for(const[k,s]of[['clip',S.clip],['loud',S.loud]]){const r=F.xtScGet(s);if(!r.ok)throw new Error(k);const ty='xu_t_'+k;F.XTU.dev[ty]={id:'t.'+k,params:r.params,script:s,kind:'effect'};res[k+'0']=F.npXuFx({type:ty,id:'fx_'+k,p:{}})}
const I={preset:'xi_t_four',xs:S.four,xv:{}};res.inst0=F.niSmpInst(I);
F.npSgTap('fx_clip');const k=F.NP_SG.iid.get(I);F.npSgTap(k);
res.clip1=F.npXuFx({type:'xu_t_clip',id:'fx_clip',p:{}});res.inst1=F.niSmpInst(I);res.ik=k;
fs.writeFileSync(process.argv[3],JSON.stringify(res));process.exit(0)"""
    r = subprocess.run(["node", "-e", js, PAGE, NPD, os.path.join(out, "page.json")], input=json.dumps({"clip": CLIP, "loud": LOUD, "four": FOUR}), capture_output=True, text=True)
    if r.returncode: check(False, "the page's conversion (NP 19, NP 20, NP 21 blocks) runs in node", r.stderr[-800:]); return None
    return json.load(open(os.path.join(out, "page.json")))

def scene(path, clip, loud, xu, inst, frames=T * SR):
    notes = [{"p": 60 + 4 * (i % 3), "s": i * .5, "l": .45, "v": .8} for i in range(14)]
    def au(nid, fx): return {"id": nid, "kind": "audio", "vol": 1, "pan": 0, "fx": fx, "aclips": [{"file": TONE, "at": 0, "off": 0, "dur": T, "gain": 1}]}
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": int(frames),
          "nodes": [au("a", [clip]), au("b", [loud]), au("c", [xu]), {"id": "d", "kind": "midi", "inst": inst, "clips": [{"s": 0, "l": 16, "off": 0, "notes": notes}], "vol": 1, "pan": 0, "fx": []}],
          "inputs": {"@master": [{"from": n} for n in "abcd"]}}
    json.dump(sc, open(path, "w")); return sc

def xu_entry(tp):
    return {"type": "xu", "id": "fx_u", "p": {"g": json.dumps({"b": [["gain", ""]], "w": [[-1, 0, ""], [0, -2, ""]]}), "v": [.25], "rs": 0, "xu": "xu_t_gain", "sid": "fx_u", "tp": tp}}

P = page()
if P:
    c0, c1, i0, i1 = P["clip0"], P["clip1"], P["inst0"], P["inst1"]
    check(c0["type"] == "xs" and c0["p"].get("sid") == "fx_clip" and c0["p"].get("tp") == 0 and c1["p"].get("tp") == 1, "the page's fx entry carries sid (its id) and tp (1 once its display is drawn)", {k: c1["p"].get(k) for k in ("sid", "tp", "rs")})
    check(i0["preset"] == "xsi" and i0.get("sid") == P["ik"] and i0.get("_tp") == 0 and i1.get("_tp") == 1, "the page's script instrument carries sid ('i<n>') and _tp", {k: i1.get(k) for k in ("sid", "_tp", "_rs")})
    check(P["loud0"]["p"].get("sid") == "fx_loud" and P["loud0"]["p"].get("tp") == 0, "a device whose display is not drawn: tp 0")

    E = Engine(); time.sleep(.2)
    caps = E.cmd(cmd="caps")
    check(caps.get("ok") and caps.get("devRead") is True, "'caps' answers devRead (alengine 0.69)", caps)
    sp = os.path.join(out, "live.json"); scene(sp, c1, P["loud0"], xu_entry(0), i1)
    E.cmd(cmd="open", rate=SR, buffer=128); r = E.cmd(cmd="project", path=sp)
    check(r.get("ok"), "the project loads", r)
    t0 = time.time(); E.cmd(cmd="play", beat=0); time.sleep(4.6)
    def by(d, a=0, b=1e9): return [m for t, m in E.ev if m.get("d") == d and a <= t - t0 < b]
    A, Bl, U, Ii = by("fx_clip", 1, 4), by("fx_loud", 0, 4.6), by("fx_u", 0, 4.6), by(P["ik"], 1, 4)
    wA = [m for m in A if "w" in m]
    check(8 * 3 <= len(wA) <= 20 * 3, "the drawn script effect: snapshots about 15 a second", len(wA))
    if wA:
        w = wA[-1]["w"]; r_ = math.sqrt(sum(v * v for v in w) / len(w))
        check(len(w) == 512 and all(math.isfinite(v) for v in w) and .03 < r_ < 1 and max(abs(v) for v in w) < 1.2, "its snapshot is its sound: 512 frames, no NaN, a sane level", {"rms": round(r_, 4), "sr": wA[-1].get("sr")})
        check(wA[-1].get("sr") == SR, "the snapshot says the engine's rate", wA[-1].get("sr"))
    check(A and all(0 < m["cpu"] < 1 for m in A[-5:]) and not any(m["off"] for m in A), "the script's live cost (cpu, a part of real time) comes through", [m["cpu"] for m in A[-3:]])
    check(len(A) <= 11 * 3 + len(wA), "at most about 11 status lines a second besides the snapshots", len(A) - len(wA))
    check(not any("w" in m for m in Bl) and not any("w" in m for m in U), "devices whose display is not drawn send no snapshots", [len(Bl), len(U)])
    check(len(U) == 0, "a quiet user device (nothing to say, not drawn) sends no lines", len(U))
    check(any(m["gr"] < .9 or m["muted"] for m in Bl[:8]), "the loud script reports the safety stage at work (gain reduction or muted)", [(m["gr"], m["muted"]) for m in Bl[:4]])
    check(any(m["muted"] and not m["held"] for m in Bl) and any(m["held"] for m in Bl) and Bl and Bl[-1]["held"] and Bl[-1]["trips"] >= 3, "then muted, and held after three trips (until Reset safety)", Bl[-1] if Bl else None)
    wI = [m for m in Ii if "w" in m]
    check(len(wI) >= 8 * 3 and any(m["voices"] > 0 for m in Ii) and all(m["voices"] <= 4 for m in Ii), "the drawn script instrument: snapshots and its voices (at most its 4)", {"lines": len(Ii), "voices": sorted({m["voices"] for m in Ii})})
    check(any(0 < m["cpu"] < 1 for m in Ii), "the instrument's live cost comes through", [m["cpu"] for m in Ii[-3:]])
    if wI:
        w = wI[-1]["w"]; check(all(math.isfinite(v) for v in w) and max(abs(v) for v in w) < 1, "its snapshot: no NaN, sane level", round(max(abs(v) for v in w), 4))
    # the live knob path: Reset safety on the loud one, a display opened on the user device
    lp = dict(P["loud0"]["p"]); lp["rs"] = 1; up = dict(xu_entry(1)["p"])
    r = E.cmd(cmd="params", seq=1, list=json.dumps([{"n": "b", "k": "fx", "i": 0, "p": lp}, {"n": "c", "k": "fx", "i": 0, "p": up}]))
    t1 = time.time() - t0; time.sleep(1.2)
    Bl2, U2 = by("fx_loud", t1 + .05, 9), by("fx_u", t1 + .2, 9)
    check(r.get("ok") and Bl2 and not Bl2[0]["held"] and Bl2[0]["trips"] <= 1, "Reset safety (rs through the knob path) clears the held state", Bl2[0] if Bl2 else r)
    check(len([m for m in U2 if "w" in m]) >= 8, "tp 1 through the knob path starts the user device's snapshots", len(U2))
    if U2 and "w" in U2[-1]:
        w = U2[-1]["w"]; r_ = math.sqrt(sum(v * v for v in w) / len(w))
        check(.03 < r_ < .2, "the user device's snapshot is the tone at its gain (0.25)", round(r_, 4))
    E.cmd(cmd="stop"); time.sleep(.3); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    try:
        x = wav_floats(g["REC"])
        check(x and all(math.isfinite(v) for v in x) and max(abs(v) for v in x) > .01, "the live sound: no NaN, not silent", round(max(abs(v) for v in x), 3) if x else 0)
    except Exception as e:
        check(False, "the live recording reads", str(e))

    # an export reports nothing, and its sound does not depend on the tap
    E2 = Engine(); time.sleep(.2); E2.cmd(cmd="open", rate=SR, buffer=128)
    outs = []
    for k, (cc, ii, xx) in enumerate([(c1, i1, xu_entry(1)), (c0, i0, xu_entry(0))]):
        s2 = os.path.join(out, "exp%d.json" % k); scene(s2, cc, P["loud0"], xx, ii, 3 * SR); w2 = os.path.join(out, "exp%d.wav" % k)
        r = E2.cmd(timeout=120, cmd="bounce", scene=s2, out=w2, **{"from": 0}, to=3, tail=0, rate=SR, auto="[]")
        check(r.get("ok"), "export %d" % k, r); outs.append(open(w2, "rb").read() if r.get("ok") else b"")
    time.sleep(.4)
    check(len(E2.ev) == 0, "an export sends no read-out lines", len(E2.ev))
    check(outs[0] and outs[0] == outs[1], "exports with the displays drawn and not drawn are byte-identical")
    E2.cmd(cmd="quit"); E2.p.wait(5)

print("np_devread_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if results and all(results) else 1)
