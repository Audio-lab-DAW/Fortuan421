/* ===== task CDX (13 Dec 2026): gain line + Clip FX on audio clips. Ilja: "a gain line, clip effects ... all integrated
   intuitively" (clip devices, task CDV). Both plug into CDV_HOOKS only:
   - Gain line (c.cd.gl = [{x,v,c}]: x = beats from the start of the clip's audio, so trims and splits keep it on the sound;
     v = dB; c = bend to the next dot): drawn on the clip in the arrangement while "Draw on clips" is on, and in the Gain Line
     device's picture. Applied in the render (stage 85), so it costs nothing while playing. Even out phrases makes the dots.
   - Clip FX (c.cd.fx like a track's t.fx, c.cd.tail beats, c.cd.ring beats the clip was lengthened to ring out): any Fortuan
     effect, rendered once in an OfflineAudioContext (stage 80) when the page is idle; Commit bakes the clip into new audio
     and keeps everything for Uncommit (c.cdu). Copy / paste / copy to selected clips, presets.
   Off: UI.cdxX=false. Docs: docs/clip-devices.md (Gain line, Clip FX). ===== */
const CDX={edit:false,drag:null,last:null,into:null,clip:null,ext:new Map(),fake:new WeakMap(),pv:null};
function cdxOn(){return cdvOn()&&UI.cdxX!==false}
/* ---------- gain line maths ---------- */
function cdgN(db){return db>=0?.75+db/48:.75*Math.exp(db/14)}
function cdgDb(n){return clamp(n>=.75?(n-.75)*48:14*Math.log(Math.max(n,1e-4)/.75),-60,12)}
function cdgBend(u,k){return k?Math.pow(u,Math.pow(4,-k)):u}
function cdgAt(gl,b){if(!gl||!gl.length)return 0;if(b<=gl[0].x)return gl[0].v;const n=gl.length;if(b>=gl[n-1].x)return gl[n-1].v;
  let lo=0,hi=n-1;while(hi-lo>1){const m=(lo+hi)>>1;if(gl[m].x<=b)lo=m;else hi=m}const a=gl[lo],z=gl[hi],w=z.x-a.x;return w>0?a.v+(z.v-a.v)*cdgBend((b-a.x)/w,a.c):z.v}
function cdgHas(c){const d=c&&c.cd,g=d&&d.gl;return !!(g&&g.length&&g.some(p=>Math.abs(p.v)>.005))}
function cdgSort(gl){gl.sort((a,b)=>a.x-b.x);for(let i=gl.length-1;i>0;i--)if(Math.abs(gl[i].x-gl[i-1].x)<1e-6)gl.splice(i-1,1);return gl}
/* the render: dB per 64-sample block, linear gain in between (cheap, no clicks) */
function cdgApply(chs,c,B){const gl=c.cd.gl,n=chs[0].length,spb=B.buf.length/B.full,K=64;let gp=Math.pow(10,cdgAt(gl,0)/20);
  for(let i0=0;i0<n;i0+=K){const i1=Math.min(n,i0+K),g1=Math.pow(10,cdgAt(gl,i1/spb)/20),dg=(g1-gp)/(i1-i0);for(const a of chs){let g=gp;for(let i=i0;i<i1;i++){a[i]*=g;g+=dg}}gp=g1}return chs}
CDV_HOOKS.stage('gainline',{order:85,active:c=>cdxOn()&&cdgHas(c),key:c=>{const B=cdvBase(c);return JSON.stringify(c.cd.gl)+'@'+(B?(+B.full).toFixed(5)+':'+B.buf.length:0)},run:(chs,sr,c,x)=>cdgApply(chs,c,x.base)});
/* ---------- Clip FX render ---------- */
function cdfList(c){const d=c&&c.cd;return d&&Array.isArray(d.fx)?d.fx:[]}
function cdfHas(c){return cdfList(c).some(f=>f&&f.on&&FXDEF[f.type])}
function cdfOk(type){const D=FXDEF[type];return !!D&&!D.midi&&type!=='side'}
const cdxIdle=()=>new Promise(r=>typeof requestIdleCallback==='function'?requestIdleCallback(()=>r(),{timeout:400}):setTimeout(r,30));
CDV_HOOKS.stage('clipfx',{order:80,active:c=>cdxOn()&&cdfHas(c),
  key:c=>JSON.stringify(cdfList(c).filter(f=>f.on).map(f=>[f.type,f.p]))+'|'+(+c.cd.tail||0)+'|'+(+c.cd.ring||0)+'|'+(+c.off).toFixed(5)+':'+(+c.len).toFixed(5)+'|'+S.bpm,
  run:(chs,sr,c,x)=>cdfRender(chs,sr,c,x.base)});
/* the used part of the clip (minus a ring-out it was lengthened by) goes through the chain; the tail rings past it */
async function cdfRender(chs,sr,c,B){await cdxIdle();const d=c.cd,nb=B.buf.length,spb=nb/B.full,ring=Math.max(0,+d.ring||0);
  const s0=clamp(Math.round(c.off*spb),0,nb),s1=clamp(Math.round((c.off+Math.max(.0625,c.len-ring))*spb),s0,nb),T=Math.max(0,Math.round((+d.tail||0)*spb)),L=s1-s0+T;if(L<=128)return chs;
  if(chs.length===1)chs=[chs[0],chs[0].slice()];
  const oc=quietMeters(new OfflineAudioContext(2,L,sr));await wlLoad(oc);
  const ab=oc.createBuffer(2,Math.max(1,s1-s0),sr);for(let i=0;i<2;i++)ab.copyToChannel(chs[i].subarray(s0,Math.max(s0+1,s1)),i);
  const src=oc.createBufferSource();src.buffer=ab;let prev=src;
  for(const f of d.fx){if(!f||!f.on||!cdfOk(f.type))continue;try{const n=mkFxNode(oc,f.type);n.set(f.p);prev.connect(n.in);prev=n.out}catch(e){console.warn('task CDX effect',f.type,e)}}
  prev.connect(oc.destination);src.start(0);const R=await oc.startRendering();
  const n2=Math.max(chs[0].length,s1+T),out=chs.map(a=>{if(a.length>=n2)return a;const y=new Float32Array(n2);y.set(a.subarray(0,Math.min(a.length,s1)));return y});
  for(let i=0;i<out.length;i++){const o=R.getChannelData(Math.min(i,R.numberOfChannels-1)),y=out[i];y.fill(0,s1,Math.min(n2,s1+T));y.set(o.subarray(0,Math.min(L,n2-s0)),s0)}
  if(n2>nb)CDX.ext.set(cdvKey(c,B),nb);return out}
