# task PQZ 4 (Ilja, 13 Dec 2026, 05:58): Quantize round 3. Pocket is a slider, strums are counted and announced, every grid value in one
# drop-down (with 5- and 7-tuplets), the pocket view draws where each note will land, nudge keys (fine / grid line / length), and
# quantize while recording.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task PQZ 4' in s: sys.exit('already applied')
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
def swap(a,z,new):
    global s
    assert s.count('\n'+a)==1,a
    i=s.index('\n'+a)+1; j=s.index('\n'+z,i)+1
    s=s[:i]+new.strip('\n')+'\n'+s[j:]

rep("ch:true,pk:false,src:'grid',gv:1,tk:'',au:false},UI.pqz||{})};",
    "ch:true,pk:100,src:'grid',gv:1,tk:'',au:false,rec:false},UI.pqz||{})};if(typeof PQZ.o.pk==='boolean')PQZ.o.pk=PQZ.o.pk?0:100;/* task PQZ 4: the pocket is a slider */")
swap("function pqzGrid(","function pqzNear(",r"""
const PQZM={s:[1,''],t:[2/3,' triplet'],d:[1.5,' dotted'],5:[4/5,' quintuplet'],7:[4/7,' septuplet']},PQZG=[[4,'1/1'],[2,'1/2'],[1,'1/4'],[.5,'1/8'],[.25,'1/16'],[.125,'1/32'],[.0625,'1/64']];
function pqzGrid(){const O=PQZ.o;return O.g?O.g*(PQZM[O.mod]||PQZM.s)[0]:(PR.snap||.25)}
function pqzName(){const O=PQZ.o;if(!O.g){const q=PR.snap||.25,f=SNAPS.find(x=>Math.abs(x[1]-q)<1e-6);return f?f[0].replace(' (beat)',''):'1/16'}return'1/'+Math.round(4/O.g)+(PQZM[O.mod]||PQZM.s)[1]}
""")
rep("function pqzFn(bs){const O=PQZ.o,g=pqzGrid(),o=prClip(),","function pqzFn(bs){const O=PQZ.o,g=pqzGrid(),o=PQZ.rc?{c:PQZ.rc}:prClip(),")
swap("function pqzDo(","function pqzPreview(",r"""
/* task PQZ 4: the plan = per group of notes the full way to its target (df) and the part of it the settings apply (d). pqzDo moves the
   notes by d; the pocket view draws df, so the user sees where the sliders lead before moving them. */
function pqzPlan(ns){const O=PQZ.o,g=pqzGrid(),k=O.str/100,G=pqzGroups(ns),near=pqzFn(G.map(x=>x.b)),pk=pqzPocket(G,near)*(1-O.pk/100),out=[];let strums=0;
  for(const x of G){if(x.ns.length>1&&x.last-x.b>.004*S.bpm/60)strums++;const t=near(x.b-pk),r=((t%1)+1)%1,w=r<1e-3||r>1-1e-3?0:Math.abs(r-.5)<1e-3?.5:1,df=t+pk-x.b,skip=Math.abs(t-(x.b-pk))<O.rg/100*g/2-1e-9;out.push({x,df,skip,d:skip?0:df*k*(1-O.ob/100*w)})}
  PQZ.strums=strums;return out}
function pqzDo(ns){const O=PQZ.o,g=pqzGrid(),k=O.str/100,mn=1/64;
  if(O.st)for(const q of pqzPlan(ns))for(const n of q.x.ns){const b=pqzBase(n),v=Math.max(0,b+q.d);n.s=v;if(Math.abs(b-v)>1e-7)n.qo=b-v;else delete n.qo}
  if(O.ln||O.en)for(const n of ns){const bl=n.l+(n.ql||0);let l=bl;if(O.ln)l=Math.max(mn,l+(Math.max(g,Math.round(l/g)*g)-l)*k);if(O.en){const e=n.s+l;let t=pqzNear(e,g,O.sw);if(t<=n.s+1e-6)t+=g;l=Math.max(mn,l+(t-e)*k)}n.l=l;if(Math.abs(bl-l)>1e-7)n.ql=bl-l;else delete n.ql}}
function pqzView(g,c){if(!PQZ.vis||!PQZ.o.st)return;const T=pqzTargets();if(!T||T.o.c!==c||!T.ns.length)return;let a=0;for(let i=0;i<T.ns.length;i++)a+=pqzBase(T.ns[i])*(i+1);
  const sig=JSON.stringify(PQZ.o)+'|'+PR.snap+'|'+c.id+'|'+T.ns.length+'|'+S.bpm+'|'+a.toFixed(5);if(PQZ.vs!==sig){PQZ.vs=sig;PQZ.vp=pqzPlan(T.ns)}
  g.save();g.lineWidth=1;for(const q of PQZ.vp){if(Math.abs(q.df)<1e-4)continue;g.strokeStyle=g.fillStyle=q.df<0?'#ff9a3c':'#4cc9f0';
    for(const n of q.x.ns){const b=pqzBase(n),xb=Math.round(KEYW+(b-PR.x)*PR.ppb),xt=Math.round(KEYW+(b+q.df-PR.x)*PR.ppb),y=py(n.p),nw=Math.max(3,n.l*PR.ppb-1),my=Math.round(y+PR.rh/2);
      g.globalAlpha=q.skip?.3:.55;g.setLineDash([2,2]);g.strokeRect(xt+.5,y+1.5,nw-1,Math.max(1,PR.rh-3));g.setLineDash([]);g.globalAlpha=q.skip?.4:1;g.fillRect(Math.min(xb,xt),my,Math.abs(xt-xb),1);g.fillRect(xb-1,y+1,2,Math.max(2,PR.rh-2));g.fillRect(xt,y+1,1,Math.max(2,PR.rh-2))}}
  g.restore()}
const PQZNF=[['1 ms','1ms'],['5 ms','5ms'],['10 ms','10ms'],['1/64','64'],['1/128','128']];
function pqzFine(){const v=UI.pqzNf||'5ms';return v.endsWith('ms')?parseFloat(v)/1000*S.bpm/60:4/(+v)}
function pqzNudge(c,ns,dir,how,fine){pqzRestore();pushUndo();const g=PR.snap||.25,st=fine?pqzFine():g,a=Math.min(...ns.map(n=>n.s));
  if(how==='len')ns.forEach(n=>n.l=Math.max(1/64,n.l+dir*st));
  else{const d=how==='line'?(dir>0?Math.floor(a/g+1e-6)*g+g:Math.ceil(a/g-1e-6)*g-g)-a:dir*st,dd=Math.max(-a,d);ns.forEach(n=>n.s+=dd)}
  fitClip(c);changed(false);dirty=true}
""")
rep("+(O.sw>50?', swing '+O.sw+'%':'')+'.');","+(O.sw>50?', swing '+O.sw+'%':'')+'.'+(O.st&&PQZ.strums?' Found '+PQZ.strums+' strum'+(PQZ.strums===1?'':'s')+' and kept '+(PQZ.strums===1?'it':'them')+' together.':''));")
# drawing + keys
rep("  dsP1Labels(g,DQ,w);if(pd&&pd.k==='rect'){","  pqzView(g,c);/* task PQZ 4 */dsP1Labels(g,DQ,w);if(pd&&pd.k==='rect'){")
rep("if(sel.length&&(k==='ArrowLeft'||k==='ArrowRight')){e.preventDefault();pushUndo();const d=(k==='ArrowRight'?1:-1)*(PR.snap||.25);sel.forEach(n=>n.s=Math.max(0,n.s+d));fitClip(c);changed(false);return true}",
    "if(sel.length&&(k==='ArrowLeft'||k==='ArrowRight')){e.preventDefault();pqzNudge(c,sel,k==='ArrowRight'?1:-1,e.shiftKey?'len':mod?'line':'move',e.altKey);return true}/* task PQZ 4: Alt = fine, Cmd/Ctrl = to the grid line, Shift = length */")
