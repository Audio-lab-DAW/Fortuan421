/* ===== task CSL (13 Dec 2026): Slice & Rearrange, a clip device. Ilja asked for an audio clip device "with all the features",
   slices and rearranging among them. The clip is cut at its hits (+ warp markers), the beat grid or in equal parts; every slice is
   a pad in the picture: drag pads to reorder, and per pad Reverse, Repeat (x2 / x4 stutter), Mute, Pitch (semitones) and Gain.
   Randomize with a seed (same seed = same result). "To drum pads / Sampler" opens the existing Slice window (ftSlOpen) with these
   slices and keeps the order in the clip it writes. Rendered once through CDV_HOOKS.stage('slices') after Transpose: the pieces
   are laid end to end in a small worker with Beats-mode style 4 ms tails, so web and 421Thalamus play the copy at no cost.
   Data: c.cd.sl = {on, by:'hits'|'grid'|'equal', gr (beats), n (parts), p:[{i, r, x, m, st, g}], seed, amt}. Off: UI.cslX=false. ===== */
const CSL={mc:new WeakMap(),w:null,seq:0,cb:new Map(),sel:0,pv:null,drag:null,src:null,max:32};
function cslOn(){return typeof UI!=='object'||UI.cslX!==false}
function cslP(c){const d=c&&c.cd;return d&&d.sl&&d.sl.on&&!c.notes?d.sl:null}
/* cut points in clip beats, [0, ..., c.len]. Hits = the warp worker's hit times (WRPON) plus warp markers; null hits = still being found */
function cslCuts(c){const s=cslP(c)||(c.cd&&c.cd.sl)||{},O=typeof WRPON!=='undefined'?WRPON.get(c.buf):null,P=c.warp&&c.warp.on&&c.warp.pts,
    sig=c.off+'|'+c.len+'|'+S.bpm+'|'+s.by+'|'+s.gr+'|'+s.n+'|'+(P?P.length+':'+P.reduce((a,q)=>a+q.s*7.1+q.b,0):'-'),m=CSL.mc.get(c);
  if(m&&m.sig===sig&&m.O===O)return m.A;const A=cslCuts0(c,s);CSL.mc.set(c,{sig,O,A});return A}
function cslCuts0(c,s){const L=c.len,o=[];let wait=false;
  if(s.by==='equal'){const n=clamp(s.n|0||8,2,CSL.max);for(let i=1;i<n;i++)o.push(L*i/n)}
  else if(s.by==='grid'){const g=+s.gr||.5;for(let x=Math.ceil(c.off/g-1e-9)*g;x<c.off+L-1e-6;x+=g)o.push(x-c.off)}
  else{const O=typeof WRPON!=='undefined'?WRPON.get(c.buf):null;
    if(Array.isArray(O)){for(const t of O)o.push(ftSlBeat(c,t))}else{wait=true;if(cslP(c)&&typeof wrpOns==='function')wrpOns(c);const g=1;for(let x=Math.ceil(c.off/g-1e-9)*g;x<c.off+L-1e-6;x+=g)o.push(x-c.off)}
    if(c.warp&&c.warp.on&&c.warp.pts)for(const q of c.warp.pts)o.push(q.b-c.off)}
  let gap=Math.max(1/32,.03*S.bpm/60),k=o.filter(b=>b>gap&&b<L-gap).sort((a,b)=>a-b);
  for(let n=0;n<40;n++){const f=[];let last=0;for(const b of k)if(b-last>=gap){f.push(b);last=b}if(f.length<=CSL.max-1&&(!f.length||L-f[f.length-1]>=gap*.5)){k=f;break}gap*=1.25;k=f}
  const A=[0,...k.map(b=>+b.toFixed(5)),L];A.wait=wait;return A}
