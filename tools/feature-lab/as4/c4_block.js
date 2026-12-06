/* the four isotopes of Proxima Centauri's own (docs/alpha-centauri-dsp.md 4.4) come first, Core is the default; the shared tables follow */
{const _t=as4Tabs;as4Tabs=function(){return[['Core','Core'],['Hollow','Hollow'],['Prime','Prime'],['Shard','Shard']].concat(_t())}}
AS4.init.iso='Core';AS4.init.w1note='1/4';AS4.init.w2note='1/4';
Object.assign(AS4.lab,{w1note:'Wave 1 note',w2note:'Wave 2 note'});
try{Object.assign(AS4P.tip,{w1note:'Wave 1 note: how long one sweep of Wave 1 takes when its sync is Note.',w2note:'Wave 2 note: how long one sweep of Wave 2 takes when its sync is Note.',
  hear:'Preview: hold to hear the preset\'s test note (keys: hold Enter or Space).'});
  Object.assign(AS4P.syn,{w1sync:['w1rate','w1note','Free'],w2sync:['w2rate','w2note','Free']})}catch(e){}
/* AS1's recipes: the contract defaults with each preset's "set" on top ("b" inside it is State B); the ids AS1 only proposed travel along
   (an engine without them ignores them). 'init' is the defaults. */
const AS4J=__AS4J__;
function as4Key(n){return String(n).toLowerCase().replace(/[^a-z0-9]+/g,'')}
{for(const k of Object.keys(AS4.PRE))delete AS4.PRE[k];AS4.PRE.init={n:'Default',g:'Basics',about:'Every control at its starting value: a plain Pulse bass.',key:31};
  for(const p of AS4J.presets){const m=/key (\d+)/.exec(p.play||'');AS4.PRE[as4Key(p.name)]={n:p.name,g:p.group,about:p.about||'',play:p.play||'',key:m?+m[1]:48,set:p.set}}}
as4Params=function(k){const o={};for(const id in AS4.p)o[id]=AS4.p[id][2];Object.assign(o,AS4.sw,AS4.init,JSON.parse(JSON.stringify(AS4J.defaults||{})),{b:{}});
  const P=AS4.PRE[k];if(P&&P.set)Object.assign(o,JSON.parse(JSON.stringify(P.set)));if(!o.b||typeof o.b!=='object')o.b={};return o};
try{IPRE.acen=[AS4.PRE,as4Params];if(PRESETS.acen)Object.assign(PRESETS.acen,as4Params('init'),{ipk:'init'})}catch(e){console.warn('task AS4 C4',e)}
/* the preset menu: AS1's groups, each preset's plain words as its tooltip */
function as4PreMenu(I){const G=[];for(const k in AS4.PRE){const g=AS4.PRE[k].g||'Basics';let x=G.find(y=>y[0]===g);if(!x)G.push(x=[g,[]]);x[1].push(k)}
  return G.map(([g,ks])=>`<optgroup label="${esc(g)}">${ks.map(k=>{const p=AS4.PRE[k];return`<option value="${k}"${k===I.ipk?' selected':''} title="${esc((p.about||'')+(p.play?' Test: '+p.play+'.':''))}">${esc(p.n)}</option>`}).join('')}</optgroup>`).join('')}
/* the preview key and the strip: Preview in both views, Render there too in the cockpit (the plain panel has it under Global) */
function as4HearBtn(){return`<button class="smtg as4hear" data-as4h="1" title="${esc(AS4P.tip.hear)}" aria-label="Preview: hold to hear the test note">Preview</button>`}
{const _b=as4cBar;as4cBar=function(cock){const h=_b(cock),add=as4HearBtn()+(cock?`<button class="smtg" data-as4b="render" title="${esc(AS4P.tip.render+' '+as4Eng())}">Render</button>`:'');
  const i=h.indexOf('</div>',h.indexOf('class="as4seg"'))+6;return h.slice(0,i)+add+h.slice(i)}}
{const _p=as4Panel;as4Panel=function(t,I){let h=_p(t,I);h=h.replace(/(<select data-s="ipre"[^>]*>)[\s\S]*?(<\/select>)/,(m,a,b)=>a+as4PreMenu(I)+b);
  if(as4cView()==='plain')h=h.replace('<div class="as4d0">','<div class="as4d0" data-as4drop="1">');return h}}
