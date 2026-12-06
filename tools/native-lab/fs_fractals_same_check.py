"""# for: task FS
Task FS (H34, the user, 6 Dec 2026): a saved and reopened Fractals sounds like the Fractals demo, also in 421Thalamus.
'Mostly the same', not bit for bit (the user: "I want it to sound mostly the same, not like bit perfect").

    python3 tools/native-lab/fs_fractals_same_check.py build/alengine [outdir]

The real page opens the Fractals test song, then:
  1. saves it as a .421 (pfPack) and reads it back (unpackProject): the song itself (S) must come back unchanged;
  2. renders some stretches with the web engine (renderMix) and with 421Thalamus (the engine's 'bounce', the scene and the
     automation lanes the page sends, nbScene and nbAutoList), the whole mix and the tracks named in TRACKS soloed;
  3. compares each pair by loudness and by the level in ten octave bands (31 Hz to 16 kHz).
Checks: the round trip changes nothing; every pair within LOUD_DB in loudness and within BAND_DB on average over the bands
that matter (within 30 dB of the loudest band). The numbers for every pair are printed, worst first.
Known and left for later (6 Dec): 421Thalamus plays about 2 dB louder overall (3 dB with every device off: the web engine's
clip panner takes a mono instrument down by 3 dB at the centre, the engine's instruments are stereo), and the hard-left Hook
about 5 dB softer. Before task FS the Acid was 8 dB louder with 31 dB more at 8 kHz, the Lead 10 dB brighter at 4 kHz.
"""
import base64, json, math, os, struct, subprocess, sys, tempfile, threading, time
import numpy as np
from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); from alsong import alsong  # noqa: E402
exe = os.path.abspath(sys.argv[1]); out = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
SR = 48000
SPANS = [(64, 96), (96, 128), (160, 192), (352, 384), (512, 544), (640, 672)]   # the bass and kick sweeps, the arp's, the hooks, the lead's, the acid's
TRACKS = ['Bass', 'Lead', 'Hook left', 'Acid', 'Arp', 'Pad', 'Kick']
LOUD_DB, BAND_DB = 5.5, 4.0
# for looking into one difference: FS_SPANS='64-72,96-104', FS_TRACKS='Kick,Bass' ('mix' for the whole song), FS_PRE='<JS run in the page first>'
if os.environ.get('FS_SPANS'): SPANS = [tuple(int(v) for v in x.split('-')) for x in os.environ['FS_SPANS'].split(',')]
if os.environ.get('FS_TRACKS'): TRACKS = [x for x in os.environ['FS_TRACKS'].split(',') if x != 'mix']
MIX = not os.environ.get('FS_TRACKS') or 'mix' in os.environ['FS_TRACKS'].split(',')
results = []
def check(ok, what, extra=None):
    results.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:900]), flush=True)

def serve(route):
    p = route.request.url.split('https://app.test/', 1)[1].split('?')[0] or 'index.html'; f = os.path.join(ROOT, p)
    if p.endswith('coi-serviceworker.js') or not os.path.isfile(f): return route.fulfill(status=404, body=b'')
    route.fulfill(status=200, body=open(f, 'rb').read(), content_type='text/html' if f.endswith('.html') else 'application/octet-stream')

B64 = "const b64=a=>{const u=new Uint8Array(a.buffer,a.byteOffset,a.byteLength);let s='';for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));return btoa(s)};"
ROUND = """const p=PJ.list.find(x=>x.id===PJ.cur)||PJ.list[PJ.list.length-1];const a=JSON.stringify(S);
 const r=await pfPack(p,{noHist:true,noJournal:true,noPreview:true});const J=await unpackProject(new File([r.blob],'fractals 1.1.421'));
 const b=JSON.stringify(J.project),A0=JSON.parse(a),B=J.project,d=[];
 const walk=(x,y,path)=>{if(d.length>20)return;if(JSON.stringify(x)===JSON.stringify(y))return;
  if(x&&y&&typeof x==='object'&&typeof y==='object'){for(const k of new Set([...Object.keys(x),...Object.keys(y)]))walk(x[k],y[k],path+'.'+k);return}
  d.push(path+': '+JSON.stringify(x).slice(0,80)+' -> '+JSON.stringify(y).slice(0,80))};walk(A0,B,"S");return{same:a===b,diffs:d}"""
WEB = "const [b0,b1,solo]=ARG;" + B64 + """const keep=S.tracks.map(t=>t.solo);try{if(solo){for(const t of S.tracks)t.solo=t.name===solo}
 const ob=await renderMix(48000,b0,b1,0,false,null);return{L:b64(ob.getChannelData(0)),R:b64(ob.getChannelData(1))}}finally{S.tracks.forEach((t,i)=>t.solo=keep[i])}"""
NAT = "const [solo]=ARG;" + B64 + """const keep=S.tracks.map(t=>t.solo);try{if(solo){for(const t of S.tracks)t.solo=t.name===solo}
 const r=nbScene();return{scene:r.scene,auto:JSON.stringify(nbAutoList()),bufs:r.bufs.map(b=>({key:b.key,sr:b.sr,ch:b.ch.map(b64)}))}}finally{S.tracks.forEach((t,i)=>t.solo=keep[i])}"""

def run(pg, body, arg=None):   # the page's own scope (its top-level let and const) through AudioLab.run
    return pg.evaluate("([s,a])=>{window.__fsA=a;return AudioLab.run(s)}", ["(async()=>{const ARG=window.__fsA;" + body + "})()", arg])
