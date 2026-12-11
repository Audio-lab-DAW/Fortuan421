#!/usr/bin/env python3
"""task PRK (Ilja, 11 Dec 17:29): notes played live on any controller (Push, MIDI keyboard, computer keys) light up on the
piano roll's keys, several at once for chords. Re-runnable: python3 tools/edits/prk_live_keys.py index.html"""
import sys
p=sys.argv[1];s=open(p).read()
HOOK="fillText(pd.name.slice(0,9),6,y+PR.rh/2+3.5)}}}\n  g.restore();"
HOOK2="fillText(pd.name.slice(0,9),6,y+PR.rh/2+3.5)}}}\n  try{prkDraw(g,pTop,pBot)}catch(e){}/* task PRK */g.restore();"
BLOCK='''/* ===== task PRK (Ilja, 11 Dec 17:29): the notes being played right now, from any controller or the computer keys, light up on the
   piano roll's keys (chords too). One shared source: the LIVE map every live note goes through. Its set/delete are watched, and the piano
   roll is marked for its next frame only when the set of sounding pitches changes; nothing runs while no note changes. ===== */
const PRK={sig:'',P:new Set()};
function prkSync(){const P=new Set();for(const L of LIVE.values())if(L&&L.p!=null)P.add(L.p|0);const sig=[...P].sort((a,b)=>a-b).join();if(sig===PRK.sig)return;PRK.sig=sig;PRK.P=P;if(PR.open)dirty=true}
{const _s=LIVE.set.bind(LIVE),_d=LIVE.delete.bind(LIVE),_c=LIVE.clear.bind(LIVE);
  LIVE.set=function(k,v){const r=_s(k,v);try{prkSync()}catch(e){}return r};LIVE.delete=function(k){const r=_d(k);try{prkSync()}catch(e){}return r};LIVE.clear=function(){_c();try{prkSync()}catch(e){}}}
function prkDraw(g,pTop,pBot){if(!PRK.P.size)return;for(const p of PRK.P){if(p>pTop||p<pBot)continue;const y=py(p),blk=[1,3,6,8,10].includes(p%12),w=blk?KEYW*.62:KEYW;
  g.fillStyle='#3ecf8e';g.fillRect(0,y,w,PR.rh-.5);
  if(PR.rh>=9){g.fillStyle='#06140d';g.font='600 10px Inter,system-ui,sans-serif';g.fillText(nname(p),Math.min(w,KEYW)-26,y+PR.rh/2+3.5)}}}
/* ===== end of task PRK ===== */
'''
if 'task PRK (Ilja' in s:
    a=s.index('/* ===== task PRK (Ilja');b=s.index('/* ===== end of task PRK ===== */\n')+len('/* ===== end of task PRK ===== */\n');s=s[:a]+BLOCK+s[b:];print('already there, block refreshed')
else:
    assert s.count(HOOK)==1;s=s.replace(HOOK,HOOK2)
    A='function prKeys(e,mod){';assert s.count(A)==1;s=s.replace(A,BLOCK+A);print('ok')
open(p,'w').write(s)
