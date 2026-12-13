# for: task SGM
"""Task SGM (lane R): the stem model picker, listening before adding, the stems replace the original clip.
  python3 tools/ui-tests/taskSGM.py [index.html] [out dir]
Checks: the Split sheet has one dropdown (Split a song: Balanced 4, Balanced 6, Clean vocals, Best quality 6, Quick; Tools: Karaoke)
with a model line, a best-for line and the download size; the last pick is remembered; without WebGPU the RoFormer models say so and
Split is off; with a (stand-in) graphics chip the Clean vocals model runs in its own worker (the app's STFT, chunking and lanes, a
stand-in engine that returns half the spectrogram) and gives Vocals + Instrumental that add up to the mix; every lane and the mix get a
play button when done (one at a time, again = stop, a click on a lane plays from there); Add removes the original clip and its empty
track in one undo step and Undo brings it back. No console errors."""
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'; os.makedirs(OUT, exist_ok=True)
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('sgm')){sessionStorage.setItem('sgm','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,wsShow:false,lite:false,liteMan:false}))}"
# a stand-in onnxruntime: spectrogram in, half of it out as the one stem (so vocals = instrumental = mix / 2)
FAKE_ORT = r"""self.ort={env:{wasm:{}},Tensor:class{constructor(t,d,s){this.type=t;this.data=d;this.dims=s}},
 InferenceSession:{create:async(m,o)=>{self.sgmEp=o&&o.executionProviders;return{inputNames:['spec_real','spec_imag'],outputNames:['out_spec_real','out_spec_imag'],release:async()=>{},
  run:async f=>{const a=f.spec_real.data,b=f.spec_imag.data,r=new Float32Array(a.length),i=new Float32Array(b.length);for(let k=0;k<a.length;k++){r[k]=a[k]*.5;i[k]=b[k]*.5}
   await new Promise(q=>setTimeout(q,30));return{out_spec_real:{data:r},out_spec_imag:{data:i}}}}}}};"""
SYN = r"""(sec=>{ensureCtx();const sr=44100,n=Math.round(sec*sr),b=ctx.createBuffer(2,n,sr),L=b.getChannelData(0),R=b.getChannelData(1);
 for(let i=0;i<n;i++){const t=i/sr,bt=t%0.5,k=Math.sin(2*Math.PI*(50+120*Math.exp(-bt*30))*bt)*Math.exp(-bt*9)*.5,v=Math.sin(2*Math.PI*440*t)*.12;L[i]=k+v;R[i]=k-v*.5}return b})"""
CLIP = r"""(sec=>{const b=(%s)(sec);const id=addBuf(b);const t=mkTrack('audio',null,'Song');S.tracks.push(t);const c=mkClip({start:0,len:b.duration*S.bpm/60,name:'Song',buf:id,dur:b.duration,gain:0,fi:0,fo:0});t.clips.push(c);changed(true);window.sgT={t,c};return 1})""" % SYN
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    cx = b.new_context(viewport={'width': 1400, 'height': 900}); pg = cx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.on('console', lambda m: errs.append('console: ' + m.text[:300]) if m.type == 'error' and 'Failed to load resource' not in m.text and 'fetching the script' not in m.text else None)
    pg.add_init_script(INIT)
    cx.route('https://huggingface.co/**', lambda r: r.fulfill(body=bytes(2000000), headers={'content-length': '2000000', 'access-control-allow-origin': '*'}, content_type='application/octet-stream'))
    cx.route('https://cdn.jsdelivr.net/**', lambda r: r.fulfill(body=FAKE_ORT, content_type='application/javascript', headers={'access-control-allow-origin': '*'}))
    cx.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c); J = lambda c: json.loads(R('JSON.stringify(' + c + ')'))
    def wait(cond, ms=30000):
        for k in range(ms // 50):
            v = J(cond)
            if v: return v
            pg.wait_for_timeout(50)
        return None
    R(CLIP + '(20)')
    R("(()=>{SGM_GPU=Promise.resolve(null);window.sgT.pr=stemsFor(sgT.t,sgT.c);return 1})()"); pg.wait_for_timeout(400)
    dd = J("(()=>{const s=document.querySelector('#stq [name=steng]');return{tag:s.tagName,groups:[...s.querySelectorAll('optgroup')].map(g=>g.label),opts:[...s.options].map(o=>o.value),v:s.value,al:s.dataset.al}})()")
    ok(dd['tag'] == 'SELECT' and dd['groups'] == ['Split a song', 'Tools'] and dd['opts'] == ['n4', 'n6', 'vox', 'sw6', 'quick', 'kar'] and dd['v'] == 'n4' and dd['al'] == 'stem.model', 'one dropdown: 5 song models and the Karaoke tool, Balanced 4 first', dd)
    def pick(k):
        R("(k=>{const s=document.querySelector('#stq [name=steng]');s.value=k;s.dispatchEvent(new Event('change',{bubbles:true}));return 1})('%s')" % k); pg.wait_for_timeout(200)
        return J("(()=>{const d=document.querySelector('#stq .sgmD');return{m:d.querySelector('b').textContent,b:d.querySelector('span').textContent,e:d.querySelector('em').textContent,go:document.getElementById('stGo').disabled,st:[...document.querySelectorAll('#stq [data-s]')].map(c=>c.parentElement.textContent.trim())}})()")
    a = pick('sw6'); ok(a['m'] == 'BS-RoFormer SW' and 'drums and bass' in a['b'] and 'WebGPU' in a['e'] and a['go'] and len(a['st']) == 6, 'no WebGPU: Best quality says it needs a graphics chip and Split is off', a)
    a = pick('n6'); ok('136 MB' in a['e'] and not a['go'] and 'Guitar' in a['st'], 'Balanced 6: Demucs, its size, Split on', a)
    a = pick('quick'); ok(a['e'] == 'Built in, no download.' and not a['go'], 'Quick: built in', a)
    R("SGM_GPU=Promise.resolve({f16:true})")
    a = pick('vox'); ok(a['m'] == 'Mel-Band RoFormer (Kim)' and '452 MB' in a['e'] and 'graphics chip' in a['e'] and not a['go'] and a['st'] == ['Vocals', 'Instrumental'], 'with a graphics chip: Clean vocals, the fp16 file size, Vocals + Instrumental', a)
    a = pick('kar'); ok(a['st'] == ['Lead vocal', 'Backing vocals'], 'Karaoke: lead and backing vocals', a)
    pick('vox'); R("document.getElementById('stGo').click()")
    ok(wait("(()=>{const j=[...SG2.jobs][0];return j&&j.phase==='done'})()", 60000), 'Clean vocals runs to the end in its worker (stand-in engine)')
    jb = J("(()=>{const j=[...SG2.jobs][0];return{kind:j.kind,n:j.n,done:j.done,ns:j.ns,en:document.querySelector('#stq .sgEn').textContent,sub:document.querySelector('#stq .sgSub').textContent,eng:UI.sgEng}})()")
    ok(jb['kind'] == 'vox' and jb['ns'] == 2 and jb['done'] == jb['n'] == 4 and jb['en'] == 'Mel-Band RoFormer (Kim)' and 'graphics chip' in jb['sub'] and jb['eng'] == 'vox', 'the sheet names the model, 4 chunks (a new one every 6 s) for 20 s, the pick is remembered', jb)
    sm = J("(()=>{const j=[...SG2.jobs][0],m=sgT.c,src=j.src,a=j.bufs[0].getChannelData(0),b=j.bufs[1].getChannelData(0),x=src.getChannelData(0);let e=0,s=0,h=0;for(let i=0;i<x.length;i+=7){const d=a[i]+b[i]-x[i];e+=d*d;s+=x[i]*x[i];h+=(a[i]-x[i]*.5)**2}return{sum:10*Math.log10(s/Math.max(e,1e-30)),half:10*Math.log10(s/4/Math.max(h,1e-30))}})()")
    ok(sm['sum'] > 60 and sm['half'] > 60, 'Vocals + Instrumental add up to the mix; the stem is the stand-in engine\'s half (the STFT and iSTFT are exact)', sm)
    pb = J("[...document.querySelectorAll('#stq .sgmPb')].map(b=>b.closest('.sgLn').classList.contains('mix')?'mix':b.closest('.sgLn').dataset.s)")
    ok(pb == ['mix', '0', '1'], 'a play button on the mix and on each stem', pb)
    R("document.querySelector('#stq .sgLn[data-s=\"0\"] .sgmPb').click()"); pg.wait_for_timeout(150)
    pl = J("({on:!!SGM_PV,i:SGM_PV&&SGM_PV.i,txt:document.querySelector('#stq .sgLn[data-s=\"0\"] .sgmPb').textContent,ph:!document.querySelector('#stq .sgmPh').hidden,tr:document.querySelector('#stq .sgmPh').style.transition})")
    ok(pl['on'] and pl['i'] == 0 and pl['txt'] == '■' and pl['ph'] and 'transform' in pl['tr'], 'play: Vocals plays, the button shows stop, the playhead is one CSS transition', pl)
    R("document.querySelector('#stq .sgLn[data-s=\"1\"] .sgmPb').click()"); pg.wait_for_timeout(100)
    pl = J("({i:SGM_PV&&SGM_PV.i,a:document.querySelector('#stq .sgLn[data-s=\"0\"] .sgmPb').textContent,b:document.querySelector('#stq .sgLn[data-s=\"1\"] .sgmPb').textContent})")
    ok(pl['i'] == 1 and pl['a'] == '▶' and pl['b'] == '■', 'one at a time: Instrumental takes over', pl)
    R("document.querySelector('#stq .sgLn[data-s=\"1\"] .sgmPb').click()"); pg.wait_for_timeout(100)
    ok(J("!SGM_PV"), 'the same button again stops it')
    cv = pg.locator('#stq .sgLn.mix .sgCv'); bb = cv.bounding_box(); pg.mouse.click(bb['x'] + bb['width'] * .5, bb['y'] + bb['height'] / 2); pg.wait_for_timeout(100)
    ok(J("SGM_PV&&SGM_PV.i===-1&&/translateX\\(4[0-9]|translateX\\(5[0-9]|translateX\\(100%\\)/.test(document.querySelector('#stq .sgmPh').style.transform)"), 'a click in the middle of the mix lane plays the original from the middle')
    pg.screenshot(path=os.path.join(OUT, 'sgm-done.png'))
    n0 = J('S.tracks.length'); u0 = J('UNDO.length')
    R("document.getElementById('sgAdd').click()"); R('sgT.pr'); pg.wait_for_timeout(300)
    ad = J("({n:S.tracks.length,names:S.tracks.slice(-2).map(t=>t.name),gone:!S.tracks.includes(sgT.t),u:UNDO.length,pv:!!SGM_PV})")
    ok(ad['n'] == n0 + 1 and ad['names'] == ['Song · Vocals', 'Song · Instrumental'] and ad['gone'] and ad['u'] == u0 + 1 and not ad['pv'], 'Add 2 tracks: the stems replace the original clip and its empty track, one undo step, playback stopped', ad)
    R('undo()'); pg.wait_for_timeout(200)
    ok(J('S.tracks.length') == n0 and J("S.tracks.some(t=>t.id===sgT.t.id&&t.clips.length===1&&!t.clips[0].mute)"), 'Undo brings the original clip back as it was')
    ok(not errs, 'no console errors', errs[:5])
    b.close()
print('%d/%d' % (N[1], N[0]))
if FAIL: print('FAILED:', FAIL); sys.exit(1)
