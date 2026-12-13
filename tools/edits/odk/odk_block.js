/* vVERSION (task ODK, Ilja 13 Dec 2026): the space outside the song gets its own grids. Stage 1 of the loop dock: surfaces only, nothing plays there yet.
   Right of the song end (UI.odkR): fade (standard: the song grid fades out over 5 bars), hatch, dots, bars (dashed bar lines), cross, none.
   Left of the song start = the loop dock (UI.odkL): ladder (standard: bands that double at 1, 2, 4, 8 bars from the dock's start line, with dotted bar lines),
   beat (beat dots along each row), weave (woven tray), none, and the right-hand styles except fade. The dock's start line sits ODK.bars + 1 bars before the song.
   Where to choose: Settings > Editing > "Outside the song"; the Grid menu on the top bar (right side only); the small loop button at the dock's start line in
   the ruler, or a right-click on empty dock space (left side only). UI.odkX=false restores the old look (one grid everywhere).
   CPU: drawn inside the arrangement's own redraw (lglGrid, the ruler pass); no loop, timer or DOM. Lightest (body.fxmin) and Live mode from Strong up (body.lvm3)
   draw both sides plain. The weave is one 6x6 pattern picture made once. */
const ODK={bars:8,R:[['fade','Fade out'],['hatch','Fine hatch'],['dots','Dots'],['bars','Dashed bar lines'],['cross','Crosses'],['none','Nothing']],
 L:[['ladder','Length ladder with dotted bar lines'],['beat','Beat dots on each row'],['weave','Woven tray'],['hatch','Fine hatch'],['dots','Dots'],['bars','Dashed bar lines'],['cross','Crosses'],['none','No grid']],pat:null,btn:null};