/* the pads in play order, fitted to n slices (edits stay with their slice number) */
function cslNorm(s,n){const p=(s.p||[]).filter(q=>q&&q.i>=0&&q.i<n),has=new Set(p.map(q=>q.i));for(let i=0;i<n;i++)if(!has.has(i))p.push({i});return p}
function cslPlain(q){return !q.r&&!(q.x>1)&&!q.m&&!q.st&&!q.g}
function cslIdent(p){return p.every((q,j)=>q.i===j&&cslPlain(q))}
function cslActive(c){const s=cslP(c);if(!s||!cslOn())return false;const A=cslCuts(c);if(A.length<3)return false;return !cslIdent(cslNorm(s,A.length-1))}
function cslKey(c){const s=cslP(c),A=cslCuts(c),p=cslNorm(s,A.length-1);return (+c.off).toFixed(5)+':'+A.join(',')+':'+p.map(q=>[q.i,q.r?1:0,q.x|0,q.m?1:0,+q.st||0,+q.g||0].join('.')).join(';')}
/* worker: lay the pieces end to end. Each piece gets a 1 ms fade in and a 4 ms tail that fades out over the next one (like Beats mode);
   a slice that simply follows the one before it is copied without a seam. */
function cslWBuild(chs,d){const C=chs.length,A=d.A,P=d.P,X=d.X||{},s0=A[0],s1=A[A.length-1],N=chs[0].length,xf=Math.max(16,Math.round(d.sr*.004)),fi=Math.max(8,Math.round(d.sr*.001));
  const out=chs.map(a=>{const o=a.slice();o.fill(0,Math.max(0,s0),Math.min(N,s1));return o});
  const plain=q=>!q.r&&!(q.x>1)&&!q.m&&!q.st&&!q.g;
  let at=s0;for(let j=0;j<P.length;j++){const q=P[j],a=A[q.i],b=A[q.i+1],Ls=b-a,gl=Math.pow(10,(+q.g||0)/20),pc=X[j];
    const nx=P[j+1],contN=nx&&plain(q)&&plain(nx)&&nx.i===q.i+1,contP=j>0&&plain(q)&&plain(P[j-1])&&P[j-1].i===q.i-1;
    if(!q.m){const rep=q.x>1?q.x|0:1,Lr=Math.max(1,Math.floor(Ls/rep));
      for(let r=0;r<rep;r++){const len=r===rep-1?Ls-Lr*(rep-1):Lr,o0=at+r*Lr,tail=contN&&r===rep-1?0:xf,fin=(r>0||!contP)&&o0>s0;
        for(let ch=0;ch<C;ch++){const x=pc?pc[ch]:chs[ch],o=out[ch],base=pc?0:a;
          for(let k=0;k<len+tail;k++){const oi=o0+k;if(oi>=s1||oi>=N)break;let v;
            if(q.r){const si=k<len?base+Ls-1-k:base-1-(k-len);v=si>=0&&si<x.length?x[si]:0}else{const si=base+k;v=si<x.length?x[si]:0}
            let w=gl;if(fin&&k<fi)w*=k/fi;if(k>=len)w*=1-(k-len)/tail;o[oi]+=v*w}}}}
    at+=Ls}
  return out}
function cslWorker(){if(CSL.w)return CSL.w;const code='onmessage=e=>{const d=e.data;let out;try{out=cslWBuild(d.chs,d)}catch(err){postMessage({id:d.id,err:String(err)});return}postMessage({id:d.id,out},out.map(o=>o.buffer))};\n'+cslWBuild.toString();
  CSL.w=new Worker(URL.createObjectURL(new Blob([code],{type:'text/javascript'})));CSL.w.onmessage=e=>{const d=e.data,f=CSL.cb.get(d.id);if(!f)return;CSL.cb.delete(d.id);f(d)};return CSL.w}