/* a render that grew (the tail rings past the end of the file) keeps the same beats per sample */
{const M=CDV.buf,_set=M.set.bind(M);M.set=(k,R)=>{const n=CDX.ext.get(k);if(n&&R&&R.buf&&R.buf.length>n&&!R._cdx){R.full=R.full*R.buf.length/n;R._cdx=1}if(CDX.ext.size>64)CDX.ext.delete(CDX.ext.keys().next().value);return _set(k,R)}}
/* ---------- gain line on the clips in the arrangement ---------- */
{const _d=drawClip;drawClip=function(g,t,c,G,w){const r=_d.apply(this,arguments);try{cdgDrawClip(g,t,c,G);cdxBadge(g,t,c,G)}catch(e){}return r}}
{const _dc=drawClipC;drawClipC=function(g,t,c,G,w){const r=_dc.apply(this,arguments);try{cdxTail(g,t,c,G)}catch(e){}return r}}
/* look (design picks, 13 Dec): badge "FX n" at the right end of the name strip; the tail = dashed clip-colour outline past the clip end,
   fill fading 30 % -> 4 %, the word "tail". Drawn with the clip (badge, inside the clip cache) and after it (tail, outside the cache). */
function cdxBadge(g,t,c,G){if(!cdxOn()||c.notes||!(G.top>=9)||G.w<70)return;const n=cdfList(c).filter(f=>f&&f.on&&FXDEF[f.type]).length;if(!n)return;
  const s='FX '+n,bw=26,bh=10,x=G.x+G.w-bw-4,y=G.y+(G.top-bh)/2+.5;g.save();g.fillStyle='#17130a';g.beginPath();g.roundRect(x,y,bw,bh,3);g.fill();g.fillStyle=t.color||'#8ab4e8';g.font='700 8px system-ui,sans-serif';g.textAlign='center';g.textBaseline='middle';g.fillText(s,x+bw/2,y+bh/2+.5);g.restore()}
function cdxTail(g,t,c,G){if(!cdxOn()||c.notes||!c.cd||!(+c.cd.tail>0)||!cdfHas(c)||G.bh<12)return;const tw=c.cd.tail*V.ppb;if(tw<6)return;const ring=+c.cd.ring>0,x=ring?G.x+G.w-tw:G.x+G.w,y=G.by,h=G.bh,col=t.color||'#8ab4e8';
  const xa=Math.max(x,X0),xb=Math.min(x+tw,X0+arrW);if(xb<=xa)return;g.save();g.beginPath();g.rect(xa,y-1,xb-xa+1,h+2);g.clip();
  if(!ring){g.fillStyle=col;
    for(let i=0;i<8;i++){g.globalAlpha=.3-.26*i/7;g.fillRect(x+tw*i/8,y,tw/8+.5,h)}g.globalAlpha=1}
  g.strokeStyle=col;g.lineWidth=1;g.setLineDash([4,3]);g.beginPath();if(ring){g.moveTo(x+.5,y);g.lineTo(x+.5,y+h)}else{g.moveTo(x,y+.5);g.lineTo(x+tw-.5,y+.5);g.lineTo(x+tw-.5,y+h-.5);g.lineTo(x,y+h-.5)}g.stroke();g.setLineDash([]);
  if(tw>=26){g.fillStyle=col;g.globalAlpha=.8;g.font='600 8px system-ui,sans-serif';g.textBaseline='top';g.fillText('tail',x+4,y+3)}g.restore()}
