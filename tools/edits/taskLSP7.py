#!/usr/bin/env python3
"""Task LSP 7 (Ilja, 7 Dec 2026, 00:03): lit controls are shaded as bevelled bodies, not outlined. Each control in the height map is a rounded
box with a bevel; the bevel's normal (the gradient of the rounded box's distance field) against the lamp's direction gives a thin highlight on
the side that faces the lamp, inside the control and following its own round shape (as the top highlight of a glass button does), a soft wider
sheen behind it, and a little shade on the far side. No ring, no dark frame. Sunk-in parts get the reverse (shade under the near wall, light on
the far wall). Patches this task's own engine block. Run from the repository root: python3 tools/edits/taskLSP7.py   (re-run after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 7' in s: sys.exit('already applied')
def cut(a, b, new, incl=True):
    global s
    assert s.count(a) == 1 and s.count(b) == 1, (s.count(a), s.count(b), a[:60], b[:60])
    i = s.index(a); j = s.index(b) + (len(b) if incl else 0); assert i < j
    s = s[:i] + new + s[j:]
# the css of a lit control
cut("  '.lspL>.lspR{background:var(--f,none);border:1.25px solid transparent}", "  '.lspL>.lspG>b{position:absolute;inset:0;",
"""  /* task LSP 7: a lit control is a bevelled body. Its highlight and shade are inset shadows (so they follow its round shape, inside it), one layer per lamp, faded with the distance from that lamp by a mask */
  '.lspL>.lspR::before,.lspL>.lspR::after{content:"";position:absolute;inset:0;border-radius:inherit;box-shadow:var(--hi);-webkit-mask:var(--r);mask:var(--r)}'+
  '.lspL>.lspR::after{box-shadow:var(--hi2,none);-webkit-mask:var(--r2,none);mask:var(--r2,none)}'+