function cslCall(chs,o){return new Promise((res,rej)=>{const id=++CSL.seq;CSL.cb.set(id,d=>d.err?rej(new Error(d.err)):res(d.out));cslWorker().postMessage({...o,id,chs},chs.map(a=>a.buffer))})}
/* clip beats -> sample bounds in the audio the stage gets (the warped copy or the file, B.full beats long) */
function cslBounds(c,B,n){const A=cslCuts(c),spb=n/B.full;return A.map(b=>clamp(Math.round((c.off+b)*spb),0,n))}
CDV_HOOKS.stage('slices',{order:30,active:c=>cslActive(c),key:c=>cslKey(c),
  run:async(chs,sr,c,x)=>{const s=cslP(c),n=chs[0].length,A=cslBounds(c,x.base,n),P=cslNorm(s,A.length-1).map(q=>({i:q.i,r:!!q.r,x:q.x|0,m:!!q.m,st:+q.st||0,g:+q.g||0})),X={},xf=Math.round(sr*.004);
    for(let j=0;j<P.length;j++){const q=P[j];if(!q.st||q.m)continue;const a=A[q.i],b=Math.min(n,A[q.i+1]+xf);if(b-a<64)continue;
      const w=typeof cdvWse==='function'&&cdvWse();X[j]=await x.call('pitch',chs.map(y=>y.slice(a,b)),{sr,semis:q.st,fm:0,wse:w})}
    return cslCall(chs,{A,P,X,sr})}});
/* ---------- the device in the dock ---------- */
const CSLPRE=[['Original',p=>p.map((q,i)=>({i}))],['Backwards order',p=>p.map((q,i)=>({i:p.length-1-i}))],['Every 2nd reversed',p=>p.map((q,i)=>({i,r:i%2===1}))],
  ['Stutter fills',p=>p.map((q,i)=>({i,x:i===p.length-1?4:i%4===3?2:0}))],['Octave jumps',p=>p.map((q,i)=>({i,st:i%4===2?12:0}))],['Half the pads muted',p=>p.map((q,i)=>({i,m:i%2===1}))]];