function cdgDrawClip(g,t,c,G){if(!c||c.notes||!cdxOn())return;const gl=c.cd&&c.cd.gl,has=gl&&gl.length;if(!has&&!CDX.edit)return;if(!has&&!(c.id===selC||c.id===hovC))return;
  if(!CDX.edit&&document.body.classList.contains('fxmin'))return;const y0=G.by??G.y,h=G.bh??G.h;if(h<12||G.w<6)return;
  const xa=X0>0?Math.max(G.x,X0):G.x,xb=X0>0?Math.min(G.x+G.w,X0+arrW):G.x+G.w;if(xb<=xa)return;
  const by=b=>y0+(1-cdgN(cdgAt(gl,b)))*h;g.save();g.beginPath();g.rect(G.x,y0,G.w,h);g.clip();
  g.strokeStyle='rgba(255,255,255,.28)';g.lineWidth=1;g.setLineDash([3,4]);g.beginPath();const y0db=Math.round(y0+(1-cdgN(0))*h)+.5;g.moveTo(xa,y0db);g.lineTo(xb,y0db);g.stroke();g.setLineDash([]);
  g.lineJoin='round';g.beginPath();for(let px=xa;px<=xb+1;px+=2){const y=by(c.off+(px-G.x)/V.ppb);px===xa?g.moveTo(px,y):g.lineTo(px,y)}
  g.strokeStyle='rgba(0,0,0,.55)';g.lineWidth=3.5;g.stroke();g.strokeStyle='#fff';g.lineWidth=1.6;g.stroke();
  if(CDX.edit&&has&&(c.id===selC||c.id===hovC||(typeof SELCS!=='undefined'&&SELCS.has(c.id)))){g.globalAlpha=1;g.fillStyle='#fff';for(let i=0;i<gl.length;i++){const p=gl[i],x=G.x+(p.x-c.off)*V.ppb;if(x<xa-5||x>xb+5)continue;const sel=CDX.drag&&CDX.drag.c===c.id&&CDX.drag.i===i;g.fillStyle='#fff';g.beginPath();g.arc(x,by(p.x),sel?5:3.2,0,7);g.fill();if(sel){g.fillStyle='#17130a';g.beginPath();g.arc(x,by(p.x),2,0,7);g.fill()}}
    const D=CDX.drag;if(D&&D.c===c.id&&gl[D.i]){const p=gl[D.i],x=G.x+(p.x-c.off)*V.ppb,y=by(p.x);g.font='600 11px system-ui,sans-serif';const s=(p.v>0?'+':'')+p.v.toFixed(1)+' dB';g.fillStyle='rgba(0,0,0,.6)';g.fillRect(x+7,y-18,g.measureText(s).width+8,15);g.fillStyle='#fff';g.fillText(s,x+11,y-7)}}
  g.restore()}
/* one editor for both places: M maps beats <-> x and dB <-> y */
function cdgDown(e,c,M,pt,redraw,el){const d=c.cd=c.cd||{},gl=d.gl=Array.isArray(d.gl)?d.gl:[];const{x,y}=pt(e);
  const bx=b=>M.x0+(b-M.b0)*M.ppb,xb=px=>clamp(M.b0+(px-M.x0)/M.ppb,M.b0,M.b1),vy=v=>M.y0+(1-cdgN(v))*M.h,yv=py=>Math.round(cdgDb(1-(py-M.y0)/M.h)*10)/10;
  pushUndo();let i=gl.findIndex(p=>Math.abs(bx(p.x)-x)<7&&Math.abs(vy(p.v)-y)<8);const now=performance.now(),L=CDX.last;
  if(i>=0&&(e.altKey||(L&&L.c===c.id&&L.i===i&&now-L.t<350))){gl.splice(i,1);CDX.last=null;redraw();changed(false);return}
  const b=xb(x),ly=vy(cdgAt(gl,b));let mode='dot',j=-1;
  if(i<0&&gl.length>1&&Math.abs(y-ly)<9&&(e.shiftKey||e.metaKey||e.ctrlKey)){j=gl.findIndex((p,k)=>k<gl.length-1&&p.x<=b&&gl[k+1].x>b);if(j>=0)mode='bend'}
  if(mode==='dot'&&i<0){if(Math.abs(y-ly)<9){gl.push({x:b,v:Math.round(cdgAt(gl,b)*10)/10})}else{gl.push({x:b,v:yv(y)});mode='draw'}cdgSort(gl);i=gl.findIndex(p=>p.x===b)}
  CDX.last={c:c.id,i,t:now};CDX.drag=mode==='bend'?null:{c:c.id,i};const c0=j>=0?(+gl[j].c||0):0,y00=y;let lx=x;
  try{el.setPointerCapture(e.pointerId)}catch(_){}redraw();
  const mv=ev=>{const P=pt(ev);if(mode==='bend'){const a=gl[j],z=gl[j+1],s=z.v>=a.v?1:-1;a.c=clamp(c0+s*(y00-P.y)/70,-1,1);if(Math.abs(a.c)<.04)delete a.c}
    else if(mode==='dot'){const p=gl[i],lo=i>0?gl[i-1].x+1e-3:M.b0,hi=i<gl.length-1?gl[i+1].x-1e-3:M.b1;p.x=clamp(xb(P.x),lo,Math.max(lo,hi));p.v=ev.shiftKey?Math.round(p.v*10)/10:yv(P.y)}
    else if(Math.abs(P.x-lx)>=8){const b0=xb(lx),b1=xb(P.x),a=Math.min(b0,b1),z=Math.max(b0,b1);for(let k=gl.length-1;k>=0;k--)if(gl[k].x>a+1e-4&&gl[k].x<z-1e-4)gl.splice(k,1);
      gl.push({x:b1,v:yv(P.y)});cdgSort(gl);i=gl.findIndex(p=>p.x===b1);CDX.drag={c:c.id,i};lx=P.x}
    redraw()};
  const up=()=>{el.removeEventListener('pointermove',mv);el.removeEventListener('pointerup',up);el.removeEventListener('pointercancel',up);CDX.drag=null;cdgSort(gl);redraw();changed(false);if(CDX.shownGl)cdgPaint(true)};
  el.addEventListener('pointermove',mv);el.addEventListener('pointerup',up);el.addEventListener('pointercancel',up)}
document.addEventListener('pointerdown',e=>{if(!CDX.edit||e.button!==0||!cdxOn()||typeof arr==='undefined'||!arr.contains(e.target))return;const{x,y}=arrPt(e),H=arrHit(x,y);if(!H||!H.c||H.c.notes||H.lane)return;
  const c=H.c,G=clipGeom(H.i,c),y0=G.by??G.y,h=G.bh??G.h;if(y<y0||y>y0+h||x<G.x+5||x>G.x+G.w-5)return;e.preventDefault();e.stopImmediatePropagation();
  if(selC!==c.id){selC=c.id;try{SELCS.clear()}catch(_){}}focusArea='arr';
  cdgDown(e,c,{x0:G.x,ppb:V.ppb,b0:c.off,b1:c.off+c.len,y0,h},ev=>arrPt(ev),()=>{dirty=true;cdgPaint()},arr)},true);
