/* vVERSION (task ODK, Ilja 13 Dec 2026): the space outside the song gets its own grids. Stage 1: the surfaces. Stages 2 and 3 are further down (shelf, docked loops).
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
function odkBase(){return-odkStart()+odkBar()*.75}
/* the clip dock's width in beats (Ilja 13 Dec): the loop dock's width while it is fairly empty, growing to the left with every parked clip, at most double */
function odkShW(){const B=odkBase(),bl=odkBar();let sum=0,far=0;for(const it of S.shelf||[])if(it&&it.c){sum+=dkfLen(it.c);if(it.b!=null)far=Math.max(far,-it.b+bl*.5)}return Math.min(2*B,Math.max(B,far,B+sum-B*.6))}
function odkLeft(){return odkOn()?odkShW():0}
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
function odkGrid(g,o,w,h){odkFit();const AY0=AY;const ye=Math.min(h,AY+TOTH-V.y);if(ye<=AY)return;const eb=Math.max(songEnd(),loopEnd()),xs=X0+(0-V.x)*V.ppb,xe=X0+(eb-V.x)*V.ppb,xl=Math.max(X0,xs),xr=Math.min(w,xe),lite=odkLite(),bl=odkBar();
  if(xr>xl){g.save();g.beginPath();g.rect(xl,AY,xr-xl,ye-AY);g.clip();o.h=ye-AY;dsA1Bands(g,o);dsA1Lines(g,o);g.restore()}
  if(xe<w){const xa=Math.max(X0,xe),st=lite?'none':odkR();if(st!=='none'){g.save();g.beginPath();g.rect(xa,AY,w-xa,ye-AY);g.clip();if(st==='fade')odkFade(g,o,xe,w,ye,eb);else odkStyle(g,st,o,xa,w,ye,h,eb,bl);g.restore()}}
  if(xs>X0){const xb=Math.min(w,xs),st=lite?'none':odkL(),L=odkStart(),xL=o.x(L),dp=o.dpr,px=v=>Math.round(v*dp)/dp,AY=Math.max(AY0,AY0-V.y)/* the tracks' top: above it is the clip dock */;if(ye<=AY)return;g.save();g.beginPath();g.rect(X0,AY,xb-X0,ye-AY);g.clip();
    g.fillStyle='rgba(0,0,0,.34)';g.fillRect(X0,AY,xb-X0,ye-AY);
    if(st==='ladder'){let p=0,i=0;for(const n of[1,2,4,8,16,32]){if(n>ODK.bars)break;const x0=px(o.x(L+p*bl)),x1=px(o.x(L+n*bl));if(!(i&1)){g.fillStyle='rgba('+o.rgb+',.045)';g.fillRect(x0,AY,x1-x0,ye-AY)}g.fillStyle='rgba('+o.rgb+',.17)';g.fillRect(x1,AY,o.hp,ye-AY);p=n;i++}
      let n=1;while(n*bl*o.ppb<14)n*=2;g.fillStyle='rgba('+o.rgb+',.24)';g.beginPath();const dy=((V.y%6)+6)%6;for(let b=L+n*bl;b<-1e-6;b+=n*bl){const k=Math.round((b-L)/bl);if(k===1||k===2||k===4||k===8)continue;const x=px(o.x(b));for(let y=AY-dy;y<ye;y+=6)g.rect(x,y,o.hp,2)}g.fill()}
    else if(st!=='none')odkStyle(g,st,o,Math.max(X0,xL),xb,ye,h,L,bl);
    g.fillStyle='rgba('+o.rgb+',.42)';g.fillRect(px(xL)-1,AY,2,ye-AY);/* the dock's start line */
    g.restore();
    if(xs<w){g.fillStyle='rgba('+o.rgb+',.14)';g.fillRect(px(xs)-1,AY,3,ye-AY);g.fillStyle='rgba('+o.rgb+',.3)';g.fillRect(px(xs),AY,o.hp,ye-AY)}/* the rail at the song start */}}
/* the ruler strip above the dock: the loop button at the start line and, on the ladder, the bar counts 1 2 4 8 */
function odkAny(){const s=S.ses;if(!s||!s.sl)return false;for(const k in s.sl)for(const q in s.sl[k])if(s.sl[k][q])return true;return false}
function odkRecDot(g,cx,cy,back){const arm=FTL8C.arm,rec=!!FTL8C.rec;if(back){g.fillStyle='rgba(9,11,18,.9)';rr(g,cx-10,cy-8,20,16,5);g.fill()}g.beginPath();g.arc(cx,cy,4.5,0,6.3);if(arm){g.fillStyle='#ff4d4d';g.fill();if(rec){g.strokeStyle='#fff';g.lineWidth=1.3;g.stroke()}}else{g.strokeStyle='rgba(255,255,255,.55)';g.lineWidth=1.3;g.stroke()}ODK.rbtn={x:cx-10,y:cy-9,w:20,h:18}}
function odkRec(){ODK.recD=!FTL8C.arm;ftF8cArm();dirty=true}
function odkRuler(g,w){ODK.btn=null;ODK.rbtn=null;if(!odkOn())return;const xs=X0+(0-V.x)*V.ppb;const y0=odkRowY(),hh=RUL/2,cy=y0+hh/2;if(xs<=X0+4){if(odkAny()&&UI.odkStrip===true)odkRecDot(g,X0+13,cy,true);return}const L=odkStart(),xL=X0+(L-V.x)*V.ppb,bl=odkBar();g.save();g.beginPath();g.rect(X0,TY,Math.min(w,xs)-X0,y0+hh+1-TY);g.clip();
  const bx=xL-26;g.strokeStyle='rgba(255,255,255,.55)';g.lineWidth=1.3;g.lineCap='round';g.beginPath();const cx=bx+8,r=3.6;g.moveTo(cx-5,cy);g.arc(cx-5+r,cy,r,Math.PI,Math.PI*1.5);g.lineTo(cx+3,cy-r);g.moveTo(cx+1,cy-r-2);g.lineTo(cx+3,cy-r);g.lineTo(cx+1,cy-r+2);
  g.moveTo(cx+5,cy);g.arc(cx+5-r,cy,r,0,Math.PI*.5);g.lineTo(cx-3,cy+r);g.moveTo(cx-1,cy+r+2);g.lineTo(cx-3,cy+r);g.lineTo(cx-1,cy+r-2);g.moveTo(bx+17,cy-1.5);g.lineTo(bx+19.5,cy+1.5);g.lineTo(bx+22,cy-1.5);g.stroke();
  ODK.btn={x:bx-3,y:y0-2,w:30,h:hh+4};odkRecDot(g,bx-13,cy,false);g.fillStyle='rgba(255,255,255,.42)';g.fillRect(Math.round(xL)-1,y0,2,hh);
  if(odkL()==='ladder'&&!odkLite()&&bl*V.ppb>=13){g.font='600 9px Inter,system-ui,sans-serif';g.textAlign='right';g.fillStyle='rgba(255,255,255,.62)';for(const n of[1,2,4,8,16,32]){if(n>ODK.bars)break;const x=X0+(L+n*bl-V.x)*V.ppb;g.fillText(String(n),x-3,y0+hh-3)}g.textAlign='left'}
  g.restore()}