""", incl=False)
# the shading of one control
cut("    const glass=lspMat(el,fx)[0]==='glass',up=H>0,side=", "+';box-shadow:'+sh+'\"></i>')}",
"""    /* task LSP 7: bevel shading. v = the direction to the lamp; an inset shadow moved away from the lamp lies on the edge that faces it */
    const glass=lspMat(el,fx)[0]==='glass',up=H>0,A=Math.abs(H),bw=Math.min(2.2,.5+A*.3),
     fall=q=>{const L=q.L,rx=L.w/2+RIM,ry=L.h/2+RIM,c0=Math.min(.6,Math.max(L.w,L.h)/2/Math.max(rx,ry));let m='radial-gradient(ellipse '+rx.toFixed(1)+'px '+ry.toFixed(1)+'px at '+(L.x+L.w/2-R.x).toFixed(1)+'px '+(L.y+L.h/2-R.y).toFixed(1)+'px,#000 '+(c0*100).toFixed(1)+'%';
      for(const u of [.15,.3,.45,.6,.8])m+=',rgba(0,0,0,'+Math.exp(-2.5*u).toFixed(3)+') '+((c0+(1-c0)*u)*100).toFixed(1)+'%';return m+',transparent 100%)'},
     shade=q=>{const o=Math.min(1,q.I/Math.exp(-q.d/LAM)),x=q.vx,y=q.vy;
      return up?'inset '+px(-x*.9)+' '+px(-y*.9)+' .5px '+mix(78*o,60)+',inset '+px(-x*bw*1.5)+' '+px(-y*bw*1.5)+' '+px(bw*2)+' '+mix(20*o,25)+',inset '+px(x*1.1)+' '+px(y*1.1)+' 1.6px rgba(0,0,0,'+(.26*o).toFixed(3)+')'
       :'inset '+px(-x*A*.9)+' '+px(-y*A*.9)+' '+px(A+.5)+' rgba(0,0,0,'+(.5*o).toFixed(3)+'),inset '+px(x*.9)+' '+px(y*.9)+' .6px '+mix(46*o,50)};
    let sh='';if(up)for(const q of near){/* the shadow it throws: its length from the height (the lamp counts as HL px high), its softness from the lamp's width */
       const len=Math.min(3*A+2,A*Math.max(q.d,4)/(HL-A)),pen=Math.min(8,.8+q.L.span*len/Math.max(q.d+q.L.span*.5,6)*.5)*(glass?.6:1),al=(glass?.2:.34)*q.I;
       sh+=(sh?',':'')+px(-q.vx*len*.5)+' '+px(-q.vy*len*.5)+' '+px(pen*.7+1)+' rgba(0,0,0,'+al.toFixed(3)+'),'+px(-q.vx*len)+' '+px(-q.vy*len)+' '+px(pen+1.5)+' rgba(0,0,0,'+(al*.5).toFixed(3)+')'}
    const n0=near[0],n1=near[1];
    out.push('<i class="lspR" style="'+n0.L.col+pos(R)+';--hi:'+shade(n0)+';--r:'+fall(n0)+(n1?';--hi2:'+shade(n1)+';--r2:'+fall(n1):'')+(sh?';box-shadow:'+sh:'')+'"></i>')}""")
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:70])
    s = s.replace(a, b, 1)
# no dark squares: a hole keeps its round corners also where the grain's own edge cuts it, and the lamp's group is left out whole only where it
# is a framed body (then with the frame's own shape); loose rows of buttons are cut out one by one
rep("""    if(!(x1>x0&&y1>y0))return'';if(x0!==X0||y0!==Y0||x1!==X1||y1!==Y1)return'M'+f(x0)+' '+f(y0)+'H'+f(x1)+'V'+f(y1)+'H'+f(x0)+'Z';
    const r=(b.rn||(b.rn=rnum(b))).map(v=>v?v+o:0),""",
"""    if(!(x1>x0&&y1>y0))return'';const L0=x0===X0,T0=y0===Y0,R0=x1===X1,B0=y1===Y1,keep=[L0&&T0,R0&&T0,R0&&B0,L0&&B0],lim=Math.min(x1-x0,y1-y0)/2,
     r=(b.rn||(b.rn=rnum(b))).map((v,i)=>v&&keep[i]?Math.min(lim,v+o):0),""")
rep("""    for(const l of Ls)if(l.grp&&!done.has(l.grp)){done.add(l.grp);const b=Object.assign(loc(l.grp.getBoundingClientRect()),{el:l.grp});gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}
    for(const b of C.concat(Ls).sort((p,q)=>q.w*q.h-p.w*p.h)){if(done.has(b.el))continue;""",
"""    for(const l of Ls){const e=lspBody(l.grp);if(e&&!done.has(e)){done.add(e);const b=Object.assign(loc(e.getBoundingClientRect()),{el:e});gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}}
    for(const b of C.concat(Ls).sort((p,q)=>q.w*q.h-p.w*p.h)){if(done.has(b.el))continue;""")
rep("""   const lspCuts=(g,a0,b0,a1,b1)=>{""", """   const framed=e=>{const c=getComputedStyle(e),t=v=>!v||v==='transparent'||/,\\s*0\\)$/.test(v);return c.backgroundImage!=='none'||!t(c.backgroundColor)||(parseFloat(c.borderTopWidth)>0&&!t(c.borderTopColor))},
    lspBody=grp=>{if(!grp)return null;if(bodies.has(grp))return bodies.get(grp);let e=framed(grp)?grp:null;const r=grp.getBoundingClientRect();
     for(let p=grp.parentElement,i=0;p&&p!==fx&&i<2;p=p.parentElement,i++){const q=p.getBoundingClientRect();if(r.left-q.left>14*k||r.top-q.top>14*k||q.right-r.right>14*k||q.bottom-r.bottom>14*k)break;if(framed(p))e=p}
     bodies.set(grp,e);return e},bodies=new Map(),
    lspCuts=(g,a0,b0,a1,b1)=>{""")
cut("const cut=new Set(),gb=[];\n    /* task LSP 4: the group a lamp sits in", "    const rx=g.w/2,ry=g.h/2,c0=Math.max(L.w,L.h)/2/Math.max(rx,ry);", "cp+=lspCuts(g,a0,b0,a1,b1);\n", incl=False)
# one body with the lamp: only in a framed group, or where the button touches the lamp; a loose row of buttons is lit like any neighbour
rep("if(L.grp&&el.parentElement===L.grp)continue;/* one body with the lamp */",
    "if(L.grp&&el.parentElement===L.grp&&(lspBody(L.grp)||(Math.max(L.x-(R0.x+R0.w),R0.x-(L.x+L.w))<1.5&&Math.max(L.y-(R0.y+R0.h),R0.y-(L.y+L.h))<1.5)))continue;/* one body with the lamp */")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
