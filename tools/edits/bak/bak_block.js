/* ===== task BAK (Ilja, 15 Dec 2026): bake what never changes, so the browser does not draw it again and again =====
   Ilja: "analyze the whole DAW and see if you can bake in more things like this ... this should have been baked in all along".
   Ranked list and measurements: docs/perf/baking-audit.md. Every piece has its own switch UI.bak<Piece>=false (old drawing); UI.bakX=false = all off.
     Edge   the glass edge light (the ::before hairline ring and ::after inner glow of .lg / .fwin / #ctxm / .modal>div / .setw) is drawn
            from colours multiplied by --edge. Edge light is 0 by default (Settings), so every panel drew fully transparent gradients
            through an xor mask, on the panel's whole area, at each repaint (the dock: 12.6 ms of 34 ms headless). While --edge is 0 and
            no live edge (--elb) is set, those two pseudo-elements are not drawn at all. Pixel-identical: they were invisible.
     Dial   filmstrip dials (as audio plug-ins do): each device dial (#fxin .kn) gets its moving parts (value arc, pointer, value dot) and the
            static ring (ticks, track arc) pre-drawn once at 256 positions into one picture per look (colours, size, screen sharpness), shown as
            the dial's own background; a value change only moves the background (no SVG geometry, no layout). The live SVG parts move into a
            hidden copy inside the dial (paintCtl and the KRW screens keep working on them); the static ring stays in place, invisible, so the
            screen layout still measures it. Re-made on a theme, size, zoom or class change (one scan 250 ms after it). Value steps of 270/255
            degrees (about a third of a device pixel at the arc end on a 38 px dial). On by default on sharp (Retina) screens only, where the
            picture is identical to the eye; on a 1x screen it is slightly softer, so there it is opt-in (UI.bakDial=true). Measured headless
            with all 17 dials of a device moving every frame: dial layout 49.5 -> 38.7 ms/s; small, the dial's own text and lights cost more.
     Solid  the arrangement canvas #arr is made with alpha:false (bak_edit.py puts a tiny getContext patch at the top of the first script,
            because context attributes are fixed at the first call). It paints every pixel itself (checked in all themes and looks); the
            glass holes are a clip-path, so they stay holes. The compositor can then skip the full-size glass canvas under it.
            UI.bakSolid=false = transparent as before, from the next start.
   Counters: BAK_HOOKS.n(). Names start with bak / BAK. */
const BAK={n:{edge:0,kfScan:0,kfBake:0,kfUse:0,kfOff:0,kfMove:0,kfSkip:0}};
function bakOn(k){try{return UI.bakX!==false&&(!k||UI['bak'+k]!==false)}catch(e){return false}}
{const st=document.createElement('style');st.id='bakCss';
 const P=['.lg','.fwin','#ctxm','.modal>div','.setw'],S=[];for(const p of P)for(const w of['::before','::after'])S.push('html.bakE0 '+p+w);
 st.textContent=S.join(',')+'{display:none!important}';document.head.appendChild(st)}