function odkMenuL(cx,cy){const cur=odkL();openMenu(cx,cy,[{head:'Loop dock'},{label:'Record the loops into the song',check:!!FTL8C.arm,act:()=>{odkRec()}},{label:'Stop all loops',act:()=>{ftF8bStopAll()}},{label:'All tracks back to the song',act:()=>{ftF8bBack()}},].concat((S.shelf||[]).length?[{label:'Empty the clip dock',act:()=>{pushUndo();odkPvStop();S.shelf=[];ftF8Done()}}]:[],[{head:'Loop dock grid'}]).concat(ODK.L.map(o=>({label:o[1]+(o[0]==='ladder'?' (standard)':''),check:cur===o[0],act:()=>{odkSet('L',o[0])}}))))}
function odkMenuR(cx,cy){const n=(ODK.R.find(o=>o[0]===odkR())||ODK.R[0])[1];return[{head:'Outside the song'},{label:'Grid after the song end: '+n+'\u2026',act:()=>{setTimeout(()=>odkMenuR2(cx,cy),0)}}]}
function odkMenuR2(cx,cy){const cur=odkR();openMenu(cx,cy,[{head:'Grid after the song end'}].concat(ODK.R.map(o=>({label:o[1]+(o[0]==='fade'?' (standard)':''),check:cur===o[0],act:()=>{odkSet('R',o[0])}}))))}
function odkPaintSet(){const a=document.getElementById('odkSelR'),b=document.getElementById('odkSelL');if(a)a.value=odkR();if(b)b.value=odkL()}
/* clicks: the loop button in the ruler, and a right-click on empty dock space, open the dock's own menu */
arr.addEventListener('pointerdown',e=>{if(!odkOn()||e.button!==0)return;const p=arrPt(e),hit=B=>B&&p.x>=B.x&&p.x<=B.x+B.w&&p.y>=B.y&&p.y<=B.y+B.h&&p.x>X0;if(hit(ODK.rbtn)){e.preventDefault();e.stopImmediatePropagation();odkRec();return}if(hit(ODK.btn)){e.preventDefault();e.stopImmediatePropagation();odkMenuL(e.clientX,e.clientY+8)}},true);
/* Settings > Editing: one card with both choices */
{const _b=ST17.build;ST17.build=function(){const r=_b.apply(this,arguments);try{if(!document.getElementById('odkC')){const s=document.getElementById('st17SnapC');if(s){const op=a=>a.map(o=>'<option value="'+o[0]+'">'+o[1]+'</option>').join('');
  s.after(ST5.card('odkC','Outside the song','<div class="cprow"><span>Grid after the song end</span><select id="odkSelR" title="How the empty space right of the song end is drawn">'+op(ODK.R)+'</select></div><div class="cprow"><span>Grid in the loop dock</span><select id="odkSelL" title="How the loop dock, left of the song start, is drawn">'+op(ODK.L)+'</select></div>'));odkPaintSet()}}}catch(e){}return r}}
document.addEventListener('change',e=>{const t=e.target;if(!t)return;if(t.id==='odkSelR')odkSet('R',t.value);else if(t.id==='odkSelL')odkSet('L',t.value)});
addEventListener('lvmchange',()=>{dirty=true});
/* ---- stage 2 (shelf) and stage 3 (docked loops), Ilja 13 Dec ----
   Shelf = the clip dock (v1.317, Ilja: ruler back at the very top): the space above the first track, left of the song start. S.shelf = [{id,b,yo,c,tk}] (b = beats, yo = px above the first track): parked copies of clips drawn like clips,
   loose cards, never played with the song. Click a card = listen (again = stop). Drag a clip up = park it (it leaves the song). Drag a card down onto a track = a copy
   lands there (or in the dock, left of the song start). Right-click: listen, remove; on the empty ledge: its height.
   Docked loops: a clip dragged left of the song start becomes a loop of its track, drawn from the dock's start line at its real length, stacked when a track has several.
   They are the clip launcher's slot clips (S.ses, task FT-F8): a click starts one on the next launch point and it loops; the track's song clips are silent until the
   track is handed back (right-click). A white line sweeps across each playing loop (drawn with the playhead, a few rectangles per frame). Drag a loop across the song
   start = a copy in the song; onto the shelf = a parked copy. CPU: no loop, timer or DOM of its own; the only timers are a listening card's notes. */
function odkShH(){return 0}/* v1.317: the clip dock no longer pushes the ruler down */
const ODK_ROW=18;/* the loop dock's own row (loop button, record dot, 1 2 4 8): right above the first track, like Tracks / Controls */
function odkRowY(){return Math.max(TY+RUL/2,AY-V.y-RUL/2)}
function odkTopLim(){return Math.min(RT*V.th,-laneH*.4)}
/* task DKF (Ilja 13 Dec): very long clips fold. dkfLen = the beats a clip is drawn over in the clip dock (8 bars at most) or the loop dock (16 bars);
   the real c.len stays for playing. A folded clip shows its whole file squeezed in, a pleated right edge and its real length. UI.dkfX=false = old look */
const DKF={shelf:8,loop:16};
function dkfOn(){return UI.dkfX!==false}
function dkfLen(c,loop){const L=c&&c.len||4;if(!dkfOn())return L;const m=(loop?DKF.loop:DKF.shelf)*odkBar();return L>m+1e-6?m:L}
function dkfFolded(c,loop){return dkfOn()&&!!c&&(c.len||0)>(loop?DKF.loop:DKF.shelf)*odkBar()+1e-6}
/* the squeezed picture is kept in the shared clip picture cache (drawClipC); lanes:[0] keeps the track's automation hairlines off it */
function dkfPic(g,t,c,G,w){const T=Object.create(t);T.lanes=[0];drawClipC(g,T,c,G,w)}
function dkfBars(c){const n=c.len/odkBar();return(Math.abs(n-Math.round(n))<.05?Math.round(n):n.toFixed(1))+' bars'}
/* the folded end: three pleats under the title bar (a few fills) and, when the clip has no title bar, a small tag with the real length */
function dkfEnd(g,G,c){const fw=Math.max(6,Math.min(15,G.w*.18)),x0=G.x+G.w-fw,pw=fw/3;g.save();g.beginPath();rr(g,G.x,G.y,G.w,G.h,4);g.clip();
  const y0=G.y+(G.top||0),hh=G.h-(G.top||0);g.fillStyle='rgba(6,8,12,.55)';g.fillRect(x0,y0,fw,hh);for(let i=0;i<3;i++){const x=x0+i*pw;g.fillStyle='rgba(255,255,255,.16)';g.fillRect(x,y0,pw*.45,hh);g.fillStyle='rgba(0,0,0,.35)';g.fillRect(x+pw*.45,y0,1,hh)}
  if(!G.top&&G.h>=20&&G.w>=70){const s=dkfBars(c);g.font='600 8px Inter,system-ui,sans-serif';const tw=g.measureText(s).width+8,tx=x0-tw-3,ty=G.y+3;g.fillStyle='rgba(6,8,12,.62)';rr(g,tx,ty,tw,11,3);g.fill();g.fillStyle='rgba(255,255,255,.85)';g.textAlign='left';g.fillText(s,tx+4,ty+8.5)}
  g.restore()}
function odkCH(){return Math.max(26,Math.min(56,Math.round(V.th*.7)))}
function odkYo(yo){const lo=odkCH()+ODK_ROW+4;return Math.max(lo,Math.min(Math.max(lo,-odkTopLim()),yo))}
function odkFix(it,i){if(it.b!=null&&it.yo!=null)return;const bl=odkBar(),ch=odkCH();it.b=odkStart()+(i%3)*Math.max(2*bl,dkfLen(it.c)+bl/2);it.yo=odkYo(ch+ODK_ROW+8+Math.floor(i/3)*(ch+8));delete it.x;delete it.y}
function odkClipLook(g,t,c,x,y,cw,ch,b){const s0=c.start,T=t||{color:'#8a90a0',kind:c.notes?'inst':'audio',clips:[],name:''},top=lfClipTop(ch),G={x,y,w:cw,h:ch,top,by:y+top,bh:ch-top};try{c.start=b;const F=dkfFolded(c,0)||(cw<c.len*V.ppb-1&&dkfOn());if(F&&t&&odkClipLook.cache)dkfPic(g,T,c,G,X0+arrW);else drawClip(g,T,c,G,X0+arrW);if(F)dkfEnd(g,G,c)}catch(e){try{odkCard(g,{c,tk:t?t.id:null},x,y,cw,ch)}catch(x){}}c.start=s0}
function odkGhost(g,t,c,p,dxB,w,h){const FT=AY-V.y;let ch=odkCH();if(p.y>=FT){const tt=S.tracks[trackAt(p.y-AY+V.y)];if(tt)ch=Math.max(16,lgzTh(tt)-6)}const cw=Math.max(14,(p.x<X0+(0-V.x)*V.ppb?dkfLen(c,p.y>=FT):c.len)*V.ppb),x=p.x-(dxB||0)*V.ppb,y=p.y-ch/2,b=V.x+(x-X0)/V.ppb;
  g.save();g.beginPath();g.rect(X0,TY+RUL,w-X0,h-TY-RUL);g.clip();g.fillStyle='rgba(0,0,0,.38)';rr(g,x+2,y+4,cw,ch,5);g.fill();odkClipLook(g,t,c,x,y,cw,ch,b);g.strokeStyle='rgba(255,255,255,.85)';g.lineWidth=1.2;rr(g,x+.5,y+.5,cw-1,ch-1,4);g.stroke();g.restore()}
