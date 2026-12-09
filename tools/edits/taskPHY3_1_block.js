/* ===== task PHY3 P1: the physical family's shared panel kit (phy*) and Prism ('prism'), the page side of a dispersion effect that
   plays only in 421Thalamus (engine: task PHY2). The contract is docs/physical-devices.md section 1, the exact DSP docs/physical-dsp.md
   section 1, the presets docs/physical-presets.json. The web engine has no version: the sound passes through and the picture says so.
   The display's group-delay curve is computed here from the same formulas as the engine (no report needed); a report from the
   engine (34 floats: 32 delays in ms, level in, level out in dB) replaces it when it arrives. Painted into a cached canvas only
   when a shown value or the report changed; no loop of its own (PX frame scheduler hook below). ===== */
const PHY={reg:{},st:new Map(),ix:new Set(),ixAt:-1e9,cache:new WeakMap(),last:-1e9,drawnAt:-1e9,vt:-1e9,err:0,
  syn:['Off','1/16','1/8','1/4','1/2','1','2','4']};
function phyNative(){return!!(typeof nbApi==='function'&&nbApi()&&typeof NBE==='object'&&NBE.on)}
function phyFmt(v,u){if(u==='ph:stg')return Math.round(v)+' stages';if(u==='ph:oct')return v.toFixed(1)+' oct';if(u==='ph:off')return v<=-89.95?'off':v.toFixed(1)+' dB';
  if(u==='ph:x')return v.toFixed(2)+' x';if(u==='ph:s')return v<1?Math.round(v*1000)+' ms':v.toFixed(v<10?2:1)+' s';return v.toFixed(2)}
{const _f=fmt;fmt=function(v,u){return typeof u==='string'&&u.length>3&&u[0]==='p'&&u[1]==='h'&&u[2]===':'?phyFmt(v,u):_f(v,u)}}
/* one device's registry entry: {type, name, p, lab, init, sec:[[name,knobs,switches]], glob:[knobs,switches], fold0, tip, short} */
function phyDefaults(d){const D={};for(const k in d.p)D[k]=d.p[k][2];Object.assign(D,JSON.parse(JSON.stringify(d.init||{})));return D}
function phyOfD(D){try{const t=curT();return t&&D&&D.dataset.d==='fx'?(t.fx||[]).find(q=>q.id===D.dataset.id):null}catch(e){return null}}
function phyFolded(r,n){const F=UI.phyFold&&UI.phyFold[r.type];return F&&typeof F==='object'?!!F[n]:r.fold0.includes(n)}
function phyFoldSet(r,n,v){UI.phyFold=UI.phyFold||{};if(!UI.phyFold[r.type]){UI.phyFold[r.type]={};for(const s of r.sec)UI.phyFold[r.type][s[0]]=r.fold0.includes(s[0])}UI.phyFold[r.type][n]=!!v;try{saveUI()}catch(e){}}
function phyVis(D,f,r){if(!r.vis)return;const p=f.p||{},q=k=>D.querySelector('.phsecs [data-bk="'+k+'"]');r.vis(p,q)}
function phyArrange(D){const f=phyOfD(D),r=f&&PHY.reg[f.type];if(!r)return;const B=D.querySelector(':scope>.devb'),S0=B&&B.querySelector(':scope>.dfs');if(!B||!S0)return;
  D.classList.add('phdev');const D0=FXDEF[f.type],TIP=r.tip;
  let host=S0.querySelector(':scope>.phsecs');if(host)host.remove();host=document.createElement('div');host.className='phsecs';
  const all={};for(const el of [...S0.querySelectorAll('[data-c]')].filter(e=>/^fx:/.test(e.dataset.c))){const k=el.dataset.c.split(':').pop(),d=D0.p[k];if(!d)continue;let n=el;
    if(!el.classList.contains('kn')){const w=document.createElement('div');w.innerHTML=ctl('kn','fx:'+f.id+':'+k,D0.lab[k]||k,specD(d),()=>f.p[k]??d[2],v=>{f.p[k]=v;changed(false)});n=w.firstElementChild;if(!n)continue;el.replaceWith(n)}
    n.dataset.bk=k;if(TIP[k])n.title=TIP[k]+' Drag up or down, shift for fine, double-click to reset.';all[k]=n}
  const sel={};for(const s of S0.querySelectorAll('select[data-x],input[data-x],button[data-nact]')){const k=s.dataset.x||s.dataset.nact,lab=s.tagName==='BUTTON'?s:(s.closest('label')||s);
    lab.dataset.bk=k;if(TIP[k])lab.title=TIP[k];const sh=r.short[k];if(sh&&lab!==s)for(const t of lab.childNodes)if(t.nodeType===3&&t.textContent.trim()){t.textContent=t.textContent.replace(t.textContent.trim(),sh);break}
    sel[k]=lab}
  const col=(name,kn,sw,fold)=>{const c=document.createElement('section');c.className='phs';c.dataset.s=name;if(fold)c.classList.add('phf');
    const h=document.createElement('button');h.type='button';h.className='phh';h.textContent=name;h.setAttribute('aria-expanded',!fold);h.title=(fold?'Open ':'Fold ')+name;c.append(h);
    const g=document.createElement('div');g.className='phk';for(const k of kn)if(all[k])g.append(all[k]);
    if(sw.length){const st=document.createElement('div');st.className='phsw';for(const k of sw)if(sel[k])st.append(sel[k]);g.append(st)}
    c.append(g);return c};
  const gl=col(r.name,r.glob[0],r.glob[1],false);gl.classList.add('phglob');gl.querySelector('.phh').disabled=true;gl.querySelector('.phh').removeAttribute('title');host.append(gl);
  for(const[n,kn,sw]of r.sec)host.append(col(n,kn,sw,phyFolded(r,n)));
  S0.append(host);phyVis(D,f,r);
  for(const x of S0.querySelectorAll('.fxs,.ndtb,.dfc,.pg-hb,.pg-lv,.pg-env'))if(!x.querySelector('[data-c],select,input,button'))x.remove()}
