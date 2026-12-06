# task QA 25 (lane A): glass_gs2 found two causes of needless work after Stop.
# 1 (automation write, core code / lane C): awStop ran changed(false) at every Stop, also when nothing was written, so every Play/Stop
#   marked the project as modified, saved it, re-ran the map analysis and gave the glass a new scene. Now only when a track was written.
# 2 (lane O, UV H28 part 2 block): uvXQuick counts the measured map columns only while stopped, so its hash changed at every Play and Stop
#   (one glass scene rebuild each); while playing the last count is kept.
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
if 'task QA 25' in s: print('already'); sys.exit(0)
a = "function awStop(){AWL.clear();for(const t of S.tracks){if(t._awBase){t.vol=t._awBase.vol;t.pan=t._awBase.pan;delete t._awBase}delete t._awUndo}paintAll(document);changed(false)}"
assert s.count(a) == 1, 'anchor 1'
s = s.replace(a, "/* task QA 25: changed() only when this playback wrote automation (it used to mark the project modified at every Stop) */\n"
  "function awStop(){const w=AWL.size>0||S.tracks.some(t=>t._awBase||t._awUndo);AWL.clear();for(const t of S.tracks){if(t._awBase){t.vol=t._awBase.vol;t.pan=t._awBase.pan;delete t._awBase}delete t._awUndo}paintAll(document);if(w)changed(false)}")
b = "{const _q=uvXQuick;uvXQuick=function(){let h=_q.apply(this,arguments);const D=MAP.d;if(D&&D.st&&!play.on){let m=0;for(let i=0;i<D.N;i+=4)if(D.st[i]===2)m++;h=gleStr(h,'m'+m)}return h}}"
assert s.count(b) == 1, 'anchor 2'
s = s.replace(b, "/* task QA 25 (lane A, for lane O): the measured count is kept while playing, so Play and Stop alone do not change the hash */\n"
  "{const _q=uvXQuick;uvXQuick=function(){let h=_q.apply(this,arguments);const D=MAP.d;if(D&&D.st){if(!play.on||UVXM.md!==D){let m=0;for(let i=0;i<D.N;i+=4)if(D.st[i]===2)m++;UVXM.m=m;UVXM.md=D}h=gleStr(h,'m'+UVXM.m)}return h}}")
open(p, 'w', encoding='utf-8').write(s); print('ok')
# 3 (lane O, UV H28 part 2 block): the ruler copy behind floating glass is repainted once a second while stopped even when nothing
#   changed, and every repaint was a new flat for the glass (an upload and a flat pyramid each second under a window). The repaint stays
#   (it catches what the signature does not see), but the flat counts as new only when the picture differs.
s = open(p, encoding='utf-8').read()
c = "const g=UVR.g;g.clearRect(0,0,w,h);try{g.drawImage(arr,S0[0],S0[1],S0[2],S0[3],0,0,w,h)}catch(e){}UVR.ver++;UVR.t=t0;"
assert s.count(c) == 1, 'anchor 3'
s = s.replace(c, "const g=UVR.g;g.clearRect(0,0,w,h);try{g.drawImage(arr,S0[0],S0[1],S0[2],S0[3],0,0,w,h)}catch(e){}"
  "/* task QA 25: a new version only when the copy changed */{let hs=w*31+h;try{const d=new Uint32Array(g.getImageData(0,0,w,h).data.buffer);for(let i=0;i<d.length;i++)hs=(Math.imul(hs,0x01000193)^d[i])|0}catch(e){hs=NaN}if(hs!==UVR.hs||hs!==hs){UVR.hs=hs;UVR.ver++}}UVR.t=t0;")
c2 = "if(!cv){cv=UVR.cv=document.createElement('canvas');UVR.g=cv.getContext('2d')}"
assert s.count(c2) == 1, 'anchor 4'
s = s.replace(c2, "if(!cv){cv=UVR.cv=document.createElement('canvas');UVR.g=cv.getContext('2d',{willReadFrequently:true});UVR.hs=null}")
open(p, 'w', encoding='utf-8').write(s); print('ok 3')