function odkShSet(v){dirty=true}
function odkCardW(c){return Math.round(Math.max(96,Math.min(210,72+(c.len||4)*5)))}
function odkTrk(it){return S.tracks.find(t=>t.id===it.tk&&ftF8Fits(t,it.c))||S.tracks.find(t=>(t.kind==='inst'||t.kind==='audio')&&ftF8Fits(t,it.c))||null}
function odkCopy(c,start){const k=ftF8Copy(c,start);delete k.rg;delete k.rgL;delete k.rgO;delete k.mute;return k}
function odkCopyOut(c,start){return odkBake(odkCopy(c,start),c,0)}
function odkName(c,t){return c.name||(t&&t.name)||'Clip'}
function odkMini(g,c,col,x,y,w,h){g.fillStyle=col;if(c.notes){let lo=127,hi=0;for(const n of c.notes){if(n.p<lo)lo=n.p;if(n.p>hi)hi=n.p}const sp=Math.max(6,hi-lo+1),o=c.off||0;g.beginPath();for(const n of c.notes){const s=n.s-o;if(s<0||s>=c.len)continue;g.rect(x+s/c.len*w,y+(1-(n.p-lo+.5)/sp)*(h-2),Math.max(1.5,Math.min(n.l,c.len-s)/c.len*w-.5),2)}g.fill();return}
  const B=BUFS.get(c.buf),P=B&&B.peaks;if(!P||!P.length){g.globalAlpha=.4;g.fillRect(x,y+h/2-.5,w,1);g.globalAlpha=1;return}const N=P.length/2,m=y+h/2,spb=60/(S.bpm||120),dur=B.buf.duration||1,a=Math.max(0,(c.off||0)*spb/dur),e=Math.min(1,a+c.len*spb/dur);g.beginPath();
  for(let i=0;i<w;i+=2){const k=Math.min(N-1,Math.floor((a+(e-a)*i/w)*N)),v=Math.max(Math.abs(P[k*2]),Math.abs(P[k*2+1]))*(h/2-1);g.rect(x+i,m-Math.max(.5,v),1.2,Math.max(1,v*2))}g.fill()}
function odkCard(g,it,x,y,cw,ch){const c=it.c,t=odkTrk(it),col=t?t.color:'#8a90a0',hot=!!(ODK.pv&&ODK.pv.it===it);g.fillStyle='rgba(0,0,0,.42)';rr(g,x+1,y+3,cw,ch,8);g.fill();g.fillStyle='#1a1f2e';rr(g,x,y,cw,ch,8);g.fill();g.strokeStyle=hot?'#fff':'rgba(255,255,255,.18)';g.lineWidth=hot?1.4:1;g.stroke();
  g.fillStyle=col;g.beginPath();g.arc(x+10,y+9.5,3,0,6.3);g.fill();g.save();g.beginPath();g.rect(x+17,y,cw-22,16);g.clip();g.fillStyle='#dfe5f3';g.font='600 10px Inter,system-ui,sans-serif';g.textAlign='left';g.fillText(odkName(c,t),x+18,y+13);g.restore();
  if(ch>=30){g.globalAlpha=.9;try{odkMini(g,c,col,x+6,y+19,cw-12,ch-25)}catch(e){}g.globalAlpha=1}}
/* ---- the folded strip (stage 6, done first: with follow scrolling the dock leaves the screen while playing) ----
   When the song start is scrolled out of view, the dock folds to a narrow strip at the left edge: one ring per docked loop (the number = its bars),
   in the track's colour; bright with a running arc while it plays, dashed while it waits for its launch point. Click a ring = start or stop,
   right-click = the loop's menu. The rail keeps a hand-back notch per track that has loops: lit while the track plays its loop instead of the song;
   click it = the track goes back to the song. Drawn in the arrangement's own redraw; the arcs come with the playhead pass. */
function odkBarsTxt(c){const n=c.len/odkBar();return Math.abs(n-Math.round(n))<1e-6?String(Math.round(n)):n<1?'·':n.toFixed(1)}
function odkNotch(g,x,y,th,t,lit){const nh=Math.max(8,Math.min(16,th-10)),ny=y+th/2-nh/2;g.fillStyle=lit?'#fff':'rgba(255,255,255,.28)';rr(g,x-3,ny,6,nh,3);g.fill();if(lit){g.fillStyle=t.color;g.fillRect(x-1,ny+3,2,nh-6)}ODK.NR.push({x:x-8,y:ny-4,w:16,h:nh+8,t,lit})}
function odkStrip(g,w,h){const s=S.ses;if(!s||!s.sl)return;const xs=X0+(0-V.x)*V.ppb,ye=Math.min(h,AY+TOTH-V.y),rows=[];let mx=0;
  S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;const L=odkSlots(t);if(!L.length)return;const th=lgzTh(t),y=AY+TRY[i]-V.y;if(y>h||y+th<AY)return;rows.push([t,L,y,th]);if(L.length>mx)mx=L.length});if(!rows.length)return;
  g.save();g.beginPath();g.rect(X0,AY,w-X0,h-AY);g.clip();
  if(xs>X0+1){if(xs<w)for(const[t,L,y,th]of rows)odkNotch(g,xs,y,th,t,FTL8B.st.has(String(t.id)));g.restore();return}if(UI.odkStrip!==true){g.restore();return}/* v1.318 (Ilja 13 Dec): no ring strip that follows the scroll; a new trigger design is coming. UI.odkStrip=true brings it back */
  mx=Math.min(4,mx);const SW=10+mx*24,xr=X0+SW;g.fillStyle='rgba(9,11,18,.86)';g.fillRect(X0,AY,SW,ye-AY);g.fillStyle='rgba(255,255,255,.3)';g.fillRect(xr,AY,1,ye-AY);
  g.font='600 9px Inter,system-ui,sans-serif';g.textAlign='center';g.textBaseline='middle';
  for(const[t,L,y,th]of rows){const r=Math.max(5,Math.min(10,th/2-3)),cy=y+th/2;
    L.slice(0,mx).forEach(([sc,c],k)=>{const cx=X0+5+12+k*24,st=ftF8bState(t.id,sc),on=st==='play'||st==='stopping';g.fillStyle='rgba(0,0,0,.4)';g.beginPath();g.arc(cx,cy,r,0,6.3);g.fill();
      g.strokeStyle=t.color;g.globalAlpha=on||st==='queued'?1:.55;g.lineWidth=on?2:1.4;if(st==='queued')g.setLineDash([3,3]);g.beginPath();g.arc(cx,cy,r,0,6.3);g.stroke();g.setLineDash([]);g.globalAlpha=1;
      if(r>=7){g.fillStyle=on?'#fff':'rgba(255,255,255,.72)';g.fillText(odkBarsTxt(c),cx,cy+.5)}
      ODK.FR.push({x:cx-12,y:cy-r-3,w:24,h:r*2+6,cx,cy,r,t,sc,c})});
    odkNotch(g,xr,y,th,t,FTL8B.st.has(String(t.id)))}
  g.textAlign='left';g.textBaseline='alphabetic';g.restore()}
