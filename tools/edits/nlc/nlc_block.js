/* ===== task NLC (Ilja, 15 Dec 2026): Extra light's unseen savings in the normal looks; blurred shadows baked =====
   Ilja: "can we implement all those [Extra light lessons in the normal look]? ... are there blurred shadows throughout the whole DAW that we can
   cut? ... Or can we not have the blurred shadows baked in so it doesn't have to re-render it?" Only changes nobody can see; each has a switch:
     Sec   the arrangement's section names: their soft shadow (canvas shadowBlur 3, 4 to 10 blurred texts every frame while playing) is drawn
           once per name into a small picture and then copied; with the section strip hidden they were still drawn into a 0-high clip, now
           skipped (UI.nlcSec=false = old way)
     Eq    the Pro EQ display's output curve glow (shadowBlur 8, every frame while the spectrum moves) is drawn once per curve shape and
           copied until a band changes (UI.nlcEq=false)
     Mx15  the Mixer's shared picture canvas at 1.5x instead of 2x on a Retina screen (0.56 of the pixels; UI.nlcMx15=false)
     Bake  blurred inset shadows (the sunk-in wells: Mixer effects lists and the like) drawn ONCE into a 9-slice picture used as a
           border-image, so a repaint copies a picture instead of blurring again. Only rules whose elements have a see-through border and one
           corner radius, in the Mixer and the device panel; the hard (unblurred) shadow parts stay box-shadows (UI.nlcBake=false)
   UI.nlcX=false switches all of them off. Counters NLC_HOOKS.n(). Names start with nlc / NLC. */
const NLC={sec:new Map(),eq:new Map(),n:{secHidden:0,secHit:0,secMiss:0,eqHit:0,eqMiss:0,mx15:0}};
function nlcOn(k){try{return UI.nlcX!==false&&(!k||UI['nlc'+k]!==false)}catch(e){return false}}
/* the device-pixel spot of a CSS point under g's transform; null when the transform turns or skews (the old way draws then) */
function nlcDev(g,x,y){const t=g.getTransform();if(t.b||t.c||t.a<=0||t.d<=0)return null;return{t,x:t.a*x+t.e,y:t.d*y+t.f}}
/* Sec: one picture per name, font, scale and sub-pixel spot (eighth pixels), copied 1:1 at a whole device pixel */
function nlcSecTxt(g,txt,x,y,sh){if(!nlcOn('Sec'))return false;if(sh<1){NLC.n.secHidden++;return true}/* the strip is hidden (clip of 0 height): nothing to draw */const P=nlcDev(g,x,y);if(!P)return false;const a=P.t.a,M=8,fx=Math.round((P.x-Math.floor(P.x))*8)/8,fy=Math.round((P.y-Math.floor(P.y))*8)/8,font=g.font,fill=g.fillStyle;
  const key=txt+'|'+font+'|'+fill+'|'+a+'|'+P.t.d+'|'+fx+'|'+fy;let c=NLC.sec.get(key);
  if(!c){NLC.n.secMiss++;if(NLC.sec.size>160)NLC.sec.clear();c=document.createElement('canvas');const q=c.getContext('2d');q.font=font;const tw=q.measureText(txt).width;
    c.width=Math.ceil(tw*a)+2*M+2;c.height=Math.ceil(16*P.t.d)+2*M;c._ox=M;c._oy=Math.ceil(12*P.t.d)+M;
    q.setTransform(a,0,0,P.t.d,c._ox+fx,c._oy+fy);q.font=font;q.fillStyle=fill;q.shadowColor='rgba(0,0,0,.8)';q.shadowBlur=3;q.fillText(txt,0,0);NLC.sec.set(key,c)}else NLC.n.secHit++;
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c,Math.floor(P.x)-c._ox,Math.floor(P.y)-c._oy);g.restore();return true}
/* Eq: the glowing output curve of one Pro EQ display, kept while its shape, size and spot stay the same */
function nlcEqGlow(g,f,MT,n,og,dy,w,h){if(!nlcOn('Eq'))return false;const P=nlcDev(g,0,0);if(!P)return false;const M=12,t=P.t;
  let hs=2166136261;const Y=new Float32Array(n);for(let k=0;k<n;k++){const y=dy(clamp(20*Math.log10(MT[k]*og),-30,30));Y[k]=y;hs=Math.imul(hs^Math.round(y*64),16777619)}
  const fx=P.x-Math.floor(P.x),fy=P.y-Math.floor(P.y),key=hs+'|'+n+'|'+w+'|'+h+'|'+t.a+'|'+t.d+'|'+fx.toFixed(3)+'|'+fy.toFixed(3);let e=NLC.eq.get(f);
  if(!e||e.key!==key){NLC.n.eqMiss++;const c=e&&e.c||document.createElement('canvas'),W=Math.ceil(w*t.a)+2*M+1,H=Math.ceil(h*t.d)+2*M+1;if(c.width!==W||c.height!==H){c.width=W;c.height=H}const q=c.getContext('2d');
    q.setTransform(1,0,0,1,0,0);q.clearRect(0,0,W,H);q.setTransform(t.a,0,0,t.d,M+fx,M+fy);q.beginPath();for(let k=0;k<n;k++)k?q.lineTo(k*2,Y[k]):q.moveTo(0,Y[k]);
    q.shadowColor='rgba(255,210,122,.6)';q.shadowBlur=8;q.strokeStyle='#ffd27a';q.lineWidth=2;q.stroke();e={c,key};NLC.eq.set(f,e)}else NLC.n.eqHit++;
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(e.c,Math.floor(P.x)-M,Math.floor(P.y)-M);g.restore();return true}
/* Mx15: the Mixer's shared canvas resolution (read by mxcGeo) */
function nlcMxD(){const r=window.devicePixelRatio||1;if(nlcOn('Mx15')&&r>=1.75){NLC.n.mx15++;return 1.5}return r}