const CSLTABS=[['slices','Slices'],['pad','Pad'],['rnd','Random']];
function cslRng(seed){let a=(seed>>>0)||1;return()=>{a|=0;a=a+0x6D2B79F5|0;let t=Math.imul(a^a>>>15,1|a);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296}}
function cslHtml(t,c){if(!cslOn())return'';const s=c.cd&&c.cd.sl;
  if(!s||!s.on)return`<div class="dev csldev off" data-d="csl" style="--c:${t.color}"><div class="devh"><span>Slice &amp; Rearrange</span><button class="tdbtn${s?'':''}" data-csla="on" title="Cut the clip at its hits into pads you can reorder, reverse, repeat and re-pitch">${s?'Switch on':'Slice it'}</button></div><p class="cdvnote">Cut this clip into slices, then drag them into a new order, reverse, stutter, mute or re-pitch each one.</p></div>`;
  const A=cslCuts(c),N=A.length-1,p=s.p=cslNorm(s,N);if(CSL.sel>=N)CSL.sel=0;const q=p[CSL.sel]||{i:0},tab=CSLTABS.find(x=>x[0]===UI.cslTab)?UI.cslTab:'slices',kn=(id,l,sp,g,st)=>ctl('kn','fx:csl:'+id,l,sp,g,st);
  const chip=(a,v,l,on,tip)=>`<button class="tdbtn${on?' on':''}" data-csl${a}="${v}"${tip?` title="${tip}"`:''}>${l}</button>`;let pane='';
  if(tab==='slices')pane=`<div class="cdvtgs"><span class="cdvlb">Cut at</span>${chip('by','hits','Hits',(s.by||'hits')==='hits','At the clip’s hits and warp markers')}${chip('by','grid','Grid',s.by==='grid','On the beat grid')}${chip('by','equal','Equal parts',s.by==='equal','In equal parts')}
      ${s.by==='grid'?`<select data-cslgr title="Grid size">${[[.25,'1/16'],[.5,'1/8'],[1,'1/4'],[2,'1/2'],[4,'1 bar']].map(([v,l])=>`<option value="${v}"${(+s.gr||.5)===v?' selected':''}>${l}</option>`).join('')}</select>`:''}${s.by==='equal'?`<select data-csln title="How many parts">${[2,3,4,6,8,12,16,24,32].map(v=>`<option${(s.n|0||8)===v?' selected':''}>${v}</option>`).join('')}</select>`:''}</div>
    <p class="cdvnote">${N} slice${N===1?'':'s'}${A.wait?' (finding the hits…)':''}. Drag pads to change the order; click a pad to hear it and edit it in Pad.</p>
    <div class="cdvtgs">${chip('a','reset','Reset order and edits',0)}${chip('a','slicer','To drum pads / Sampler…',0,'Open the Slice window with these slices: To pads or To Sampler, the clip it writes plays your order')}${chip('a','off','Switch off',0,'Hear the clip as it was (your slices are kept)')}</div>`;
  else if(tab==='pad')pane=`<p class="cdvnote">Pad ${CSL.sel+1}: slice ${q.i+1} of ${N}</p><div class="fxk">${kn('st','Pitch',specD([-24,24,0,'st']),()=>(p[CSL.sel]||{}).st||0,v=>cslSet('st',Math.round(v)))}${kn('g','Gain',specD([-24,12,0,'dB']),()=>(p[CSL.sel]||{}).g||0,v=>cslSet('g',Math.round(v*2)/2))}</div>
    <div class="cdvtgs">${chip('t','r','Reverse',q.r,'Play this slice backwards')}${chip('x','1','x1',!(q.x>1),'Play once')}${chip('x','2','x2',q.x===2,'Stutter: the first half twice')}${chip('x','4','x4',q.x===4,'Stutter: the first quarter four times')}${chip('t','m','Mute',q.m,'Silence this pad')}${chip('a','padreset','Reset pad',0)}</div>`;
  else pane=`<div class="fxk">${ctl('kn','fx:csl:amt','Amount',specD([0,100,50,'%']),()=>Math.round((s.amt??.5)*100),v=>{s.amt=clamp(v/100,0,1);changed(false)})}<label class="csls" title="Same seed, same result">Seed <input type="number" min="1" max="99999" value="${s.seed||1}" data-cslseed></label></div>
    <div class="cdvtgs">${chip('a','shuffle','Shuffle',0,'A new order (Amount = how many pads move)')}${chip('a','chaos','Randomize',0,'New order plus reverses, stutters, octaves and mutes')}${chip('a','reset','Reset',0)}</div><p class="cdvnote">Each press uses the seed, then moves it on by one. Type a seed to get a result back.</p>`;
  const pre=`<label class="cdvpre">Preset <select data-cslpre><option value="">${esc(cslPreName(p))}</option>${CSLPRE.map(([nm],i)=>`<option value="${i}">${esc(nm)}</option>`).join('')}</select></label>`;
  const tabs=`<div class="acxTabs cdvtabs" role="tablist" aria-label="Slice and Rearrange">${CSLTABS.map(([k,nm])=>`<button class="acxT${k===tab?' on':''}" role="tab" aria-selected="${k===tab}" data-csltab="${k}">${nm}</button>`).join('')}</div>`;
  return`<div class="dev csldev" data-d="csl" style="--c:${t.color}"><div class="devh"><span>Slice &amp; Rearrange</span></div><div class="devb cdvb"><div class="cslpic"><canvas class="cslcv" title="Pads in play order. Click to hear and pick one, drag to move it, Alt-click mutes it."></canvas></div><div class="cdvside"><div class="cdvtop">${pre}${tabs}</div><div class="cdvpane">${pane}</div></div></div></div>`}
function cslPreName(p){const n=p.length;for(const[nm,f]of CSLPRE){const r=f(p);if(r.every((a,j)=>a.i===p[j].i&&!!a.r===!!p[j].r&&(a.x|0)===(p[j].x|0)&&!!a.m===!!p[j].m&&(a.st||0)===(p[j].st||0)&&!p[j].g))return nm}return n?'Custom':'Original'}
function cslCur(){const f=CDV.shown&&findClip(CDV.shown);if(!f)return null;const s=cslP(f.c);return s?{t:f.t,c:f.c,s}:null}
function cslSet(k,v){const o=cslCur();if(!o)return;const q=o.s.p[CSL.sel];if(!q)return;if(v)q[k]=v;else delete q[k];changed(false);cslPaint()}
function cslEdit(fn,re){const o=cslCur();if(!o)return;pushUndo();fn(o.s,o.c);changed(false);if(re!==false)renderFx();else cslPaint()}
function cslRand(s,mode){const r=cslRng(s.seed||1),a=s.amt??.5,p=s.p.map(q=>({...q}));const n=p.length;
  for(let j=n-1;j>0;j--){if(r()>a)continue;const k=Math.floor(r()*(j+1));[p[j],p[k]]=[p[k],p[j]]}
  if(mode==='chaos')p.forEach((q,j)=>{q.r=r()<a*.3||undefined;q.x=r()<a*.25?(r()<.6?2:4):undefined;q.st=r()<a*.15?[-12,-5,7,12][Math.floor(r()*4)]:undefined;q.m=j>0&&r()<a*.12||undefined;for(const k in q)if(q[k]===undefined)delete q[k]});
  s.p=p;s.seed=((s.seed||1)%99999)+1}
