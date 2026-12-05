#!/usr/bin/env python3
"""Task PM1: paTick by subscription. Re-runnable edit of index.html with asserted anchors.
paTick read every parameter of the song every 33 ms AND rebuilt the whole list (paEnum: 200+ entries, 3 closures each)
every time. Now the list is reused and rebuilt only when the song's structure changes (pmSig: tracks, instruments,
devices, macros, the device panel's controls) and at least once a second; the value loop (record, macro learn/follow,
playback) is paScan's own, unchanged. python3 tools/perf/pm/pm1.py [index.html]"""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
OLD = "function paTick(now){if(now-PAT<33)return;PAT=now;const E=paScan(now);"
NEW = "function paTick(now){if(now-PAT<33)return;PAT=now;const E=pmScan(now);"
BLOCK = r"""
/* task PM1: paTick's list of parameters is reused between ticks (paEnum built 200+ entries with three closures each, 30
   times a second). pmSig compares the song's structure with the last tick's, without allocating: tracks, names,
   instruments, devices and their parameter counts, macros, the selected track and the device panel's controls (CT). A
   change, a first call or one second gone rebuilds the list exactly as paScan does; the value loop is paScan's own. */
const PM1={E:null,sig:[],t:-1e9,n:0};
function pmSig(){const s=PM1.sig;let i=0,ch=false;const p=v=>{if(s[i]!==v){s[i]=v;ch=true}i++};
  p(S);p(S.tracks);p(S.tracks.length);
  for(const t of S.tracks){p(t);p(t.id);p(t.name);const I=t.inst;p(I);if(I){p(I.preset);if(I.preset==='venom'){let n=0;for(const k in I)if(typeof I[k]==='number')n++;p(n)}}
    const F=t.fx;p(F);if(F){p(F.length);for(const m of F){p(m);p(m&&m.type);p(m&&m.id);const P=m&&m.p;p(P);let n=0;if(P)for(const k in P)if(typeof P[k]==='number')n++;p(n)}}
    const M=t.macro;p(M);if(M&&M.items){p(M.items.length);for(const it of M.items){p(it);p(it.kind);p(it.name)}}}
  let ct=null;try{ct=curT()}catch(e){}p(ct);p(ct&&ct.inst);p(CT.size);CT.forEach(p);
  if(s.length!==i){s.length=i;ch=true}return ch}
function pmScan(now){const P=PM1,d=pmSig();
  if(!P.E||d||now-P.t>1000||now<P.t){P.E=paEnum();P.t=now;P.n++;PAREG.clear();for(const e of P.E)PAREG.set(e.id,e)}
  const E=P.E;
  for(const e of E){let raw;try{raw=e.get()}catch(err){continue}if(typeof raw!=='number'||!isFinite(raw))continue;
    const n=e.spec.n(raw),last=PALAST.get(e.id);PALAST.set(e.id,n);
    if(last===undefined||Math.abs(n-last)<1e-4)continue;
    if(MAC.learn)macLearn(e,last,n);if(!e.id.startsWith('x:'))macFollow(e,n);
    if(paArmed(e.owner))paRec(e.id,n,now)}
  return E}
"""
# the value loop must stay paScan's: assert it is still the one copied above
LOOP = """  for(const e of E){PAREG.set(e.id,e);let raw;try{raw=e.get()}catch(err){continue}if(typeof raw!=='number'||!isFinite(raw))continue;
    const n=e.spec.n(raw),last=PALAST.get(e.id);PALAST.set(e.id,n);
    if(last===undefined||Math.abs(n-last)<1e-4)continue;
    if(MAC.learn)macLearn(e,last,n);if(!e.id.startsWith('x:'))macFollow(e,n);
    if(paArmed(e.owner))paRec(e.id,n,now)}"""
assert s.count(LOOP) == 1, 'paScan value loop changed: re-check pmScan against it'
if 'function pmScan(' in s:
    print('pm1: already applied'); sys.exit(0)
assert s.count(OLD) == 1, 'paTick anchor not found'
s = s.replace(OLD, NEW)
i = s.index(NEW); j = s.index('\n', i) + 1
s = s[:j] + BLOCK.lstrip('\n') + s[j:]
open(F, 'w', encoding='utf-8').write(s); print('pm1: applied')