/* Bake: blurred inset box-shadows as a baked 9-slice border-image (one picture per rule and screen scale) */
const NLCB={sheet:null,sig:'',csig:'',cand:null,img:new Map(),n:0,rules:[],t:0,t0:0,ms:0};
function nlcbSplit(v){const out=[];let d=0,c='';for(const ch of v){if(ch==='(')d++;else if(ch===')')d--;if(ch===','&&!d){out.push(c.trim());c=''}else c+=ch}if(c.trim())out.push(c.trim());return out}
function nlcbParse(sh){const col=(sh.match(/(rgba?|hsla?)\([^)]*\)|#[0-9a-f]{3,8}\b/i)||[])[0];if(!col)return null;const L=sh.replace(col,' ').replace(/!important/,'').match(/-?\d*\.?\d+(px)?\b/g)||[];const n=L.map(parseFloat);
  return{inset:/\binset\b/.test(sh),x:n[0]||0,y:n[1]||0,b:n[2]||0,s:n[3]||0,col,src:sh.replace(/!important/,'').trim()}}
function nlcbAlpha(c){const m=String(c).match(/rgba?\(([^)]*)\)/);if(!m)return 1;const p=m[1].split(/[ ,\/]+/).filter(Boolean);return p.length>3?parseFloat(p[3]):1}
function nlcbImg(parts,R,bw,k,S){const W=(2*S+4),c=document.createElement('canvas');c.width=Math.round(W*k);c.height=Math.round(W*k);const g=c.getContext('2d');g.scale(k,k);
  const rr=(x,y,w,h,r)=>{r=Math.max(0,Math.min(r,w/2,h/2));g.moveTo(x+r,y);g.arcTo(x+w,y,x+w,y+h,r);g.arcTo(x+w,y+h,x,y+h,r);g.arcTo(x,y+h,x,y,r);g.arcTo(x,y,x+w,y,r);g.closePath()};
  const px=bw,py=bw,pw=W-2*bw,ph=W-2*bw,pr=Math.max(0,R-bw);
  for(const s of parts.slice().reverse()){g.save();g.beginPath();rr(px,py,pw,ph,pr);g.clip();
    const F=400,D=4000;g.translate(-D,0);g.beginPath();g.rect(-F,-F,2*F+W,2*F+W);rr(px+s.s+s.x,py+s.s+s.y,pw-2*s.s,ph-2*s.s,Math.max(0,pr-s.s));/* the hole; the shape itself lies far to the left, only its shadow lands */
    g.shadowColor=s.col;g.shadowBlur=s.b*k;g.shadowOffsetX=D*k;g.shadowOffsetY=0;g.fillStyle='#000';g.fill('evenodd');g.restore()}
  return c}
