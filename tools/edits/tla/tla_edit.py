#!/usr/bin/env python3
"""task TLA: Touch/Latch recording, segment shapes, trim handle. Idempotent. Usage: python3 tla_edit.py <repo> [version]"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
here=os.path.dirname(os.path.abspath(__file__))
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
def rd(n):return open(os.path.join(here,n),encoding='utf-8').read().rstrip('\n')+'\n'
def rep(a,b,n=1):
    global s
    if b in s:return
    c=s.count(a)
    if c!=n:raise SystemExit('anchor count %d!=%d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
# 1. shapes, early (envAt runs at start-up)
early=rd('tla_early.js');A='/* task TLA (10 Dec 2026): segment shapes.'
if A in s:
    i=s.index(A);j=s.index('  return r}\n',s.index('function tlBake',i))+len('  return r}\n')
    if 'function tlPlay' in s[j:j+6000]:j=s.index('return r}\n',s.index('function tlPlay',j))+len('return r}\n')
    if 'function tlCopyExtra' in s[j:j+3000]:j=s.index('TLSELM.set(key,r);return r}\n',j)+len('TLSELM.set(key,r);return r}\n')
    M='/* end task TLA early */'
    if M in s[i:i+80000]:j=s.index('\n',s.index(M,i))+1
    s=s[:i]+early+s[j:]
else:
    k=s.index('const crvC=f=>');s=s[:k]+early+s[k:]
rep("return a.v+(z.v-a.v)*crvF((b-a.b)/Math.max(1e-9,z.b-a.b),a.c)}","return a.v+(z.v-a.v)*tlF((b-a.b)/Math.max(1e-9,z.b-a.b),a)}")
rep("if(p&&p.c){const n=14;for(let k=1;k<n;k++){const t=k/n;g.lineTo(px(p.b+(q.b-p.b)*t),py(p.v+(q.v-p.v)*crvF(t,p.c)))}}",
    "if(p&&(p.c||p.s)){const n=p.s?tlN(px(q.b)-px(p.b)):14;for(let k=1;k<n;k++){const t=k/n;g.lineTo(px(p.b+(q.b-p.b)*t),py(p.v+(q.v-p.v)*tlF(t,p)))}}")
rep("const x=px((a.b+z.b)/2),y=py(a.v+(z.v-a.v)*crvF(.5,a.c));","const x=px((a.b+z.b)/2),y=py(a.v+(z.v-a.v)*tlF(.5,a));")
rep("(LA.top+3+(1-(a.v+(z.v-a.v)*crvF(.5,a.c)))*(LH-6))","(LA.top+3+(1-(a.v+(z.v-a.v)*tlF(.5,a)))*(LH-6))")
rep("if(pv&&pv.c){const n=Math.max(4,Math.min(16,Math.ceil((q.b-pb)*4)));","if(pv&&(pv.c||pv.s)){const n=pv.s?Math.max(16,Math.min(512,Math.ceil((q.b-pb)*48))):Math.max(4,Math.min(16,Math.ceil((q.b-pb)*4)));")
# 421Thalamus gets shaped segments as plain points
rep("const pts=P=>{const r=[];for(const q of P)r.push(","const pts=P=>{const r=[];for(const q of tlBake(P))r.push(")
rep("pts=[];for(const q of P)pts.push(+q.b||0,clamp(+q.v||0,0,1),+q.c||0);","pts=[];for(const q of tlBake(P))pts.push(+q.b||0,clamp(+q.v||0,0,1),+q.c||0);",2)
rep("p.map(q=>q.b+','+q.v+','+(q.c||0)).join(';')","p.map(q=>q.b+','+q.v+','+(q.c||0)+(q.s||'')).join(';')")
# the diamond on a shaped segment: up/down = more/fewer steps or waves
rep("ad.k==='lcv'){const a=ad.left,z=ad.right,vt=1-(y-ad.LA.top-3)/(LH-6),dv=z.v-a.v;if(a.s){","ad.k==='lcv'){const a=ad.left,z=ad.right,vt=1-(y-ad.LA.top-3-tlD(ad.LA.k))/(LH-6-tlD(ad.LA.k)),dv=z.v-a.v;if(a.s){")
rep("ad.k==='lcv'){const a=ad.left,z=ad.right,vt=1-(y-ad.LA.top-3)/(LH-6),dv=z.v-a.v;if(Math.abs(dv)>.02)",
    "ad.k==='lcv'){const a=ad.left,z=ad.right,vt=1-(y-ad.LA.top-3-tlD(ad.LA.k))/(LH-6-tlD(ad.LA.k)),dv=z.v-a.v;if(a.s){if(ad.tlY==null){ad.tlY=y;ad.tlC=+a.c||0}a.c=Math.round(clamp(ad.tlC+(ad.tlY-y)/50,-1,1)*100)/100}else if(Math.abs(dv)>.02)")
# a loop jump during recording starts a fresh sweep instead of clearing the whole loop
rep("if(!s||now-s.t>350){s={b,t:now};PASESS.set(id,s)}\n","if(!s||now-s.t>350){s={b,t:now};PASESS.set(id,s)}else if(play.on&&b<s.b-1e-3)s.b=b;\n")
rep("PAT=now;const E=pmScan(now);","PAT=now;const E=pmScan(now);try{tlTick(now)}catch(e){console.error('task TLA',e)}")
rep("vy=v=>top+3+(1-v)*(LH-6),d=LI.def;","vy=v=>top+3+tlD(k)+(1-v)*(LH-6-tlD(k)),d=LI.def;")
rep("yf=v=>top+3+(1-v)*(LH-6),lw=","yf=v=>top+3+tlD(k)+(1-v)*(LH-6-tlD(k)),lw=")
rep("const vy=v=>LA.top+3+(1-v)*(LH-6),vOf=yy=>clamp(1-(yy-LA.top-3)/(LH-6),0,1);c.env=","const vy=v=>LA.top+3+tlD(LA.k)+(1-v)*(LH-6-tlD(LA.k)),vOf=yy=>clamp(1-(yy-LA.top-3-tlD(LA.k))/(LH-6-tlD(LA.k)),0,1);c.env=")
rep("LA0.top+3+(1-(a.v+(p2.v-a.v)*crvF(.5,a.c)))*(LH-6)-y)<8})}arr.style.cursor=onH","LA0.top+3+tlD(LA0.k)+(1-(a.v+(p2.v-a.v)*tlF(.5,a)))*(LH-6-tlD(LA0.k))-y)<8})}arr.style.cursor=onH")
rep("ad.q.v=clamp(1-(y-ad.LA.top-3)/(LH-6),0,1);ad.pts.sort(","ad.q.v=clamp(1-(y-ad.LA.top-3-tlD(ad.LA.k))/(LH-6-tlD(ad.LA.k)),0,1);ad.pts.sort(")
rep("x0=X0+(c.start-V.x)*V.ppb,vy=v=>LA.top+3+(1-v)*(LH-6),pts=c.env[LA.k]","x0=X0+(c.start-V.x)*V.ppb,vy=v=>LA.top+3+tlD(LA.k)+(1-v)*(LH-6-tlD(LA.k)),pts=c.env[LA.k]",2)
if 'ea=ph,eb=ph+nb*p0' not in s:
    rep("const ph=typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos,ea=Math.min(Math.max(ph,W.ec.start),W.ec.start+W.ec.len),eb=Math.min(ph+nb*p0,W.ec.start+W.ec.len);o.push({k:'bars',n:nb+(nb===1?' bar':' bars')+' from playhead',a:ea,b:Math.max(ea,eb)});return o}","const ph=typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos,LC=cl.filter(q=>q.env&&q.env[W.ek]&&q.env[W.ek].length),lo=LC.length?Math.min(...LC.map(q=>q.start)):W.ec.start,hi=LC.length?Math.max(...LC.map(q=>q.start+q.len)):W.ec.start+W.ec.len,ea=Math.min(Math.max(ph,lo),hi),eb=Math.min(ph+nb*p0,hi);/* N bars after the playhead on this lane, clamped to the lane's envelopes (any clip of it, not just the one the editor was opened on) */o.push({k:'bars',n:nb+(nb===1?' bar':' bars')+' from playhead',a:ea,b:Math.max(ea,eb)});return o}")
# "N bars from playhead" really starts at the playhead (it used the selected clip's start), and on a clip envelope it stays inside that clip (empty when the playhead is outside it)
if 'ea=ph,eb=ph+nb*p0' not in s:
    rep("o.push({k:'bars',n:nb+(nb===1?' bar':' bars')+' from playhead',a:W.ec.start,b:W.ec.start+nb*p0});return o}","const ph=typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos,LC=cl.filter(q=>q.env&&q.env[W.ek]&&q.env[W.ek].length),lo=LC.length?Math.min(...LC.map(q=>q.start)):W.ec.start,hi=LC.length?Math.max(...LC.map(q=>q.start+q.len)):W.ec.start+W.ec.len,ea=Math.min(Math.max(ph,lo),hi),eb=Math.min(ph+nb*p0,hi);/* N bars after the playhead on this lane, clamped to the lane's envelopes (any clip of it, not just the one the editor was opened on) */o.push({k:'bars',n:nb+(nb===1?' bar':' bars')+' from playhead',a:ea,b:Math.max(ea,eb)});return o}")
rep("const ph=typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos,LC=cl.filter(q=>q.env&&q.env[W.ek]&&q.env[W.ek].length),lo=LC.length?Math.min(...LC.map(q=>q.start)):W.ec.start,hi=LC.length?Math.max(...LC.map(q=>q.start+q.len)):W.ec.start+W.ec.len,ea=Math.min(Math.max(ph,lo),hi),eb=Math.min(ph+nb*p0,hi);/* N bars after the playhead on this lane, clamped to the lane's envelopes (any clip of it, not just the one the editor was opened on) */","const ph=typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos,ea=ph,eb=ph+nb*p0;/* N bars literally from the playhead, across every clip on this lane (envelopes or not) */")
rep("const p=p0,sc=(t.clips||[]).find(q=>q.id===selC),a=sc?sc.start:(typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos);o.push(","const p=p0,a=typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos;o.push(")
rep("if(!W.ec&&W.rk==='bars'){const pk=pos+'|'+selC;","if(W.rk==='bars'){const pk=pos+'|'+selC;")
rep("  if(UI.asmBoxX===false){if(ASMBOX.b)ASMBOX.b.style.display='none';ASMBOX.k='';return}\n","")
rep("if(R-L<2||top+LH<AY||top>arr.clientHeight){B.style.display='none';return}const col=asmCol(W)","if(x1<X0-3||x0>arr.clientWidth||top+LH<AY||top>arr.clientHeight){B.style.display='none';return}const col=asmCol(W)")
rep("'px;top:'+Math.max(top,AY)+'px;width:'+(R-L)+'px;","'px;top:'+Math.max(top,AY)+'px;width:'+Math.max(3,R-L)+'px;")
# the Automation editor's range must stand out from the (yellow) envelope: cool blue outline, brighter inside, everything outside dimmed, legible label
rep(".asmbx{position:absolute;box-sizing:border-box;border:1px dashed;border-radius:3px;display:none}",".asmbx{position:absolute;box-sizing:border-box;border:2px solid #7cc4ff;border-radius:3px;display:none;outline:4000px solid rgba(6,8,14,.3)}")
rep(".asmbl{position:absolute;left:0;top:-15px;display:flex;gap:3px;font:9px/12px system-ui,sans-serif;white-space:nowrap;opacity:.8}",".asmbl{position:absolute;left:0;top:-17px;display:flex;gap:3px;font:600 10px/14px system-ui,sans-serif;white-space:nowrap}")
rep(".asmbl i,#asmBoxW .asmbl b{font-style:normal;font-weight:500;padding:0 5px;border-radius:6px;background:rgba(14,15,19,.72);color:#c9ccd4;border:1px solid var(--c)}#asmBoxW .asmbl b{color:var(--c)}",".asmbl i,#asmBoxW .asmbl b{font-style:normal;font-weight:600;padding:0 6px;border-radius:7px;background:rgba(14,28,48,.94);color:#e6f2ff;border:1px solid #7cc4ff}#asmBoxW .asmbl b{background:#7cc4ff;color:#0b1a2b}")
rep("border-color:color-mix(in srgb,'+col+' 45%,transparent);background:color-mix(in srgb,'+col+' 6%,transparent);--c:'+col;","border-color:#7cc4ff;background:rgba(124,196,255,.1);--c:#7cc4ff;';")
rep('if(LI.id)paDrawLane(g,w,top,vy,LI,col);else for(const c of t.clips){const x0=X0+(c.start-V.x)*V.ppb,x1=x0+c.len*V.ppb;if(x1<X0||x0>w)continue;const pts=(c.env&&c.env[k])||[],off=c.envOff&&c.envOff[k];','if(LI.id)paDrawLane(g,w,top,vy,LI,col);else for(const c of tlDraw(t,k)){const x0=X0+(c.start-V.x)*V.ppb,x1=x0+c.len*V.ppb;if(x1<X0||x0>w)continue;const pts=(c.env&&c.env[k])||[],off=c.envOff&&c.envOff[k];',1)
if "for(const k of tlKeys(c))if(!(c.envOff&&c.envOff[k]))E[k]=tlPlay(c,k);" not in s:
    rep("for(const k in c.env||{})if(!(c.envOff&&c.envOff[k]))E[k]=c.env[k];\n  if(E.vol&&E.vol.length)schedEnv","for(const k in c.env||{})if(!(c.envOff&&c.envOff[k]))E[k]=tlPlay(c,k);\n  if(E.vol&&E.vol.length)schedEnv")
rep("g.fillRect(x0,top+1,x1-x0,LH-2);g.save();g.beginPath();g.rect(Math.max(x0,X0),top,x1-Math.max(x0,X0),LH);g.clip();\n      g.beginPath();g.moveTo(x0,vy(envAt(pts,0,d)));envTrace(g,pts,b=>x0+b*V.ppb,vy);g.lineTo(x1,vy(envAt(pts,c.len,d)));",
"g.fillRect(x0,top+1,x1-x0,LH-2);const BX=pts.length?tlBox(c,k):{s:0,e:c.len},bx0=x0+BX.s*V.ppb,bx1=x0+BX.e*V.ppb;g.save();g.beginPath();g.rect(Math.max(Math.min(x0,bx0),X0),top,Math.max(x1,bx1)-Math.max(Math.min(x0,bx0),X0),LH);g.clip();\n      g.beginPath();g.moveTo(bx0,vy(envAt(pts,BX.s,d)));envTrace(g,pts,b=>x0+b*V.ppb,vy);g.lineTo(bx1,vy(envAt(pts,BX.e,d)));")
rep("g.lineTo(x1,top+LH);g.lineTo(x0,top+LH);g.closePath();g.fillStyle=col+'1c';g.fill()}","g.lineTo(bx1,top+LH);g.lineTo(bx0,top+LH);g.closePath();g.fillStyle=col+'1c';g.fill()}")
# 2. the block, inside the main script's block
blk=rd('tla_block.js');A='/* ===== task TLA (10 Dec 2026';Z='/* ===== end of task TLA ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    k=s.index("\n}\n\n{const u=document.querySelector('#bUndo')")+1;s=s[:k]+blk+s[k:]
if len(sys.argv)>2:
    import re;s=re.sub(r"VERSION='\d+\.\d+'","VERSION='%s'"%sys.argv[2],s,count=1)
open(p,'w',encoding='utf-8').write(s);print('ok')
