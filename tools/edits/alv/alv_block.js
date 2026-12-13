/* task ALV (13 Dec 2026): the live value line on every automation lane. Ilja liked how a parameter lane's flat line went up and down with a sine
   envelope while playing and ran on to the end of the song. Now every lane (parameter lanes, clip envelopes, envelopes on parameter lanes) shows
   the value at the playhead as a faint hairline in the lane's colour across the whole lane, with a tiny dot on the playhead.
   ALV 2 (Ilja, 13 Dec): hairline (one screen pixel), very faint so it reads as behind the automation lines, both ways, very CPU and GPU friendly.
   Playing: parameter lanes show the knob's real value (automation, envelopes and modulators), clip lanes the envelope at the playhead.
   Stopped: the value is read from the lane at the playhead, so moving or scrubbing the playhead moves the lines at once.
   CPU: no loop, no canvas. The lines are small DOM strips inside the playhead layer (#arrPhW), updated from arrPH, which already runs when the
   playhead moves or the arrangement is drawn (zero cost while nothing moves). While playing the strip box glides with the shared playhead
   glide (pxGlide); the lines never move sideways, only their heights are set from script, at most 30 times a second while playing. Off: UI.alv=false, Lightest (body.fxmin), Live mode from
   Very strong (CPU saving 80+). */
const ALV={el:null,dt:null,ls:[],L:[],t:0,on:false,x:'',G:{a:null,el:null,n0:0,t0:0,v:0,key:'',end:0,starts:0,keep:0,rt:[],hold:0,why:'',log:null},n:{set:0,skip:0}};
function alvOn(){if(UI.alv===false)return false;if(document.body.classList.contains('fxmin'))return false;try{if(lvmLive()&&lvmLv()>=80)return false}catch(e){}return true}
function alvMake(){if(!PHL.w)return null;if(ALV.el&&ALV.el.parentNode===PHL.w&&ALV.dt&&ALV.dt.parentNode===PHL.w)return ALV.el;
  if(!document.getElementById('alvCss')){const s=document.createElement('style');s.id='alvCss';
    s.textContent='#alvW,#alvD{position:absolute;left:0;top:0;width:0;height:0;pointer-events:none}#alvW i{position:absolute;left:0;top:0;height:var(--alvH,1px);opacity:.26}#alvD b{position:absolute;left:-1.5px;top:-1.5px;width:3px;height:3px;border-radius:50%;opacity:.55}#alvD.alvNd{display:none}';
    document.head.appendChild(s)}
  for(const e of [ALV.el,ALV.dt])if(e)e.remove();
  const d=document.createElement('div');d.id='alvW';d.setAttribute('aria-hidden','true');const t=document.createElement('div');t.id='alvD';t.setAttribute('aria-hidden','true');
  PHL.w.insertBefore(t,PHL.w.firstChild);PHL.w.insertBefore(d,PHL.w.firstChild);ALV.el=d;ALV.dt=t;ALV.ls=[];ALV.x='';ALV.lx='';return d}
/* the value of lane k of track t at beat b (0..1), or null where the lane has nothing to say (a clip lane outside its clips) */
function alvClipVal(t,k,b){let v=null;for(const c of tlDraw(t,k)){const pts=c.env&&c.env[k];if(!pts||!pts.length||(c.envOff&&c.envOff[k]))continue;let lb=b-c.start;if(lb<0||lb>c.len)continue;
    const BX=tlBox(c,k);if(!BX||lb<BX.s-1e-6||lb>BX.e+1e-6)continue;const Lp=c.envLoop&&+c.envLoop[k];if(Lp>0&&Lp<c.len)lb=lb%Lp;v=envAt(pts,lb,.5)}return v}
function alvVal(t,k,b,live){if(k.startsWith('p:')){const id=k.slice(2),e=PAREG.get(id);
    if(live&&e){try{return e.spec.n(e.get())}catch(er){}}
    const ek=lfEk(t,k);if(ek){const v=alvClipVal(t,ek,b);if(v!=null)return v}
    let d=.5;try{if(e)d=e.spec.n(e.get())}catch(er){}return envAt((S.pauto||{})[id],b,d)}
  return alvClipVal(t,k,b)}