/* drawn after the clips, before the ruler: the ledge, its cards, and whatever is being dragged */
function odkOver(g,w,h){ODK.SR=[];ODK.FR=[];ODK.NR=[];if(!odkOn())return;try{odkStrip(g,w,h)}catch(e){}const xs=X0+(0-V.x)*V.ppb,FT=AY-V.y,yb=Math.min(h,FT-ODK_ROW),xr=Math.min(w,xs-1),L=S.shelf||[],xl=Math.max(X0,X0+(-odkShW()-V.x)*V.ppb);
  if(xr>xl+4&&yb>AY+2){g.save();g.beginPath();g.rect(xl,AY,xr-xl,yb-AY);g.clip();const D=ODK.drag;
    if(ODK.zone==='shelf'||(D&&D.moved&&D.p&&(D.k==='loop'||D.k==='card')&&odkInShelf(D.p))){g.strokeStyle='rgba(255,255,255,.5)';g.lineWidth=1.2;g.setLineDash([5,4]);rr(g,xl+4.5,AY+4.5,xr-xl-9,yb-AY-9,6);g.stroke();g.setLineDash([])}
    if(!L.length&&yb-AY>=40){g.fillStyle='rgba(255,255,255,.22)';g.font='500 10px Inter,system-ui,sans-serif';g.textAlign='left';g.fillText('Clip dock: drag clips here',xl+12,yb-10)}
    const ch=odkCH();L.forEach((it,i)=>{odkFix(it,i);const x=X0+(it.b-V.x)*V.ppb,cw=Math.max(14,dkfLen(it.c)*V.ppb),y=FT-it.yo;if(x>xr||x+cw<X0||y>yb||y+ch<AY)return;odkClipLook.cache=true;odkClipLook(g,odkTrk(it),it.c,x,y,cw,ch,it.b);odkClipLook.cache=false;
      if(ODK.pv&&ODK.pv.it===it){g.strokeStyle='#fff';g.lineWidth=1.4;rr(g,x+.7,y+.7,cw-1.4,ch-1.4,4);g.stroke()}ODK.SR.push({x,y,w:cw,h:ch,it})});g.restore();if(ODK.pv&&!play.on)dirty=true}
  const D=ODK.drag;if(D&&D.moved&&D.p&&(D.k==='card'||D.k==='loop')){const c=D.k==='card'?D.it.c:D.R.c,inS=odkInShelf(D.p),T=inS?null:odkTarget(D.p,c);if(T){const y=AY+TRY[T.i]-V.y,th=lgzTh(T.t),x=T.dock?X0+(odkStart()-V.x)*V.ppb:X0+(T.b-V.x)*V.ppb;g.save();g.beginPath();g.rect(X0,AY,w-X0,h-AY);g.clip();g.fillStyle=T.ok?'rgba(255,255,255,.08)':'rgba(255,80,80,.14)';g.strokeStyle=T.ok?'rgba(255,255,255,.55)':'#ff6b6b';g.lineWidth=1.2;g.setLineDash([4,3]);rr(g,x+.5,y+2.5,(T.dock?dkfLen(c,1):c.len)*V.ppb-1,th-6,4);g.fill();g.stroke();g.setLineDash([]);g.restore()}
    if(!(D.k==='card'&&inS))odkGhost(g,D.k==='card'?odkTrk(D.it):D.R.t,c,D.p,D.dxB,w,h)}/* the clip under the cursor, the way an envelope block is carried */
  if(ODK.zone==='dock'&&ODK.zp){const i=trackAt(ODK.zp.y-AY+V.y),t=S.tracks[i];if(t){const y=AY+TRY[i]-V.y,xs=X0+(0-V.x)*V.ppb;g.save();g.beginPath();g.rect(X0,AY,w-X0,h-AY);g.clip();g.fillStyle='rgba(255,255,255,.07)';g.strokeStyle='rgba(255,255,255,.8)';g.lineWidth=1.3;rr(g,X0+(odkStart()-V.x)*V.ppb+.5,y+2.5,xs-(X0+(odkStart()-V.x)*V.ppb)-3,lgzTh(t)-6,4);g.fill();g.stroke();g.restore()}}
  if(ODK.zone&&ODK.zp&&ad&&ad.k==='move'&&ad.c)odkGhost(g,ad.t0||ad.t,ad.c,ODK.zp,(ad.b0||0)-(ad.s0||0),w,h)}
function odkTarget(p,c){if(p.y<AY||p.y>AY+TOTH-V.y)return null;const i=trackAt(p.y-AY+V.y),t=S.tracks[i];if(!t||HIDT.has(t))return null;const xs=X0+(0-V.x)*V.ppb,dock=p.x<xs-10,b=dock?0:Math.max(0,gsnSnap(V.x+(p.x-X0)/V.ppb));return{t,i,b,dock,ok:(t.kind==='inst'||t.kind==='audio')&&ftF8Fits(t,c)}}
/* the docked loops of one track, in scene order */
function odkSlots(t){const s=S.ses;if(!s||!s.sl||!Array.isArray(s.sc))return[];const r=s.sl[String(t.id)];if(!r)return[];const L=[];for(const sc of s.sc)if(r[sc.id])L.push([sc.id,r[sc.id]]);return L}
function odkFit(){let m=8;const bl=odkBar(),s=S.ses;if(s&&s.sl)for(const k in s.sl)for(const q in s.sl[k]){const c=s.sl[k][q];if(c){let L=dkfLen(c,1);for(const ek of odkEK(c))L=Math.max(L,Math.min(odkEL(c,ek),DKF.loop*bl));while(m*bl<L-1e-6&&m<256)m*=2}}ODK.bars=m}
function odkDock(t,c){const s=ftF8Ses(true);let sc=s.sc.find(x=>!ftF8Slot(t.id,x.id));if(!sc){sc={id:rid(),n:ftF8Name('Dock '+(s.sc.length+1))};s.sc.push(sc)}const k=odkCopy(c,0);ftF8Put(t.id,sc.id,k);return k}
function odkLoops(g,w,h){ODK.LR=[];ODK.ER=[];if(!odkOn())return;const s=S.ses;if(!s||!s.sl)return;const xs=X0+(0-V.x)*V.ppb;if(xs<=X0)return;const L0=odkStart(),x0=X0+(L0-V.x)*V.ppb;g.save();g.beginPath();g.rect(X0,AY,Math.min(w,xs)-X0,h-AY);g.clip();
  S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;const L=odkSlots(t);if(!L.length)return;const th=lgzTh(t),y=AY+TRY[i]-V.y;if(y>h||y+th<AY)return;const n=L.length,hh=(th-5)/n;
    L.forEach(([sc,c],k)=>{const gy=y+2+k*hh,gF=Math.max(6,hh-(n>1?2:0)),EKs=odkEK(c),eh=EKs.length?Math.max(7,Math.min(20,(gF-20)/EKs.length)):0,eOk=EKs.length&&gF-EKs.length*eh>=12,gh=eOk?gF-EKs.length*eh:gF,top=lfClipTop(gh),G={x:x0,y:gy,w:dkfLen(c,1)*V.ppb,h:gh,top,by:gy+top,bh:gh-top},st=ftF8bState(t.id,sc),s0=c.start;
      try{c.start=L0;if(dkfFolded(c,1)){dkfPic(g,t,c,G,w);dkfEnd(g,G,c)}else drawClip(g,t,c,G,w)}catch(e){}c.start=s0;
      if(st==='play'||st==='stopping'){g.strokeStyle='rgba(255,255,255,.9)';g.lineWidth=1.5;rr(g,G.x+.75,G.y+.75,G.w-1.5,G.h-1.5,4);g.stroke()}
      else if(st==='queued'){g.setLineDash([5,4]);g.strokeStyle='#fff';g.lineWidth=1.5;rr(g,G.x+.75,G.y+.75,G.w-1.5,G.h-1.5,4);g.stroke();g.setLineDash([])}
      else{g.fillStyle='rgba(6,8,14,.4)';g.fillRect(G.x,G.y,G.w,G.h)}
      if(G.w>=90&&G.h>=24){const nt=odkNote(c);if(nt){g.font='600 8px Inter,system-ui,sans-serif';g.textAlign='right';g.fillStyle='rgba(255,255,255,.78)';g.fillText(nt,G.x+G.w-6,G.y+G.h-4);g.textAlign='left'}}
      try{odkTab(g,G,st)}catch(e){}ODK.LR.push({x:G.x,y:G.y,w:G.w,h:G.h,t,sc,c});if(eOk)EKs.forEach((ek,j)=>{try{odkEnvStrip(g,t,sc,c,ek,x0,gy+gh+j*eh+1,eh-2,st==='play'||st==='stopping')}catch(e){}})})});g.restore()}
/* the play tab (Ilja 13 Dec, v1.321): a see-through strip on the loop's left edge with a faint play / stop mark, so the loop underneath stays readable.
   Click it (or the loop) = start / stop. Only a few fills per docked loop inside the arrangement redraw. */
function odkTabW(G){return Math.max(9,Math.min(14,G.w*.3))}
function odkTab(g,G,st){const tw=odkTabW(G),on=st==='play'||st==='stopping',q=st==='queued',cy=G.y+G.h/2,cx=G.x+tw/2+.5,r=Math.max(2.5,Math.min(4,G.h/6));
  g.save();g.beginPath();g.rect(G.x,G.y,tw,G.h);g.clip();g.fillStyle=on?'rgba(255,255,255,.12)':'rgba(0,0,0,.16)';g.fillRect(G.x,G.y,tw,G.h);g.fillStyle='rgba(255,255,255,.10)';g.fillRect(G.x+tw-1,G.y+3,1,G.h-6);
  g.globalAlpha=on?.85:q?.7:.5;g.fillStyle='#fff';g.strokeStyle='#fff';g.lineWidth=1;
  if(on)g.fillRect(cx-r*.8,cy-r*.8,r*1.6,r*1.6);else{g.beginPath();g.moveTo(cx-r*.7,cy-r);g.lineTo(cx-r*.7,cy+r);g.lineTo(cx+r,cy);g.closePath();if(q)g.stroke();else g.fill()}
  g.restore()}