function cslWire(t,c,el){const cv=el.querySelector('.cslcv');CSL.pv=null;if(cv)cslPaint()}
/* the picture: one pad per slice in play order, the slice's waveform in it (reversed when reversed), badges for repeat/pitch/mute. Drawn on change only. */
/* look (design picks, 13 Dec): top strip ORIGINAL (slices numbered), main row PLAYS AS (tile width = slice length, shade by the original index),
   selected tile lifted 6 px with a 2 px white outline, muted = dashed outline, reversed = mirrored wave + ◀, pitched +n, repeat = white bracket + ×n,
   dotted line from the selected slice's original place to its new place. */
function cslRects(c,p,A,W){const n=p.length,pad=6,gap=2,tot=p.reduce((a,q)=>a+(A[q.i+1]-A[q.i]),0)||1,k=(W-2*pad-gap*(n-1))/tot,R=[];let x=pad;for(const q of p){const w=Math.max(3,(A[q.i+1]-A[q.i])*k);R.push({x,w});x+=w+gap}
  const O=[];x=pad;const k2=(W-2*pad-gap*(n-1))/(A[A.length-1]||1);for(let i=0;i<n;i++){const w=Math.max(3,(A[i+1]-A[i])*k2);O.push({x,w});x+=w+gap}return{R,O}}
const cslShade=i=>`hsl(${42-1.2*i},${Math.max(20,88-2*i)}%,${Math.max(30,74-2.6*i)}%)`;
function cslWave(g,B,c,P,PN,b0,b1,x,y,w,h,rev,ga){if(w<2)return;const m=y+h/2,hh=Math.max(1,h/2-2);g.fillStyle='rgba(10,12,19,.72)';
  for(let px=0;px<w;px++){let u=px/w;if(rev)u=1-u;const a=Math.floor(b0+(b1-b0)*u),e=Math.max(a+1,Math.floor(b0+(b1-b0)*(u+1/w)));let mn=0,mx=0;for(let z=Math.max(0,a);z<Math.min(PN,e);z++){if(P[2*z]<mn)mn=P[2*z];if(P[2*z+1]>mx)mx=P[2*z+1]}
    const up=Math.min(hh,mx*hh*ga),dn=Math.min(hh,-mn*hh*ga);g.fillRect(x+px,m-up,1,Math.max(1,up+dn))}}
