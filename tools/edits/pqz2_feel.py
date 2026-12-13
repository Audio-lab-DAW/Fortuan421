# task PQZ 2 (Ilja, 13 Dec 2026, picked "All three, in this order"): the feel-keeping pack for the piano roll's Quantize.
# Range, chords together, back to played timing (n.qo / n.ql remember the played offset), keep my pocket, looser off-beats.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PQZ 2' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
def swap(a,z,new):
    """replace from the line starting with a up to (not including) the line starting with z"""
    global s
    i=s.index('\n'+a)+1; j=s.index('\n'+z,i)+1
    assert s.count('\n'+a)==1 and i<j
    s=s[:i]+new.strip('\n')+'\n'+s[j:]

rep("o:Object.assign({g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false},UI.pqz||{})};",
    "o:Object.assign({g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:true,pk:false},UI.pqz||{})};")

swap("function pqzRestore(","function pqzApply(",r"""
/* task PQZ 2: the feel-keeping pack. A quantized note remembers how far it was moved (n.qo for the start, n.ql for the length, in beats),
   so quantize always works from the PLAYED position: another strength later, or "Back to played", loses nothing. */
function pqzRestore(){const P=PQZ.pv;if(!P)return;for(const[n,q] of P.m){n.s=q.s;n.l=q.l;if(q.qo)n.qo=q.qo;else delete n.qo;if(q.ql)n.ql=q.ql;else delete n.ql}PQZ.pv=null;dirty=true}
function pqzBase(n){return n.s+(n.qo||0)}
function pqzGroups(ns){const O=PQZ.o,gap=.03*S.bpm/60,srt=ns.slice().sort((a,b)=>pqzBase(a)-pqzBase(b)),G=[];let cur=null;for(const n of srt){const b=pqzBase(n);if(O.ch&&cur&&b-cur.last<=gap){cur.ns.push(n);cur.last=b}else G.push(cur={b,last:b,ns:[n]})}return G}
function pqzPocket(G,g){const O=PQZ.o;if(!G.length)return 0;let a=0;for(const x of G)a+=x.b-pqzNear(x.b,g,O.sw);return a/G.length}
function pqzDo(ns){const O=PQZ.o,g=pqzGrid(),k=O.str/100,mn=1/64;
  if(O.st){const G=pqzGroups(ns),pk=O.pk?pqzPocket(G,g):0;for(const x of G){const t=pqzNear(x.b-pk,g,O.sw),r=((t%1)+1)%1,w=r<1e-3||r>1-1e-3?0:Math.abs(r-.5)<1e-3?.5:1;let d=t+pk-x.b;if(Math.abs(t-(x.b-pk))<O.rg/100*g/2-1e-9)d=0;d*=k*(1-O.ob/100*w);
      for(const n of x.ns){const b=pqzBase(n),v=Math.max(0,b+d);n.s=v;if(Math.abs(b-v)>1e-7)n.qo=b-v;else delete n.qo}}}
  if(O.ln||O.en)for(const n of ns){const bl=n.l+(n.ql||0);let l=bl;if(O.ln)l=Math.max(mn,l+(Math.max(g,Math.round(l/g)*g)-l)*k);if(O.en){const e=n.s+l;let t=pqzNear(e,g,O.sw);if(t<=n.s+1e-6)t+=g;l=Math.max(mn,l+(t-e)*k)}n.l=l;if(Math.abs(bl-l)>1e-7)n.ql=bl-l;else delete n.ql}}
function pqzPreview(){pqzRestore();const T=pqzTargets();if(!T||!T.ns.length)return;PQZ.pv={m:new Map(T.ns.map(n=>[n,{s:n.s,l:n.l,qo:n.qo,ql:n.ql}]))};pqzDo(T.ns);dirty=true}
function pqzPlayed(){pqzRestore();const T=pqzTargets();if(!T)return;const ns=T.ns.filter(n=>n.qo||n.ql);if(!ns.length){toast('These notes are where they were played.');return}pushUndo();for(const n of ns){n.s=Math.max(0,n.s+(n.qo||0));n.l=Math.max(1/64,n.l+(n.ql||0));delete n.qo;delete n.ql}fitClip(T.o.c);changed(false);dirty=true;toast(ns.length+' note'+(ns.length===1?'':'s')+' back to the played timing.');if($('#feelP')&&FEEL.tab==='quant')feelDraw()}
""")