function nlcBakeScan(){if(!document.body)return;const on=nlcOn('Bake'),Z=(typeof ZOOM==='number'&&ZOOM)||1,k=Math.round((window.devicePixelRatio||1)*Z*100)/100;
  if(!NLCB.sheet){const el=document.createElement('style');el.id='nlcBake';document.head.appendChild(el);NLCB.sheet=el}
  const el=NLCB.sheet;if(el!==document.head.lastElementChild)document.head.appendChild(el);el.sheet&&(el.sheet.disabled=!on);if(!on)return;
  const mw=document.getElementById('mixWin'),fx=document.getElementById('fxin'),ss=document.styleSheets.length,sig=k+'|'+ss+'|'+pmEff()+'|'+(mw&&!mw.hidden?1:0)+'|'+(fx?fx.childElementCount:0);if(sig===NLCB.sig)return;NLCB.sig=sig;NLCB.t0=performance.now();
  /* the candidate rules (blurred inset parts, plain values) are collected once per set of style sheets */
  const csig=ss+'|'+pmEff();if(NLCB.csig!==csig){NLCB.csig=csig;const C=[];const walk=rules=>{for(const r of rules){try{if(r.type===4&&r.cssRules){if(matchMedia(r.conditionText).matches)walk(r.cssRules);continue}if(r.type!==1)continue;
      const v=r.style.getPropertyValue('box-shadow');if(!v||v.indexOf('inset')<0||/var\(|calc\(/.test(v))continue;const parts=nlcbSplit(v).map(nlcbParse);if(parts.some(x=>!x))continue;
      const soft=parts.filter(x=>x.inset&&x.b>.5);if(soft.length)C.push({sel:r.selectorText,parts,soft})}catch(e){}}};
    for(const sh of document.styleSheets){if(sh.ownerNode===el||(sh.ownerNode&&/^(xltSoft|kind)/.test(sh.ownerNode.id||'')))continue;try{walk(sh.cssRules)}catch(e){}}NLCB.cand=C}
  const mine=new Set(NLCB.rules.map(x=>x[0]));/* our own pictures stay on (switching the sheet off and on would restyle the whole page twice) */
  const out=[];const seen=new Set(),done=[];
  for(const{sel,parts,soft}of NLCB.cand||[]){try{if(seen.has(sel))continue;let els;try{els=[...document.querySelectorAll(sel)].filter(e=>e.closest('#mixWin,#fxin'))}catch(e){continue}if(!els.length)continue;
    let R=null,bw=null,ok=true,minS=1e9;for(const e of els.slice(0,40)){const cs=getComputedStyle(e);if(cs.display==='none')continue;const rs=[cs.borderTopLeftRadius,cs.borderTopRightRadius,cs.borderBottomLeftRadius,cs.borderBottomRightRadius].map(parseFloat);
      const bs=[cs.borderTopWidth,cs.borderRightWidth,cs.borderBottomWidth,cs.borderLeftWidth].map(parseFloat);const bc=[cs.borderTopColor,cs.borderRightColor,cs.borderBottomColor,cs.borderLeftColor];
      if(rs.some(x=>x!==rs[0])||/%/.test(cs.borderTopLeftRadius)||bs.some(x=>x!==bs[0])||bc.some((c,i)=>bs[i]>0&&nlcbAlpha(c)>0)||(cs.borderImageSource!=='none'&&!(mine.has(sel)&&cs.borderImageSource.indexOf('data:image/png')>=0))||(nlcbSplit(cs.boxShadow).length!==parts.length&&!(mine.has(sel)&&nlcbSplit(cs.boxShadow).length===parts.length-soft.length))){ok=false;break}
      if(R==null){R=rs[0];bw=bs[0]}else if(R!==rs[0]||bw!==bs[0]){ok=false;break}const b=e.getBoundingClientRect();if(b.width>1)minS=Math.min(minS,b.width,b.height)/Z}
    if(!ok||R==null)continue;const S=Math.ceil(Math.max(...soft.map(x=>Math.abs(x.x)+Math.abs(x.y)+Math.max(0,x.s)+1.5*x.b))+R+bw+1);if(minS<2*S+1)continue;
    seen.add(sel);const key=sel+'|'+k+'|'+R+'|'+bw;let url=NLCB.img.get(key);if(!url){url=nlcbImg(soft,R,bw,k,S).toDataURL('image/png');NLCB.img.set(key,url)}
    const keep=parts.filter(x=>!(x.inset&&x.b>.5)).map(x=>x.src).join(', ')||'none';
    out.push(sel.split(',').map(x=>x.trim()+':not(#nlcBakeX)').join(',')+'{box-shadow:'+keep+'!important;border-image:url('+url+') '+Math.round(S*k)+' / '+S+'px / 0 stretch!important}');done.push([sel,soft.length,els.length,S])}catch(e){}}NLCB.rules=done;
  const tx=out.join('\n');if(el.textContent!==tx)el.textContent=tx;NLCB.n=out.length;NLCB.ms=performance.now()-NLCB.t0}
function nlcBakeSoon(){clearTimeout(NLCB.t);NLCB.t=setTimeout(()=>{try{nlcBakeScan()}catch(e){console.error('task NLC bake',e)}},700)/* after the open has been painted (styles are ready then, and the light engine has added its Mixer sheet); never in the open itself */}
{const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);nlcBakeSoon();return r};if(window.renderMixer===_r)window.renderMixer=renderMixer}
{const _f=renderFx;renderFx=function(){const r=_f.apply(this,arguments);nlcBakeSoon();return r};if(window.renderFx===_f)window.renderFx=renderFx}
{const _p=pmApply;pmApply=function(){const r=_p.apply(this,arguments);NLCB.sig='';try{nlcBakeScan()}catch(e){}return r}}
addEventListener('resize',()=>{NLCB.sig='';setTimeout(()=>{try{nlcBakeScan()}catch(e){}},300)});
window.nlcSecTxt=nlcSecTxt;window.nlcEqGlow=nlcEqGlow;window.nlcMxD=nlcMxD;
window.NLC_HOOKS={on:nlcOn,bake:()=>{NLCB.sig='';nlcBakeScan();return NLCB.rules},n:()=>Object.assign({},NLC.n,{sec:NLC.sec.size,eq:NLC.eq.size,baked:NLCB.n,bakeMs:NLCB.ms}),clear:()=>{NLC.sec.clear();NLC.eq.clear()}};
/* ===== end of task NLC ===== */