try{const _dv4P=dv4;dv4=function(D){let ph=false;try{const f=phyOfD(D);if(f&&PHY.reg[f.type]){ph=true;const B=D.querySelector(':scope>.devb');if(B)B.style.minWidth='';phyArrange(D)}}catch(e){console.warn('Fortuan 4:2:1 physical panel',e)}
  const r=_dv4P.apply(this,arguments);if(ph)try{if(typeof paintAll==='function')paintAll(D)}catch(e){}return r}}catch(e){}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.phdev .phs:not(.phglob)>.phh');if(!b)return;e.stopPropagation();const D=b.closest('.dev'),f=phyOfD(D),r=f&&PHY.reg[f.type];if(!r)return;
  const c=b.parentNode,n=c.dataset.s,v=!c.classList.contains('phf');phyFoldSet(r,n,v);c.classList.toggle('phf',v);b.setAttribute('aria-expanded',!v);b.title=(v?'Open ':'Fold ')+n;try{dvgDirty()}catch(x){}},true);
document.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('.phdev .phsecs');if(!s)return;const D=s.closest('.dev');setTimeout(()=>{const f=phyOfD(D),r=f&&PHY.reg[f.type];if(r)phyVis(D,f,r)},0)});
{const st=document.createElement('style');st.textContent=`#fxin .phdev>.devb>.dfs{color:#ececf1;display:flex;flex-direction:column;min-width:0}
#fxin .phdev .phsecs{display:flex;align-items:stretch;gap:0;flex:1 1 auto;min-height:0}
#fxin .phdev .phs{display:flex;flex-direction:column;padding:0 8px;box-shadow:inset 1px 0 0 color-mix(in srgb,currentColor 14%,transparent)}
#fxin .phdev .phs:first-child{box-shadow:none;padding-left:0}
#fxin .phdev .phh{height:18px;min-height:18px;padding:0 2px;border:0;background:none;text-align:left;font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 70%,transparent);cursor:pointer;white-space:nowrap}
#fxin .phdev .phh:hover{color:inherit}#fxin .phdev .phglob>.phh{cursor:default;color:#9ad7ff}#fxin .phdev .phglob>.phh:hover{color:#9ad7ff}
#fxin .phdev .phs:not(.phglob)>.phh::before{content:'';display:inline-block;width:0;height:0;margin:0 5px 1px 0;border:3.5px solid transparent;border-top:4.5px solid currentColor;border-bottom:0;vertical-align:middle}
#fxin .phdev .phk{display:grid;grid-template-rows:repeat(3,auto);grid-auto-flow:column;grid-auto-columns:max-content;gap:3px 4px;align-content:start}
#fxin .phdev .phk>.kn{margin:0!important}
#fxin .phdev .phk>.phoff{opacity:.38}
#fxin .phdev .phsw{grid-row:1/-1;display:grid;grid-template-rows:repeat(4,auto);grid-auto-flow:column;grid-auto-columns:minmax(84px,112px);gap:3px 6px;padding-top:2px;align-content:start}
#fxin .phdev .phsw>label{display:flex;flex-direction:column;align-items:stretch;gap:1px;font-size:10px;color:color-mix(in srgb,currentColor 72%,transparent);white-space:nowrap;margin:0!important}
#fxin .phdev .phsw>label:has(input[type=checkbox]){flex-direction:row;align-items:center;gap:4px;font-size:11px;color:inherit}
#fxin .phdev .phsw select{height:20px;font-size:11px;padding:0 4px;width:100%;color:#dcdee6}
#fxin .phdev .phsw select option{color:initial}
#fxin .phdev .phsw>button{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0!important}
#fxin .phdev .phsw>[hidden]{display:none!important}
#fxin .phdev .phs.phf{padding:0 2px}#fxin .phdev .phs.phf>.phk{display:none}`;document.head.appendChild(st)}
/* the engine's report of one device (made on first use); a device sends an array of 'len' floats (a leading id is allowed) */
function phyRep(id,n){let s=PHY.st.get(id);if(!s){s={v:new Float32Array(n),seq:0,at:-1e9};PHY.st.set(id,s)}return s}
function phyIs(id){if(PHY.ix.has(id))return true;const now=performance.now();if(now-PHY.ixAt<500)return false;PHY.ixAt=now;PHY.ix.clear();
  try{for(const t of S.tracks)for(const f of t.fx||[])if(f&&PHY.reg[f.type])PHY.ix.add(String(f.id))}catch(e){}return PHY.ix.has(id)}
