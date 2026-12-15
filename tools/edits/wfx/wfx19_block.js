/* task WFX stage 19 (Ilja 15 Dec 2026, 23:09): "you should be able to select multiple markers by right-click drag. And you should be able to slide them all
   together." A right-button drag over the open clip (not on a marker line, where a right press still removes it) draws a box and picks every marker in it
   (Shift adds to the pick); dragging any picked marker then slides them all, keeping their spacing (wzGroup). A right click that does not move still
   opens the menu. Off: UI.wfxX=false. */
function wfxRbIn(x,y){const G=WZ.G;return !!(G&&x>=G.x&&x<=G.x+G.w&&y>=G.y&&y<=G.y+G.h)}
addEventListener('pointerdown',e=>{try{if(UI.wfxX===false||e.button!==2||e.target!==arr||typeof WZ!=='object'||!WZ.on||!WZ.c||!WZ.c.warp)return;const{x,y}=arrPt(e);if(!wfxRbIn(x,y))return;const H=arrHit(x,y);if(H.c===WZ.c&&H.zone==='wm')return;
  WFX.rb={x0:x,y0:y,x1:x,cx:e.clientX,cy:e.clientY,add:e.shiftKey,mv:0};e.preventDefault();e.stopImmediatePropagation()}catch(er){}},true);
addEventListener('pointermove',e=>{const B=WFX.rb;if(!B)return;const{x}=arrPt(e);B.x1=clamp(x,WZ.xa,WZ.xb);if(Math.abs(B.x1-B.x0)>=4)B.mv=1;dirty=true;e.stopImmediatePropagation()},true);
addEventListener('pointerup',e=>{const B=WFX.rb;if(!B||e.button!==2)return;WFX.rb=null;e.stopImmediatePropagation();const c=WZ.c;dirty=true;if(!c||!WZ.on)return;
  if(B.mv){const bx=v=>V.x+(v-X0)/V.ppb;wzSelIn(c,bx(Math.min(B.x0,B.x1)),bx(Math.max(B.x0,B.x1)),B.add);WFX.rbT=performance.now();return}
  WFX.rbPass=1;try{arr.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,clientX:B.cx,clientY:B.cy,button:2}))}finally{WFX.rbPass=0}},true);
addEventListener('contextmenu',e=>{if(WFX.rbPass)return;if(WFX.rb||(WFX.rbT&&performance.now()-WFX.rbT<400)){e.preventDefault();e.stopImmediatePropagation()}},true);
{const _d=wzDeco;wzDeco=function(g){const r=_d.apply(this,arguments);try{const B=WFX.rb,G=WZ.G;if(B&&B.mv&&G){const a=Math.min(B.x0,B.x1),w=Math.abs(B.x1-B.x0);g.save();g.fillStyle='rgba(255,211,90,.12)';g.fillRect(a,G.y,w,G.h);g.strokeStyle='rgba(255,211,90,.7)';g.lineWidth=1;g.strokeRect(a+.5,G.y+.5,w-1,G.h-1);g.restore()}}catch(e){}return r}}
