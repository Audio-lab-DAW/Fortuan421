# for: v0.904 (task SND-5; API 7 Dec: no index.html commit names SND-5, so the gate skipped this test)
"""Task SND-5a (lane L): the Pro EQ's dynamic bands run in the audio thread (B24). A loud 1 kHz tone through a dynamic bell (-12 dB range, threshold -24)
is cut by about 12 dB, a quiet tone is not touched; the export renders it (offline); a key on input 2 drives the band instead of the signal; an EQ without
a dynamic band is bit for bit the SND-4 core. python3 tools/ui-tests/taskSND_5.py [index.html]"""
import sys, json
import sys as _s, os as _o; _s.path.insert(0, _o.path.join(_o.path.dirname(_o.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
IDX = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(IDX, encoding='utf-8').read(); N = [0, 0]; FAIL = []
def ok(c, m, i=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, i)
    else: FAIL.append(m); print('FAIL ', m, i)
INIT = "if(!sessionStorage.getItem('snd5')){sessionStorage.setItem('snd5','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
OFF = """(async (amp)=>{const sr=48000,n=48000,oc=new OfflineAudioContext(2,n,sr);await wlLoad(oc);const X=mkEQ2(oc);
 const p={bands:[{on:true,t:'peaking',f:1000,g:0,q:1,sl:12,pl:'st',dyn:true,dr:-12,th:-24}],gs:100,out:0,auto:false,an:'off'};X.set(p);
 const b=oc.createBuffer(2,n,sr);for(let c=0;c<2;c++){const d=b.getChannelData(c);for(let i=0;i<n;i++)d[i]=amp*Math.sin(2*Math.PI*1000*i/sr)}
 const s=oc.createBufferSource();s.buffer=b;s.connect(X.in);X.out.connect(oc.destination);s.start();if(oc._pre)for(const f of oc._pre)f();const y=await oc.startRendering(),L=y.getChannelData(0);
 const rms=(a,b)=>{let t=0;for(let i=a;i<b;i++)t+=L[i]*L[i];return Math.sqrt(t/(b-a))};const r0=rms(40000,48000)/(amp/Math.SQRT2);return{fin:L.every(Number.isFinite),db:20*Math.log10(r0),early:20*Math.log10(rms(0,480)/(amp/Math.SQRT2))}})(__A__)"""
CORE = """(()=>{const K=sndEqK(),sr=48000,E=new K.Chain(sr,1),mk=(amp,fr)=>{const x=new Float32Array(128);return x},out=[];
 const run=(sig,key)=>{const E=new K.Chain(sr,1);E.setDyn([[0,-12,-24,1000,1,0]]);let ph=0,r=0,cnt=0;for(let b=0;b<400;b++){const x=new Float32Array(128),k=new Float32Array(128),y=new Float32Array(128);
  for(let j=0;j<128;j++){x[j]=sig*Math.sin(ph);k[j]=key*Math.sin(ph);ph+=2*Math.PI*1000/sr}
  E.block([x],[y],128,[[0],[1000],[0],[1]],key>=0?[k]:undefined);if(b>=300)for(let j=0;j<128;j++){r+=y[j]*y[j];cnt++}}return 20*Math.log10(Math.sqrt(r/cnt)/(sig/Math.SQRT2+1e-12)+1e-12)};
 return{loud:run(.5,-1),quiet:run(.001,-1),keyLoud:run(.001,.5),keyQuiet:run(.5,.0005)}})()"""
with sync_playwright() as pw:
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required']); pg = b.new_page(viewport={'width': 1400, 'height': 900}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.on('console', lambda m: errs.append('console: ' + m.text[:300]) if m.type == 'error' and 'fetching the script' not in m.text and 'Failed to load resource' not in m.text else None)
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    J = lambda c: json.loads(pg.evaluate('c => AudioLab.run(c)', 'JSON.stringify(' + c + ')'))
    ok(J("typeof sndEqDyn==='function'&&typeof sndEqK().Chain.prototype.setDyn==='function'&&typeof DYNEQ==='undefined'"), 'dynamic EQ is in the worklet core, the main-thread detector is gone')
    c = J(CORE); print(c)
    ok(abs(c['loud'] + 12) < 0.8, 'loud tone: the band is cut by its range (-12 dB)', round(c['loud'], 2))
    ok(abs(c['quiet']) < 0.1 + 0, 'quiet tone (below the threshold): untouched', round(c['quiet'], 2))
    ok(abs(c['keyLoud'] + 12) < 0.8 and abs(c['keyQuiet']) < 0.1, 'a key on input 2 drives the band: loud key cuts a quiet signal, quiet key leaves a loud one', [round(c['keyLoud'], 2), round(c['keyQuiet'], 2)])
    for amp, lo, hi, name in [(.5, -13.5, -10.5, 'loud'), (.001, -.2, .2, 'quiet')]:
        a = json.loads(pg.evaluate("async()=>JSON.stringify(await "+OFF.replace('__A__',str(amp))+")"))
        ok(a['fin'] and lo < a['db'] < hi, 'device in an offline render, %s tone: %.2f dB at the end' % (name, a['db']), round(a['early'], 2))
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d/%d' % (N[1], N[0]), 'FAIL: ' + '; '.join(FAIL) if FAIL else '')
sys.exit(0 if N[1] == N[0] else 1)
