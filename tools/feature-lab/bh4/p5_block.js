/* ===== task BH4 P5: Black Hole's presets, its sidechain key track, where Hawking goes, and the display report only while shown.
   Presets: the twelve of docs/black-hole-presets.json (task BH1 run 5), put in by p5.py as BH5PRE (each with State B) plus
   'Default' (the contract's defaults); the preset menu's tooltip says what each one does and what it suits.
   Trigger = Sidechain: 'Key track' picks the track whose hits start each fall (f.p.src, as the Ducker's; 421Thalamus reads it as
   the key). 'To output 2' on: 'Hawking to' picks the track that takes the radiation (f.p.hto); the scene gives that track the
   input {from: this track, dev: this device} (alengine 0.84's second output). The engine's display report is asked for only while
   the display is on screen (p.dshow 0 when hidden or another track is shown; BH2 E5a). No layout reads; nothing per frame. ===== */
const BH5={pre:@@BHPRE@@,
  tip:{src:'Key track: the track whose hits start each fall when Trigger is Sidechain (a kick makes the kick the black hole). In sound terms: another track decides when this one gets cut short.',
    hto:'Hawking to: the track that takes the Hawking radiation when To output 2 is on, so the glow of what was swallowed has its own fader and effects.'}};
function bhTrkOf(f){try{for(const t of S.tracks)for(const q of t.fx||[])if(q===f||q.id===f.id)return t}catch(e){}return null}
function bhTrkBy(id){return id==null?null:(S.tracks||[]).find(t=>String(t.id)===String(id))||null}
/* the presets: defaults first, then BH1's twelve, all in the shared preset menu with plain tooltips */
try{if(FXDEF.bhole){const D={};for(const k in BH4.p)D[k]=BH4.p[k][2];Object.assign(D,JSON.parse(JSON.stringify(BH4.init)));
  const L=[['default','Default',D]],M={default:{t:'The contract defaults: a clear fall with a sinking pitch.'}};
  for(const r of BH5.pre){L.push([r.slug,r.name,Object.assign({},D,r.p)]);M[r.slug]={t:r.words+(r.use?' For '+r.use+'.':'')}}
  FXPRE.bhole=mergePre(PRS('Basics',L.slice(0,1)),PRS('Starting points',L.slice(1)));FXMETA.bhole=Object.assign(FXMETA.bhole||{},M);
  FXBTN.bhole=(FXBTN.bhole||[]).filter(b=>b[0]!=='src'&&b[0]!=='hto').concat([['src','Key track',BH5.tip.src],['hto','Hawking to',BH5.tip.hto]]);
  const A=NACT.bhole||{},at=(f,k)=>{const b=document.querySelector(`.dev[data-id="${f.id}"] [data-nact="${k}"]`),r=b?b.getBoundingClientRect():{left:200,bottom:200};return[r.left,r.bottom+4]};
  A.src=f=>{const[x,y]=at(f,'src');bhPickSrc(f,x,y)};A.hto=f=>{const[x,y]=at(f,'hto');bhPickHto(f,x,y)};NACT.bhole=A;
  BH4P.tip.src=BH5.tip.src;BH4P.tip.hto=BH5.tip.hto}}catch(e){console.warn('task BH4 P5',e)}
/* the sidechain key: any other track that this one does not already play into (that would be a loop) */
function bhSrcList(f){const me=bhTrkOf(f);return S.tracks.filter(q=>q!==me&&q.kind!=='group'&&q.kind!=='master'&&!(me&&typeof abxReach==='function'&&abxReach(me,q)))}
function bhSetSrc(f,id){if(!f||f.type!=='bhole')return false;try{pushUndo()}catch(e){}if(id==null)delete f.p.src;else{f.p.src=String(id);if(f.p.trig!=='Sidechain')f.p.trig='Sidechain'}
  changed(true);try{renderFx()}catch(e){}try{if(typeof cabSoon==='function')cabSoon()}catch(e){}return true}
function bhPickSrc(f,x,y){const me=bhTrkOf(f),cur=f.p.src,it=bhSrcList(f).map(q=>({label:q.name,dot:q.color,check:String(cur)===String(q.id),sub:'Each hit of '+q.name+' starts a fall',act:()=>bhSetSrc(f,q.id)}));
  openMenu(x,y,[{head:'Which track starts the falls on '+(me?me.name:'this track')+'?'},...(it.length?it:[{label:'No other track yet',dis:true}]),{label:'None: its own onsets',check:!cur,act:()=>bhSetSrc(f,null)}])}