/* Edge: follow --edge as applyTrans writes it (the only writer) */
function bakEdge(){const r=document.documentElement,v=r.style.getPropertyValue('--edge'),z=bakOn('Edge')&&v!==''&&!(parseFloat(v)>0);
  if(r.classList.contains('bakE0')!==z){r.classList.toggle('bakE0',z);BAK.n.edge++}}
{const _a=applyTrans;applyTrans=function(){const x=_a.apply(this,arguments);try{bakEdge();bakKfSoon&&bakKfSoon()}catch(e){}return x}}
try{bakEdge()}catch(e){}
/* Dial: filmstrip pictures */
const BKF={N:256,C:16,cache:new Map(),max:24,t:0,mo:null,ids:new Map()};
function bakKfId(key){let i=BKF.ids.get(key);if(!i){i='k'+(BKF.ids.size+1);BKF.ids.set(key,i)}return i}
function bakKfKids(sv){const o=[];for(const c of sv.children){const k=c.classList;if(k.contains('scT')||k.contains('scD')||k.contains('kb')||k.contains('kv')||k.contains('ki'))o.push(c);else return null}return o}
function bakKfSt(c){/* our own hiding of the static ring must not count: read the style without it */const ours=c.style.getPropertyValue('visibility')==='hidden'&&c.style.getPropertyPriority('visibility')==='important';if(ours)c.style.removeProperty('visibility');const s=getComputedStyle(c),o=bakKfSt2(s);if(ours)c.style.setProperty('visibility','hidden','important');return o}
function bakKfSt2(s){return{d:s.display,v:s.visibility,st:s.stroke,sw:s.strokeWidth,lc:s.strokeLinecap,lj:s.strokeLinejoin,f:s.fill,o:+s.opacity*(+s.strokeOpacity||1),fo:+s.opacity*(+s.fillOpacity||1),ve:s.vectorEffect}}
/* draw one frame: the dial at value n, the parts in their DOM order, in viewBox units */
function bakKfDraw(g,parts,n,bi){const a=-135+270*n,a0=bi?0:-135;
  for(const P of parts){const s=P.s;if(s.d==='none'||s.v==='hidden')continue;const k=P.k;g.lineCap=s.lc||'butt';g.lineJoin=s.lj||'miter';
    if(k==='scD'){const q=kp(a,16.3);if(s.f&&s.f!=='none'){g.globalAlpha=s.fo;g.fillStyle=s.f;g.beginPath();g.arc(q[0],q[1],P.r,0,Math.PI*2);g.fill()}continue}
    let path=null;if(k==='kv'){const d=arcD(Math.min(a0,a),Math.max(a0,a));if(!d)continue;path=new Path2D(d)}
    else if(k==='ki'){const q=kp(a,9.5);path=new Path2D('M18 18L'+q[0].toFixed(2)+' '+q[1].toFixed(2))}
    else{if(!P.d)continue;path=new Path2D(P.d)}
    if(s.f&&s.f!=='none'&&k!=='ki'&&k!=='kv'){g.globalAlpha=s.fo;g.fillStyle=s.f;g.fill(path)}
    if(s.st&&s.st!=='none'){const w=parseFloat(s.sw);if(!(w>0))continue;g.globalAlpha=s.o;g.strokeStyle=s.st;g.lineWidth=s.ve==='non-scaling-stroke'?w*P.u:w;g.stroke(path)}}
  g.globalAlpha=1}
function bakKfAtlas(key,dw,dh,parts,bi){let A=BKF.cache.get(key);if(A){A.t=performance.now();return A}
  const N=BKF.N,C=BKF.C,R=Math.ceil(N/C),cv=document.createElement('canvas');cv.width=C*dw;cv.height=R*dh;const g=cv.getContext('2d');
  const sc=Math.min(dw,dh)/36,ox=(dw-36*sc)/2,oy=(dh-36*sc)/2;
  for(let i=0;i<N;i++){g.setTransform(sc,0,0,sc,(i%C)*dw+ox,Math.floor(i/C)*dh+oy);g.save();g.beginPath();g.rect(-ox/sc,-oy/sc,dw/sc,dh/sc);g.clip();bakKfDraw(g,parts,i/(N-1),bi);g.restore()}
  A={url:'',t:performance.now(),w:dw,h:dh,wait:[]};BKF.cache.set(key,A);BAK.n.kfBake++;
  cv.toBlob(b=>{if(!b){BKF.cache.delete(key);return}A.url=URL.createObjectURL(b);const w=A.wait;A.wait=[];for(const f of w)try{f()}catch(e){}},'image/png');
  if(BKF.cache.size>BKF.max){let ok=null,ot=1e18;for(const[k,v]of BKF.cache)if(v!==A&&v.t<ot&&v.url){ot=v.t;ok=k}
    if(ok!=null&&!document.querySelector('.kn.bakKf[data-bkf="'+bakKfId(ok)+'"]')){URL.revokeObjectURL(BKF.cache.get(ok).url);BKF.cache.delete(ok)}}
  return A}