/* the visible lanes, collected on a full drawing (g given) and reused while only the playhead moves */
function alvLanes(h){const L=[];for(let i=0;i<S.tracks.length;i++){const t=S.tracks[i];if(!t.lanes||!t.lanes.length||HIDT.has(t))continue;
    t.lanes.forEach((k,j)=>{if(typeof k!=='string'||k==='+'||k.startsWith('tk:'))return;const top=AY+TRY[i]+lgzTh(i)+j*LH-V.y;if(top+LH<AY||top>h)return;
      let col='#9aa0aa';try{const LI=laneInfo(k);if(!LI)return;col=LI.off?'#8a8d96':LI.col}catch(e){return}const dd=tlD(k);L.push({t,k,top,dd,col})})}
  return L}
function alvHide(){for(const e of [ALV.el,ALV.dt])if(e&&e.style.display!=='none')e.style.display='none';pxGlideStop(ALV.G)}
function alvSync(g,w,h){if(!alvOn()||OVW.on||OVW.a||!PHL.w||PHL.w.style.display==='none'){alvHide();return}
  const now=performance.now(),pl=play.on&&!play.counting;if(!g&&pl&&now-ALV.t<32)return;ALV.t=now;
  if(g||!ALV.on){ALV.L=alvLanes(h);ALV.on=true}
  const L=ALV.L;if(!L.length){alvHide();return}
  const d=alvMake();if(!d)return;const dt=ALV.dt,b=curDisp(),dp=(window.devicePixelRatio||1)*ZOOM,px=X0+(b-V.x)*V.ppb-(SUBAP||0);
  if(d.style.display==='none')d.style.display='';
  /* the lines: still, from the lane's left edge to the right edge; one screen pixel thick */
  const lx=X0+'|'+dp;if(lx!==ALV.lx){ALV.lx=lx;d.style.transform='translate3d('+X0+'px,0,0)';d.style.setProperty('--alvH',Math.max(.5,1/dp)+'px')}
  /* the dots: on the playhead, gliding with it while playing */
  const inV=px>=X0-1&&px<=w+2;if(!inV){if(dt.style.display!=='none')dt.style.display='none';pxGlideStop(ALV.G);ALV.x=''}
  else{if(dt.style.display==='none')dt.style.display='';const T=n=>'translate3d('+(n/dp)+'px,0,0)';let gl=false;if(pl){const v=pxPhVel()*dp;if(v)gl=pxGlide(ALV.G,dt,px*dp,(w+40)*dp,'alv|'+dp,T,v)}
    if(!gl){if(ALV.G.a)pxGlideStop(ALV.G);const ts=T(Math.round(px*dp));if(ts!==ALV.x){ALV.x=ts;dt.style.transform=ts}}else ALV.x=''}
  while(ALV.ls.length<L.length){const i=document.createElement('i'),o=document.createElement('b');d.appendChild(i);dt.appendChild(o);ALV.ls.push({e:i,o,y:'',c:'',w:'',s:''})}
  const W=Math.ceil(w-X0+2)+'px',hide=o=>{if(o.s!=='none'){o.s='none';o.e.style.display='none';o.o.style.display='none'}};
  for(let n=0;n<ALV.ls.length;n++){const o=ALV.ls[n],q=L[n];if(!q){hide(o);continue}
    let v=null;try{v=alvVal(q.t,q.k,b,pl)}catch(e){}
    if(v==null||!isFinite(v)){hide(o);continue}
    const y=q.top+3+q.dd+(1-Math.max(0,Math.min(1,v)))*(LH-6-q.dd),yr=Math.round(y*dp)/dp,ts='translate3d(0,'+yr+'px,0)';
    if(yr<AY-1||yr>h){hide(o);continue}
    if(o.s!==''){o.s='';o.e.style.display='';o.o.style.display=''}
    if(ts!==o.y){o.y=ts;o.e.style.transform=ts;o.o.style.transform=ts;ALV.n.set++}else ALV.n.skip++;
    if(o.c!==q.col){o.c=q.col;o.e.style.background=q.col;o.o.style.background=q.col}if(o.w!==W){o.w=W;o.e.style.width=W}}}
{const _ph=arrPH;arrPH=function(g,w,h){const r=_ph.apply(this,arguments);try{alvSync(g,w,h)}catch(e){if(!ALV.err){ALV.err=1;console.error('task ALV',e)}}return r}}
/* a stop, a jump of the playhead or a change of Live mode draws again, so the lines follow */
addEventListener('lvmchange',()=>{ALV.on=false;dirty=true});
window.ALV_HOOKS={stat:()=>({on:alvOn(),lanes:ALV.L.length,n:Object.assign({},ALV.n),gliding:!!ALV.G.a}),val:alvVal};
