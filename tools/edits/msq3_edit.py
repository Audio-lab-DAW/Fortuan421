# task MSQ 3 (Ilja, 11 Dec 2026, 16:52): Mixer batch.
# 1. Dragging only the top/bottom edge of a compact Mixer taller now brings the full Mixer back (it also needed the full width before).
# 2. The Stereo field picture always fills its whole picture (the Small/Medium sizes are gone).
# 3. Scrolling waves keep their speed: after a late frame the history moves on by the time that passed (gap rows filled in between the
#    last and the new reading), and the in-between frames keep sliding up to two rows, instead of pausing.
# 4. The picture picker shows still pictures (no live drawing while it is open).
# 5. One pan: the pan-style choices (picker "Pan" row, right-click "Pan control" list, Mixer settings "Pan control") are gone; the
#    stereoscope pan screen (SSE) is the only pan in the headers, compact and full Mixer. Drag, double-click and "Centre this channel" stay.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 3' in s: sys.exit('already applied')
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:80],s.count(a))
    s=s.replace(a,b)
# 2
rep("const S0=Math.min(W,H)*({s:.5,m:.75}[mxOpt('stereo','size')]||1),sx=(W-S0)/2","const S0=Math.min(W,H)/* task MSQ 3: always the whole square */,sx=(W-S0)/2")
rep("if(v==='stereo'){const sz=mxOpt('stereo','size')||'l';it.push('-',{head:'Size'},...[['s','Small'],['m','Medium'],['l','Large (fills the strip)']].map(([k,l])=>({label:l,check:sz===k,act:()=>mxSet('stereo','size',k)})))}","")
# 3
rep("pcuO=Math.min(1,dt/(H0.pd||33))*H/Math.min(200,Math.floor(H/1.5))","pcuO=Math.min(2,dt/(H0.pd||33))*H/Math.min(200,Math.floor(H/1.5))")
rep("else{const n3=performance.now();if(H0.pt){const d3=n3-H0.pt;if(d3<80)H0.pd=(H0.pd||d3)*.8+d3*.2}H0.pt=n3;H0.i=(H0.i+1)%200;H0.l[H0.i]=pl;H0.r[H0.i]=pr}",
    "else{const n3=performance.now();let k=1;if(H0.pt){const d3=n3-H0.pt,pd=H0.pd||d3;k=UI.msqWv===false?1:Math.min(40,Math.max(1,Math.round(d3/pd)));if(k===1&&d3<80)H0.pd=pd*.8+d3*.2}H0.pt=n3;"
    "/* task MSQ 3: a late frame moves the history on by the time that passed, the rows between filled from the last to the new reading */"
    "const i0=H0.i,l0=H0.l[i0],r0=H0.r[i0];for(let q=1;q<k;q++){const j=(i0+q)%200,f=q/k;H0.l[j]=l0+(pl-l0)*f;H0.r[j]=r0+(pr-r0)*f;if(H0.h)H0.h[j]=0;if(H0.bc){H0.bc[j*3]=H0.bc[i0*3];H0.bc[j*3+1]=H0.bc[i0*3+1];H0.bc[j*3+2]=H0.bc[i0*3+2]}}H0.i=(i0+k)%200;H0.l[H0.i]=pl;H0.r[H0.i]=pr}")
# 4 + 5 (picker)
rep('<canvas class="w9pc" data-id="master" data-hk="w9:${k}" data-v="${k}" aria-hidden="true"></canvas>','<i class="w9pc w9ps" aria-hidden="true">${v.pv||v.ic||""}</i>')
i=s.index('<div class="w9s">Pan</div><div class="w9p">');j=s.index('</div>',s.index('</button>`).join(\'\')',i))+6
s=s[:i]+s[j:]
# 5 (right-click menu on the pan screen)
a=s.index("openMenu(e.clientX,e.clientY,[{head:'Pan control'},...W9PAN.map(");b=s.index("})),'-',",a)+len("})),'-',")
s=s[:a]+"openMenu(e.clientX,e.clientY,["+s[b:]
# block code
A="/* ===== end of task MSQ ===== */"
rep(A,r"""/* task MSQ 3: one pan (the stereoscope screen): the Mixer settings' pan-style row is hidden */
{const _ms=mxsSync;mxsSync=function(){const r=_ms.apply(this,arguments);try{for(const el of document.querySelectorAll('[data-mxpan]')){const l=el.closest('label');if(l&&!l.hidden)l.hidden=true}}catch(e){}return r}}
{const st=document.createElement('style');st.id='msq3Css';st.textContent='#w9m .w9t .w9ps{position:absolute;left:0;top:0;width:100%;height:100%;display:block;border-radius:8px;background:#07080b;overflow:hidden}#w9m .w9t .w9ps svg{width:100%!important;height:100%!important;display:block}';document.head.appendChild(st)}
"""+A)
B="{const _o=ovH27Fit;ovH27Fit=function(w,rw,rh,k){_o.apply(this,arguments);OVH27.hold=false;return lfMxClampRz(w,rw,rh,k)}}"
rep(B,B+r"""
/* task MSQ 3 (outermost): a compact Mixer dragged taller by its top or bottom edge alone goes full again and takes the full width; the rest of
   that drag keeps the full width, so only going low again (below the snap height) brings compact back */
{const _o=ovH27Fit;ovH27Fit=function(w,rw,rh,k){const T=OVH27.T;if(UI.msqUp!==false&&T&&OVH27.on&&/[ns]/.test(k)&&!/[ew]/.test(k)){if(OVH27.cur==='cmp'&&rh>=T.fh-10&&rw<T.fw-10)T.msqV=1;if(T.msqV&&rw<T.fw)return _o.call(this,w,T.fw,rh,k)}return _o.apply(this,arguments)}}""")
open(p,'w',encoding='utf-8').write(s);print('ok')