function bakKfVal(el){const C=CT.get(el.dataset.c);if(!C||C.kind!=='kn')return null;try{return{n:Math.max(0,Math.min(1,C.spec.n(C.get()))),bi:!!C.spec.bi}}catch(e){return null}}
function bakKfPos(el){const B=el._bkf;if(!B)return;const v=bakKfVal(el);if(!v)return;const i=Math.round(v.n*(BKF.N-1));if(i===B.i){BAK.n.kfSkip++;return}B.i=i;
  B.sv.style.setProperty('background-position',(-(i%BKF.C)*B.cw).toFixed(3)+'px '+(-Math.floor(i/BKF.C)*B.ch).toFixed(3)+'px','important');BAK.n.kfMove++}
/* undo: the moving parts go back into the dial's own picture, in their places */
function bakKfOff(el){const B=el._bkf;if(!B)return;el._bkf=null;BAK.n.kfOff++;
  for(const c of B.kids){c.style.removeProperty('visibility');if(c.parentNode!==B.sv)B.sv.appendChild(c)}
  /* restore the original order */for(const c of B.kids)B.sv.appendChild(c);
  if(B.hold&&B.hold.parentNode)B.hold.remove();if(B.ph)for(const q of B.ph)q.remove();for(const p of['background-image','background-size','background-position','background-repeat','background-origin','background-clip'])B.sv.style.removeProperty(p);
  el.classList.remove('bakKf');el.removeAttribute('data-bkf')}
function bakKfOne(el){const sv=el.querySelector(':scope>svg:not(.bakKs)'),v=bakKfVal(el);
  if(!sv||!v){bakKfOff(el);return}
  const B0=el._bkf,kids=B0?B0.kids:bakKfKids(sv);if(!kids||!kids.length||!kids.some(c=>c.classList.contains('kv'))){bakKfOff(el);return}
  const ss=getComputedStyle(sv);if(!B0&&((ss.backgroundImage&&ss.backgroundImage!=='none')||!/rgba\(0, 0, 0, 0\)|transparent/.test(ss.backgroundColor))){bakKfOff(el);return}
  /* the viewBox fills the content box (some dials have padding); the picture goes there too (background origin and clip = content box) */
  const r=sv.getBoundingClientRect(),px=x=>parseFloat(x)||0,ph=px(ss.paddingLeft)+px(ss.paddingRight)+px(ss.borderLeftWidth)+px(ss.borderRightWidth),pv=px(ss.paddingTop)+px(ss.paddingBottom)+px(ss.borderTopWidth)+px(ss.borderBottomWidth),bb=ss.boxSizing==='border-box',
    cw=px(ss.width)-(bb?ph:0),ch=px(ss.height)-(bb?pv:0);if(!(r.width>2&&r.height>2&&cw>2&&ch>2)){return}
  const sx=r.width/(cw+ph),sy=r.height/(ch+pv),dpr=(window.XLT_DPR0?XLT_DPR0():window.devicePixelRatio)||1/* sharp also when Extra light draws canvases at 1x */,dw=Math.max(2,Math.round(cw*sx*dpr)),dh=Math.max(2,Math.round(ch*sy*dpr)),u=36/Math.min(cw,ch);
  const parts=kids.map(c=>{const k=['scT','scD','kb','kv','ki'].find(x=>c.classList.contains(x));return{k,s:bakKfSt(c),d:c.getAttribute('d'),r:+c.getAttribute('r')||1.15,u}});
  const key=[dw,dh,v.bi?1:0,u.toFixed(3),parts.map(P=>P.k+':'+Object.values(P.s).join(',')+':'+(P.k==='scT'||P.k==='kb'?P.d:'')+':'+(P.k==='scD'?P.r:'')).join('|')].join('#');
  if(B0&&B0.key===key&&B0.cw===cw&&B0.ch===ch){bakKfPos(el);return}
  const A=bakKfAtlas(key,dw,dh,parts,v.bi);
  const apply=()=>{if(!el.isConnected||!bakKfWant())return;
    let B=el._bkf;if(!B){let hold=document.createElementNS('http://www.w3.org/2000/svg','svg');hold.setAttribute('class','bakKs');hold.setAttribute('aria-hidden','true');
      B=el._bkf={sv,kids,hold,key:'',i:-1,cw,ch};
      for(const c of kids){if(c.classList.contains('scT')||c.classList.contains('kb'))c.style.setProperty('visibility','hidden','important');else{
        /* the value dot pokes out of the ring: an invisible copy stays where it was, so the dial screen measures the same box */
        if(c.classList.contains('scD')){const q=c.cloneNode(false);q.setAttribute('class','bakScD');q.style.setProperty('visibility','hidden','important');c.before(q);(B.ph||(B.ph=[])).push(q)}hold.appendChild(c)}}
      el.appendChild(hold);el.classList.add('bakKf');BAK.n.kfUse++}
    B.key=key;B.cw=cw;B.ch=ch;B.i=-1;el.setAttribute('data-bkf',bakKfId(key));
    sv.style.setProperty('background-image','url('+A.url+')','important');sv.style.setProperty('background-repeat','no-repeat','important');sv.style.setProperty('background-origin','content-box','important');sv.style.setProperty('background-clip','content-box','important');
    sv.style.setProperty('background-size',(BKF.C*cw).toFixed(3)+'px '+(Math.ceil(BKF.N/BKF.C)*ch).toFixed(3)+'px','important');bakKfPos(el)};
  if(A.url)apply();else A.wait.push(apply)}
