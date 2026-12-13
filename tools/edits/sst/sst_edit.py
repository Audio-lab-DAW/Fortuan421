#!/usr/bin/env python3
"""task SST (Ilja, 13 Dec 2026): the Sections button sits at the right end of the header cap, next to where the song starts (left of the
playhead), faded like the Controls button and lighting up as the pointer comes near; new "markers on a bar" icon + tooltip.
The strip itself is hidden by default (UI.lgfSec unset). Idempotent: run on a fresh index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(old,new,count=1):
    global s
    n=s.count(old);assert n==count,(n,old[:100]);s=s.replace(old,new)
if '/*SST*/' not in s:
    # tooltip text
    rep("b.title=on?'Hide the section strip':'Show the section strip: drag in it to mark intro, drop, chorus…'}",
        "b.title=on?'Hide the section markers strip':'Mark sections: show the strip where you drag out intro, verse, drop, chorus…'}")
    rep("b.setAttribute('aria-label','Sections');","b.setAttribute('aria-label','Mark sections');")
    # new icon: a flag on a segmented bar
    rep('<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="4" width="6" height="8" rx="1.5" fill="none" stroke="currentColor" stroke-width="1.3"/><rect x="8.5" y="4" width="6" height="8" rx="1.5" fill="none" stroke="currentColor" stroke-width="1.3"/></svg>',
        '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M2.6 2v7.2" stroke="currentColor" stroke-width="1.2" stroke-linecap="round" fill="none"/><path d="M2.6 2.2h4.4l-1.2 1.7 1.2 1.7H2.6z" fill="currentColor"/><rect x="1.2" y="10" width="4.6" height="3.4" rx=".9" fill="currentColor" opacity=".95"/><rect x="6.6" y="10" width="3.8" height="3.4" rx=".9" fill="currentColor" opacity=".6"/><rect x="11.2" y="10" width="3.6" height="3.4" rx=".9" fill="currentColor" opacity=".35"/></svg>')
    # style: pinned to the right end of the cap, faded, proximity reveal through --lfp
    i=s.index("{const st=document.createElement('style');st.textContent='#bSecs{position:relative;")
    j=s.index("document.head.appendChild(st)}",i)+len("document.head.appendChild(st)}")
    new="{const st=document.createElement('style');st.textContent='/*SST*/#hdrcol .cap #bSecs{position:absolute;right:4px;top:2px;margin:0;height:14px;width:20px;min-height:14px;padding:0;display:flex;align-items:center;justify-content:center;border-radius:3px;border:1px solid rgba(255,255,255,.08);background:rgba(255,255,255,.04);color:#a9aebb;pointer-events:auto;cursor:pointer;z-index:6;opacity:calc(.2 + .8*var(--lfp,0));transition:opacity .15s}#hdrcol .cap #bSecs svg{width:12px;height:12px}#hdrcol .cap #bSecs:hover,#hdrcol .cap #bSecs:focus-visible{opacity:1;color:#e4e8f1;background:rgba(255,255,255,.1)}#hdrcol .cap #bSecs.on{opacity:max(.55,calc(.2 + .8*var(--lfp,0)));color:#e8f1ff;border-color:rgba(255,255,255,.22)}#hdrcol .cap #bColl{right:28px!important}#hdrcol .cap #bHcz{right:54px}body.tr-right #hdrcol .cap #bSecs{right:auto;left:4px}body.tr-right #hdrcol .cap #bColl{right:auto!important;left:28px!important}body.tr-right #hdrcol .cap #bHcz{right:auto;left:54px}';document.head.appendChild(st)}"
    s=s[:i]+new+s[j:]
    # proximity reveal: the Controls fade also drives the Sections button
    rep("const upd=()=>{raf=0;const b=document.getElementById('bHcz');if(!b||!ev)return;const r=b.getBoundingClientRect(),dx=Math.max(r.left-ev.clientX,0,ev.clientX-r.right),dy=Math.max(r.top-ev.clientY,0,ev.clientY-r.bottom),d=Math.hypot(dx,dy),R=90;b.style.setProperty('--lfp',Math.max(0,1-d/R).toFixed(2))};",
        "const upd=()=>{raf=0;if(!ev)return;for(const id of['bHcz','bSecs']){const b=document.getElementById(id);if(!b)continue;const r=b.getBoundingClientRect(),dx=Math.max(r.left-ev.clientX,0,ev.clientX-r.right),dy=Math.max(r.top-ev.clientY,0,ev.clientY-r.bottom),d=Math.hypot(dx,dy),R=90;const v=Math.max(0,1-d/R).toFixed(2);if(b.style.getPropertyValue('--lfp')!==v)b.style.setProperty('--lfp',v)}/* task SST: Sections button too */};")
    rep("document.addEventListener('pointerleave',()=>{ev=null;const b=document.getElementById('bHcz');if(b)b.style.setProperty('--lfp',0)});})();",
        "document.addEventListener('pointerleave',()=>{ev=null;for(const id of['bHcz','bSecs']){const b=document.getElementById(id);if(b)b.style.setProperty('--lfp',0)}});})();")
    import re;m=re.search(r"const VERSION='1\.(\d+)',",s);assert m;s=s.replace(m.group(0),"const VERSION='1.%d',"%(int(m.group(1))+1),1)  # bump
open(p,'w',encoding='utf-8').write(s)