document.addEventListener('keydown',e=>{if(CDX.edit&&e.key==='Escape'){cdgEdit(false)}},true);
function cdgEdit(on){CDX.edit=!!on;try{CLC.clear()}catch(e){}dirty=true;if(on)toast('Gain line: click a clip’s line to add a dot, drag dots, draw with a drag. Double-click or Alt-click removes a dot, Shift-drag the line bends it. Esc ends.');if(CDX.shownGl)renderFx()}
/* ---------- devices in the clip dock ---------- */
const CDGPRE=[['Flat',[]],['Swell in',[{u:0,v:-18,c:-.5},{u:1,v:0}]],['Fade away',[{u:0,v:0,c:.5},{u:1,v:-18}]],['Dip in the middle',[{u:0,v:0},{u:.3,v:-6},{u:.7,v:-6},{u:1,v:0}]],['Pump every beat','pump'],['Gate 1/8','gate']];
const CDFPRE=[['Clean',[],0],['Throw delay',[['delay',{sync:'1/8 dotted',feedback:45,mix:35}]],4],['Reverb wash',[['reverb',{decay:4.5,mix:45,predelay:20}]],8],['Warm drive',[['drive',{drive:28,mix:80}]],0],
  ['Telephone',[['filter',{freq:2600,q:2}],['drive',{drive:40,mix:60}]],0],['Vocal polish',[['comp',{threshold:-24,ratio:3,attack:8,release:150,makeup:4}],['reverb',{decay:1.6,mix:15}]],2],['Tape echo',[['tdelay',{feedback:55,mix:30}]],6],['Dream blur',[['blur',{mix:55}]],4]];
function cdgPreset(c,P){const o=c.off,l=c.len;if(P==='pump'){const g=[];for(let k=Math.ceil(c.start-1e-6);k<c.start+l;k++){const b=o+(k-c.start);if(b<o-1e-6)continue;g.push({x:b,v:-14,c:.6},{x:Math.min(o+l,b+.5),v:0});if(b+.97<o+l)g.push({x:b+.97,v:0})}return cdgSort(g)}
  if(P==='gate'){const g=[];for(let b=0;b<l-1e-6;b+=.5){g.push({x:o+b,v:0},{x:o+Math.min(l,b+.24),v:0},{x:o+Math.min(l,b+.26),v:-30},{x:o+Math.min(l,b+.49),v:-30})}return cdgSort(g)}
  return P.map(p=>({x:o+p.u*l,v:p.v,...(p.c?{c:p.c}:{})}))}
function cdxFake(t,c){let f=CDX.fake.get(c);if(!f){f={id:'cdx:'+c.id,name:t.name,kind:'audio',vol:1,pan:0,clips:[],sends:{},cdxClip:c,get fx(){const d=c.cd=c.cd||{};return d.fx=Array.isArray(d.fx)?d.fx:[]},set fx(v){(c.cd=c.cd||{}).fx=v}};CDX.fake.set(c,f)}f.color=t.color;f.name=t.name;return f}
const cdxTabs=(k,L,cur)=>`<div class="acxTabs cdvtabs" role="tablist">${L.map(([a,n])=>`<button class="acxT${a===cur?' on':''}" role="tab" aria-selected="${a===cur}" data-cdxtab="${k}:${a}">${n}</button>`).join('')}</div>`;
function cdfHtml(t,c){if(!cdxOn())return'';const d=c.cd=c.cd||{},L=cdfList(c),tab=['chain','tail','commit'].includes(UI.cdfTab)?UI.cdfTab:'chain',sel=cdvSelClips().filter(o=>o.c!==c).length;
  const slots=L.map((f,i)=>`<div class="cdfslot${f.on?'':' off'}" data-fid="${f.id}"><button data-cdf="pw" title="On / off">⏻</button><span>${esc((FXDEF[f.type]||{}).name||f.type)}</span><button data-cdf="up" title="Earlier in the chain"${i?'':' disabled'}>↑</button><button data-cdf="dn" title="Later in the chain"${i<L.length-1?'':' disabled'}>↓</button><button data-cdf="rm" title="Remove">✕</button></div>`).join('');
  let pane='';
  if(tab==='chain')pane=`<div class="cdvtgs"><button class="tdbtn" data-cdf="add" title="Open the effects browser; what you add goes onto this clip">＋ Add effect</button><button class="tdbtn" data-cdf="copy"${L.length?'':' disabled'}>Copy chain</button><button class="tdbtn" data-cdf="paste"${CDX.clip?'':' disabled'}>Paste chain</button><button class="tdbtn" data-cdf="toSel"${sel&&L.length?'':' disabled'} title="Give the other selected audio clips the same chain">Copy to ${sel} selected clip${sel===1?'':'s'}</button><button class="tdbtn" data-cdf="clear"${L.length?'':' disabled'}>Clear</button></div><p class="cdvnote">Effects here belong to this clip only. They are rendered once into the clip, so they cost nothing while the song plays.</p>`;
  else if(tab==='tail')pane=`<div class="fxk">${ctl('kn','fx:cdf:tail','Tail',specD([0,16,0,'beats']),()=>+d.tail||0,v=>{d.tail=Math.round(v*4)/4;if(d.ring){c.len=Math.max(.25,c.len-d.ring+d.tail);d.ring=d.tail}changed(false)})}</div><div class="cdvtgs"><button class="tdbtn${d.ring?' on':''}" data-cdf="ring" title="Make the clip longer by the tail so delays and reverbs ring out past the end"${(+d.tail||0)>0||d.ring?'':' disabled'}>Ring out past the clip end</button></div><p class="cdvnote">The tail lets delays and reverbs keep sounding after the clip’s audio ends.</p>`;
  else pane=c.cdu?`<div class="cdvtgs"><button class="tdbtn on" data-cdf="uncommit" title="Back to the original audio with all clip devices">Uncommit</button></div><p class="cdvnote">This clip plays committed audio. Uncommit brings back the original audio, its effects and settings.</p>`
    :`<div class="cdvtgs"><button class="tdbtn" data-cdf="commit"${cdvActive(c)?'':' disabled'} title="Bake every clip device into new audio">Commit</button></div><p class="cdvnote">Commit turns the clip with all its clip devices into new audio. Everything is kept, so Uncommit can bring it back.</p>`;
  const pre=`<label class="cdvpre">Preset <select data-cdxpre="fx"><option value="">${esc(cdfPreName(c))}</option>${CDFPRE.map(([n],i)=>`<option value="b${i}">${esc(n)}</option>`).join('')}${(UI.cdfUser||[]).map((u,i)=>`<option value="u${i}">${esc(u.n)}</option>`).join('')}<option value="save">Save as preset…</option></select></label>`;
  const fk=cdxFake(t,c),kn=(id,l,sp,g,s)=>ctl('kn','fx:'+id,l,sp,g,s);let devs='';for(const f of L){if(!FXDEF[f.type])continue;try{devs+=fxDevHtml(fk,f,kn)}catch(e){console.warn('task CDX panel',f.type,e)}}
  return`<div class="dev cdxdev" data-d="cdf" data-id="cdf-${c.id}" style="--c:${t.color}"><div class="devh"><span>Clip FX</span><em class="cdvbz">${c.cdu?'committed':L.length?L.length+' effect'+(L.length===1?'':'s'):''}</em></div><div class="devb cdvb"><div class="cdxpic cdfchain">${slots||'<p class="cdvnote">No effects yet.</p>'}<button class="cdfadd" data-cdf="add">＋ Add effect</button></div><div class="cdvside"><div class="cdvtop">${pre}${cdxTabs('cdf',[['chain','Chain'],['tail','Tail'],['commit','Commit']],tab)}</div><div class="cdvpane">${pane}</div></div></div></div>${devs}`}