function phyFeed(id,a,n){if(!a||typeof a.length!=='number'||a.length<n)return false;const s=phyRep(String(id),n),o=a.length-n;for(let i=0;i<n;i++){const x=+a[i+o];s.v[i]=Number.isFinite(x)?x:0}s.seq++;s.at=PHY.last=performance.now();return true}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.dr)for(const id in e.dr)if(phyIs(id)){const q=phyTypeOf(id);if(q&&PHY.reg[q].rep)phyFeed(id,e.dr[id],PHY.reg[q].rep)}}catch(err){}return r}}
function phyTypeOf(id){try{for(const t of S.tracks)for(const f of t.fx||[])if(f&&String(f.id)===id&&PHY.reg[f.type])return f.type}catch(e){}return null}
function phyBusy(now){return now-PHY.last<400&&PHY.vt-PHY.drawnAt<50}
try{if(typeof drawViz==='function'){const _dv=drawViz;drawViz=function(){PHY.vt=performance.now();return _dv.apply(this,arguments)}}}catch(e){console.warn('task PHY3',e)}
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(phyBusy))PX_HOOKS.busy.push(phyBusy)}catch(e){console.error('task PHY3',e)}},0);
/* the shared drawing wrapper: paints fn(g,w,h,f,rep,sc) into a cached canvas when the key changed; every other frame is one drawImage.
   Says 'plays in 421Thalamus only' over the picture when the web engine plays. */
function phyDraw(g,w,h,f,fn,key){const r=PHY.reg[f.type],rp=PHY.st.get(String(f.id)),k=key+'|'+(rp?rp.seq:0)+'|'+(phyNative()?1:0)+'|'+w+'x'+h+'|'+((window.LOOK&&LOOK.tm&&LOOK.tm.display)||'');
  const dpr=Math.max(1,(g.getTransform?g.getTransform().a:1)||1);let c=PHY.cache.get(f);
  if(!c||c.k!==k||c.dpr!==dpr){if(!c){c={cv:document.createElement('canvas')};PHY.cache.set(f,c)}c.cv.width=Math.max(1,Math.round(w*dpr));c.cv.height=Math.max(1,Math.round(h*dpr));
    const cg=c.cv.getContext('2d');cg.setTransform(dpr,0,0,dpr,0,0);fn(cg,w,h,f,rp&&rp.at>0?rp.v:null,dpr);
    if(!phyNative()){const T=(window.LOOK||{}).tm||{};cg.fillStyle='rgba(7,8,12,.74)';cg.fillRect(0,h-34,w,34);txt(cg,r.name+' plays in 421Thalamus only',w/2,h-19,'rgba(255,255,255,.88)',11,'center');
      txt(cg,nbApi()?'Turn it on in View > Play Through 421Thalamus. Until then the sound passes through.':'It plays in the Fortuan 4:2:1 desktop app. Here the sound passes through.',w/2,h-6,'rgba(255,255,255,.6)',9,'center')}
    c.k=k;c.dpr=dpr}
  PHY.drawnAt=performance.now();g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c.cv,0,0);g.restore()}