function cslPaint(){const cv=fxin.querySelector('.cslcv');const o=cslCur();if(!cv||!o)return;const{c,s}=o,A=cslCuts(c),p=s.p=cslNorm(s,A.length-1),B=cdvBase(c),N=p.length;
  const W=cv.clientWidth,H=cv.clientHeight,k=[JSON.stringify(p),A.join(','),CSL.sel,W,H,B&&B.buf.length,CSL.drag&&CSL.drag.on?CSL.drag.j+':'+CSL.drag.to:''].join('|');if(CSL.pv===k||W<4||H<4)return;CSL.pv=k;
  const dpr=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1);cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,H);
  const{R,O}=cslRects(c,p,A,W),P=B&&B.peaks,PN=P?P.length/2:0,full=B&&B.full,oy=16,oh=22,my=oh+oy+30,mh=Math.max(20,H-my-8),dr=CSL.drag&&CSL.drag.on,dj=dr?CSL.drag.j:-1;g.textBaseline='alphabetic';
  g.fillStyle='rgba(255,255,255,.4)';g.font='700 8.5px system-ui,sans-serif';g.fillText('ORIGINAL',6,oy-5);g.fillText('PLAYS AS',6,my-12);
  const rr=(x,y,w,h)=>{g.beginPath();g.roundRect(x,y,w,h,5)};
  for(let i=0;i<N;i++){const r=O[i];g.globalAlpha=.85;g.fillStyle=cslShade(i);rr(r.x,oy,r.w,oh);g.fill();if(P&&full>0)cslWave(g,B,c,P,PN,(c.off+A[i])/full*PN,(c.off+A[i+1])/full*PN,r.x,oy,r.w,oh,false,1);
    g.globalAlpha=1;if(r.w>=12){g.fillStyle='rgba(10,12,19,.8)';g.font='700 9px system-ui,sans-serif';g.fillText(String(i+1),r.x+3,oy+oh-4)}}
  const order=p.map((q,j)=>j);if(dr&&CSL.drag.to!==dj){order.splice(dj,1);order.splice(CSL.drag.to,0,dj)}
  const sel=CSL.sel;
  if(sel>=0&&sel<N&&!(p[sel].m)){const q=p[sel],a=O[q.i],b=R[sel];g.strokeStyle='rgba(255,255,255,.6)';g.lineWidth=1;g.setLineDash([2,3]);g.beginPath();g.moveTo(a.x+a.w/2,oy+oh);g.lineTo(b.x+b.w/2,my-6);g.stroke();g.setLineDash([])}
  p.forEach((q,j)=>{const r=R[j],on=j===sel,ly=on?my:my+6,hh=mh-(on?0:6),ga=Math.pow(10,(+q.g||0)/20);g.globalAlpha=dr&&dj===j?.45:1;
    if(q.m){g.strokeStyle='rgba(255,255,255,.55)';g.lineWidth=1;g.setLineDash([3,3]);rr(r.x+.5,ly+.5,r.w-1,hh-1);g.stroke();g.setLineDash([]);if(r.w>=12){g.fillStyle='rgba(255,255,255,.7)';g.font='700 9px system-ui,sans-serif';g.fillText('M',r.x+4,ly+hh/2+3)}}
    else{g.fillStyle=cslShade(q.i);rr(r.x,ly,r.w,hh);g.fill();if(P&&full>0)cslWave(g,B,c,P,PN,(c.off+A[q.i])/full*PN,(c.off+A[q.i+1])/full*PN,r.x,ly,r.w,hh,!!q.r,ga);
      if(r.w>=14){g.fillStyle='rgba(10,12,19,.85)';g.font='700 9px system-ui,sans-serif';const bd=[];if(q.r)bd.push('◀');if(q.st)bd.push((q.st>0?'+':'')+q.st);if(q.g)bd.push((q.g>0?'+':'')+q.g+'dB');if(bd.length)g.fillText(bd.join(' '),r.x+3,ly+hh-4)}
      if(q.x>1){g.strokeStyle='#fff';g.lineWidth=1.4;g.beginPath();g.moveTo(r.x,ly-4);g.lineTo(r.x,ly-8);g.lineTo(r.x+r.w,ly-8);g.lineTo(r.x+r.w,ly-4);g.stroke();g.fillStyle='#fff';g.font='700 9px system-ui,sans-serif';g.fillText('×'+q.x,r.x+r.w/2-7,ly-11)}}
    if(on){g.strokeStyle='#fff';g.lineWidth=2;rr(r.x+1,ly+1,Math.max(1,r.w-2),hh-2);g.stroke()}
    else if(dr&&CSL.drag.to===j){g.strokeStyle='rgba(255,255,255,.8)';g.lineWidth=1.5;rr(r.x+.5,ly+.5,r.w-1,hh-1);g.stroke()}g.globalAlpha=1})}
