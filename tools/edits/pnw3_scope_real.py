# task PNW 3 (Ilja, 10 Dec 2026, 16:57): drum tracks (Hats, Open hat, Clap) showed a needle with an amber tip instead of the stereo field.
# With 421Thalamus playing, a track's analyser answers with the track's real samples only while the engine sends them (a sounding track,
# about 20 times a second); between hits it falls back to a buffer rebuilt from peak/RMS/correlation: 4 repeated points, drawn as a
# vertical needle (the old pan look). The pan scope now draws only from real samples (web engine, or fresh engine samples); otherwise it fades.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PNW 3' in s: sys.exit('already applied')
a="if(go&&N&&N.aL&&N.aR){const B=UFS.b||(UFS.b=[new Float32Array(512),new Float32Array(512)]);"
assert s.count(a)==1
s=s.replace(a,"if(go&&N&&N.aL&&N.aR&&(!nb||ufScReal(p.dataset.id))){/* task PNW 3 */const B=UFS.b||(UFS.b=[new Float32Array(512),new Float32Array(512)]);",1)
b="function ufScTick(){"
assert s.count(b)==1
s=s.replace(b,"""/* task PNW 3: true while 421Thalamus sends this track's own samples (not the peak/RMS rebuild, which draws as a needle) */
function ufScReal(id){try{const sn=typeof NBM==='object'&&NBM&&NBM.ts&&(NBM.ts.get(id)||NBM.ts.get(+id));return !!(sn&&sn.L&&sn.L.length&&performance.now()-sn.at<160)}catch(e){return false}}
"""+b,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