/* the track that takes Hawking: any other track that does not play into this one */
function bhHtoList(f){const me=bhTrkOf(f);return S.tracks.filter(q=>q!==me&&q.kind!=='master'&&!(me&&typeof abxReach==='function'&&abxReach(q,me)))}
function bhSetHto(f,id){if(!f||f.type!=='bhole')return false;try{pushUndo()}catch(e){}if(id==null)delete f.p.hto;else{f.p.hto=String(id);f.p.hout=true}changed(true);try{renderFx()}catch(e){}return true}
function bhHtoNew(f){if(!f||f.type!=='bhole')return null;try{pushUndo()}catch(e){}const n=typeof RETN==='function'?RETN().length:0,r={id:rid(),kind:'return',name:'Hawking',color:['#7fd0ff','#c39bff','#ffb36b','#9be38a'][n%4],vol:.8,pan:0,mute:false,solo:false,fx:[],clips:[]};
  S.tracks.push(r);f.p.hto=String(r.id);f.p.hout=true;changed(true);try{renderFx()}catch(e){}
  try{toast('Black Hole: the Hawking radiation now plays on its own return track, Hawking.')}catch(e){}return r}
function bhPickHto(f,x,y){const cur=f.p.hto,it=bhHtoList(f).map(q=>({label:q.name,dot:q.color,check:String(cur)===String(q.id),sub:'The radiation plays on '+q.name,act:()=>bhSetHto(f,q.id)}));
  openMenu(x,y,[{head:'Which track takes the Hawking radiation?'},...it,{label:'A new return track',sub:'Made for it, named Hawking',act:()=>bhHtoNew(f)},{label:'None',check:!cur,act:()=>bhSetHto(f,null)}])}
/* the panel: Key track in Horizon (shown with Trigger Sidechain), Hawking to in Hawking (shown with To output 2), named after the track */
{const _ar=bhArrange;bhArrange=function(D){const r=_ar.apply(this,arguments);try{const f=bhOfD(D);if(f&&f.type==='bhole'){const S0=D.querySelector(':scope>.devb>.dfs');
  for(const[k,sn]of[['src','Horizon'],['hto','Hawking']]){const b=S0&&S0.querySelector('button[data-nact="'+k+'"]'),sw=S0&&S0.querySelector('.bhsecs .bhs[data-s="'+sn+'"] .bhsw');
    if(b&&sw){b.dataset.bk=k;b.title=BH5.tip[k];b.classList.add('bh5b');sw.append(b)}}
  bhVis(D,f)}}catch(e){console.warn('task BH4 P5',e)}return r}}
{const _vi=bhVis;bhVis=function(D,f){const r=_vi.apply(this,arguments);try{const p=f.p||{},q=k=>D.querySelector('.bhsecs [data-bk="'+k+'"]'),a=q('src'),b=q('hto');
  if(a){a.hidden=p.trig!=='Sidechain';const t=bhTrkBy(p.src);a.textContent=t?'Key: '+t.name:'Key track';a.classList.toggle('bh5none',!t)}
  if(b){b.hidden=!p.hout;const t=bhTrkBy(p.hto);b.textContent=t?'To: '+t.name:'Hawking to';b.classList.toggle('bh5none',!t)}}catch(e){}return r}}
/* the scene: the track chosen in Hawking to takes this device's second output (only while To output 2 is on) */
function bhHtoInputs(sc){if(!sc||!sc.inputs)return 0;let n=0;const ids=new Set((sc.nodes||[]).map(x=>String(x.id)));
  for(const t of S.tracks)for(const f of t.fx||[]){if(!f||f.type!=='bhole'||f.on===false||!f.p||!f.p.hout||f.p.hto==null)continue;const to=String(f.p.hto),from=String(t.id);
    if(to===from||!ids.has(to)||!ids.has(from))continue;(sc.inputs[to]=sc.inputs[to]||[]).push({from,dev:f.id});n++}
  return n}
{const _ns=nbScene;nbScene=function(){const r=_ns.apply(this,arguments);try{bhHtoInputs(r&&r.scene)}catch(e){console.warn('task BH4 P5',e)}return r}}
/* the display report only while this device's display is on screen (IntersectionObserver's answer, no layout read) */
function bhShown(id){id=String(id);try{for(const c of VIZ)if(c&&c.dataset&&c.dataset.id===id&&c.isConnected&&cvVis(c))return true}catch(e){}return false}
{const _fp=nbFxP;nbFxP=function(f){const r=_fp.apply(this,arguments);if(f&&f.type==='bhole')return Object.assign({},r,{dshow:bhShown(f.id)?1:0});return r}}
try{const st=document.createElement('style');st.textContent=`#fxin .bhdev .bhsw>button.bh5b{max-width:112px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#fxin .bhdev .bhsw>button.bh5none{font-style:italic}`;document.head.append(st)}catch(e){}
try{if(typeof BH_HOOKS==='object'&&BH_HOOKS){BH_HOOKS.shown=bhShown;BH_HOOKS.hto=bhHtoInputs}}catch(e){}
/* ===== end task BH4 P5 ===== */
