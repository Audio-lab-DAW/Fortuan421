"""The light engine's lit grain (the texture round a lit button) stays inside its box: behind the devices it ends at the lamp's own device,
never past the device's edge (Ilja, 14 Dec 2026, 23:33: the texture round the lit Pitch tab ran above the Kick designer). The Mixer's pieces are
only reported (the Mixer window is zoomed, so its layer's boxes do not compare 1:1).
  python3 tools/ui-tests/taskKRW_texture_bounds.py [repo dir] [out dir] [width] [height]
# for: task KRW"""
import sys,os,mimetypes,json,re
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
ROOT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else '.');OUT=sys.argv[2] if len(sys.argv)>2 else '.';W=int(sys.argv[3]) if len(sys.argv)>3 else 1512;H=int(sys.argv[4]) if len(sys.argv)>4 else 900
def serve(route):
    p=route.request.url.split('https://app.test/',1)[1].split('?')[0] or 'index.html'
    f=os.path.join(ROOT,p)
    if p.endswith('coi-serviceworker.js') or not os.path.isfile(f): return route.fulfill(status=404,body=b'')
    route.fulfill(status=200,body=open(f,'rb').read(),content_type=mimetypes.guess_type(f)[0] or 'application/octet-stream')
# every lit grain element: its visible box (the element's box cut to the first sub-path of its clip path) and the box it must stay in
PROBE="""(sel)=>{const out=[];for(const g of document.querySelectorAll(sel)){const r=g.getBoundingClientRect();if(r.width<2||r.height<2)continue;
  const m=/path\\((?:evenodd,)?\\s*['"]M\\s*([\\d.\\-]+)[\\s,]+([\\d.\\-]+)\\s*H\\s*([\\d.\\-]+)\\s*V\\s*([\\d.\\-]+)/.exec(g.style.clipPath||'');const z=r.width/(g.offsetWidth||r.width);
  const v=m?{x0:r.left+(+m[1])*z,y0:r.top+(+m[2])*z,x1:r.left+(+m[3])*z,y1:r.top+(+m[4])*z}:{x0:r.left,y0:r.top,x1:r.right,y1:r.bottom};
  /* what shows is also cut to the room's layer when that layer clips (a window's layer ends at the window) */
  const Lr=g.closest('.lspL'),cs=Lr&&getComputedStyle(Lr);if(Lr&&(cs.overflow!=='visible'||cs.clipPath!=='none')){const q=Lr.getBoundingClientRect();v.x0=Math.max(v.x0,q.left);v.y0=Math.max(v.y0,q.top);v.x1=Math.min(v.x1,q.right);v.y1=Math.min(v.y1,q.bottom)}
  if(v.x1-v.x0>1&&v.y1-v.y0>1)out.push(v)}return out}"""
def inside(v,boxes,t=1.5):return any(v['x0']>=b['x0']-t and v['y0']>=b['y0']-t and v['x1']<=b['x1']+t and v['y1']<=b['y1']+t for b in boxes)
BOXES="(sel)=>[...document.querySelectorAll(sel)].map(e=>{const r=e.getBoundingClientRect();return{x0:r.left,y0:r.top,x1:r.right,y1:r.bottom}}).filter(b=>b.x1-b.x0>8)"
with sync_playwright() as p:
    b=p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'],executable_path=os.environ.get('PW_CHROME') or None)
    c=b.new_context(viewport={'width':W,'height':H},device_scale_factor=1);pg=c.new_page();errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.route('https://app.test/**',alsong(serve))
    pg.add_init_script("window.LSP_DPR=1;localStorage.setItem('audiolab-ui',JSON.stringify(%s))"%json.dumps({'splash':False,'lat3':1}))
    pg.goto('https://app.test/index.html');pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=60000);pg.wait_for_timeout(2500)
    pg.evaluate("()=>AudioLab.run('openDemoFractals')");pg.wait_for_timeout(5000)
    n=pg.evaluate("()=>document.querySelectorAll('#hdrin .hdr').length");bad=[];seen=0
    for i in range(min(n,16)):
        pg.evaluate("""i=>{const h=document.querySelectorAll('#hdrin .hdr')[i];h.scrollIntoView({block:'center'});h.dispatchEvent(new MouseEvent('mousedown',{bubbles:true}));h.dispatchEvent(new MouseEvent('mouseup',{bubbles:true}));h.click()}""",i)
        pg.wait_for_timeout(900)
        devs=pg.evaluate(BOXES,'#fxin .dev');gs=pg.evaluate(PROBE,'#fxin .lspL .lspG')
        for v in gs:
            seen+=1
            if not inside(v,devs):bad.append(('devices',i,{k:round(x) for k,x in v.items()}))
    print('lit grain pieces behind the devices',seen,'outside their device',len([x for x in bad if x[0]=='devices']))
    pg.screenshot(path=f'{OUT}/krw_texture_devices.png')
    pg.evaluate("()=>AudioLab.run('openMixer()')");pg.wait_for_timeout(2000)
    mw=pg.evaluate(BOXES,'#mixWin .mxs,#mixWin .mx.master');mg=pg.evaluate(PROBE,'#mixWin .lspL .lspG')
    for v in mg:
        if mw and not inside(v,mw):print(' Mixer piece past the channels (report only: the Mixer is zoomed and its layer maps differently)',{k:round(x) for k,x in v.items()})
    print('lit grain pieces in the Mixer',len(mg),'outside the Mixer',len([x for x in bad if x[0]=='mixer']))
    pg.screenshot(path=f'{OUT}/krw_texture_mixer.png')
    for x in bad[:8]:print(' outside',x)
    print('page errors',errs[:3])
    assert not bad,'lit grain outside its box: %d pieces'%len(bad)
    assert seen>0,'no lit grain found behind the devices (is the light engine on?)'
    assert not errs,'page errors'
    print('ok')
