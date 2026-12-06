#!/usr/bin/env python3
"""Task PX (performance lead): which DOM writes happen every frame? A MutationObserver census of the app playing, same setup
as style_trace.py (Fractals, 4k at zoom 1.5, mixer and devices open, --settings). Each change is counted per element and kind
(style property, attribute, text) and tagged 'frame0' (written inside the frame function) or 'other' (timers, events, own
animation frames). Why: Chromium redoes its whole layer assignment (the trace's 'Layerize', 8 to 12 ms a frame at 4k in the
cloud) whenever a frame changes the page's geometry (a text that changes width, a bar's width or left, an element shown or
hidden); a canvas redraw or a transform on a composited layer does not.

  python3 tools/perf/mut_census.py --settings               playing, 4 s
  python3 tools/perf/mut_census.py --settings --eval CODE    the same after an experiment (AudioLab.run)
"""
import sys, os, json, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, HERE)

PROBE = r'''(secs)=>new Promise(res=>{
  const C=new Map(),nm=el=>{if(!el||el.nodeType!==1)el=el&&el.parentElement;if(!el)return'?';let s=el.tagName.toLowerCase()+(el.id?'#'+el.id:'')+(el.classList.length?'.'+[...el.classList].slice(0,2).join('.'):'');
    const p=el.closest('[id]');if(p&&p!==el)s=p.tagName.toLowerCase()+'#'+p.id+' > '+s;return s};
  const sp=s=>{const o={};for(const d of String(s||'').split(';')){const i=d.indexOf(':');if(i>0)o[d.slice(0,i).trim()]=d.slice(i+1).trim()}return o};
  const add=(recs,tag)=>{for(const r of recs){let k;if(r.type==='attributes'&&r.attributeName==='style'){const a=sp(r.oldValue),b=sp(r.target.getAttribute('style'));const ch=[];for(const p of new Set([...Object.keys(a),...Object.keys(b)]))if(a[p]!==b[p])ch.push(p);if(!ch.length)continue;k='style:'+ch.sort().join(',')}
      else if(r.type==='attributes')k='attr:'+r.attributeName;else if(r.type==='characterData')k='text';else k='children';
      const key=tag+' | '+k+' | '+nm(r.target);C.set(key,(C.get(key)||0)+1)}};
  const ob=new MutationObserver(r=>add(r,'other'));ob.observe(document,{subtree:true,attributes:true,attributeOldValue:true,characterData:true,childList:true});
  AudioLab.run("{const _m=frame0;window.__pxMutRestore=()=>{frame0=_m};frame0=function(){window.__pxMutTake('other');try{return _m.apply(this,arguments)}finally{window.__pxMutTake('frame0')}}}");
  /* scroll offsets are not mutations: count their writes too (a changed offset of a scroller that is not its own layer
     changes the paint properties of everything inside it) */
  const SP=[];for(const pr of['scrollTop','scrollLeft']){const d=Object.getOwnPropertyDescriptor(Element.prototype,pr);SP.push([pr,d]);
    Object.defineProperty(Element.prototype,pr,{configurable:true,get:d.get,set(v){const o=d.get.call(this);d.set.call(this,v);const n=d.get.call(this);
      const key='scroll | '+pr+(o!==n?' changed':' same')+' | '+nm(this);C.set(key,(C.get(key)||0)+1)}})}
  const unSP=()=>{for(const[pr,d]of SP)Object.defineProperty(Element.prototype,pr,d)};
  window.__pxMutTake=t=>add(ob.takeRecords(),t);let fr=0;const cnt=()=>{fr++;if(!done)requestAnimationFrame(cnt)};let done=false;requestAnimationFrame(cnt);
  setTimeout(()=>{done=true;window.__pxMutTake('other');ob.disconnect();unSP();window.__pxMutRestore();res({frames:fr,secs,rows:[...C].sort((a,b)=>b[1]-a[1]).slice(0,80)})},secs*1000)})'''

def main():
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--index', default=os.path.join(ROOT, 'index.html')); ap.add_argument('--size', default='4k', choices=['4k', 'gate', 'small'])
    ap.add_argument('--glass', default='solid', choices=['glass', 'light', 'solid']); ap.add_argument('--secs', type=float, default=4)
    ap.add_argument('--settings', action='store_true'); ap.add_argument('--idle', action='store_true'); ap.add_argument('--eval'); ap.add_argument('--json')
    a = ap.parse_args(); s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        try:
            pg = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']).new_page()
            pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
            pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
            pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
            pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, 'px_measure.js'), encoding='utf-8').read())
            pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=a.settings, bars=16, beat=0, glass=a.glass))
            pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
            if a.idle: pg.evaluate('__PX.stop()'); pg.wait_for_timeout(6000)
            if a.eval: print('eval:', pg.evaluate('c=>{try{return String(AudioLab.run(c))}catch(e){return "error "+e}}', a.eval)); pg.wait_for_timeout(1500)
            o = pg.evaluate(PROBE, a.secs)
        finally:
            b.close()
    print('%d frames in %.1f s; changes a frame, where (frame0 = inside the frame function), kind, element' % (o['frames'], a.secs))
    for k, n in o['rows']: print('  %7.2f  %s' % (n / max(1, o['frames']), k[:200]))
    if a.json: json.dump(o, open(a.json, 'w'), indent=1)

if __name__ == '__main__':
    main()
