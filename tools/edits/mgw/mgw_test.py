#!/usr/bin/env python3
# for: task MGW
"""Task MGW check. python3 tools/edits/mgw/mgw_test.py
1) Chromium itself: an OfflineAudioContext that loaded a worklet module is never freed on the page, but is freed with its frame.
2) The app: offline renders give the same samples through the frame as on the page (bgfRender of the Normal benchmark song), their
   AudioBuffers are page AudioBuffers, frames are removed, and an audio restart disconnects the old context's nodes. No page errors.
Needs: pip install playwright, /usr/bin/google-chrome."""
import sys, os, json
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
ok = True
def check(c, m):
    global ok
    print(('ok   ' if c else 'FAIL ') + m); ok = ok and c
MINI = '''<html><body><script>
window.fin={};const FR=new FinalizationRegistry(k=>{fin[k]=(fin[k]||0)+1});
const url=URL.createObjectURL(new Blob(['registerProcessor("p",class extends AudioWorkletProcessor{process(i,o){return false}})'],{type:'text/javascript'}));
let fr=null;window.go=async(inFrame,n)=>{for(let i=0;i<n;i++){let W=window;if(inFrame){if(!fr){fr=document.createElement('iframe');document.body.appendChild(fr)}W=fr.contentWindow}
 const oc=new W.OfflineAudioContext(2,4410,44100);FR.register(oc,inFrame?'frame':'page');await oc.audioWorklet.addModule(url);new AudioWorkletNode(oc,'p').connect(oc.destination);await oc.startRendering()}
 if(fr){fr.remove();fr=null}}
</script></body></html>'''
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], headless=True)
    pg = b.new_page(); pg.route('https://mini.test/**', lambda r: r.fulfill(body=MINI, content_type='text/html')); pg.goto('https://mini.test/')
    cdp = pg.context.new_cdp_session(pg)
    pg.evaluate('()=>go(true,6)'); pg.evaluate('()=>go(false,6)')  # frame first: pinned page contexts made earlier also keep later frame ones (seen headless)
    for _ in range(8): cdp.send('HeapProfiler.collectGarbage'); pg.wait_for_timeout(700)
    f = pg.evaluate('()=>fin'); print('     Chromium frees:', f)
    check(f.get('frame', 0) == 6, 'offline contexts made in a frame are freed with the frame (the page ones: %d of 6, Chromium keeps them)' % f.get('page', 0))
    pg.close()
    pg = b.new_context(viewport={'width': 1600, 'height': 950}).new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(4000)
    pg.evaluate('()=>BMK_HOOKS.open("normal").then(t=>window.__T=t)'); pg.wait_for_function('()=>window.__T', timeout=60000); pg.wait_for_timeout(3000)
    E = lambda f: pg.evaluate('(f)=>AudioLab.run("("+f+")")()', f)
    r = E('''async()=>{const out=[];const ts=S.tracks.filter(t=>t.kind==='inst'&&t.inst&&t.clips.some(c=>c.notes&&c.notes.length)).slice(0,4);
      for(const t of ts){const c=t.clips.find(c=>c.notes&&c.notes.length);const got={};
        for(const on of['f1','f2','t1']){UI.mgw=on[0]==='t';const x=await bgfRender(t,c,44100);if(!x||!x.buf){got[on]=null;continue}
          const L=x.buf.getChannelData(0);let e=0;for(let i=0;i<L.length;i+=7)e+=Math.abs(L[i]);got[on]={n:L.length,e,L:Array.from(L.subarray(0,Math.min(L.length,200000)))}}
        const cmp=(a,q)=>{if(!a||!q||a.n!==q.n)return 1;let d=0;for(let i=0;i<a.L.length;i++)d=Math.max(d,Math.abs(a.L[i]-q.L[i]));return d};
        out.push({name:t.name,e:got.f1&&+got.f1.e.toFixed(2),pagePage:cmp(got.f1,got.f2),pageFrame:cmp(got.f1,got.t1)})}
      UI.mgw=true;const oc=new OfflineAudioContext(2,44100,44100);await wlLoad(oc);const b=await oc.startRendering();
      return{out,inst:oc instanceof OfflineAudioContext,buf:b instanceof AudioBuffer,frame:!!oc._mgw,st:mgwStat()}}''')
    for o in r['out']: print('     ', o)
    det = [o for o in r['out'] if o['pagePage'] == 0]   # noise instruments differ between two page renders too
    check(len(det) >= 2 and all(o['pageFrame'] == 0 and (o['e'] or 0) > 0 for o in det), 'renders through the frame are sample-identical to page renders and not silent (%d tracks)' % len(det))
    check(r['inst'] and r['buf'] and r['frame'], 'context is an OfflineAudioContext, its result a page AudioBuffer')
    pg.wait_for_timeout(22000)
    st = E('()=>mgwStat()'); print('     ', st)
    check(st['frames'] >= 1 and st['freed'] >= st['frames'] - 1, 'frames are removed after their renders (and when quiet)')
    st = E('async()=>{ensureCtx();start();await new Promise(r=>setTimeout(r,1500));restartAudio(true);await new Promise(r=>setTimeout(r,1500));const s=mgwStat();return{cut:s.cut,closed:s.ctxClosed,play:play.on,state:ctx.state}}')
    print('     ', st)
    check(st['closed'] >= 1 and st['cut'] > 50 and st['play'], 'an audio restart disconnects the old graph and keeps playing')
    check(not errs, 'no page errors ' + json.dumps(errs[:3]))
    b.close()
sys.exit(0 if ok else 1)