/* on by default only on sharp screens (device pixel ratio 1.5 or more): there the picture is identical to the eye; at 1x it is a touch softer, so it waits for UI.bakDial=true */
function bakKfWant(){if(!bakOn('Dial'))return false;let d=1;try{d=window.XLT_DPR0?XLT_DPR0():window.devicePixelRatio||1}catch(e){}return UI.bakDial===true||d>=1.5}
function bakKfScan(){BKF.t=0;BAK.n.kfScan++;if(!bakKfWant()){for(const el of document.querySelectorAll('.kn.bakKf'))bakKfOff(el);return}
  const fx=document.getElementById('fxin');if(!fx)return;for(const el of fx.querySelectorAll('.kn'))try{bakKfOne(el)}catch(e){bakKfOff(el)}}
function bakKfSoon(ms){if(BKF.t)clearTimeout(BKF.t);BKF.t=setTimeout(()=>{if(document.hidden){bakKfSoon(1000);return}try{bakKfScan()}catch(e){}},ms??250)}
{const st=document.createElement('style');st.textContent='.kn>svg.bakKs{display:none!important}';document.head.appendChild(st)}
{const _p=paintCtl;paintCtl=function(el){const r=_p.apply(this,arguments);if(el&&el._bkf)try{bakKfPos(el)}catch(e){}return r}}
{const _r=renderFx;renderFx=function(){const r=_r.apply(this,arguments);bakKfSoon();return r}}
addEventListener('resize',()=>bakKfSoon());
/* a look, theme or size change: classes on html/body (not their inline style: some of it is written every frame) and the apply functions */
try{BKF.mo=new MutationObserver(()=>bakKfSoon());BKF.mo.observe(document.documentElement,{attributes:true,attributeFilter:['class']});BKF.mo.observe(document.body,{attributes:true,attributeFilter:['class']})}catch(e){}
{const _s=applyScale;applyScale=function(){const r=_s.apply(this,arguments);bakKfSoon(400);return r}}
{const _t=tmApply;tmApply=function(){const r=_t.apply(this,arguments);bakKfSoon();return r}}
{const _m=pmApply;pmApply=function(){const r=_m.apply(this,arguments);bakKfSoon();return r}}
bakKfSoon(1500);
window.BAK_HOOKS={n:()=>({...BAK.n,kfCache:BKF.cache.size,solid:!!window.__bakSolid}),edge:bakEdge,dials:bakKfScan};
/* ===== end of task BAK ===== */
