/* ---- v0.7xx (task EQS S1): the Pro EQ's live spectrum from 421Thalamus. With an engine whose 'caps' says eqSpec (alengine 0.80)
   each Pro EQ goes to the engine with its page id (p._nbid); the page names the EQs whose display it draws with a spectrum
   ({"cmd":"eqspec","ids":"a,b","pre":"a"}: when that changes, and every 2 s while something is shown) and the meter line carries
   "eqs":{"<fx id>":["<post>"(,"<pre>")]}: 200 points from 10 Hz to 22 kHz, one byte each (dB = 12 - b / 2), about 30 a second
   while the EQ plays, measured as the web analysers do (4096 points, Blackman, |X| / N). vizEQ2 draws them (eqsGet, eqsAt) in
   place of its web analysers, smoothed as the analysers smooth (0.82 a frame); a shown Pro EQ no longer keeps the web engine
   awake (pwgFed). PW: the EQ no longer needs the web engine. 421Thalamus off, an older engine or UI.eqsEng===false: the web
   analysers as before. ---- */
const EQSN={caps:null,busy:false,d:new Map(),want:new Map(),key:'',at:0,lines:0,got:0,sent:0,last:null,P:200,K:199/Math.log(2200)};
const EQS_HOOKS=window.EQS_HOOKS||{};window.EQS_HOOKS=EQS_HOOKS;
function eqsCaps(){if(!(typeof NBE==='object'&&NBE.on)){EQSN.caps=null;return false}if(EQSN.caps!==null||EQSN.busy)return EQSN.caps===true;const A=nbApi();if(!A||!A.cmd)return false;EQSN.busy=true;
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{EQSN.caps=!!(r&&r.ok&&r.eqSpec)}).catch(()=>{EQSN.caps=false}).finally(()=>{EQSN.busy=false});return false}
function eqsOn(){return UI.eqsEng!==false&&eqsCaps()}
{const _p=nbFxP;nbFxP=function(f){const p=_p.apply(this,arguments);return f&&f.id!=null&&f.type==='eq'?Object.assign({},p,{_nbid:String(f.id)}):p}}
/* one curve: bytes -> dB, smoothed in magnitude as an AnalyserNode does (0.82 a 60 Hz frame = 0.67 a report) */
function eqsCurve(s,raw,lin,out,fresh){const b=atob(s),n=Math.min(raw.length,b.length);if(n<raw.length)return false;const k=fresh?0:.67;
  for(let i=0;i<n;i++){const m=Math.pow(10,(12-b.charCodeAt(i)/2)/20);lin[i]=k*lin[i]+(1-k)*m;out[i]=lin[i]>1e-7?20*Math.log10(lin[i]):-140}return true}
function eqsIn(e){if(!e.eqs||UI.eqsEng===false)return;EQSN.lines++;const now=performance.now();
  for(const id in e.eqs){const v=e.eqs[id];if(!Array.isArray(v)||typeof v[0]!=='string')continue;let D=EQSN.d.get(id);
    if(!D){const F=()=>new Float32Array(EQSN.P);D={raw:F(),lp:F(),lq:F(),post:F(),pre:F(),at:-1e9,pat:-1e9,o:{post:null,pre:null}};D.o.post=D.post;EQSN.d.set(id,D)}
    if(eqsCurve(v[0],D.raw,D.lp,D.post,now-D.at>300))D.at=now;
    if(typeof v[1]==='string'&&eqsCurve(v[1],D.raw,D.lq,D.pre,now-D.pat>300))D.pat=now}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.eqs)eqsIn(e)}catch(err){}return r}}
/* vizEQ2 asks while it draws a spectrum: the engine's curves for this EQ ({post, pre or null}) when they are fresh, else null (web analysers) */
function eqsGet(f,an){if(!f||!eqsOn())return null;const id=String(f.id),now=performance.now(),pre=an==='prepost';let w=EQSN.want.get(id);
  if(!w){EQSN.want.set(id,{at:now,pre});queueMicrotask(eqsSend)}else{if(w.pre!==pre)queueMicrotask(eqsSend);w.at=now;w.pre=pre}
  const D=EQSN.d.get(id);if(!D||now-D.at>350)return null;EQSN.got++;D.o.pre=pre&&now-D.pat<350?D.pre:null;return D.o}
/* the value at frequency fr from 200 log-spaced points (10 Hz..22 kHz), between the two nearest */
function eqsAt(a,fr){const u=Math.log(Math.max(10,fr)/10)*EQSN.K,i=Math.min(198,u|0),t=Math.min(1,u-i);return a[i]+(a[i+1]-a[i])*t}
function eqsSend(){if(!eqsOn())return;const now=performance.now(),ids=[],pre=[];
  for(const[id,w]of EQSN.want){if(now-w.at>1500){EQSN.want.delete(id);continue}ids.push(id);if(w.pre)pre.push(id)}
  ids.sort();pre.sort();const key=ids.join(',')+'|'+pre.join(',');if(key===EQSN.key&&(!ids.length||now-EQSN.at<2000))return;
  const A=nbApi();if(!A||!A.cmd)return;EQSN.key=key;EQSN.at=now;EQSN.sent++;Promise.resolve().then(()=>A.cmd('eqspec',{ids:ids.join(','),pre:pre.join(',')})).then(r=>{EQSN.last=r}).catch(()=>{})}
setInterval(()=>{try{if(EQSN.want.size||EQSN.key!=='|'&&EQSN.key)eqsSend()}catch(e){}},500);
/* pwcWhy's 'display': a Pro EQ fed by 421Thalamus no longer keeps the web engine awake */
{const _pf=pwgFed;pwgFed=function(f){if(f&&f.type==='eq')return!!eqsOn();return _pf.apply(this,arguments)}}
EQS_HOOKS.stat=()=>({caps:EQSN.caps,lines:EQSN.lines,got:EQSN.got,sent:EQSN.sent,shown:EQSN.want.size,last:EQSN.last});
/* ---- end task EQS S1 ---- */