function cslPadAt(cv,x,y,N){const o=cslCur();if(!o||y<16+22+30-12)return -1;const A=cslCuts(o.c),p=o.s.p,{R}=cslRects(o.c,p,A,cv.clientWidth);for(let j=0;j<R.length&&j<N;j++)if(x>=R[j].x-1&&x<=R[j].x+R[j].w+1)return j;
  let b=-1,d=1e9;R.forEach((r,j)=>{const e=Math.abs(x-(r.x+r.w/2));if(e<d){d=e;b=j}});return d<8?b:-1}
/* hear one pad: the rendered clip from where that pad starts (or the plain slice while the render is still being made) */
function cslHear(c,s,j){try{const A=cslCuts(c),p=s.p,V=srcView(c);if(!V||!V.full)return;ensureCtx();if(ctx.state!=='running')ctx.resume();if(CSL.src){try{CSL.src.stop()}catch(e){}CSL.src=null}
  let b0=0;for(let k=0;k<j;k++)b0+=A[p[k].i+1]-A[p[k].i];const len=A[p[j].i+1]-A[p[j].i],sec=V.buf.duration/V.full,st=(c.off+b0)*sec,du=len*sec;
  const src=ctx.createBufferSource(),gn=ctx.createGain(),w=ctx.currentTime+.005;src.buffer=V.buf;gn.gain.setValueAtTime(.85,w);gn.gain.setValueAtTime(.85,w+Math.max(.004,du-.006));gn.gain.linearRampToValueAtTime(0,w+du);src.connect(gn);gn.connect(prevIn||ctx.destination);src.start(w,st,du+.01);CSL.src=src;src.onended=()=>{if(CSL.src===src)CSL.src=null}}catch(e){}}
fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('.cslcv');if(!cv)return;const o=cslCur();if(!o)return;const N=o.s.p.length,j=cslPadAt(cv,e.offsetX,e.offsetY,N);if(j<0)return;
  e.preventDefault();e.stopPropagation();if(e.altKey){CSL.sel=j;cslEdit(s=>{const q=s.p[j];if(q.m)delete q.m;else q.m=true});return}
  CSL.drag={j,to:j,x:e.offsetX,y:e.offsetY,on:false};cv.setPointerCapture(e.pointerId);
  const mv=ev=>{const D=CSL.drag;if(!D)return;if(!D.on&&Math.hypot(ev.offsetX-D.x,ev.offsetY-D.y)>6)D.on=true;if(D.on){const k=cslPadAt(cv,ev.offsetX,ev.offsetY,N);if(k>=0&&k!==D.to){D.to=k;cslPaint()}}};
  const up=()=>{cv.removeEventListener('pointermove',mv);cv.removeEventListener('pointerup',up);cv.removeEventListener('pointercancel',up);const D=CSL.drag;CSL.drag=null;if(!D)return;
    if(D.on&&D.to!==D.j){CSL.sel=D.to;cslEdit(s=>{const[q]=s.p.splice(D.j,1);s.p.splice(D.to,0,q)})}else{CSL.sel=D.j;CSL.pv=null;if(UI.cslTab==='pad')renderFx();else cslPaint();const f=cslCur();if(f)cslHear(f.c,f.s,D.j)}};
  cv.addEventListener('pointermove',mv);cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up)},true);
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('button');if(!b||!b.closest('.csldev'))return;const f=CDV.shown&&findClip(CDV.shown);if(!f)return;const c=f.c,D=b.dataset;e.stopPropagation();
  if(D.csltab){UI.cslTab=D.csltab;saveUI();renderFx();return}
  if(D.csla==='on'){pushUndo();const d=c.cd=c.cd||{};d.sl=d.sl||{by:'hits',gr:.5,n:8,p:[],seed:1,amt:.5};d.sl.on=true;CSL.sel=0;changed(false);renderFx();return}
  if(D.csla==='off'){cslEdit(s=>{s.on=false});return}
  if(D.csla==='reset'){cslEdit(s=>{s.p=[]});return}
  if(D.csla==='padreset'){cslEdit(s=>{const q=s.p[CSL.sel];if(q)s.p[CSL.sel]={i:q.i}});return}
  if(D.csla==='shuffle'||D.csla==='chaos'){cslEdit(s=>cslRand(s,D.csla));return}
  if(D.csla==='slicer'){cslToSlicer(f.t,c);return}
  if(D.cslby){cslEdit(s=>{s.by=D.cslby});return}
  if(D.cslt){cslEdit(s=>{const q=s.p[CSL.sel];if(!q)return;if(q[D.cslt])delete q[D.cslt];else q[D.cslt]=true});return}
  if(D.cslx){cslEdit(s=>{const q=s.p[CSL.sel];if(!q)return;const v=+D.cslx;if(v>1)q.x=v;else delete q.x});return}},true);