function cdfPreName(c){const L=cdfList(c);if(!L.length)return'Clean';const n=c.cd.fxPre,p=n&&(CDFPRE.find(x=>x[0]===n)||[])[1],u=n&&(UI.cdfUser||[]).find(x=>x.n===n);const s=L.map(f=>f.type).join(',');if(p&&p.map(x=>x[0]).join(',')===s)return n;if(u&&u.fx.map(f=>f.type).join(',')===s)return n;return'Custom'}
function cdgHtml(t,c){if(!cdxOn())return'';const d=c.cd=c.cd||{},tab=UI.cdgTab==='phr'?'phr':'line',P=UI.cdgPh=UI.cdgPh||{m:'loud',db:-6,amt:100,gap:.5};let pane='';
  if(tab==='line')pane=`<div class="cdvtgs"><button class="tdbtn${CDX.edit?' on':''}" data-cdg="edit" title="Draw and move the gain line right on the clips in the arrangement">Draw on clips</button><button class="tdbtn" data-cdg="reset"${(d.gl||[]).length?'':' disabled'}>Reset</button><button class="tdbtn" data-cdg="toSel"${cdvSelClips().length>1&&(d.gl||[]).length?'':' disabled'}>Copy to selected clips</button></div><p class="cdvnote">Click the line to add a dot, drag to move it, drag on empty space to draw. Double-click removes a dot, Shift-drag bends the line. It shapes the clip’s level before the track’s devices.</p>`;
  else pane=`<div class="cdvtgs"><button class="tdbtn${P.m==='loud'?' on':''}" data-cdg="m:loud">Match the loudest</button><button class="tdbtn${P.m==='fix'?' on':''}" data-cdg="m:fix">Target level</button></div><div class="fxk">${P.m==='fix'?ctl('kn','fx:cdg:db','Target',specD([-24,0,-6,'dB']),()=>P.db,v=>{P.db=Math.round(v*2)/2;saveUI()}):''}${ctl('kn','fx:cdg:amt','Strength',specD([0,100,100,'%']),()=>P.amt,v=>{P.amt=Math.round(v);saveUI()})}${ctl('kn','fx:cdg:gap','Pause',specD([.125,2,.5,'beats']),()=>P.gap,v=>{P.gap=Math.round(v*8)/8;saveUI()})}</div><div class="cdvtgs"><button class="tdbtn" data-cdg="even" title="Finds the phrases (sound between pauses) and sets dots so each phrase gets the same level">Even out phrases</button></div>`;
  const pre=`<label class="cdvpre">Preset <select data-cdxpre="gl"><option value="">${(d.gl||[]).length?'Custom':'Flat'}</option>${CDGPRE.map(([n],i)=>`<option value="b${i}">${esc(n)}</option>`).join('')}${(UI.cdgUser||[]).map((u,i)=>`<option value="u${i}">${esc(u.n)}</option>`).join('')}<option value="save">Save as preset…</option></select></label>`;
  return`<div class="dev cdxdev" data-d="cdg" data-id="cdg-${c.id}" style="--c:${t.color}"><div class="devh"><span>Gain Line</span><em class="cdvbz">${(d.gl||[]).length?(d.gl.length+' dot'+(d.gl.length===1?'':'s')):''}</em></div><div class="devb cdvb"><div class="cdxpic"><canvas class="cdgcv" title="The clip’s gain line: click to add a dot, drag to move, drag on empty space to draw"></canvas></div><div class="cdvside"><div class="cdvtop">${pre}${cdxTabs('cdg',[['line','Line'],['phr','Phrases']],tab)}</div><div class="cdvpane">${pane}</div></div></div></div>`}