const AS4R={busy:false,n:0,last:null,hear:null};
function as4PrevKey(I){const p=AS4.PRE[I&&I.ipk];return clamp(p&&p.key||48,0,127)}
function as4HearOn(t){as4HearOff();if(!as4OK(t&&t.inst))return false;if(!as4Native()){as4WebNote();return false}
  try{AS4R.hear=voiceOn(t,as4PrevKey(t.inst),.85)}catch(e){AS4R.hear=null}return!!AS4R.hear}
function as4HearOff(){const h=AS4R.hear;AS4R.hear=null;try{if(h&&h.off)h.off()}catch(e){}try{const b=fxin.querySelector('[data-as4h].on');if(b)b.classList.remove('on')}catch(e){}}
/* Render: 421Thalamus plays the preset's test note into a buffer (held, or the Length for a one-shot), the tail is trimmed at -90 dB and
   the result goes on a new audio track under this one at the play head, as the Kick designer's Render does */
function as4HoldS(I){const L=(+I.len||90)/1000;if(+I.shot)return Math.max(.05,Math.min(8,L));return Math.max(.25,Math.min(4,(+I.aa||0)+(+I.ah||0)+(+I.ad||.4)+.3))}
function as4TailS(I){return Math.min(12,(+I.ar||.15)+(+I.space||0)/100*4+((+I.echo||0)>0?2.5:0)+((+I.a2||-90)>-89.95?(+I.lring||400)/1000:0)+.5)}
function as4Trim(buf,db){const th=Math.pow(10,(db||-90)/20);let e=0;for(let c=0;c<buf.numberOfChannels;c++){const d=buf.getChannelData(c);for(let i=d.length-1;i>=e;i--)if(Math.abs(d[i])>th){e=i+1;break}}
  const n=Math.max(1,e),o=new AudioBuffer({numberOfChannels:buf.numberOfChannels,length:n,sampleRate:buf.sampleRate});for(let c=0;c<buf.numberOfChannels;c++)o.copyToChannel(buf.getChannelData(c).subarray(0,n),c);return o}
as4Render=async function(t){const I=t&&t.inst;if(!as4OK(I))return false;
  if(!as4Native()||typeof npBxRender!=='function'){try{toast(ACEN_NAME+' plays in 421Thalamus only, so Render needs it on (View > Play Through 421Thalamus).')}catch(e){}return false}
  if(AS4R.busy||(typeof NBX==='object'&&NBX.busy)){try{toast(ACEN_NAME+': 421Thalamus is still rendering.')}catch(e){}return false}
  AS4R.busy=true;try{const spb=60/S.bpm,hold=as4HoldS(I),Lb=hold/spb,tail=as4TailS(I),sr=typeof ctx==='object'&&ctx?ctx.sampleRate:48000,key=as4PrevKey(I);
    try{toast(ACEN_NAME+': rendering the one-shot in 421Thalamus…')}catch(e){}
    const x=Object.assign({},t,{clips:[mkClip({start:0,len:Lb,name:ACEN_NAME,notes:[{p:key,s:0,l:Lb,v:.85}]})],fx:[],vol:1,pan:0,mute:false,solo:false});
    const raw=await npBxRender(x,0,Lb,tail,sr),buf=as4Trim(raw,-90);if(buf.length<=1)throw new Error('the render came back silent');
    const id=addBuf(buf);try{pushUndo()}catch(e){}const pn=AS4.PRE[I.ipk],nm=ACEN_NAME+' '+(pn?pn.n:'render'),at=Math.max(0,Math.floor(+pos||0));
    const nt=mkTrack('audio',null,nm,t.color);nt.clips.push(mkClip({start:at,len:buf.duration/spb,name:nm,buf:id,dur:buf.duration,gain:0,fi:0,fo:0}));
    S.tracks.splice(S.tracks.indexOf(t)+1,0,nt);changed(true);AS4R.n++;AS4R.last={id:nt.id,frames:buf.length,raw:raw.length,hold,tail,key};
    try{toast(ACEN_NAME+' rendered: '+buf.duration.toFixed(2)+' s on the new track '+nm+'.',{track:nt.id})}catch(e){}return nt}
  catch(e){console.warn(ACEN_NAME+' render',e);try{toast(ACEN_NAME+' could not render: '+((e&&e.message)||'no answer from 421Thalamus')+'.')}catch(x){}return false}
  finally{AS4R.busy=false}};