function phyCats(){return(window.LOOK||{})}
/* registers one device on the page: the entry, browser category, icon, commands, presets (from docs/physical-presets.json, copied below) */
function phyReg(r){PHY.reg[r.type]=r;
  ND(r.type,{name:r.name,vw:r.vw,grp:r.grp,desc:r.desc,hint:r.hint,logo:r.logo,p:r.p,dial:Object.keys(r.p),lab:r.lab,init:r.init,sel:r.sel,
    node:c=>{const g=c.createGain();return{in:g,out:g,set(){}}},draw:(g,w,h,f)=>{try{phyDraw(g,w,h,f,r.paint,r.key(f))}catch(e){if(!PHY.err){PHY.err=1;console.warn(r.name+' display',e)}}}});
  Object.defineProperty(FXDESC,r.type,{get:()=>r.desc+'. '+(phyNative()?'Plays in 421Thalamus.':'Plays in 421Thalamus only (desktop app); the web engine lets the sound through.'),enumerable:true,configurable:true});
  try{let c=FXCAT.find(x=>x[0]===r.cat);if(!c){c=[r.cat,[]];FXCAT.push(c)}if(!c[1].includes(r.type))c[1].push(r.type)}catch(e){}
  try{FXIC[r.type]=r.icon}catch(e){}
  try{const add=()=>{const t=typeof curT==='function'?curT():null;if(!t||!FXDEF[r.type])return null;try{pushUndo()}catch(e){}t.fx=t.fx||[];const f=mkFx(r.type);t.fx.push(f);changed(true);try{renderFx()}catch(e){}return f};
    XT_CMD_DYN.set('fx.'+r.type+'.add',{id:'fx.'+r.type+'.add',g:'fx',l:'Add '+r.name+' to the selected track',run:add});XT_CMD.n=-1}catch(e){}
  try{const D=phyDefaults(r),L=[['default','Default',D]],M={default:{t:r.defNote}};
    for(const q of r.pre){const slug=q.name.toLowerCase().replace(/[^a-z0-9]+/g,'');L.push([slug,q.name,Object.assign({},D,q.values)]);M[slug]={t:q.note}}
    FXPRE[r.type]=mergePre(PRS('Basics',L.slice(0,1)),PRS('Starting points',L.slice(1)));FXMETA[r.type]=Object.assign(FXMETA[r.type]||{},M)}catch(e){console.warn('task PHY3 presets',e)}}
/* ---------- Prism ---------- */
const PHYP={fs:48000};
/* the chain's section centres and radii (docs/physical-dsp.md section 1) */
function phyPrismSecs(p,fs){const K=Math.round((+p.amt||0)/2);if(K<1)return[];let w=Math.max(.25,8*(+p.spread||0)/100),pc=+p.pitch||800,f1=pc*Math.pow(2,-w/2),f2=pc*Math.pow(2,w/2);
  if(f2>.45*fs){f1=f1*.45*fs/f2;f2=.45*fs}f1=Math.max(f1,20);if(f2<1.19*f1)f2=1.19*f1;const up=p.dir==='Up',o=[];
  for(let k=0;k<K;k++){const u=(k+.5)/K;let fk,df;if(!up){fk=f1*Math.pow(f2/f1,u);df=fk*Math.log(f2/f1)/K}else{fk=Math.sqrt(f1*f1+u*(f2*f2-f1*f1));df=(f2*f2-f1*f1)/(2*K*fk)}
    const r=1-Math.min(.9,Math.max(2e-4,2*Math.PI*df/fs));o.push([2*Math.PI*fk/fs,r])}return o}
