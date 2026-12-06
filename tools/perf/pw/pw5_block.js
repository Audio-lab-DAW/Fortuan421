/* ---- v0.7xx (task PW 5): the metronome's click from 421Thalamus. Until now a click while the song plays kept the whole web engine
   awake (pwcWhy 'click'): the clicks were scheduled into the web AudioContext. With an engine whose 'caps' says click (alengine 0.74)
   the page renders its own two click sounds once (clickSound into an OfflineAudioContext at the engine's rate: the same sound),
   sends them with the beats to click on (the bar pattern, odd metres as the scheduler does, on the engine's beat line), and the engine
   adds them to what the device plays, sample exact, past the meters (as the web click goes straight to the output). The web clicks
   of the playing song are then left out and the web engine may rest with the click on. Count-in, the metronome page's preview,
   UI.pwClick===false, an older engine or 421Thalamus off: as before. ---- */
const PWCK={caps:null,busy:false,key:'',snd:'',hi:'',lo:'',g:null,live:false,at:0,was:false,sent:0,skipped:0,err:''};
function pwkCaps(){if(PWCK.caps!==null||PWCK.cb)return PWCK.caps===true;const A=nbApi();if(!A)return false;PWCK.cb=true;
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{PWCK.caps=!!(r&&r.ok&&r.click)}).catch(()=>{PWCK.caps=false}).finally(()=>{PWCK.cb=false});return false}
function pwkSr(){try{if(NBM.lines&&NBM.sr>0)return NBM.sr}catch(e){}return ctx?ctx.sampleRate:48000}
/* the beats the scheduler clicks on (schedule(): odd metres on the bar's unit, accent on the downbeat; else the 4-beat pattern) */
function pwkAt(end){const o=[],W=b=>{try{return npTmOn()?npTmW(b):b}catch(e){return b}},put=(b,l)=>o.push(W(b).toFixed(6)+':'+(l===2?2:1));
  if(!sigFlat()){let b=0;for(let k=0;k<200000&&b<end;k++){const P=barPos(b),u=4/P.sig.d,j=Math.ceil((P.inBar-1e-9)/u),bb=P.start+j*u;if(bb>=P.start+P.len-1e-9){b=P.start+P.len;continue}if(bb>=end)break;put(bb,j===0?2:1);b=bb+u*.5}}
  else{const P=pat(),N=P.length,st=4/N;for(let i=0;i*st<end&&i<200000;i++){const b=i*st,k=Math.round(((b%4)+4)%4/st)%N;if(P[k])put(b,P[k])}}
  return o.join(',')}
function pwkB64(a){const u=new Uint8Array(a.buffer,a.byteOffset,a.byteLength);let s='';for(let i=0;i<u.length;i+=0x8000)s+=String.fromCharCode.apply(null,u.subarray(i,i+0x8000));return btoa(s)}
async function pwkRender(lvl,sr){const n=Math.ceil(sr*.25),oc=new OfflineAudioContext(1,n,sr);clickSound(oc,oc.destination,0,lvl,UI.clickSnd);const b=await oc.startRendering();
  const d=b.getChannelData(0);let e=d.length;while(e>0&&Math.abs(d[e-1])<1e-7)e--;return pwkB64(d.slice(0,Math.max(1,e)))}
function pwkSend(on,key){const A=nbApi();if(!A)return;PWCK.busy=true;PWCK.live=false;const g=(UI.clickLvl??50)/100;
  (async()=>{let o={on:false};if(on){const sr=pwkSr(),sk=[UI.clickSnd,UI.clickHi,UI.clickLo,sr].join('|');
      if(sk!==PWCK.snd){PWCK.hi=await pwkRender(2,sr);PWCK.lo=await pwkRender(1,sr);PWCK.snd=sk}
      o={on:true,hi:PWCK.hi,lo:PWCK.lo,at:key.slice(key.indexOf('#')+1),gain:g}}
    const r=await A.cmd('click',o);if(!(r&&r.ok))throw new Error((r&&r.error)||'no answer');
    PWCK.key=on?key:'off';PWCK.g=on?g:PWCK.g;PWCK.sent++;PWCK.err='';if(on)PWCK.live=pwkKey()===key})().catch(e=>{PWCK.err=String(e&&e.message||e);PWCK.key='';PWCK.at=performance.now()+4000}).finally(()=>{PWCK.busy=false})}
function pwkKey(){const end=Math.ceil((Math.max(mapSongEnd(),S.loop?loopB():0,(play.on?curDisp():pos)||0)+64)/256)*256;
  return[UI.clickSnd,UI.clickHi,UI.clickLo,pwkSr()].join('|')+'#'+pwkAt(end)}
function pwkTick(){try{if(!NBE.on||!NBE.ready){PWCK.live=false;PWCK.key='';PWCK.caps=null;PWCK.g=null;return}
  const want=!!(S.click&&UI.clickPlay!==false&&UI.pwClick!==false),now=performance.now(),rise=play.on&&!PWCK.was;PWCK.was=play.on;
  if(PWCK.busy||!pwkCaps())return;
  if(!want){PWCK.live=false;if(PWCK.key&&PWCK.key!=='off')pwkSend(false);return}
  if(!rise&&now-PWCK.at<1000){const g=(UI.clickLvl??50)/100;if(PWCK.live&&g!==PWCK.g){PWCK.g=g;const A=nbApi();A&&A.cmd('click',{gain:g}).catch(()=>{})}return}
  PWCK.at=now;const k=pwkKey();if(k!==PWCK.key)pwkSend(true,k)}catch(e){PWCK.err=String(e&&e.message||e)}}
function pwkLive(){return!!(PWCK.live&&!PWCK.busy&&NBE.on&&S.click&&UI.clickPlay!==false&&UI.pwClick!==false)}
{const _cs=clickSound;clickSound=function(c,dest,w){if(c===ctx&&dest===clickOut&&play.on&&w>=play.t0-1e-3&&pwkLive()){PWCK.skipped++;return}return _cs.apply(this,arguments)}}
setInterval(pwkTick,250);
PW_HOOKS.click=()=>({caps:PWCK.caps,live:pwkLive(),sent:PWCK.sent,skipped:PWCK.skipped,err:PWCK.err});
/* ---- end task PW 5 ---- */
