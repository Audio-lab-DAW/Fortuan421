#!/usr/bin/env python3
"""task KRW (Ilja, 14 Dec 2026, 21:17): the texture everywhere and softer lamp highlights on neighbouring buttons; (devices, tracks, transport bar, Mixer) 20 % larger and with darker dark dots.
Same change in index.html and in the light engine's source files. Idempotent: each step checks for its new text first."""
import os
R=os.path.join(os.path.dirname(__file__),'..','..','..')
FILES=['index.html','tools/edits/taskLSP8_block.js','tools/edits/taskLSPMX_part.js']
SW=[  # (old, new): the lit grain's dark dots, the flat grain's dark dots, the tile size, the Mixer paper's shadows and tile size
 ('0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -1.9 0 0 0 .95','0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -2.5 0 0 0 1.25'),
 ('0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -3 0 0 0 1.5','0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -3.8 0 0 0 1.95'),
 ('.lspL .lspG>b{position:absolute;inset:0;opacity:.33;background-size:128px 128px}','.lspL .lspG>b{position:absolute;inset:0;opacity:.33;background-size:154px 154px}'),
 ('.lspL .lspF{opacity:.055;background-size:128px 128px;','.lspL .lspF{opacity:.055;background-size:154px 154px;'),
 ("D[o+3]=Math.min(255,-v*78)","D[o+3]=Math.min(255,-v*108)"),
 ("MXS.paper()+' right 0 top 0/96px 96px'","MXS.paper()+' right 0 top 0/115px 115px'"),
 ("MXS.paper()+' right 0 bottom 0/96px 96px","MXS.paper()+' right 0 bottom 0/115px 115px"),
 ("const soft=v=>.62*Math.pow(v,.6);","/* task KRW (Ilja, 14 Dec 21:15: still too harsh on the button right beside a lit one): another 40 % gentler right beside the lamp, the reach unchanged */const soft=v=>.62*Math.pow(v,.6)*(1-.4*v);"),
 ("+mix(a*.2,40)+' '+(c1*100).toFixed(1)+'%,'+mix(a*.08,30)","+mix(a*.1,40)+' '+(c1*100).toFixed(1)+'%,'+mix(a*.05,30)"),
 ("sf=M[1]===fx||(room.open&&!glass)?null:loc(M[1].getBoundingClientRect())","sf=M[1]===fx||(room.open&&!glass)?(fx.id==='fxin'&&L.el.closest&&L.el.closest('#fxin .dev')?loc(L.el.closest('#fxin .dev').getBoundingClientRect()):null)/* task KRW (Ilja, 14 Dec 23:33): behind the devices the lit grain ends at the lamp's own device, never past its edge */:loc(M[1].getBoundingClientRect())"),
 ("{sel:'#fxin',own:true,open:true}","{sel:'#fxin',own:true,open:true,lit:GEN+',#fxin i.krwLp'/* task KRW: each dial in a row screen is a lamp */}"),
 ("b.col=b.col||'';b.span=","b.krw=el._krwR||null;/* task KRW: a dial's lamp lights only its own row screen */b.col=b.col||'';b.span="),
 ('for(const L of Ls){if(L.el===el||el.contains(L.el)||L.el.contains(el))continue;if(L.grp&&el.parentElement===L.grp&&','for(const L of Ls){if(L.krw&&L.krw!==el)continue;if(L.el===el||el.contains(L.el)||L.el.contains(el))continue;if(!L.krw&&L.grp&&el.parentElement===L.grp&&'),
 ('near.length=Math.min(near.length,2);',"near.length=Math.min(near.length,el.classList.contains('krwR')?48:2)/* task KRW: every dial of a row lights its screen */;"),
 ('band(near[0]);if(near[1])band(near[1])','for(const q of near)band(q)'),
 ('for(const L of Ls){if(L.bulb)continue;',"for(const L of Ls){if(L.bulb||L.krw)continue;/* task KRW: a dial's lamp throws no grain light outside its screen */"),
 ('for(const L of Ls){const e=Math.min(60,38+L.span*.28)','for(const L of Ls){if(L.krw)continue;/* task KRW: and no pool on the device */const e=Math.min(60,38+L.span*.28)'),
 ('cw=up?Math.min(1.7,Math.max(1,Math.min(fw,fh)*.075)):Math.min(1.5,Math.max(.9,A*.6)),',"cw=up?Math.min(1.7,Math.max(1,Math.min(fw,fh)*.075)):el.classList.contains('krwR')?1.5/* task KRW: the row screen's wall, as wide as it is drawn */:Math.min(1.5,Math.max(.9,A*.6)),"),
 ('P.push([x,y,nx,ny,I<.04?0:cw*e*e*(3-2*e)*(lit>=.5?1:lit<=.15?0:(lit-.15)/.35)])',"P.push([x,y,nx,ny,I<.04?0:KRWS?cw/* task KRW: a row screen's wall is lit as one even band, its brightness alone follows the lamps */:cw*e*e*(3-2*e)*(lit>=.5?1:lit<=.15?0:(lit-.15)/.35)])"),
 ('const band=q=>{const L=q.L;if(L.frame)return;','const band=q=>{const L=q.L;if(L.frame)return;const KRWS=!!L.krw;'),
 ('out.push(\'<i class="lspH"\'+anc(',"out.push('<i class=\"lspH'+(L.krw?' krwH':'')+'\"'+anc("),
]
for f in FILES:
  p=os.path.join(R,f)
  if not os.path.exists(p):continue
  s=open(p).read();n=0
  for o,w in SW:
    if w not in s and o in s:s=s.replace(o,w);n+=1  # skip a swap already made (some new texts contain the old one)
  open(p,'w').write(s);print(f,n,'changed')