/* group delay in ms at 32 log points 30 Hz .. 16 kHz */
function phyPrismGD(p,fs){const S=phyPrismSecs(p,fs),o=new Float32Array(32);for(let i=0;i<32;i++){const w=2*Math.PI*30*Math.pow(16000/30,i/31)/fs;let s=0;
  for(const[th,r]of S){const a=1-r*r,r2=1+r*r;s+=a/(r2-2*r*Math.cos(w-th))+a/(r2-2*r*Math.cos(w+th))}o[i]=s/fs*1000}return o}
function phyPrismPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');const gd=v&&v.length>=32?v:phyPrismGD(p,PHYP.fs);let mx=0;for(let i=0;i<32;i++)if(gd[i]>mx)mx=gd[i];const top=h*.56,cy=top/2+2,px=w*.3,pw=Math.min(54,w*.12),ph=Math.min(top-12,64);
  /* the prism: a triangle of glass; a beam comes in from the left and fans out to the right, one line per frequency (lows red-ish, highs blue-ish) */
  g.save();g.lineWidth=1;g.strokeStyle=ink;g.globalAlpha=.8;g.beginPath();g.moveTo(px,cy-ph/2);g.lineTo(px+pw,cy+ph/2);g.lineTo(px-pw,cy+ph/2);g.closePath();g.stroke();g.globalAlpha=1;
  const cp=(ph<20?0:1);g.strokeStyle=ink;g.globalAlpha=.9;g.beginPath();g.moveTo(8,cy+4);g.lineTo(px-pw*.25,cy+4);g.stroke();
  const wet=(+p.mix||0)/100,N=32,x0=px+pw*.45,x1=w-12,fb=(+p.fb||0)/100;
  const copies=fb>.02?Math.min(3,1+Math.floor(fb*4)):0;
  for(let c=0;c<=copies;c++){const al=c===0?1:Math.pow(fb,c)*.9;for(let i=0;i<N;i++){const u=i/(N-1),y=cy-ph/2+u*ph,len=(mx>0?gd[i]/mx:0)*(x1-x0)*(1-.12*c)+6;
    g.globalAlpha=Math.max(.04,al*(.25+.55*wet));g.strokeStyle='hsl('+Math.round(8+u*215)+',70%,'+(T.light?42:62)+'%)';g.beginPath();g.moveTo(x0+c*3,y);g.lineTo(x0+c*3+Math.max(4,len),y);g.stroke()}}
  g.restore();
  /* the group-delay curve under it, ms on the axis */
  const cx0=34,cx1=w-12,cy0=top+14,cy1=h-22,cw=cx1-cx0,chh=cy1-cy0;g.save();g.lineWidth=1;g.strokeStyle=mut;g.globalAlpha=.4;g.beginPath();g.moveTo(cx0,cy1);g.lineTo(cx1,cy1);g.moveTo(cx0,cy0);g.lineTo(cx0,cy1);g.stroke();g.globalAlpha=1;
  g.strokeStyle=un;g.lineWidth=1.5;g.beginPath();for(let i=0;i<32;i++){const x=cx0+cw*i/31,y=cy1-(mx>0?gd[i]/mx:0)*chh;i?g.lineTo(x,y):g.moveTo(x,y)}g.stroke();g.restore();
  txt(g,'0',cx0-4,cy1+3,mut,8,'right');txt(g,(mx<10?mx.toFixed(1):Math.round(mx))+' ms',cx0-4,cy0+6,mut,8,'right');
  for(const[hz,lb]of[[100,'100'],[1000,'1k'],[10000,'10k']]){const x=cx0+cw*Math.log(hz/30)/Math.log(16000/30);txt(g,lb,x,h-10,mut,8,'center')}
  txt(g,'Delay by frequency (Hz)',cx1,cy0-2,mut,8,'right');
  txt(g,Math.round(+p.amt||0)+' stages · '+(p.dir==='Up'?'lows first':'highs first'),10,14,ink,10);
  if(v&&v.length>=34)txt(g,'In '+v[32].toFixed(0)+' dB   Out '+v[33].toFixed(0)+' dB',w-10,14,mut,9,'right')}