rep("feelDraw=function(){_fd();const b=$('#prQz');","feelDraw=function(){_fd();PQZ.vis=!!$('#feelP')&&FEEL.tab==='quant';dirty=true;const b=$('#prQz');")
rep("feelOpen=function(){_fo();if(!$('#feelP')){const b=$('#prQz');","feelOpen=function(){_fo();if(!$('#feelP')){PQZ.vis=false;dirty=true;const b=$('#prQz');")
# panel
rep("st=T&&cnt?pqzStat(T):null;\n  const sl=(k,l,mn,mx,v,ic,tip)=>","st=T&&cnt?pqzStat(T):null;PQZ.strums=0;if(T&&cnt&&O.st)pqzPlan(T.ns);\n  const sl=(k,l,mn,mx,v,ic,tip)=>")
rep("[[0,'Snap'],[1,'1/4'],[.5,'1/8'],[.25,'1/16'],[.125,'1/32'],[.0625,'1/64']].map(([g,l])=>`<button data-pqg=","[[0,'Snap'],...PQZG.slice(1)].map(([g,l])=>`<button data-pqg=")
rep("[['s','Straight'],['t','Triplet'],['d','Dotted']].map(([m,l])=>`<button data-pqm=","[['s','Straight'],['t','Triplet'],['d','Dotted'],['5','5-let'],['7','7-let']].map(([m,l])=>`<button data-pqm=")
rep("""${esc(t.name)}</option>`).join('')}</select>`:''}</div>`;""",
    """${esc(t.name)}</option>`).join('')}</select>`:`<select data-pq="gs" aria-label="Every grid value"><option value="0|s"${O.g?'':' selected'}>Snap (${esc(O.g?'follow':pqzName())})</option>${Object.keys(PQZM).sort((a,b)=>'std57'.indexOf(a)-'std57'.indexOf(b)).map(m=>`<optgroup label="${{s:'Straight',t:'Triplet',d:'Dotted',5:'Quintuplet',7:'Septuplet'}[m]}">${PQZG.map(([g,l])=>`<option value="${g}|${m}"${O.g===g&&O.mod===m?' selected':''}>${l}${{s:'',t:'T',d:'.',5:' Q',7:' S'}[m]}</option>`).join('')}</optgroup>`).join('')}</select>`}</div>`;""")