swap("function pqzStat(","function pqzSave(",r"""
function pqzStat(T){const g=pqzGrid(),O=PQZ.o,ms=60000/S.bpm,pv=PQZ.pv;let off=0,far=0,a=0,q=0,pl=0;const D=[];
  for(const n of T.ns){const o=pv&&pv.m.get(n),b=o?o.s+(o.qo||0):pqzBase(n),d=b-pqzNear(b,g,O.sw);D.push(d);a+=d;if(Math.abs(d)>1e-4){off++;far=Math.max(far,Math.abs(d))}if(o?o.qo||o.ql:n.qo||n.ql)pl++}
  a/=D.length;for(const d of D)q+=(d-a)*(d-a);return{off,ms:Math.round(far*ms),avg:Math.round(a*ms),sc:Math.round(Math.sqrt(q/D.length)*ms),pl}}
function pqzHTML(){const O=PQZ.o,T=pqzTargets(),cnt=T?T.ns.length:0,tgt=T?(T.some?cnt+' selected note'+(cnt===1?'':'s'):'all '+cnt+' notes in the clip'):'no clip open',st=T&&cnt?pqzStat(T):null;
  const sl=(k,l,mn,mx,v,ic,tip)=>`<label class="fsl" title="${tip}"><span>${ic}${l}</span><input type="range" data-pq="${k}" min="${mn}" max="${mx}" value="${v}"><output>${v}%</output></label>`,ck=(k,l,tip)=>`<label class="chk" title="${tip}"><input type="checkbox" data-pq="${k}"${O[k]?' checked':''}> ${l}</label>`;
  return`<div class="seg fsg pqg">${[[0,'Snap'],[1,'1/4'],[.5,'1/8'],[.25,'1/16'],[.125,'1/32'],[.0625,'1/64']].map(([g,l])=>`<button data-pqg="${g}" class="${O.g===g?'on':''}"${g?'':` title="Follows the piano roll's Snap setting (now ${esc(pqzName())})"`}>${l}</button>`).join('')}</div>
    <div class="seg fsg">${[['s','Straight'],['t','Triplet'],['d','Dotted']].map(([m,l])=>`<button data-pqm="${m}" class="${O.g&&O.mod===m?'on':''}"${O.g?'':' disabled'}>${l}</button>`).join('')}</div>
    ${sl('str','Strength',0,100,O.str,FIC.push,'100% puts notes exactly on the grid; less moves them only part of the way and keeps some of the feel')}${sl('sw','Swing',50,75,O.sw,FIC.clk,'50% is straight. Higher delays every second grid step; 67% is a triplet shuffle')}
    <div class="pqck">${ck('st','Starts','Move note starts to the grid; the length stays')}${ck('en','Ends','Move note ends to the grid')}${ck('ln','Lengths','Round note lengths to whole grid steps')}</div>
    <div class="pqh">Keep the feel</div>
    ${sl('rg','Leave close notes',0,90,O.rg,FIC.len,'Notes that are already this close to the grid stay as played; only the ones further off are fixed. 0% fixes every note, 50% only notes more than a quarter of a grid step off')}${sl('ob','Looser off-beats',0,100,O.ob,FIC.vel,'Notes on the beat stay fully tight; notes between the beats get less strength, so the part breathes like a player')}
    <div class="pqck">${ck('ch','Chords together','Notes played almost at the same time move as one, so a strummed chord, a flam or a roll keeps its spread')}${ck('pk','Keep my pocket','Measures how early or late you play on average and keeps that; only the scatter around it is tightened')}</div>
    <div class="fact"><small>Applies to ${tgt}${st?' · '+(st.off?st.off+' off the '+esc(pqzName())+' grid, furthest '+st.ms+' ms':'all on the '+esc(pqzName())+' grid')+(st.off&&cnt>1?' · played '+(st.avg?Math.abs(st.avg)+' ms '+(st.avg>0?'late':'early'):'on the beat')+' on average, scatter '+st.sc+' ms':''):''}. You see and hear it while you adjust; Q quantizes from anywhere in the piano roll.</small><button data-pq="played"${st&&st.pl?'':' disabled'} title="Puts the notes back where they were played or drawn before they were quantized${st&&st.pl?' ('+st.pl+' remembered)':''}">Back to played</button><button data-pq="cancel">Undo preview</button><button class="pri" data-pq="go">Quantize</button></div>`}
""")
rep("if(a.dataset.pq==='go')pqzApply();else{pqzRestore();feelDraw()}","if(a.dataset.pq==='go')pqzApply();else if(a.dataset.pq==='played')pqzPlayed();else{pqzRestore();feelDraw()}")
rep("#feelP .pqck{display:flex;gap:14px}'","#feelP .pqck{display:flex;gap:14px}#feelP .pqh{font:var(--fw6) var(--fs1) var(--ffu);color:#8d92a3;text-transform:uppercase;letter-spacing:.06em;margin-top:2px}#feelP .fact button:disabled{opacity:.35}'")
# the notes' menu: Back to played
rep("{label:'Quantize settings…',sub:'Grid, strength, swing, starts / ends / lengths',key:'⇧Q',act:pqzOpen},'-',",
    "{label:'Quantize settings…',sub:'Grid, strength, swing, starts / ends / lengths, keep the feel',key:'⇧Q',act:pqzOpen},{label:'Back to played timing',sub:'Undo every quantize on these notes',dis:!tg.some(q=>q.qo||q.ql),act:pqzPlayed},'-',")
open(p,'w',encoding='utf-8').write(s);print('ok')