const PHYPRI={tip:{amt:'Stages: how many all-pass steps the sound passes through. More stages smear it more: a click turns into a chirp. 0 does nothing.',
  pitch:'Pitch: the middle of the band that gets smeared, in Hz.',spread:'Spread: how wide that band is, up to 8 octaves.',
  dir:'Direction: Down lets the highs arrive first (a falling zap); Up lets the lows arrive first (a rising one).',
  fb:'Feedback: sends the smeared sound round again, so the chirp repeats and fades like a spring.',tone:'Tone: a low pass inside the feedback; lower makes each repeat darker.',
  sync:'Sweep: moves Pitch down over this length, locked to the song. Off means no sweep.',sdepth:'Sweep depth: how many octaves Pitch falls over the length.',
  band:'Band: which part of the sound goes through the chain. The rest passes untouched.',xlo:'Split low: where Lo ends and Mid begins.',xhi:'Split high: where Mid ends and Hi begins.',
  trans:'Transient only: only the attack goes through the chain; the rest of the sound stays dry.',mix:'Mix: how much of the smeared sound you hear against the dry sound.'},
  short:{dir:'Direction',sync:'Sweep',band:'Band'}};
try{if(typeof ND==='function'&&!FXDEF.prism){
  const PRE=PHYPRESETS.prism;
  phyReg({type:'prism',name:'Prism',cat:'Tone',vw:560,grp:['Tone','#9ad7ff'],desc:'Smears a sound in time by frequency: clicks become chirps, drums get lasers',hint:'Prism plays in 421Thalamus · Stages sets how much it smears, Direction which end arrives first',
    logo:['#9ad7ff','#0e2a3d','<path d="M24 6 L42 38 L6 38 Z" stroke-width="2.4"/><path d="M2 26 L17 26" stroke-width="2.2"/><path d="M30 24 L46 18 M31 28 L46 28 M30 32 L46 38" stroke-width="2"/>','PRISM'],
    icon:'<path d="M12 3 L21 19 L3 19 Z"/><path d="M1 13 H8 M16 12 L23 9 M16.5 14 H23 M16 16 L23 19"/>',
    p:{amt:[0,256,32,'ph:stg'],pitch:[30,12000,800,'Hz',1],spread:[0,100,50,'%'],fb:[0,95,0,'%'],tone:[500,20000,8000,'Hz',1],sdepth:[0,6,2,'ph:oct'],xlo:[40,1000,150,'Hz',1],xhi:[1000,12000,3000,'Hz',1],trans:[0,100,0,'%'],mix:[0,100,100,'%']},
    lab:{amt:'Stages',pitch:'Pitch',spread:'Spread',fb:'Feedback',tone:'Tone',sdepth:'Sweep depth',xlo:'Split low',xhi:'Split high',trans:'Transient',mix:'Mix'},
    init:{dir:'Down',sync:'Off',band:'All'},
    sel:[['dir','Direction',[['Down','Down (highs first)'],['Up','Up (lows first)']]],['sync','Sweep',PHY.syn.map(x=>[x,x==='Off'?'Off':x==='1'?'1 bar':x==='2'||x==='4'?x+' bars':x+' bar'])],['band','Band',['All','Lo','Mid','Hi']]],
    glob:[['mix'],['band']],sec:[['Chain',['amt','pitch','spread'],['dir']],['Feedback',['fb','tone'],[]],['Sweep',['sdepth'],['sync']],['Split',['xlo','xhi'],[]],['Transient',['trans'],[]]],fold0:[],
    tip:PHYPRI.tip,short:PHYPRI.short,rep:34,pre:PRE,defNote:'Thirty-two stages around 800 Hz: a plain, short laser on a click.',
    vis:(p,q)=>{const lo=p.band==='Mid'||p.band==='Lo'||p.band==='Hi';for(const k of['xlo','xhi']){const e=q(k);if(e)e.classList.toggle('phoff',p.band==='All')}const s=p.sync==='Off';const e=q('sdepth');if(e)e.classList.toggle('phoff',s)},
    key:f=>{const p=f.p||{};return[p.amt,p.pitch,p.spread,p.dir,p.fb,p.mix].join(',')},paint:phyPrismPaint});
}}catch(e){console.warn('Fortuan 4:2:1 Prism',e)}
/* ===== end task PHY3 P1 ===== */
