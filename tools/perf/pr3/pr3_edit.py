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
if "LM30>=7.5&&pr3Mt()" not in s: rep("if(now-LM30>=7.5){/* level meters:", "if(now-LM30>=7.5&&pr3Dom()){/* level meters:")
rep("if(API4T){API4T=0;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:''}", "if(API4T){API4T=0;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:(arr._pr3h?'translate3d(0px,0,0)':'')/* task PR3 */}")
rep("if(pxFlMove(f,x,w)){/* task PX 3a: moved by the compositor */}else if(Math.abs(x-TMFX)>.25){TMFX=x;f.style.left=x.toFixed(1)+'px';tmClip(f,x)}}", "if(pxFlMove(f,x,w)){/* task PX 3a: moved by the compositor */}else if(Math.abs(x-TMFX)>.25){/* task PR3: a flag hidden behind the tabs is not moved every frame (its place is written when it shows again) */tmClip(f,x);if(UI.pr3Dom===false||f.style.visibility!=='hidden'){TMFX=x;f.style.left=x.toFixed(1)+'px'}}}")
# 8 Dec: the dots comment was appended on every run (the old text is part of the new one): keep one
_c="/* task PR3: the dots step at most every 66 ms (they move about 5 px a second, so a step is under half a pixel) */"
while _c+_c in s: s=s.replace(_c+_c,_c)
# 8 Dec (0.914 trace): with the Mixer open, canvas-only drawing (device pictures, pads, big grid) runs on the frames between the Mixer's drawing frames
rep("vz=now-LVZ>=(calm?500:UI.lite?33:busy?15:31);if(vz)LVZ=now;", "vz=now-LVZ>=(calm?500:UI.lite?33:busy?15:31)&&pr3Cv();/* task PR3: with the Mixer open, on the frames between the Mixer's drawing frames */if(vz)LVZ=now;")
# 8 Dec: the report names the automatic frame cap
rep("try{T('frame limit',+UI.fpsCap?UI.fpsCap+' fps':'none')}catch(e){}", "try{T('frame limit',UI.fpsCap===-1?'automatic (now '+(window.PR3_HOOKS&&PR3_HOOKS.dyn?PR3_HOOKS.dyn.fps+' fps, '+PR3_HOOKS.dyn.steps+' steps':'?')+')':+UI.fpsCap?UI.fpsCap+' fps':'none')}catch(e){}")
rep("function ltpFrame(t){if(t===LTP.ft)return;", "function ltpFrame(t){if(t===LTP.ft)return;/* task PR3: under the automatic frame cap a screen refresh the app skips is not a frame */try{if(window.PR3_HOOKS&&PR3_HOOKS.gate&&!PR3_HOOKS.gate(t))return}catch(e){}")
# 8 Dec: meters on every frame; their text read-outs stay on the Mixer's drawing frames
rep("if(now-LM30>=7.5&&pr3Dom()){", "if(now-LM30>=7.5&&pr3Mt()){")
s = s.replace("meters.a!==s1&&pr3Dom()","meters.a!==s1&&pr3Slow()").replace("meters.b!==s2&&pr3Dom()","meters.b!==s2&&pr3Slow()")
rep("if(meters.a!==s1){meters.a=s1;lkOut($('#pkNow'),s1)}", "if(meters.a!==s1&&pr3Slow()){meters.a=s1;lkOut($('#pkNow'),s1)}")
rep("if(meters.b!==s2){meters.b=s2;$('#pkMax').textContent=s2}", "if(meters.b!==s2&&pr3Slow()){meters.b=s2;$('#pkMax').textContent=s2}")
# 8 Dec: track header meters through pr3Hb / pr3HPk
rep("if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;bars[ci].style.height=hs}", "if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;pr3Hb(bars[ci],hs)}")
rep("if(bb&&bb._h!==hs){bb._h=hs;bb.style.height=hs}", "if(bb&&bb._h!==hs){bb._h=hs;pr3Hb(bb,hs)}")
rep("if(u._b!==ps){u._b=ps;u.style.display=ps?'':'none';if(ps)u.style.bottom=ps;u.classList.toggle('ov',b._pv>=-.1)}", "if(u._b!==ps){u._b=ps;pr3HPk(u,ps,b)}")
# 8 Dec: Mixer level bars and peak marks through pr3Bar / pr3Pk (no layer list rebuild)
def repall(old, new, n):
    global s
    if old not in s and new in s: return
    assert s.count(old) == n, (old[:70], s.count(old)); s = s.replace(old, new)