/* ---- stage 5: looping envelopes with their own length, docked under a loop ----
   A docked loop may carry Volume, Pan, Filter cutoff and Resonance envelopes (c.env[k], dots b = beats, v = 0..1) with their OWN length
   (c.envLoop[k] beats; none = the loop's length). Shorter than the loop: it repeats inside it (1 bar under 4 bars = 4 times). Longer: it runs on
   across the loop's repeats (an 8 bar sweep over a 1 bar loop). Both count from the launch point. Each is drawn as a strip under its loop, at its
   real length from the dock's start line, with its own sweep line. Edit in the strip: drag a dot, click empty space = new dot, double-click a dot =
   remove it; right-click = length, shapes, remove. Add one from the loop's right-click menu. Playback: the launcher's loop copies (ftF8bBeh, which
   the web engine, 421Thalamus and Record into the song all read) get the right window of the envelope, so no engine change. A copy dragged into
   the song gets the envelope baked over its length. */
ODK.EK=['vol','pan','cut','res'];
function odkEK(c){const r=[];if(c&&c.env)for(const k of ODK.EK)if(Array.isArray(c.env[k])&&c.env[k].length)r.push(k);return r}
function odkEL(c,k){const L=c.envLoop&&+c.envLoop[k];return L>0?L:c.len}
/* the window ph..ph+len of an envelope that repeats every L beats, as plain dots from 0 */
function odkEnvWin(P,L,ph,len){const out=[],E=1e-4,d=.5;L=Math.max(1/64,L);ph=((ph%L)+L)%L;if(L-ph<E)ph=0;let o=-ph;
  for(let n=0;n<4096&&o<len-1e-6;n++,o+=L){const lo=Math.max(0,-o),hi=Math.min(L,len-o);out.push({b:o+lo,v:envAt(P,lo,d)});for(const q of P)if(q.b>lo+E&&q.b<hi-E){const z={b:o+q.b,v:q.v};if(q.c)z.c=q.c;out.push(z)}out.push({b:o+hi-E,v:envAt(P,hi-E,d)})}return out}
/* a loop copy (or a copy for the song) with its own-length envelopes written out over its length; from = beats since the launch point */
function odkBake(y,c,from){const ks=odkEK(c).filter(k=>c.envLoop&&+c.envLoop[k]>0);if(!ks.length)return y;const env=Object.assign({},y.env),el=Object.assign({},y.envLoop),eL=y.envL?Object.assign({},y.envL):null;
  for(const k of ks){env[k]=odkEnvWin(c.env[k],+c.envLoop[k],from,y.len);delete el[k];if(eL)delete eL[k]}const z=Object.assign({},y,{env});if(Object.keys(el).length)z.envLoop=el;else delete z.envLoop;if(eL)z.envL=eL;return z}
{const _bh=ftF8bBeh;ftF8bBeh=function(t,B,lo,hi,a,e){const r=_bh.apply(this,arguments);if(!B||B.k!=='slot'||!r.length||!odkOn())return r;let c=null;try{c=ftF8Slot(t.id,B.sc)}catch(x){}if(!c||!c.envLoop)return r;
  try{return r.map(y=>odkBake(y,c,y.start-B.q))}catch(x){return r}}}
function odkEnvCol(k){try{return dsAutoCol(k)}catch(e){return'#ffe08a'}}
function odkEnvStrip(g,t,sc,c,k,x0,y,h,on){const L=odkEL(c,k),P=c.env[k],w=L*V.ppb,col=odkEnvCol(k),X=b=>x0+b*V.ppb,Y=v=>y+2+(1-Math.max(0,Math.min(1,v)))*(h-4);
  g.fillStyle='rgba(8,10,16,.72)';rr(g,x0,y,w,h,3);g.fill();g.globalAlpha=on?.95:.5;g.strokeStyle=col;g.lineWidth=1;rr(g,x0+.5,y+.5,w-1,h-1,3);g.stroke();
  g.save();g.beginPath();g.rect(x0,y,w,h);g.clip();g.lineWidth=1.4;g.beginPath();g.moveTo(x0,Y(P[0].v));for(const q of P)if(q.b<=L+1e-6)g.lineTo(X(q.b),Y(q.v));g.lineTo(x0+w,Y(envAt(P,L,.5)));g.stroke();
  if(h>=10&&V.ppb>=6){g.fillStyle=col;for(const q of P)if(q.b<=L+1e-6)g.fillRect(X(q.b)-1.5,Y(q.v)-1.5,3,3)}
  if(w>=74&&h>=10){g.globalAlpha*=.75;g.fillStyle='#fff';g.font='600 8px Inter,system-ui,sans-serif';g.textAlign='right';g.fillText(ENVNAME[k]+' · '+ftF8Len({len:L}),x0+w-4,y+h/2+3);g.textAlign='left'}
  g.restore();g.globalAlpha=1;ODK.ER.push({x:x0,y,w,h,t,sc,c,k,L})}
function odkShape(k,sh,L){const lo=k==='vol'?.3:k==='cut'?.3:.12,hi=k==='vol'?.75:k==='cut'?1:.88;
  if(sh==='up')return[{b:0,v:lo},{b:L,v:hi}];if(sh==='down')return[{b:0,v:hi},{b:L,v:lo}];if(sh==='tri')return[{b:0,v:lo},{b:L/2,v:hi},{b:L,v:lo}];
  if(sh==='gate')return[{b:0,v:hi},{b:L/2-.01,v:hi},{b:L/2,v:lo},{b:L,v:lo}];if(sh==='sine'){const r=[];for(let i=0;i<=8;i++)r.push({b:L*i/8,v:lo+(hi-lo)*(.5-.5*Math.cos(i/8*Math.PI*2))});return r}
  return[{b:0,v:ENVDEF[k]}]}
function odkEnvTouch(c,k){if(c.envL){delete c.envL[k];if(!Object.keys(c.envL).length)delete c.envL}}
function odkEnvAfter(){odkFit();ftF8Done();try{if(FTL8B.st.size)ftF8bChanged()}catch(e){}dirty=true}
function odkEnvAdd(c,k){pushUndo();const L=Math.min(c.len,odkBar());c.env=c.env||{};c.env[k]=odkShape(k,k==='pan'?'tri':k==='cut'?'down':'up',L);c.envLoop=c.envLoop||{};if(L<c.len-1e-6)c.envLoop[k]=L;else delete c.envLoop[k];odkEnvTouch(c,k);odkEnvAfter()}
function odkEnvDel(c,k){pushUndo();delete c.env[k];if(c.envLoop)delete c.envLoop[k];if(c.envOff)delete c.envOff[k];odkEnvTouch(c,k);odkEnvAfter()}
function odkEnvLen(c,k,L){const L0=odkEL(c,k);if(!(L>0)||Math.abs(L-L0)<1e-6)return;pushUndo();const f=L/L0;for(const q of c.env[k])q.b*=f;c.envLoop=c.envLoop||{};if(Math.abs(L-c.len)<1e-6)delete c.envLoop[k];else c.envLoop[k]=L;odkEnvTouch(c,k);odkEnvAfter()}
function odkEnvMenu(R,mx,my){const c=R.c,k=R.k,bl=odkBar(),L0=odkEL(c,k),LEN=[[1,'1 beat'],[bl/2,'½ bar'],[bl,'1 bar'],[bl*2,'2 bars'],[bl*4,'4 bars'],[bl*8,'8 bars'],[bl*16,'16 bars']];
  openMenu(mx,my,[{head:ENVNAME[k]+' envelope of '+odkName(c,R.t)},{head:'Its own length'},{chips:LEN.map(o=>({label:o[1],on:Math.abs(L0-o[0])<1e-6,tip:'This envelope repeats every '+o[1]+', whatever the length of the loop',act:()=>{odkEnvLen(c,k,o[0])}}))},
    {label:'Same length as the loop',check:Math.abs(L0-c.len)<1e-6,act:()=>{odkEnvLen(c,k,c.len)}},{head:'Shape'},{chips:[['up','Ramp up'],['down','Ramp down'],['tri','Triangle'],['sine','Sine'],['gate','Gate'],['flat','Flat']].map(o=>({label:o[1],act:()=>{pushUndo();c.env[k]=odkShape(k,o[0],odkEL(c,k));odkEnvTouch(c,k);odkEnvAfter()}}))},
    {label:c.envOff&&c.envOff[k]?'Switch this envelope on':'Switch this envelope off',act:()=>{pushUndo();c.envOff=c.envOff||{};if(c.envOff[k])delete c.envOff[k];else c.envOff[k]=1;odkEnvAfter()}},{label:'Remove this envelope',act:()=>{odkEnvDel(c,k)}}])}