def f32(s): return np.frombuffer(base64.b64decode(s), dtype='<f4').astype(np.float64)
def wav(path):
    b = open(path, 'rb').read(); i = b.index(b'data'); n = int.from_bytes(b[i + 4:i + 8], 'little')
    x = np.frombuffer(b[i + 8:i + 8 + n], dtype='<f4').astype(np.float64); return x[0::2], x[1::2]
BANDS = [31.25 * 2 ** k for k in range(10)]
def profile(L, R):
    m = (L + R) / 2; rms = math.sqrt(float(np.mean(m * m)) + 1e-20)
    sp = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2; fr = np.fft.rfftfreq(len(m), 1 / SR)
    bands = [10 * math.log10(float(sp[(fr >= f / math.sqrt(2)) & (fr < f * math.sqrt(2))].sum()) + 1e-20) for f in BANDS]
    return 20 * math.log10(rms + 1e-12), bands

# the engine on its null device
eng = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
ans = []; cv = threading.Condition()
def rd():
    for line in eng.stdout:
        try: m = json.loads(line)
        except Exception: continue
        if 're' in m:
            with cv: ans.append(m); cv.notify_all()
threading.Thread(target=rd, daemon=True).start()
def cmd(**o):
    with cv: k = len(ans)
    eng.stdin.write(json.dumps(o) + "\n"); eng.stdin.flush(); t = time.time() + 300
    with cv:
        while time.time() < t:
            for a in ans[k:]:
                if a.get('re') == o['cmd']: return a
            cv.wait(1)
    return {"ok": False, "error": "no answer"}
cmd(cmd="open", rate=SR, buffer=256)

pairs = []
with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get('AL_CHROME') or None, args=['--autoplay-policy=no-user-gesture-required']); pg = b.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300])); pg.route('https://app.test/**', alsong(serve))
    pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(2000)
    pg.evaluate("()=>AudioLab.run('openDemoFractals()')")
    pg.wait_for_function("()=>AudioLab.run('S.tracks.length>10&&S.tracks.every(t=>(t.clips||[]).every(c=>c.notes||BUFS.has(c.buf)))')", timeout=180000); pg.wait_for_timeout(3000)
    rt = run(pg, ROUND)
    check(rt['same'], "saved as a .421 and read back, the song is the same", None if rt['same'] else rt['diffs'][:10])
    written = set()
    if os.environ.get('FS_PRE'): run(pg, os.environ['FS_PRE'] + ';changed(true)')
    for solo in ([None] if MIX else []) + TRACKS:
        d = run(pg, NAT, [solo]); j = os.path.join(out, 'scene.json'); json.dump({'scene': d['scene'], 'bufs': d['bufs']}, open(j, 'w'))
        node = ("const W=require(process.argv[1]),d=require(process.argv[2]);const bufs=d.bufs.map(b=>({key:b.key,sr:b.sr,ch:b.ch.map(x=>{const u=Buffer.from(x,'base64');return new Float32Array(u.buffer,u.byteOffset,u.length/4)})}));"
                "console.log(W.writeProject(d.scene,bufs,new Set(),'bounce.json'))")
        r = subprocess.run(['node', '-e', node, os.path.join(ROOT, 'desktop', 'native-engine.js'), j], capture_output=True, text=True)
        if r.returncode: check(False, "the shell writes the project", r.stderr[-400:]); break
        sp = r.stdout.strip().splitlines()[-1]
        for b0, b1 in SPANS:
            w = run(pg, WEB, [b0, b1, solo]); wl, wr = f32(w['L']), f32(w['R'])
            o = os.path.join(out, 'nat.wav'); a = cmd(cmd="bounce", scene=sp, out=o, **{"from": b0, "to": b1, "tail": 0, "rate": SR, "auto": d['auto']})
            if not a.get('ok'): check(False, "421Thalamus renders %s %d-%d" % (solo or 'the mix', b0, b1), a); continue
            nl, nr = wav(o); n = min(len(wl), len(nl))
            lw, bw = profile(wl[:n], wr[:n]); ln, bn = profile(nl[:n], nr[:n])
            if lw < -70 and ln < -70: continue   # the track is silent there in both
            top = max(bw); use = [i for i in range(len(BANDS)) if bw[i] > top - 30]
            bd = sum(abs(bw[i] - bn[i]) for i in use) / max(1, len(use))
            pairs.append({'what': (solo or 'mix') + ' %d-%d' % (b0, b1), 'web': round(lw, 1), 'native': round(ln, 1), 'loud': round(ln - lw, 1), 'bands': round(bd, 1),
                          'per': {int(BANDS[i]): round(bn[i] - bw[i], 1) for i in use}})
    b.close()
cmd(cmd="quit")
check(not errs, "no page errors", errs[:3])
pairs.sort(key=lambda x: -(abs(x['loud']) / LOUD_DB + x['bands'] / BAND_DB))
for x in pairs: print("  %-16s web %6.1f dB  native %6.1f dB  loudness %+5.1f dB  bands %4.1f dB  %s" % (x['what'], x['web'], x['native'], x['loud'], x['bands'], x['per']))
json.dump(pairs, open(os.path.join(out, 'fs_pairs.json'), 'w'), indent=1)
bad = [x['what'] for x in pairs if abs(x['loud']) > LOUD_DB or x['bands'] > BAND_DB]
check(pairs and not bad, "web engine and 421Thalamus sound mostly the same (loudness within %g dB, bands within %g dB on average)" % (LOUD_DB, BAND_DB), bad or None)
print(json.dumps({"passed": sum(results), "of": len(results)}))
sys.exit(0 if all(results) else 1)