CDV_HOOKS.device('clipfx',{html:(t,c)=>cdfHtml(t,c),wire:(t,c,el)=>{for(const f of cdfList(c)){const D=el.querySelector(`.dev[data-d="fx"][data-id="${CSS.escape(String(f.id))}"]`);if(D)D.classList.add('cdxf')}}});
CDV_HOOKS.device('gainline',{html:(t,c)=>cdgHtml(t,c),wire:(t,c)=>{CDX.shownGl=c.id;CDX.pv=null;cdgPaint(true)}});
/* the Gain Line picture: the clip as it sounds now + the line; drawn on change only */
function cdgPaint(force){const cv=CDV.shown&&fxin.querySelector('.cdgcv');if(!cv){CDX.shownGl=null;return}const f=findClip(CDV.shown);if(!f)return;const c=f.c,gl=(c.cd&&c.cd.gl)||[];
  const B=srcView(c),W=cv.clientWidth,H=cv.clientHeight,k=[JSON.stringify(gl),c.off,c.len,c.gain,B&&B.buf.length,W,H,CDV.ver.get(c.id),CDX.drag&&CDX.drag.i].join('|');if(!force&&CDX.pv===k)return;CDX.pv=k;if(W<4||H<4)return;
  const dpr=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1);cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,H);
  const y0=6,h=H-12,vy=v=>y0+(1-cdgN(v))*h,bx=b=>(b-c.off)/c.len*W;
  if(B&&B.peaks&&B.full>0){const P=B.peaks,N=P.length/2,k0=c.off/B.full*N,k1=(c.off+c.len)/B.full*N,m=H/2;g.fillStyle=f.t.color||'#8ab4e8';g.globalAlpha=.45;
    for(let x=0;x<W;x++){const a=Math.floor(k0+(k1-k0)*x/W),b=Math.max(a+1,Math.floor(k0+(k1-k0)*(x+1)/W));let mx=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++)mx=Math.max(mx,-P[2*q],P[2*q+1]);const s=Math.min(m-2,mx*(m-4));g.fillRect(x,m-s,1,Math.max(1,2*s))}g.globalAlpha=1}
  g.strokeStyle='rgba(255,255,255,.28)';g.setLineDash([3,4]);g.beginPath();g.moveTo(0,Math.round(vy(0))+.5);g.lineTo(W,Math.round(vy(0))+.5);g.stroke();g.setLineDash([]);
  g.fillStyle='rgba(255,255,255,.45)';g.font='10px system-ui,sans-serif';g.fillText('0 dB',4,vy(0)-3);g.fillText('+12',4,y0+9);
  g.lineJoin='round';g.beginPath();for(let x=0;x<=W;x+=2){const y=vy(cdgAt(gl,c.off+x/W*c.len));x?g.lineTo(x,y):g.moveTo(x,y)}g.strokeStyle='rgba(0,0,0,.55)';g.lineWidth=3.5;g.stroke();g.strokeStyle='#fff';g.lineWidth=1.6;g.stroke();
  gl.forEach((p,i)=>{const x=bx(p.x);if(x<-4||x>W+4)return;const sel=CDX.drag&&CDX.drag.c===c.id&&CDX.drag.i===i;g.fillStyle='#fff';g.beginPath();g.arc(x,vy(p.v),sel?5:3.2,0,7);g.fill();if(sel){g.fillStyle='#17130a';g.beginPath();g.arc(x,vy(p.v),2,0,7);g.fill()}});
  const D=CDX.drag;if(D&&D.c===c.id&&gl[D.i]){const p=gl[D.i],s=(p.v>0?'+':'')+p.v.toFixed(1)+' dB';g.font='600 11px system-ui,sans-serif';g.fillStyle='#fff';g.fillText(s,clamp(bx(p.x)+8,4,W-60),clamp(vy(p.v)-8,12,H-4))}}
{const _p=cdvPaint;cdvPaint=function(){const r=_p.apply(this,arguments);try{cdgPaint()}catch(e){}return r}}
fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('.cdgcv');if(!cv||!CDV.shown||e.button!==0)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,W=cv.clientWidth,H=cv.clientHeight;e.preventDefault();
  cdgDown(e,c,{x0:0,ppb:W/c.len,b0:c.off,b1:c.off+c.len,y0:6,h:H-12},ev=>({x:ev.offsetX,y:ev.offsetY}),()=>{dirty=true;cdgPaint(true)},cv)});