function odkEnvPt(R,p){return{b:Math.max(0,Math.min(R.L,(p.x-R.x)/V.ppb)),v:Math.max(0,Math.min(1,1-(p.y-R.y-2)/Math.max(1,R.h-4)))}}
function odkEnvDot(R,p){const P=R.c.env[R.k];let best=null,bd=7;for(const q of P){const d=Math.hypot(R.x+q.b*V.ppb-p.x,R.y+2+(1-q.v)*(R.h-4)-p.y);if(d<bd){bd=d;best=q}}return best}
function odkHitE(p){const xs=X0+(0-V.x)*V.ppb;if(p.x<=X0||p.x>=xs||p.y<AY)return null;return odkHit(ODK.ER,p)}
/* ---- stage 6 (into the song) and stage 7 (press modes, follow actions) ----
   Record: the red dot beside the loop button in the ruler (it stays at the left edge when the dock is folded), or the dock's menu, arms the launcher's
   "record to arrangement" (task FT-F8c). Play your loops; on Stop what you played is written into the song as clips (envelopes included), the tracks
   go back to the song and the dot switches off. Needs the song loop off. Push and Launchpad: Session mode shows the docked loops as pads (task FT-C2d).
   Press modes (c.pm on the loop): a click starts and stops (standard), plays while held ('hold'), or restarts from its beginning ('re'). Pads follow
   start/stop and restart; hold needs the mouse. Follow actions (c.fa, the launcher's own): after 1, 2, 4 or 8 plays go to the next, previous, any or
   another loop of the track, play again, or stop. Both are in the loop's right-click menu and shown as a small note on the loop. */
function odkIsDock(scid){const s=S.ses,sc=s&&Array.isArray(s.sc)&&s.sc.find(x=>x.id===scid);return!!(sc&&/^Dock \d/.test(sc.n||''))}
function odkPm(c){return c&&(c.pm==='hold'||c.pm==='re')?c.pm:'tog'}
{const _l=ftF8bLaunch;ftF8bLaunch=function(tid,scid){try{if(odkOn()&&!ODK.raw&&odkIsDock(scid)){const c=ftF8Slot(tid,scid);if(c&&odkPm(c)!=='re'){const st=ftF8bState(tid,scid);if(st==='play'||st==='queued')return ftF8bStopT(tid)}}}catch(e){}const r=_l.apply(this,arguments);
  try{if(odkOn()&&odkIsDock(scid)){const z=FTL8B.st.get(String(tid));if(z&&z.cur&&z.cur.k==='slot'&&z.cur.sc===scid&&!z.nx)z.nx=ftF8bFollow(tid,z.cur)}}catch(e){}/* a loop started from Stop gets its follow action too */return r}}
function odkStartRaw(R){ODK.raw=1;try{if(!FTL8B.hint)FTL8B.hint=true;return ftF8bLaunch(R.t.id,R.sc)}finally{ODK.raw=0}}
{const _e=ftF8cEnd;ftF8cEnd=function(E){const n=_e.apply(this,arguments);try{if(n>0&&ODK.recD&&odkOn()){ODK.recD=false;setTimeout(()=>{try{if(play.on)ftF8bBack();else{for(const tid of[...FTL8B.st.keys()])ftF8bSet(tid,{k:'arr'});ftF8bChanged()}if(FTL8C.arm&&!play.on)ftF8cArm(false)}catch(e){}dirty=true},160)}}catch(e){}dirty=true;return n}}
function odkNote(c){const a=[];const pm=odkPm(c);if(pm==='hold')a.push('held');else if(pm==='re')a.push('restarts');const fa=c.fa;if(fa&&fa.a){const n=Math.max(1,fa.n|0||1),L=(FTF8B_FA.find(o=>o[0]===fa.a)||[])[1]||fa.a;a.push((n>1?n+'× ':'')+'→ '+L)}return a.join(' · ')}
/* with the playhead: the sweep line of each playing loop, and the line on a listening card */
function odkSweep(g,w){const P=ODK.pv;if(P&&ODK.SR)for(const r of ODK.SR)if(r.it===P.it){const f=Math.min(1,(performance.now()-P.t0)/Math.max(1,P.dur));g.fillStyle='#fff';g.fillRect(r.x+f*r.w,r.y+1,1.3,r.h-2)}
  if(!play.on||!FTL8B.st.size)return;const b=curDisp(),F=ODK.FR;if(F&&F.length){g.strokeStyle='#fff';g.lineWidth=2.2;g.lineCap='butt';for(const R of F){const z=FTL8B.st.get(String(R.t.id));if(!z||!z.cur||z.cur.k!=='slot'||z.cur.sc!==R.sc)continue;const len=R.c.len,ph=(((b-z.cur.q)%len)+len)%len/len;g.beginPath();g.arc(R.cx,R.cy,R.r,-Math.PI/2,-Math.PI/2+ph*Math.PI*2);g.stroke()}}
  const Es=ODK.ER;if(Es&&Es.length){g.fillStyle='#fff';for(const R of Es){const z=FTL8B.st.get(String(R.t.id));if(!z||!z.cur||z.cur.k!=='slot'||z.cur.sc!==R.sc)continue;const x=R.x+(((b-z.cur.q)%R.L)+R.L)%R.L*V.ppb;if(x>=X0&&x<=w)g.fillRect(x-.5,R.y,1,R.h)}}
  const A=ODK.LR;if(!A||!A.length)return;for(const R of A){const z=FTL8B.st.get(String(R.t.id));if(!z||!z.cur||z.cur.k!=='slot'||z.cur.sc!==R.sc)continue;const len=R.c.len,ph=(((b-z.cur.q)%len)+len)%len/len,x=R.x+ph*R.w,xa=Math.max(X0,R.x);if(x<X0||x>w)continue;
    g.fillStyle='rgba(255,255,255,.07)';g.fillRect(xa,R.y,x-xa,R.h);g.fillStyle='#fff';g.fillRect(x-.75,R.y-1,1.5,R.h+2)}}
{const _ph=arrPH;arrPH=function(g,w,h){const r=_ph.apply(this,arguments);try{odkSweep(g,w)}catch(e){}return r}}
FTL8.subs.push(()=>{dirty=true});
function odkHit(A,p){if(!A)return null;for(let i=A.length-1;i>=0;i--){const r=A[i];if(p.x>=r.x&&p.x<=r.x+r.w&&p.y>=r.y&&p.y<=r.y+r.h)return r}return null}
function odkHitL(p){const xs=X0+(0-V.x)*V.ppb;if(p.x<=X0||p.x>=xs||p.y<AY)return null;return odkHit(ODK.LR,p)}
function odkInShelf(p){if(!odkOn())return false;const xs=X0+(0-V.x)*V.ppb;return p.x>X0&&p.x<xs-4&&p.y>=TY&&p.y<AY-V.y-2}/* the clip dock: left of the song start, above the first track (the ruler row there scrolls it into view) */
/* a song clip lifted above the first track (anywhere, also over the song) is carried under the cursor and lands in the clip dock */
function odkUp(p){return odkOn()&&p.x>X0&&p.y>=TY&&p.y<AY-V.y-2}
function odkEdge(p){if(p.x>X0&&p.y<AY+6){const top=odkTopLim();if(V.y>top){V.y=Math.max(top,V.y-12);dirty=true}}}/* dragging into the ruler above the dock scrolls the clip dock into view */
/* listening to a parked clip: audio straight to the output, notes through its track's instrument */
function odkPvStop(){const P=ODK.pv;if(!P)return;ODK.pv=null;try{if(P.src)P.src.stop()}catch(e){}for(const id of P.tm)clearTimeout(id);for(const v of P.vs)try{v.off()}catch(e){}dirty=true}
function odkPreview(it){const was=ODK.pv&&ODK.pv.it===it;odkPvStop();if(was)return;const c=it.c,spb=60/(S.bpm||120);ensureCtx();if(ctx.state!=='running')ctx.resume();const P={it,t0:performance.now(),dur:c.len*spb*1000,tm:[],vs:[],src:null};
  if(c.notes){const t=odkTrk(it);if(!t||t.kind!=='inst'){toast('Add an instrument track to hear this clip.');return}const o=c.off||0;
    for(const n of c.notes){const s=n.s-o;if(s<0||s>=c.len)continue;P.tm.push(setTimeout(()=>{if(ODK.pv!==P)return;const v=voiceOn(t,n.p,n.v||.8);if(v){P.vs.push(v);P.tm.push(setTimeout(()=>{try{v.off()}catch(e){}},Math.max(30,Math.min(n.l,c.len-s)*spb*1000)))}},s*spb*1000))}}
  else{const B=BUFS.get(c.buf);if(!B||!B.buf){toast('This sound is not loaded yet.');return}const b=B.buf,s=ctx.createBufferSource(),gn=ctx.createGain(),off=Math.max(0,Math.min(b.duration-.01,(c.off||0)*spb));s.buffer=b;gn.gain.value=.8;s.connect(gn);gn.connect(ctx.destination);P.dur=Math.max(.05,Math.min(c.len*spb,b.duration-off))*1000;s.start(0,off,P.dur/1000);P.src=s}
  P.tm.push(setTimeout(()=>{if(ODK.pv===P)odkPvStop()},P.dur+80));ODK.pv=P;dirty=true}