fxin.addEventListener('change',e=>{const el=e.target;if(!el.closest||!el.closest('.csldev'))return;const o=cslCur();if(!o)return;e.stopPropagation();
  if(el.dataset.cslgr!=null){cslEdit(s=>{s.gr=+el.value});return}if(el.dataset.csln!=null){cslEdit(s=>{s.n=+el.value});return}
  if(el.dataset.cslseed!=null){o.s.seed=clamp(Math.round(+el.value)||1,1,99999);changed(false);return}
  if(el.dataset.cslpre!=null&&el.value!==''){const P=CSLPRE[+el.value];if(P)cslEdit(s=>{s.p=P[1](s.p)});}},true);
/* "To drum pads / Sampler": the existing Slice window, opened with these slices; the clip it writes plays the pads' order */
function cslToSlicer(t,c){if(typeof ftSlOpen!=='function'||!ftSlOpen(t,c))return;const s=cslP(c);if(!s)return;const A=cslCuts(c),F=FTSL;
  F.pts=[F.r0,...A.slice(1,-1).map(b=>ftSlSec(c,c.off+b)).filter(x=>x>F.r0+.005&&x<F.r1-.005)];F.csl={c,A,P:cslNorm(s,A.length-1).map(q=>({...q})),n:F.pts.length};
  F.msg='Slices from Slice & Rearrange. The clip it writes plays your order'+(s.p.some(q=>q.r||q.st||q.g)?' (reverse, pitch and gain stay in the audio clip).':'.');ftSlPaint()}
{const _mk=ftSlMake;ftSlMake=function(kind,o){const r=_mk.apply(this,arguments);try{const F=FTSL,X=F.csl;F.csl=null;
  if(r&&r.clip&&X&&X.c===F.c&&X.n===F.pts.length&&cslOn()){const lim=kind==='pads'?16:64,N=[];let b=0;
    for(const q of X.P){const len=X.A[q.i+1]-X.A[q.i];if(!q.m&&q.i<lim){const rep=q.x>1?q.x:1,lr=len/rep;for(let k=0;k<rep;k++)N.push({p:ftSlNote0+q.i,s:b+k*lr,l:Math.max(.03,lr),v:.85})}b+=len}
    r.clip.notes=N;changed(true)}}catch(e){console.warn('task CSL slicer',e)}return r}}
CDV_HOOKS.device('slices',{html:(t,c)=>cslHtml(t,c),wire:(t,c,el)=>cslWire(t,c,el)});
{const _ch=changed;changed=function(){const r=_ch.apply(this,arguments);try{if(CDV.shown&&fxin.querySelector('.cslcv'))cslPaint()}catch(e){}return r}}
{const st=document.createElement('style');st.textContent=`
#fxin .csldev{min-width:1040px}#fxin .csldev.off{min-width:0;max-width:300px;opacity:1}#fxin .csldev.off .devh button{flex:none}
#fxin .cslpic{flex:0 0 620px;display:flex}#fxin .cslcv{width:620px;height:100%;min-height:150px;border-radius:8px;background:#0a0c13;display:block;cursor:pointer;touch-action:none}
#fxin .csls{display:flex;flex-direction:column;gap:4px;font-size:11px;opacity:.85}#fxin .csls input{width:76px}
#fxin .csldev .cdvtgs select{min-height:24px}`;document.head.appendChild(st)}
/* ===== end of task CSL ===== */