rep("so the part breathes like a player')}","so the part breathes like a player')}${sl('pk','Pocket to grid',0,100,O.pk,FIC.clk,'How much of your average early or late feel is pulled onto the grid. 0% keeps your pocket and only removes the scatter around it; 100% puts everything on the grid')}")
rep("${ck('ch','Chords together','Notes played almost at the same time move as one, so a strummed chord, a flam or a roll keeps its spread')}${ck('pk','Keep my pocket','Measures how early or late you play on average and keeps that; only the scatter around it is tightened')}</div>",
    "${ck('ch','Keep strums and chords together','Strums are found by themselves: notes played almost at the same time move as one, so a strummed chord, a flam or a roll keeps its spread')}${ck('rec','Quantize while recording','New recordings land quantized with these settings. The played timing is remembered, so Back to played still works')}</div>")
rep("<div class=\"fact\"><small>Applies to ${tgt}${st?","<div class=\"fact\"><small>${PQZ.strums&&O.ch&&O.st?`<b class=\"pqst\">${PQZ.strums} strum${PQZ.strums===1?'':'s'} found, kept together.</b> `:''}Applies to ${tgt}${st?")
rep("You see and hear it while you adjust; Q quantizes from anywhere in the piano roll.","The dashed boxes show where each note lands at full strength (orange = played late, blue = early). Q quantizes from anywhere in the piano roll.")
rep("if(q){PQZ.o[q.dataset.pq]=q.dataset.pq==='gv'?+q.value:q.value;","if(q){if(q.dataset.pq==='gs'){const v=q.value.split('|');PQZ.o.g=+v[0];PQZ.o.mod=v[1]}else PQZ.o[q.dataset.pq]=q.dataset.pq==='gv'?+q.value:q.value;")
rep("#feelP .pqsrc select{max-width:130px;","#feelP .pqst{color:#f5c84c;font-weight:600}#feelP .pqck{flex-wrap:wrap}#feelP .pqsrc select{max-width:130px;")
# menu: Nudge
rep("{label:'Transpose',ic:PRICO.scale,kids:[",
    "{label:'Nudge',ic:FIC.push,kids:[{head:'Nudge'},{label:'Later',sub:'One grid step',key:'→',act:()=>pqzNudge(c,tg,1,'move')},{label:'Earlier',sub:'One grid step',key:'←',act:()=>pqzNudge(c,tg,-1,'move')},{label:'Later, fine',sub:(PQZNF.find(x=>x[1]===(UI.pqzNf||'5ms'))||PQZNF[1])[0],key:'⌥→',act:()=>pqzNudge(c,tg,1,'move',1)},{label:'Earlier, fine',sub:(PQZNF.find(x=>x[1]===(UI.pqzNf||'5ms'))||PQZNF[1])[0],key:'⌥←',act:()=>pqzNudge(c,tg,-1,'move',1)},{label:'To the next grid line',key:'⌘→',act:()=>pqzNudge(c,tg,1,'line')},{label:'To the previous grid line',key:'⌘←',act:()=>pqzNudge(c,tg,-1,'line')},{label:'Longer',sub:'Alt for the fine step',key:'⇧→',act:()=>pqzNudge(c,tg,1,'len')},{label:'Shorter',key:'⇧←',act:()=>pqzNudge(c,tg,-1,'len')},{head:'Fine step'},{chips:PQZNF.map(([l,v])=>({label:l,on:(UI.pqzNf||'5ms')===v,act:()=>{UI.pqzNf=v;saveUI();toast('Fine nudge step: '+l+'.')}}))}]},\n    {label:'Transpose',ic:PRICO.scale,kids:[")
# quantize while recording
ANCH="function pqzSave(){UI.pqz={...PQZ.o};saveUI()}"
rep(ANCH,ANCH+r"""
{const _rs=recStop;recStop=async function(){const on=REC.on&&PQZ.o.rec,had=on?new Set(S.tracks.flatMap(t=>t.clips.map(c=>c.id))):null,r=await _rs.apply(this,arguments);
    if(on){let n=0;try{for(const t of S.tracks)for(const c of t.clips)if(c.notes&&c.notes.length&&!had.has(c.id)){PQZ.rc=c;pqzDo(c.notes);n+=c.notes.length}}finally{PQZ.rc=null}
      if(n){changed(false);dirty=true;toast('Quantized the '+n+' recorded note'+(n===1?'':'s')+' to '+pqzSrcName()+'. Back to played timing puts them back.')}}return r}}""")
open(p,'w',encoding='utf-8').write(s);print('ok')