function odkOn(){return UI.odkX!==false}
function odkR(){const v=UI.odkR;return ODK.R.some(o=>o[0]===v)?v:'fade'}
function odkL(){const v=UI.odkL;return ODK.L.some(o=>o[0]===v)?v:'ladder'}
function odkBar(){return Math.max(1,barStart(1)-barStart(0))}
/* the dock's start line, in beats (negative): every loop will start here and run towards the song */
function odkStart(){return-(ODK.bars+1)*odkBar()}
function odkLeft(){return odkOn()?-odkStart()+odkBar()*.75:0}
function odkLite(){const c=document.body.classList;return c.contains('fxmin')||c.contains('lvm3')}
function odkSet(side,v){const k=side==='L'?'odkL':'odkR',def=side==='L'?'ladder':'fade';if(!ODK[side].some(o=>o[0]===v))return false;UI[k]=v===def?undefined:v;try{saveUI()}catch(e){}dirty=true;odkPaintSet();return true}
function odkRows(h){const R=[];S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;const th=lgzTh(t),y=AY+TRY[i]-V.y;if(y>h||y+th<AY)return;R.push([y,th])});return R}
function odkWeave(g){if(ODK.pat)return ODK.pat;const c=document.createElement('canvas');c.width=c.height=6;const q=c.getContext('2d');q.fillStyle='rgba(255,255,255,.05)';q.fillRect(0,0,3,1);q.fillRect(3,3,3,1);return ODK.pat=g.createPattern(c,'repeat')}
/* one style in the box xa..xb (already clipped). a0 = the beat the bars count from, bl = bar length there, dir = 1 right of the song, -1 in the dock */
function odkStyle(g,st,o,xa,xb,ye,h,a0,bl){const rgb=o.rgb,dp=o.dpr,px=v=>Math.round(v*dp)/dp,y0=AY,hh=ye-AY,ppb=o.ppb,k=Math.max(.6,Math.min(1.6,(o.bar||.06)/.06));
  const bA=a0+Math.floor(((xa-X0)/ppb+V.x-a0)/bl)*bl,bB=V.x+(xb-X0)/ppb;let n=1;while(n*bl*ppb<14)n*=2;
  if(st==='hatch'){g.strokeStyle='rgba('+rgb+','+(.075*k).toFixed(3)+')';g.lineWidth=1;g.beginPath();const s=9,x0=xa-hh-((xa-hh)%s+s)%s;for(let x=x0;x<xb;x+=s){g.moveTo(x,y0+hh);g.lineTo(x+hh,y0)}g.stroke();return}
  if(st==='weave'){g.fillStyle=odkWeave(g);g.fillRect(xa,y0,xb-xa,hh);g.fillStyle='rgba('+rgb+',.2)';for(let b=bA;b<=bB;b+=n*bl)g.fillRect(px(o.x(b)),y0,o.hp,7);return}
  if(st==='bars'){g.fillStyle='rgba('+rgb+','+(.2*k).toFixed(3)+')';g.beginPath();for(let b=bA;b<=bB;b+=n*bl){const x=px(o.x(b));for(let y=y0+((V.y%9)+9)%9-9;y<ye;y+=9)g.rect(x,y,o.hp,2)}g.fill();return}
  const R=odkRows(h);
  if(st==='cross'){let m=n;while(m*bl*ppb<44)m*=2;g.fillStyle='rgba('+rgb+','+(.22*k).toFixed(3)+')';g.beginPath();for(let b=bA;b<=bB;b+=m*bl){const x=px(o.x(b));for(const r of R){const y=px(r[0]+r[1]);g.rect(x-4,y-o.hp,9,o.hp);g.rect(x,y-4-o.hp,o.hp,9)}}g.fill();return}
  if(st==='dots'||st==='beat'){let q=1;while(q*ppb<12)q*=2;const stp=Math.min(q,n*bl),tb=st==='beat',aS='rgba('+rgb+','+(.3*k).toFixed(3)+')',aB='rgba('+rgb+','+(.42*k).toFixed(3)+')';
    for(const pass of[0,1]){g.fillStyle=pass?aB:aS;g.beginPath();for(let b=bA;b<=bB;b+=stp){const bar=Math.abs((b-a0)/bl-Math.round((b-a0)/bl))<1e-6;if(tb?bar!==!!pass:pass)continue;const x=px(o.x(b)),s=tb&&bar?3:1.5;
      for(const r of R){if(tb){g.rect(x-s/2+.5,px(r[0]+r[1]/2)-s/2,s,s)}else if(r[1]>=30){for(let i=1;i<=3;i++)g.rect(x,px(r[0]+r[1]*i/3)-2,1.5,1.5)}else g.rect(x,px(r[0]+r[1])-2,1.5,1.5)}}g.fill()}return}}
/* the song grid itself (bands and lines) carried on past the end, fading out over 5 bars */
function odkFade(g,o,xe,xb,ye,eb){const bl=odkBar(),N=5;for(let i=0;i<N;i++){const a=eb+i*bl,x0=o.x(a),x1=o.x(a+bl);if(x0>xb)break;if(x1<X0)continue;g.save();g.beginPath();g.rect(x0,AY,x1-x0,ye-AY);g.clip();g.globalAlpha=1-(i+.5)/N;
    const q=Object.assign({},o,{b0:a,b1:a+bl,h:ye-AY});dsA1Bands(g,q);dsA1Lines(g,q);g.restore()}}
