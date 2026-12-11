# task MXC 2 (Ilja, 11 Dec 2026: "everything needs to be in a shared canvas"): the Mixer's pan stereoscope screens now draw into the same
# shared Mixer canvas as the channel pictures (MXC), at their own boxes, instead of one canvas per channel. The engine (SSE) still draws each
# track once into its small offscreen picture; only the copy target changes. Their canvases stay invisible in place for layout.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MXC 2' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
# geo: also measure the pan screens
rep("SHC.ok=true;SHC.force=2;".replace('SHC','MXC'),
    "for(const sc of ms.querySelectorAll('.mxp[data-k=\"hp\"] canvas.ssec')){const r=sc.getBoundingClientRect();if(r.width<2||r.height<2){MXC.r.delete(sc);continue}MXC.r.set(sc,{x:(r.left-x0)*d,y:(r.top-y0)*d,w:r.width/Z,h:r.height/Z,dw:r.width*d,dh:r.height*d,pin:false});if(sc.width>1){sc.width=1;sc.height=1}}/* task MXC 2 */\n  MXC.ok=true;MXC.force=2;")
# target: a Mixer pan screen becomes a box on the shared canvas
rep("function sseMxCv(p){let cv=p._ssec;if(!cv||!cv.isConnected){cv=document.createElement('canvas');cv.className='ssec';cv.setAttribute('aria-hidden','true');p.prepend(cv);p._ssec=cv;p._sseg=null}",
    "function sseMxCv(p){let cv=p._ssec;if(!cv||!cv.isConnected){cv=document.createElement('canvas');cv.className='ssec';cv.setAttribute('aria-hidden','true');p.prepend(cv);p._ssec=cv;p._sseg=null;if(typeof MXC!=='undefined'&&MXC.ok&&!MXC.rq){MXC.rq=requestAnimationFrame(()=>{MXC.rq=0;try{mxcGeo()}catch(e){}})}}\n  if(typeof MXC!=='undefined'&&MXC.ok&&UI.mxc2!==false){const R=MXC.r.get(cv);if(R){let g=p._ssem;if(!g||g.R!==R)g=p._ssem={mxc:1,R,cv,p,w:R.w,h:R.h};return g}}/* task MXC 2 */")
rep("function sseCopy(E,g,W,H){","function sseCopy(E,g,W,H){if(g.mxc){mxcSse(E,g,0);return}")
rep("function sseClear(g){","function sseClear(g){if(g.mxc){mxcSse(null,g,1);return}")
rep("/* ===== end of task MXC ===== */","""/* task MXC 2: copy (or clear) one Mixer pan screen on the shared canvas */
function mxcSse(E,g,clr){if(!MXC.ok||!MXC.g)return;const R=g.R,c=MXC.g,x=Math.round(R.x+(MXC.sl-MXC.ms.scrollLeft)*MXC.ks),y=Math.round(R.y),w=Math.round(R.dw),h=Math.round(R.dh);c.save();c.setTransform(1,0,0,1,0,0);c.clearRect(x,y,w,h);
  if(!clr){c.imageSmoothingEnabled=true;c.drawImage(E.cv,0,0,SSE.W,SSE.H,x,y,w,h);SSE.n.copy++;
    /* the centre hairline and the pan line, drawn here because the shared canvas lies over the screen's own lines */const q=w/Math.max(1,g.cv.clientWidth||R.w),lw=Math.max(1,Math.round(q)),pn=parseFloat(g.p.style.getPropertyValue('--pn'));
    c.fillStyle='rgba(205,214,235,.3)';c.fillRect(x+Math.round(w/2),y+Math.round(3*q),lw,h-Math.round(6*q));if(isFinite(pn)){c.fillStyle='#eef1f7';c.fillRect(x+Math.round((pn*(w/q-8)+4)*q),y+Math.round(2*q),lw,h-Math.round(4*q))}}c.restore()}
{const st=document.createElement('style');st.textContent='#mixWin.mxc .mxp canvas.ssec{opacity:0}';document.head.appendChild(st)}
/* ===== end of task MXC ===== */""")
open(p,'w',encoding='utf-8').write(s);print('ok')