/* Even out phrases: sound between pauses = a phrase; each phrase gets dots that bring it to the same level */
function cdgPhrases(c){const B=cdvBase(c),P=UI.cdgPh||{m:'loud',db:-6,amt:100,gap:.5};if(!B||!B.peaks||!(B.full>0))return 0;const pk=B.peaks,N=pk.length/2,bpb=N/B.full,k0=Math.max(0,Math.floor(c.off*bpb)),k1=Math.min(N,Math.ceil((c.off+c.len)*bpb));
  const amp=[];let mx=0;for(let k=k0;k<k1;k++){const a=Math.max(-pk[2*k],pk[2*k+1]);amp.push(a);if(a>mx)mx=a}if(mx<1e-5)return 0;const th=Math.max(mx*Math.pow(10,-30/20),Math.pow(10,-54/20)),gapK=Math.max(1,Math.round(P.gap*bpb));
  const ph=[];let s=-1,lastOn=-1e9;for(let i=0;i<amp.length;i++){if(amp[i]>=th){if(s<0||i-lastOn>gapK){if(s>=0)ph.push([s,lastOn]);s=i}lastOn=i}}if(s>=0)ph.push([s,lastOn]);
  const lv=ph.filter(([a,b])=>b-a>=Math.max(1,Math.round(.125*bpb))).map(([a,b])=>{const v=amp.slice(a,b+1).sort((x,y)=>x-y);return{a,b,db:20*Math.log10(Math.max(1e-6,v[Math.floor(v.length*.9)]))}});if(!lv.length)return 0;
  const tg=P.m==='fix'?P.db:Math.max(...lv.map(o=>o.db)),am=(P.amt??100)/100,tb=k=>c.off+(k-k0+.0)/bpb,r=Math.min(.0625,.5/bpb),gl=[];
  for(const o of lv){const v=Math.round(clamp((tg-o.db)*am,-24,12)*10)/10;gl.push({x:Math.max(c.off,tb(o.a)-r),v},{x:Math.min(c.off+c.len,tb(o.b+1)),v})}
  pushUndo();c.cd=c.cd||{};c.cd.gl=cdgSort(gl);changed(false);return lv.length}
/* ---------- clicks in the dock ---------- */
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-cdxtab],[data-cdf],[data-cdg]');if(!b||!CDV.shown||!fxin.contains(b))return;const F=findClip(CDV.shown);if(!F)return;const{t,c}=F,d=c.cd=c.cd||{};
  if(b.dataset.cdxtab){const[k,v]=b.dataset.cdxtab.split(':');UI[k+'Tab']=v;saveUI();renderFx();return}
  const g=b.dataset.cdg;if(g){if(g==='edit'){cdgEdit(!CDX.edit);return}if(g==='reset'){pushUndo();d.gl=[];changed(false);renderFx();return}
    if(g==='toSel'){pushUndo();const L=cdvSelClips().filter(o=>o.c!==c);for(const o of L){const e2=o.c.cd=o.c.cd||{};e2.gl=d.gl.map(p=>({...p,x:o.c.off+(p.x-c.off)/c.len*o.c.len}))}changed(false);toast('Gain line copied to '+L.length+' clip'+(L.length===1?'':'s')+'.');return}
    if(g.startsWith('m:')){UI.cdgPh.m=g.slice(2);saveUI();renderFx();return}if(g==='even'){const n=cdgPhrases(c);toast(n?'Evened out '+n+' phrase'+(n===1?'':'s')+'.':'No phrases found in this clip.');renderFx()}return}
  const a=b.dataset.cdf;if(!a)return;const slot=b.closest('.cdfslot'),L=d.fx=cdfList(c),i=slot?L.findIndex(f=>f.id===slot.dataset.fid):-1;
  if(a==='add'){const T=S.tracks.find(x=>x===t);if(!T)return;CDX.into={cid:c.id,tid:t.id,ids:new Set(t.fx.map(f=>f.id))};openFxBrowser(t);return}
  pushUndo();
  if(a==='pw'&&i>=0)L[i].on=!L[i].on;else if(a==='rm'&&i>=0)L.splice(i,1);else if(a==='up'&&i>0)L.splice(i-1,0,L.splice(i,1)[0]);else if(a==='dn'&&i>=0&&i<L.length-1)L.splice(i+1,0,L.splice(i,1)[0]);
  else if(a==='copy'){CDX.clip=JSON.stringify({fx:L,tail:d.tail||0});toast('Clip FX chain copied.');UNDO.pop()}
  else if(a==='paste'&&CDX.clip){const o=JSON.parse(CDX.clip);d.fx=o.fx.map(cloneFx);d.tail=o.tail}
  else if(a==='toSel'){const S2=cdvSelClips().filter(o=>o.c!==c);for(const o of S2){const e2=o.c.cd=o.c.cd||{};e2.fx=L.map(cloneFx);e2.tail=d.tail||0}toast('Clip FX copied to '+S2.length+' clip'+(S2.length===1?'':'s')+'.')}
  else if(a==='clear'){d.fx=[];if(d.ring){c.len=Math.max(.25,c.len-d.ring);d.ring=0}}
  else if(a==='ring'){if(d.ring){c.len=Math.max(.25,c.len-d.ring);d.ring=0}else if(+d.tail>0){d.ring=+d.tail;c.len+=d.ring}}
  else if(a==='commit'){UNDO.pop();cdfCommit(c);return}else if(a==='uncommit'){cdfUncommit(c);return}
  changed(false);renderFx()});
fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('[data-cdxpre]');if(!s||!CDV.shown)return;const F=findClip(CDV.shown);if(!F)return;const c=F.c,d=c.cd=c.cd||{},v=s.value,w=s.dataset.cdxpre;
  if(w==='gl'){if(v==='save'){const L=UI.cdgUser=UI.cdgUser||[];L.push({n:'My gain line '+(L.length+1),p:(d.gl||[]).map(p=>({u:(p.x-c.off)/c.len,v:p.v,...(p.c?{c:p.c}:{})}))});saveUI();toast('Saved as “My gain line '+L.length+'”.');renderFx();return}
    const P=v[0]==='b'?(CDGPRE[+v.slice(1)]||[])[1]:v[0]==='u'?((UI.cdgUser||[])[+v.slice(1)]||{}).p:null;if(!P)return;pushUndo();d.gl=cdgPreset(c,P);changed(false);renderFx();return}
  if(v==='save'){const L=UI.cdfUser=UI.cdfUser||[];L.push({n:'My clip FX '+(L.length+1),fx:JSON.parse(JSON.stringify(cdfList(c))),tail:d.tail||0});saveUI();toast('Saved as “My clip FX '+L.length+'”.');renderFx();return}
  let fx=null,tail=0;if(v[0]==='b'){const p=CDFPRE[+v.slice(1)];if(!p)return;fx=p[1].map(([ty,o])=>{const f=mkFx(ty);Object.assign(f.p,o);return f});tail=p[2]}else if(v[0]==='u'){const u=(UI.cdfUser||[])[+v.slice(1)];if(!u)return;fx=u.fx.map(cloneFx);tail=u.tail||0}if(!fx)return;
  pushUndo();if(d.ring){c.len=Math.max(.25,c.len-d.ring);d.ring=0}d.fx=fx;d.tail=tail;d.fxPre=v[0]==='b'?CDFPRE[+v.slice(1)][0]:(UI.cdfUser[+v.slice(1)]||{}).n;changed(false);renderFx()});