/* the dark veil after the song end: with Fade out it comes in over the same 5 bars instead of at a hard edge */
function odkVeil(g,xe){if(!odkOn()||odkR()!=='fade'||odkLite())return'rgba(0,0,0,.42)';const G=g.createLinearGradient(xe,0,xe+5*odkBar()*V.ppb,0);G.addColorStop(0,'rgba(0,0,0,0)');G.addColorStop(1,'rgba(0,0,0,.42)');return G}
/* called from lglGrid in place of the one grid: song grid between start and end, then each outside in its own style */
function odkGrid(g,o,w,h){const ye=Math.min(h,AY+TOTH-V.y);if(ye<=AY)return;const eb=Math.max(songEnd(),loopEnd()),xs=X0+(0-V.x)*V.ppb,xe=X0+(eb-V.x)*V.ppb,xl=Math.max(X0,xs),xr=Math.min(w,xe),lite=odkLite(),bl=odkBar();
  if(xr>xl){g.save();g.beginPath();g.rect(xl,AY,xr-xl,ye-AY);g.clip();o.h=ye-AY;dsA1Bands(g,o);dsA1Lines(g,o);g.restore()}
  if(xe<w){const xa=Math.max(X0,xe),st=lite?'none':odkR();if(st!=='none'){g.save();g.beginPath();g.rect(xa,AY,w-xa,ye-AY);g.clip();if(st==='fade')odkFade(g,o,xe,w,ye,eb);else odkStyle(g,st,o,xa,w,ye,h,eb,bl);g.restore()}}
  if(xs>X0){const xb=Math.min(w,xs),st=lite?'none':odkL(),L=odkStart(),xL=o.x(L),dp=o.dpr,px=v=>Math.round(v*dp)/dp;g.save();g.beginPath();g.rect(X0,AY,xb-X0,ye-AY);g.clip();
    g.fillStyle='rgba(0,0,0,.34)';g.fillRect(X0,AY,xb-X0,ye-AY);
    if(st==='ladder'){let p=0,i=0;for(const n of[1,2,4,8,16,32]){if(n>ODK.bars)break;const x0=px(o.x(L+p*bl)),x1=px(o.x(L+n*bl));if(!(i&1)){g.fillStyle='rgba('+o.rgb+',.045)';g.fillRect(x0,AY,x1-x0,ye-AY)}g.fillStyle='rgba('+o.rgb+',.17)';g.fillRect(x1,AY,o.hp,ye-AY);p=n;i++}
      let n=1;while(n*bl*o.ppb<14)n*=2;g.fillStyle='rgba('+o.rgb+',.24)';g.beginPath();const dy=((V.y%6)+6)%6;for(let b=L+n*bl;b<-1e-6;b+=n*bl){const k=Math.round((b-L)/bl);if(k===1||k===2||k===4||k===8)continue;const x=px(o.x(b));for(let y=AY-dy;y<ye;y+=6)g.rect(x,y,o.hp,2)}g.fill()}
    else if(st!=='none')odkStyle(g,st,o,Math.max(X0,xL),xb,ye,h,L,bl);
    g.fillStyle='rgba('+o.rgb+',.42)';g.fillRect(px(xL)-1,AY,2,ye-AY);/* the dock's start line */
    g.restore();
    if(xs<w){g.fillStyle='rgba('+o.rgb+',.14)';g.fillRect(px(xs)-1,AY,3,ye-AY);g.fillStyle='rgba('+o.rgb+',.3)';g.fillRect(px(xs),AY,o.hp,ye-AY)}/* the rail at the song start */}}
/* the ruler strip above the dock: the loop button at the start line and, on the ladder, the bar counts 1 2 4 8 */
function odkRuler(g,w){ODK.btn=null;if(!odkOn())return;const xs=X0+(0-V.x)*V.ppb;if(xs<=X0+4)return;const L=odkStart(),xL=X0+(L-V.x)*V.ppb,y0=TY+RUL/2,hh=RUL/2,cy=y0+hh/2,bl=odkBar();g.save();g.beginPath();g.rect(X0,TY,Math.min(w,xs)-X0,RUL);g.clip();
  const bx=xL-26;g.strokeStyle='rgba(255,255,255,.55)';g.lineWidth=1.3;g.lineCap='round';g.beginPath();const cx=bx+8,r=3.6;g.moveTo(cx-5,cy);g.arc(cx-5+r,cy,r,Math.PI,Math.PI*1.5);g.lineTo(cx+3,cy-r);g.moveTo(cx+1,cy-r-2);g.lineTo(cx+3,cy-r);g.lineTo(cx+1,cy-r+2);
  g.moveTo(cx+5,cy);g.arc(cx+5-r,cy,r,0,Math.PI*.5);g.lineTo(cx-3,cy+r);g.moveTo(cx-1,cy+r+2);g.lineTo(cx-3,cy+r);g.lineTo(cx-1,cy+r-2);g.moveTo(bx+17,cy-1.5);g.lineTo(bx+19.5,cy+1.5);g.lineTo(bx+22,cy-1.5);g.stroke();
  ODK.btn={x:bx-3,y:y0-2,w:30,h:hh+4};g.fillStyle='rgba(255,255,255,.42)';g.fillRect(Math.round(xL)-1,y0,2,hh);
  if(odkL()==='ladder'&&!odkLite()&&bl*V.ppb>=13){g.font='600 9px Inter,system-ui,sans-serif';g.textAlign='right';g.fillStyle='rgba(255,255,255,.62)';for(const n of[1,2,4,8,16,32]){if(n>ODK.bars)break;const x=X0+(L+n*bl-V.x)*V.ppb;g.fillText(String(n),x-3,y0+hh-3)}g.textAlign='left'}
  g.restore()}
