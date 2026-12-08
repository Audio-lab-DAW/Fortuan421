#!/usr/bin/env python3
"""Task PR3 (Ilja, 7 Dec 2026): speed round 2. Inserts pr3_block.js (beside this file) before the live fix marker (inside the main block,
so it can wrap the block's own functions). Run again after editing the block: the old one is replaced."""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read(); blk = open(os.path.join(HERE, 'pr3_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = re.sub(r"/\* ===== task PR3 \(Ilja.*?/\* ===== end task PR3 ===== \*/\n", lambda m: '', s, flags=re.S)
END = '/* ===== live fix 6 Dec (inside the main block, so the wrappers reach the block\'s own functions) ===== */'
assert s.count(END) == 1; s = s.replace(END, blk + END)
def rep(old, new):
    global s
    if new in s: return
    assert s.count(old) == 1, (old[:70], s.count(old)); s = s.replace(old, new)
rep("new MutationObserver(soon).observe(fxin,{childList:true,subtree:true,attributes:true,attributeFilter:['class','style']})}catch(e){}",
    "{let mt=0;new MutationObserver(()=>{if(mt)return;mt=setTimeout(()=>{mt=0;soon()},UI.pr3Eq===false?0:120)}).observe(fxin,{childList:true,subtree:true,attributes:true,attributeFilter:['class','style']})}}catch(e){}/* task PR3: at most every 120 ms */")
rep("setInterval(()=>{if(window.pxSoon)window.pxSoon('ovr',ovReach);else ovReach()},1000);", "setInterval(()=>{if(window.pxSoon)window.pxSoon('ovr',ovReach);else ovReach()},4000);/* task PR3: was 1000 */")
rep("{const st=document.createElement('style');st.textContent='body.ltcd #mixWin svg.cabs .cdir{animation:none!important}';document.head.appendChild(st)}",
    "{const st=document.createElement('style');st.textContent='body.ltcd #mixWin svg.cabs .cdir{animation:none!important}';document.head.appendChild(st)}/* task PR3: the dots step at most every 66 ms (they move about 5 px a second, so a step is under half a pixel) */")
rep("setInterval(()=>{try{ltCdTick()}catch(e){}},33);","setInterval(()=>{try{ltCdTick()}catch(e){}},UI.pr3Cd===false?33:66);")
rep("const tr=document.getElementById('tr');if(tr)tr.style.setProperty('--lfx',v)}};requestAnimationFrame(lfTk)}",
    "/* task PR3: the offset is written on the clock boxes that show the ticks, not on the whole bar (an inherited variable on a container restyles everything inside it each frame) */if(window.PR3_LFX===false){const tr=document.getElementById('tr');if(tr)tr.style.setProperty('--lfx',v)}else{let E=lfTk.e;if(!E||!E.length||!E[0].isConnected||t-lfTk.q>2000){E=lfTk.e=document.querySelectorAll('#tr .lcd.mdtk');lfTk.q=t}for(let i=0;i<E.length;i++)E[i].style.setProperty('--lfx',v)}}};requestAnimationFrame(lfTk)}")
rep("ABXL2.set(id,{k});\n  el.classList.add('abxl');", "ABXL2.set(id,{k});\n  if(!el.classList.contains('abxl'))el.classList.add('abxl');/* task PR3: writing a class that is there still counts as a change for watchers (it woke the light engine at every sidechain level step) */")
rep("const g30=now-LG30>=33;if(g30)LG30=now;", "const g30=pr3G30(now-LG30>=33);/* task PR3: with the Mixer open, the Mixer's own draw frames */if(g30)LG30=now;")
rep("if(now-LM30>=7.5){/* level meters:", "if(now-LM30>=7.5&&pr3Dom()){/* level meters:")
rep("if(API4T){API4T=0;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:''}", "if(API4T){API4T=0;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:(arr._pr3h?'translate3d(0px,0,0)':'')/* task PR3 */}")
rep("if(pxFlMove(f,x,w)){/* task PX 3a: moved by the compositor */}else if(Math.abs(x-TMFX)>.25){TMFX=x;f.style.left=x.toFixed(1)+'px';tmClip(f,x)}}", "if(pxFlMove(f,x,w)){/* task PX 3a: moved by the compositor */}else if(Math.abs(x-TMFX)>.25){/* task PR3: a flag hidden behind the tabs is not moved every frame (its place is written when it shows again) */tmClip(f,x);if(UI.pr3Dom===false||f.style.visibility!=='hidden'){TMFX=x;f.style.left=x.toFixed(1)+'px'}}}")
# 8 Dec: the dots comment was appended on every run (the old text is part of the new one): keep one
_c="/* task PR3: the dots step at most every 66 ms (they move about 5 px a second, so a step is under half a pixel) */"
while _c+_c in s: s=s.replace(_c+_c,_c)
# 8 Dec (0.914 trace): with the Mixer open, canvas-only drawing (device pictures, pads, big grid) runs on the frames between the Mixer's drawing frames
rep("vz=now-LVZ>=(calm?500:UI.lite?33:busy?15:31);if(vz)LVZ=now;", "vz=now-LVZ>=(calm?500:UI.lite?33:busy?15:31)&&pr3Cv();/* task PR3: with the Mixer open, on the frames between the Mixer's drawing frames */if(vz)LVZ=now;")
open(P, 'w', encoding='utf-8').write(s); print('PR3 applied to', P)