function odkToggle(R){const st=ftF8bState(R.t.id,R.sc);if(odkPm(R.c)==='re'&&(st==='play'||st==='queued')){odkStartRaw(R);dirty=true;return}if(st==='play'||st==='queued')ftF8bStopT(R.t.id);else{if(!FTL8B.hint){FTL8B.hint=true;if(!ODK.tipD)toast('This track now plays its loop instead of its song clips. Click the notch on the line at the song start to hand it back.')}ftF8bLaunch(R.t.id,R.sc)}dirty=true}
function odkBackT(t){ftF8bSet(t.id,{k:'arr'});ftF8bChanged();dirty=true}
function odkPark(c,t,p,dxB){if(!Array.isArray(S.shelf))S.shelf=[];const ch=odkCH(),FT=AY-V.y;let b=V.x+(p.x-X0)/V.ppb-(dxB||0);b=Math.max(-2*odkBase()+.001,Math.min(b,-dkfLen(c)));const q=odkFree(b,odkYo(FT-(p.y-ch/2)),dkfLen(c));S.shelf.push({id:rid(),b:q[0],yo:q[1],c:odkCopy(c,0),tk:t?t.id:null})}
/* a dropped clip never lands on top of another one: it slides left, then up a row (moving one by hand stays free) */
function odkFree(b,yo,len){const ch=odkCH(),lo=-2*odkBase()+.001,L=S.shelf||[],lo2=odkYo(0),hi=odkYo(1e9),hit=(b,yo)=>L.find(it=>it.b!=null&&b<it.b+dkfLen(it.c)-1e-6&&b+len>it.b+1e-6&&Math.abs(yo-it.yo)<ch+2),rows=[yo];for(let y=lo2;y<=hi;y+=ch+6)rows.push(y);rows.sort((a,c)=>Math.abs(a-yo)-Math.abs(c-yo));
  for(const y of rows){let x=Math.min(b,-len);for(let n=0;n<40;n++){const o=hit(x,y);if(!o)return[x,y];x=o.b-len-.25;if(x<lo)break}}return[b,yo]}
/* a clip dragged out of the song: onto the shelf (parked, it leaves the song) or into the dock (becomes a loop of the track it was dropped on) */
function odkTake(id,z,p){let t=null,c=null;for(const q of S.tracks){const k=(q.clips||[]).find(x=>x.id===id);if(k){t=q;c=k;break}}if(!c)return;
  if(z==='shelf'){pushUndo();t.clips=t.clips.filter(x=>x!==c);odkPark(c,t,p,ODK.zdx);ftF8Done();if(!ODK.tipS){ODK.tipS=1;toast('Parked in the clip dock. Click it to listen, drag it onto a track to use it.')}return}
  let d=S.tracks[trackAt(p.y-AY+V.y)];if(!d||!(d.kind==='inst'||d.kind==='audio')||!ftF8Fits(d,c))d=t;if(!ftF8Fits(d,c)){toast('This clip does not fit this track.');return}
  pushUndo();t.clips=t.clips.filter(x=>x!==c);odkDock(d,c);odkFit();ftF8Done();if(!ODK.tipD){ODK.tipD=1;toast('Docked as a loop. Click it to start it on the next bar. While it plays, the track\'s song clips are silent; the notch on the line at the song start hands the track back.')}}
function odkDrop(D,p){const c=D.k==='card'?D.it.c:D.R.c;
  if(D.k==='loop'&&odkInShelf(p)){pushUndo();odkPark(c,D.R.t,p,D.dxB);ftF8Done();return}
  if(D.k==='card'&&(odkInShelf(p)||p.y<AY)){changed(false);return}
  const T=odkTarget(p,c);if(!T)return;if(!T.ok){toast('This clip does not fit this track.');return}
  if(T.dock){if(D.k==='loop'){if(T.t===D.R.t)return;pushUndo();ftF8Put(D.R.t.id,D.R.sc,null);odkDock(T.t,c)}else{pushUndo();odkDock(T.t,c)}odkFit();ftF8Done();return}
  pushUndo();T.t.clips.push(odkCopyOut(c,T.b));ftF8Done()}
arr.addEventListener('pointerdown',e=>{if(!odkOn()||e.button!==0)return;const p=arrPt(e);let k=null;
  if(p.y>=AY){const n=odkHit(ODK.NR,p);if(n&&n.lit){e.preventDefault();e.stopImmediatePropagation();odkBackT(n.t);return}const f=odkHit(ODK.FR,p);if(f){e.preventDefault();e.stopImmediatePropagation();if(odkPm(f.c)==='hold'){odkStartRaw(f);ODK.drag={k:'hold',R:f,x0:p.x,y0:p.y,moved:false,p};try{arr.setPointerCapture(e.pointerId)}catch(x){}dirty=true}else odkToggle(f);return}}
  const sr=p.y>=AY?odkHit(ODK.SR,p):null;if(sr){e.preventDefault();e.stopImmediatePropagation();k={k:'card',it:sr.it,b0:sr.it.b,yo0:sr.it.yo,dxB:(p.x-sr.x)/V.ppb,dy:p.y-sr.y,x0:p.x,y0:p.y,moved:false,p}}
  else{const E=odkHitE(p);if(E){e.preventDefault();e.stopImmediatePropagation();pushUndo();const P=E.c.env[E.k];let q=odkEnvDot(E,p);if(!q){q=odkEnvPt(E,p);P.push(q);P.sort((a,b)=>a.b-b.b)}odkEnvTouch(E.c,E.k);k={k:'edot',R:E,q,x0:p.x,y0:p.y,moved:true,p};dirty=true}
    else{const r=odkHitL(p);if(!r)return;e.preventDefault();e.stopImmediatePropagation();k={k:'loop',R:r,dxB:(p.x-r.x)/V.ppb,x0:p.x,y0:p.y,moved:false,p};if(odkPm(r.c)==='hold'){odkStartRaw(r);k.held=true;dirty=true}}}
  ODK.drag=k;try{arr.setPointerCapture(e.pointerId)}catch(x){}},true);