function odkMenuL(cx,cy){const cur=odkL();openMenu(cx,cy,[{head:'Loop dock grid'}].concat(ODK.L.map(o=>({label:o[1]+(o[0]==='ladder'?' (standard)':''),check:cur===o[0],act:()=>{odkSet('L',o[0])}}))))}
function odkMenuR(cx,cy){const n=(ODK.R.find(o=>o[0]===odkR())||ODK.R[0])[1];return[{head:'Outside the song'},{label:'Grid after the song end: '+n+'\u2026',act:()=>{setTimeout(()=>odkMenuR2(cx,cy),0)}}]}
function odkMenuR2(cx,cy){const cur=odkR();openMenu(cx,cy,[{head:'Grid after the song end'}].concat(ODK.R.map(o=>({label:o[1]+(o[0]==='fade'?' (standard)':''),check:cur===o[0],act:()=>{odkSet('R',o[0])}}))))}
function odkPaintSet(){const a=document.getElementById('odkSelR'),b=document.getElementById('odkSelL');if(a)a.value=odkR();if(b)b.value=odkL()}
/* clicks: the loop button in the ruler, and a right-click on empty dock space, open the dock's own menu */
arr.addEventListener('pointerdown',e=>{if(!odkOn()||e.button!==0||!ODK.btn)return;const p=arrPt(e),B=ODK.btn;if(p.x>=B.x&&p.x<=B.x+B.w&&p.y>=B.y&&p.y<=B.y+B.h&&p.x>X0){e.preventDefault();e.stopImmediatePropagation();odkMenuL(e.clientX,e.clientY+8)}},true);
arr.addEventListener('contextmenu',e=>{if(!odkOn())return;const p=arrPt(e),xs=X0+(0-V.x)*V.ppb;if(p.x<=X0||p.x>=xs-2||p.y<AY||p.y>AY+TOTH-V.y)return;let H=null;try{H=arrHit(p.x,p.y)}catch(x){}if(H&&(H.c||H.clip||H.k))return;e.preventDefault();e.stopImmediatePropagation();odkMenuL(e.clientX,e.clientY)},true);
/* Settings > Editing: one card with both choices */
{const _b=ST17.build;ST17.build=function(){const r=_b.apply(this,arguments);try{if(!document.getElementById('odkC')){const s=document.getElementById('st17SnapC');if(s){const op=a=>a.map(o=>'<option value="'+o[0]+'">'+o[1]+'</option>').join('');
  s.after(ST5.card('odkC','Outside the song','<div class="cprow"><span>Grid after the song end</span><select id="odkSelR" title="How the empty space right of the song end is drawn">'+op(ODK.R)+'</select></div><div class="cprow"><span>Grid in the loop dock</span><select id="odkSelL" title="How the loop dock, left of the song start, is drawn">'+op(ODK.L)+'</select></div>'));odkPaintSet()}}}catch(e){}return r}}
document.addEventListener('change',e=>{const t=e.target;if(!t)return;if(t.id==='odkSelR')odkSet('R',t.value);else if(t.id==='odkSelL')odkSet('L',t.value)});
addEventListener('lvmchange',()=>{dirty=true});
window.ODK_HOOKS={start:odkStart,bar:odkBar,set:odkSet,styles:()=>({R:odkR(),L:odkL()}),menu:odkMenuL};