rep("if(u._c!==c){u._c=c;u.style.clipPath=`inset(${c}% 0 0 0)`}", "if(u._c!==c){u._c=c;pr3Bar(u,c)}")
rep("if(fm[k]._c!==c){fm[k]._c=c;fm[k].style.clipPath=`inset(${c}% 0 0 0)`}", "if(fm[k]._c!==c){fm[k]._c=c;pr3Bar(fm[k],c)}")
rep("if(s2._b!==b2){s2._b=b2;s2.style.display=b2?'block':'none';if(b2)s2.style.bottom=b2}}}}H0.i=", "if(s2._b!==b2){s2._b=b2;pr3Pk(s2,b2,fm[k])}}}}H0.i=")
rep("if(s2._b!==b2){s2._b=b2;s2.style.display=b2?'block':'none';if(b2)s2.style.bottom=b2}", "if(s2._b!==b2){s2._b=b2;pr3Pk(s2,b2,u)}")
repall("u=>{const x=/inset\\(([\\d.]+)%/.exec(u.style.clipPath||'');", "u=>{if(u._c!=null)return 1-u._c/100;/* task PR3: the level as drawMixer wrote it */const x=/inset\\(([\\d.]+)%/.exec(u.style.clipPath||'');", 2)
# 8 Dec: the Mixer's peak number is written only when it changed; the master's correlation read-out on slow frames
rep("const e1=document.getElementById('mxPk');if(e1)e1.textContent=H0.max>-90?H0.max.toFixed(1):'–';", "const e1=document.getElementById('mxPk');if(e1){const tx=H0.max>-90?H0.max.toFixed(1):'–';if(e1._t!==tx){e1._t=tx;e1.textContent=tx}}")
rep("  if(o.mCorr){const me=UI.pm3d===false?w.querySelector('.mxme .mxco')", "  if(o.mCorr&&pr3Slow()){const me=UI.pm3d===false?w.querySelector('.mxme .mxco')")
# 8 Dec (Ilja 14:56): the faders' smallest height is doubled (64 -> 128 px; the tight-window fallbacks 60/64 -> 128 too)
rep("const CMIN=40,FMIN=64,FMAX=156;", "const CMIN=40,FMIN=128,FMAX=156;/* task PR3: was 64 (Ilja: faders not tall enough) */")
rep("Math.round(clamp(o.fh,64,Math.max(64,fw.offsetHeight+cv.offsetHeight-40)))", "Math.round(clamp(o.fh,128,Math.max(128,fw.offsetHeight+cv.offsetHeight-40)))")
rep("if(need>0)ms.style.setProperty('--fh',Math.max(60,fw.offsetHeight-need)+'px')", "if(need>0)ms.style.setProperty('--fh',Math.max(128,fw.offsetHeight-need)+'px')")
rep("if(need>0)ms.style.setProperty('--fh',Math.max(64,fh-need)+'px')", "if(need>0)ms.style.setProperty('--fh',Math.max(128,fh-need)+'px')")
rep("if(fh>60){ms.style.setProperty('--fh',Math.max(60,Math.floor(fh-need))+'px')", "if(fh>128){ms.style.setProperty('--fh',Math.max(128,Math.floor(fh-need))+'px')")
rep("#mixWin.mxnov .mx .mxf .fwrap{height:auto!important;flex:1 1 60px;min-height:60px}", "#mixWin.mxnov .mx .mxf .fwrap{height:auto!important;flex:1 1 128px;min-height:128px}")
rep("rg('fh','Fader height',76,320,4,", "rg('fh','Fader height',128,320,4,")
rep("const v=k==='fh'?(o.fh||76):o[k];", "const v=k==='fh'?(o.fh||128):o[k];")
rep("mxsSet(k,k==='fh'&&v<=76?0:v)", "mxsSet(k,k==='fh'&&v<=128?0:v)")
rep("(mxsO().fx?slots*22+4:0)+40+64,needW=", "(mxsO().fx?slots*22+4:0)+40+128,needW=")
open(P, 'w', encoding='utf-8').write(s); print('PR3 applied to', P)