arr.addEventListener('pointermove',e=>{const D=ODK.drag;if(D&&D.k==='edot'){const p=arrPt(e),R=D.R,P=R.c.env[R.k],i=P.indexOf(D.q),n=odkEnvPt(R,p),sn=e.altKey?0:(V.ppb>=40?.25:V.ppb>=14?.5:1);if(sn)n.b=Math.round(n.b/sn)*sn;D.q.b=Math.max(i>0?P[i-1].b:0,Math.min(i<P.length-1?P[i+1].b:R.L,n.b));D.q.v=n.v;dirty=true;e.stopImmediatePropagation();return}
  if(D){const p=arrPt(e);if(!D.moved&&Math.hypot(p.x-D.x0,p.y-D.y0)>4){D.moved=true;if(D.k==='card')pushUndo()}if(D.moved){D.p=p;if(D.k==='card'||D.k==='loop')odkEdge(p);if(D.k==='card'){if(odkInShelf(p)&&p.y>=AY){D.it.b=Math.max(-2*odkBase()+.001,Math.min(V.x+(p.x-X0)/V.ppb-D.dxB,-dkfLen(D.it.c)));D.it.yo=odkYo(AY-V.y-(p.y-D.dy))}else if(!odkInShelf(p)){D.it.b=D.b0;D.it.yo=D.yo0}/* out of the clip dock it waits at home while its copy is carried */}dirty=true}e.stopImmediatePropagation();return}
  if(!odkOn())return;if(ad&&ad.k==='move'&&ad.c){const p=arrPt(e),xs=X0+(0-V.x)*V.ppb,c=ad.c;odkEdge(p);const z=odkUp(p)?'shelf':(p.y>=AY&&p.y>=AY-V.y&&p.x>X0&&p.x<xs-10?'dock':null);ODK.zp=p;ODK.zdx=(ad.b0||0)-(ad.s0||0);if(z!==ODK.zone||z){ODK.zone=z;dirty=true}
    if(z){/* the clip waits at home while its copy is carried under the cursor */try{if(ad.t0&&ad.t!==ad.t0){ad.t.clips=ad.t.clips.filter(q=>q!==c);ad.t0.clips.push(c);ad.t=ad.t0}if(ad.s0!=null)c.start=ad.s0;ad.ghost=null}catch(x){}e.stopImmediatePropagation()}}else if(ODK.zone){ODK.zone=null;dirty=true}},true);
arr.addEventListener('pointerup',e=>{const D=ODK.drag;if(D){ODK.drag=null;e.stopImmediatePropagation();try{arr.releasePointerCapture(e.pointerId)}catch(x){}const p=arrPt(e);if(D.k==='edot'){odkEnvAfter();return}if(D.k==='hold'||D.held){ftF8bStopT(D.R.t.id);if(D.k==='loop'&&D.moved)odkDrop(D,p);dirty=true;return}if(!D.moved){if(D.k==='card')odkPreview(D.it);else odkToggle(D.R)}else odkDrop(D,p);dirty=true;return}
  if(ODK.zone&&ad&&ad.k==='move'&&ad.c){const z=ODK.zone,p=arrPt(e),c=ad.c;ODK.zone=null;/* put it back where it came from first, so the ordinary drop changes nothing; then take it out */
    try{if(ad.t0&&ad.t!==ad.t0&&z==='shelf'){ad.t.clips=ad.t.clips.filter(q=>q!==c);ad.t0.clips.push(c);ad.t=ad.t0}if(ad.s0!=null)c.start=ad.s0}catch(x){}setTimeout(()=>{try{odkTake(c.id,z,p)}catch(x){console.warn('Fortuan dock',x)}},0)}},true);
function odkLoopMenu(R,mx,my){const st=ftF8bState(R.t.id,R.sc),on=st==='play'||st==='queued',z=FTL8B.st.has(String(R.t.id));openMenu(mx,my,[{head:odkName(R.c,R.t)},{label:on?'Stop this loop':'Start this loop',act:()=>{odkToggle(R)}}].concat(z?[{label:'Hand '+R.t.name+' back to the song',act:()=>{odkBackT(R.t)}}]:[],[{head:'A click on it'},{chips:[['tog','Starts and stops'],['hold','Plays while held'],['re','Restarts it']].map(o=>({label:o[1],on:odkPm(R.c)===o[0],tip:o[0]==='tog'?'A click starts the loop, another click stops it':o[0]==='hold'?'The loop plays while you hold the mouse button':'Every click starts the loop again from its beginning',act:()=>{pushUndo();if(o[0]==='tog')delete R.c.pm;else R.c.pm=o[0];ftF8Done()}}))},{head:'After it has played'},{chips:FTF8B_FA.map(([k,l])=>({label:k?l:'Keeps looping',on:((R.c.fa&&R.c.fa.a)||'')===k,tip:k==='next'?'Then the next loop of this track starts':k==='prev'?'Then the previous loop of this track starts':k==='rand'?'Then any loop of this track starts':k==='other'?'Then another loop of this track starts':k==='again'?'Then it starts again':k==='stop'?'Then it stops':'It loops until you stop it',act:()=>{ftF8bFa(R.t.id,R.sc,k,(R.c.fa&&R.c.fa.n)||1)}}))},{chips:[1,2,4,8].map(v=>({label:v+(v===1?' time':' times'),on:((R.c.fa&&R.c.fa.n)||1)===v,dis:!(R.c.fa&&R.c.fa.a),tip:'What comes after happens when the loop has played '+v+(v===1?' time':' times'),act:()=>{ftF8bFa(R.t.id,R.sc,R.c.fa&&R.c.fa.a,v)}}))},{head:'Looping envelopes'},{chips:ODK.EK.map(k=>{const has=odkEK(R.c).includes(k);return{label:ENVNAME[k],on:has,tip:has?'Remove the '+ENVNAME[k]+' envelope of this loop':'Give this loop a '+ENVNAME[k]+' envelope with its own length',act:()=>{if(has)odkEnvDel(R.c,k);else odkEnvAdd(R.c,k)}}})},{label:'Park a copy in the clip dock',act:()=>{pushUndo();const n=(S.shelf||[]).length;S.shelf=S.shelf||[];S.shelf.push({id:rid(),c:odkCopy(R.c,0),tk:R.t.id});odkFix(S.shelf[n],n);ftF8Done();if(V.y>-odkCH()-ODK_ROW-8){V.y=Math.max(odkTopLim(),-S.shelf[n].yo-6);dirty=true}}},{label:'Remove from the dock',act:()=>{pushUndo();if(on||z)ftF8bStopT(R.t.id);ftF8Put(R.t.id,R.sc,null);odkFit();ftF8Done()}}]));}
arr.addEventListener('pointercancel',()=>{ODK.drag=null;ODK.zone=null},true);
arr.addEventListener('dblclick',e=>{if(!odkOn())return;const p=arrPt(e);{const E=odkHitE(p);if(E){e.preventDefault();e.stopImmediatePropagation();const q=odkEnvDot(E,p),P=E.c.env[E.k];if(q&&P.length>1){P.splice(P.indexOf(q),1);odkEnvAfter()}return}}if((p.y>=AY&&odkHit(ODK.SR,p))||odkHitL(p)||(p.y>=AY&&odkHit(ODK.FR,p))){e.preventDefault();e.stopImmediatePropagation()}},true);
arr.addEventListener('contextmenu',e=>{if(!odkOn())return;const p=arrPt(e),xs=X0+(0-V.x)*V.ppb,eat=()=>{e.preventDefault();e.stopImmediatePropagation()};
  if(odkInShelf(p)&&p.y>=AY){eat();const r=odkHit(ODK.SR,p);if(r){const it=r.it;openMenu(e.clientX,e.clientY,[{head:odkName(it.c,odkTrk(it))},{label:ODK.pv&&ODK.pv.it===it?'Stop listening':'Listen',act:()=>{odkPreview(it)}},{label:'Remove from the clip dock',act:()=>{pushUndo();odkPvStop();S.shelf=(S.shelf||[]).filter(x=>x!==it);ftF8Done()}}])}
    else odkMenuL(e.clientX,e.clientY);return}
  {const E=odkHitE(p);if(E){eat();odkEnvMenu(E,e.clientX,e.clientY);return}}
  const R=odkHitL(p)||(p.y>=AY?odkHit(ODK.FR,p):null);if(R){eat();odkLoopMenu(R,e.clientX,e.clientY);return}
  if(p.x<=X0||p.x>=xs-2||p.y<AY||p.y>AY+TOTH-V.y)return;let H=null;try{H=arrHit(p.x,p.y)}catch(x){}if(H&&(H.c||H.clip||H.k))return;eat();odkMenuL(e.clientX,e.clientY)},true);
window.ODK_HOOKS={rec:odkRec,pressMode:odkPm,envAdd:odkEnvAdd,envLen:odkEnvLen,envWin:odkEnvWin,start:odkStart,bar:odkBar,set:odkSet,styles:()=>({R:odkR(),L:odkL()}),menu:odkMenuL,shelf:()=>S.shelf||[],shelfH:odkShH,setShelfH:odkShSet,dock:odkDock,loops:odkSlots,toggle:odkToggle,preview:odkPreview};
/* ===== end task ODK ===== */