/* the effect panels of the clip's chain: their own buttons and menus act on the clip's chain (curT() = the clip's chain while they run) */
for(const ev of['click','change','input'])document.addEventListener(ev,e=>{const D=e.target.closest&&e.target.closest('#fxin .dev.cdxf');if(!D||!CDV.shown)return;const F=findClip(CDV.shown);if(!F)return;const fk=cdxFake(F.t,F.c);IBCTX=fk;
  setTimeout(()=>{if(IBCTX===fk)IBCTX=null;changed(false);if(ev!=='input')renderFx()},0)},true);
/* effects added from the browser while "Add effect" was pressed in Clip FX move from the track onto the clip */
function cdfAdopt(){const I=CDX.into;if(!I)return;const ibEl=document.getElementById('ib');if((ibEl&&!ibEl.hidden)||(typeof CHG!=='undefined'&&CHG))return;CDX.into=null;
  const t=S.tracks.find(x=>x.id===I.tid),F=findClip(I.cid);if(!t||!F)return;const nw=t.fx.filter(f=>!I.ids.has(f.id));if(!nw.length)return;
  t.fx=t.fx.filter(f=>I.ids.has(f.id));const d=F.c.cd=F.c.cd||{};d.fx=cdfList(F.c);let n=0;for(const f of nw)if(cdfOk(f.type)){d.fx.push(f);n++}else t.fx.push(f);
  try{syncGraph()}catch(e){}UI.cdvDock='clip';selC=F.c.id;changed(true);renderFx();if(n)toast('Added to the clip’s Clip FX.')}
{const _e=chgEnd;chgEnd=function(){const r=_e.apply(this,arguments);if(CDX.into)setTimeout(cdfAdopt,0);return r}}
{const _c=chooseIB;chooseIB=function(){const r=_c.apply(this,arguments);if(CDX.into)setTimeout(cdfAdopt,0);return r}}
document.addEventListener('pointerup',()=>{if(CDX.into)setTimeout(cdfAdopt,30)},true);
/* Commit: the clip with all its clip devices becomes new audio; the old audio, settings and warp are kept for Uncommit */
async function cdfCommit(c){if(!cdvActive(c)){toast('Nothing to commit on this clip.');return}toast('Committing the clip…');await CDV_HOOKS.ready([c]);const v=srcView(c);if(!v||!v.buf||!(v.full>0)){toast('Could not commit the clip.');return}
  pushUndo();const nb=ctx.createBuffer(v.buf.numberOfChannels,v.buf.length,v.buf.sampleRate);for(let i=0;i<v.buf.numberOfChannels;i++)nb.copyToChannel(v.buf.getChannelData(i),i);const id=addBuf(nb);
  c.cdu={buf:c.buf,dur:c.dur,cd:JSON.parse(JSON.stringify(c.cd||{})),warp:c.warp?JSON.parse(JSON.stringify(c.warp)):null};c.buf=id;c.dur=v.full*60/S.bpm;delete c.warp;c.cd={};
  changed(true);renderFx();toast('Committed. Uncommit (Clip FX › Commit) brings the original back.')}
function cdfUncommit(c){const u=c.cdu;if(!u||!BUFS.has(u.buf)){toast('The original audio is not in this song any more.');return}pushUndo();c.buf=u.buf;c.dur=u.dur;c.cd=u.cd||{};if(u.warp)c.warp=u.warp;else delete c.warp;delete c.cdu;changed(true);renderFx()}
{const st=document.createElement('style');st.textContent=`
#fxin .cdxdev{min-width:640px}#fxin .cdxpic{flex:0 0 260px;display:flex;flex-direction:column;gap:4px}#fxin .cdgcv{width:260px;height:100%;min-height:130px;border-radius:8px;background:rgba(0,0,0,.28);display:block;cursor:crosshair;touch-action:none}
#fxin .cdfchain{background:rgba(0,0,0,.28);border-radius:8px;padding:8px;min-height:130px;box-sizing:border-box;overflow:auto}
#fxin .cdfslot{display:flex;align-items:center;gap:4px;padding:3px 4px 3px 2px;border-radius:6px;background:rgba(255,255,255,.07);border-left:3px solid var(--c,#8cf)}#fxin .cdfslot.off{opacity:.5}
#fxin .cdfslot span{flex:1 1 auto;font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#fxin .cdfslot button,#fxin .cdfadd{font:inherit;font-size:11px;background:transparent;border:0;color:inherit;opacity:.75;cursor:pointer;padding:2px 4px}
#fxin .cdfslot button:disabled{opacity:.2;cursor:default}#fxin .cdfadd{align-self:flex-start;margin-top:2px;opacity:.85}#fxin .dev.cdxf>.devh::before{content:'clip';font-size:9px;letter-spacing:.06em;text-transform:uppercase;opacity:.6;margin-right:4px}`;document.head.appendChild(st)}
/* ===== end of task CDX ===== */
