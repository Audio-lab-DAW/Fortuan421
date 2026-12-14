#!/usr/bin/env python3
# for: task MGL
"""Atlas tile equals the old per-track canvas pixel for pixel; copies match. python3 tools/edits/mgl/mgl_test.py [index.html]"""
import sys
import os;sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
src=open(sys.argv[1] if len(sys.argv)>1 else os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..','index.html'),encoding='utf-8').read()
JS=r'''()=>{const n=256,L=new Float32Array(n),R=new Float32Array(n);for(let i=0;i<n;i++){L[i]=Math.sin(i*.3)*.5;R[i]=Math.sin(i*.3+.7)*.4+(i%7==0?.3:0)}
 UI.mglAt=false;const A=sseOff('__t_old');UI.mglAt=true;sseOff('__t_x');const B=sseOff('__t_new');
 for(let k=0;k<5;k++){sseDraw(A,L,R,n,'#ececf1',k&1);sseDraw(B,L,R,n,'#ececf1',k&1)}sseDraw(A,null,null,0,'#ececf1');sseDraw(B,null,null,0,'#ececf1');
 const a=A.x.getImageData(0,0,SSE.W,SSE.H).data,b=B.x.getImageData(B.ox,B.oy,SSE.W,SSE.H).data;let d=0,nz=0;for(let i=0;i<a.length;i++){d=Math.max(d,Math.abs(a[i]-b[i]));if(a[i])nz++}
 const mk=()=>{const c=document.createElement('canvas');c.width=190;c.height=56;return{cv:c,c:c.getContext('2d')}};const ga=mk(),gb=mk();sseCopy(A,ga,190,56);sseCopy(B,gb,190,56);
 const p=ga.c.getImageData(0,0,190,56).data,q=gb.c.getImageData(0,0,190,56).data;let d2=0;for(let i=0;i<p.length;i++)d2=Math.max(d2,Math.abs(p[i]-q[i]));
 const el=[...document.querySelectorAll('[data-c]')].find(e=>{const C=CT.get(e.dataset.c);return C&&C.spec&&C.set&&e.querySelector('output')&&typeof C.get()==='number'});let pa=null;
 if(el){const C=CT.get(el.dataset.c),o=el.querySelector('output'),v0=C.get();paintCtl(el);const t0=o.textContent,v1=C.spec.v(Math.min(1,C.spec.n(v0)+.3)>C.spec.n(v0)+.01?Math.min(1,C.spec.n(v0)+.3):Math.max(0,C.spec.n(v0)-.3));
  C.set(v1);mglPaintAuto();const t1=o.textContent;C.set(v0);paintCtl(el);const t2=o.textContent;C.set(v1);mglPaintAuto();const t3=o.textContent;C.set(v0);mglPaintAuto();const t4=o.textContent;
  pa={id:el.dataset.c,ok:t1!==t0&&t2===t0&&t3===t1&&t4===t0,t:[t0,t1,t2,t3,t4]}}
 return{paint:pa,maxdiff:d,nonzero:nz,copydiff:d2,tile:[B.ox,B.oy,B.ti],at:MGL_HOOKS.atlas()}}'''
with sync_playwright() as pw:
    b=pw.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--use-angle=swiftshader','--enable-unsafe-swiftshader'],headless=True)
    pg=b.new_context(viewport={'width':1400,'height':900}).new_page(); errs=[]; pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000); pg.wait_for_timeout(3000)
    pg.evaluate('c=>AudioLab.run(c)',"window.__eq=("+JS+")()"); print(pg.evaluate('()=>__eq'),errs[:3]); b.close()