try{if(typeof PRESETS==='object'&&PRESETS.acen){
  /* Preview: held with the mouse, or with Enter or Space on the button */
  fxin.addEventListener('pointerdown',e=>{const b=e.target.closest&&e.target.closest('[data-as4h]');if(!b||e.button)return;const t=curT();if(!t||!as4OK(t.inst))return;e.preventDefault();
    if(as4HearOn(t))b.classList.add('on');const up=()=>{removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);as4HearOff()};addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true)},true);
  fxin.addEventListener('keydown',e=>{const b=e.target.closest&&e.target.closest('[data-as4h]');if(!b||(e.key!=='Enter'&&e.key!==' '))return;e.preventDefault();e.stopPropagation();if(e.repeat||AS4R.hear)return;
    const t=curT();if(t&&as4HearOn(t))b.classList.add('on')},true);
  fxin.addEventListener('keyup',e=>{if(e.target.closest&&e.target.closest('[data-as4h]')&&(e.key==='Enter'||e.key===' ')){e.preventDefault();as4HearOff()}},true);
  fxin.addEventListener('click',e=>{if(e.target.closest&&e.target.closest('[data-as4h]'))e.stopImmediatePropagation()},true);
  addEventListener('blur',()=>{if(AS4R.hear)as4HearOff()});
  /* a sample dropped anywhere on the plain panel becomes the isotope (the cockpit's reactor takes drops itself) */
  const isA=e=>{const d=e.dataTransfer;if(!d)return false;if(d.files&&d.files.length)return/^audio\/|\.(wav|aiff?|mp3|flac|ogg|m4a)$/i.test(d.files[0].type||d.files[0].name||'');return Array.from(d.types||[]).includes('Files')};
  fxin.addEventListener('dragover',e=>{const z=e.target.closest&&e.target.closest('[data-as4drop]');if(!z||!isA(e))return;e.preventDefault();z.classList.add('as4over')},true);
  fxin.addEventListener('dragleave',e=>{const z=e.target.closest&&e.target.closest('[data-as4drop]');if(z&&!z.contains(e.relatedTarget))z.classList.remove('as4over')},true);
  fxin.addEventListener('drop',e=>{const z=e.target.closest&&e.target.closest('[data-as4drop]');if(!z)return;z.classList.remove('as4over');const f=e.dataTransfer&&e.dataTransfer.files&&e.dataTransfer.files[0];if(!f)return;
    e.preventDefault();e.stopImmediatePropagation();const t=curT();if(t&&as4OK(t.inst))as4File(t,f)},true);
  XT_CMD_DYN.set('inst.acen.render',{id:'inst.acen.render',g:'fx',l:ACEN_NAME+': render the test note to a new audio track',run:()=>{const t=as4Cur();if(t)as4Render(t);return!!t}});
  XT_CMD_DYN.set('inst.acen.preview',{id:'inst.acen.preview',g:'fx',l:ACEN_NAME+': play the test note for a second',run:()=>{const t=as4Cur();if(!t||!as4HearOn(t))return false;setTimeout(as4HearOff,1000);return true}});XT_CMD.n=-1;
}}catch(e){console.warn('Fortuan 4:2:1 '+ACEN_NAME+' C4',e)}
{const st=document.createElement('style');st.textContent=`.as4d [data-as4h].on{background:color-mix(in srgb,#63ccff 40%,transparent)}
.as4d .as4d0.as4over{outline:2px dashed #63ccff;outline-offset:-2px;border-radius:8px}`;document.head.appendChild(st)}
window.AS4_HOOKS=Object.assign(window.AS4_HOOKS||{},{render:as4Render,hearOn:as4HearOn,hearOff:as4HearOff,rstat:()=>({n:AS4R.n,last:AS4R.last,busy:AS4R.busy,hear:!!AS4R.hear})});
