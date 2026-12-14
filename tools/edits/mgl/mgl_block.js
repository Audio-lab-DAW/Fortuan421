/* ===== task MGL (14 Dec 2026, benchmark B1 fix #3): the graphics process drew about 40 page canvases a frame (2,077 canvas jobs a second at
   Normal on the Mac mini). The stereoscope engine alone gave each shown track an offscreen picture (160x40) that was redrawn every frame while
   playing: one canvas job per track. Now all those pictures are tiles of ONE shared canvas (the atlas), so the engine's drawing is one job a
   frame whatever the number of tracks; the copies into the header and Mixer screens read their tile. Same pictures, same rate, same look.
   Tiles are 2 px apart (smoothing never reads a neighbour). Off switch: UI.mglAt=false (back to one canvas per track, from the next track). ===== */
const MGLA={cv:null,x:null,cols:8,rows:0,pw:0,ph:0,n:0};
function mglAtOn(){try{return UI.mglAt!==false}catch(e){return true}}
/* make the atlas big enough for tile i (grows by 8 rows; the old tiles are copied over) */
function mglAtFit(i){const pw=SSE.W+4,ph=SSE.H+4,need=Math.floor(i/MGLA.cols)+1;if(MGLA.cv&&need<=MGLA.rows)return true;
 const rows=Math.max(8,Math.ceil(need/8)*8);if(rows>64)return false;/* over 512 tracks: the old way */
 const cv=document.createElement('canvas');cv.width=MGLA.cols*pw;cv.height=rows*ph;const x=cv.getContext('2d');if(!x)return false;
 if(MGLA.cv){x.drawImage(MGLA.cv,0,0);for(const E of SSE.c.values())if(E.ma){E.cv=cv;E.x=x}}
 MGLA.cv=cv;MGLA.x=x;MGLA.rows=rows;MGLA.pw=pw;MGLA.ph=ph;return true}
{const _o=sseOff;sseOff=function(id){let E=SSE.c.get(id);if(E||!mglAtOn())return _o.apply(this,arguments);
 const used=new Set();for(const e of SSE.c.values())if(e.ma)used.add(e.ti);let i=0;while(used.has(i))i++;
 if(!mglAtFit(i))return _o.apply(this,arguments);
 const ox=(i%MGLA.cols)*MGLA.pw+2,oy=Math.floor(i/MGLA.cols)*MGLA.ph+2;MGLA.x.setTransform(1,0,0,1,0,0);MGLA.x.clearRect(ox-2,oy-2,MGLA.pw,MGLA.ph);
 E={cv:MGLA.cv,x:MGLA.x,pk:0,q:9,live:false,ma:1,ti:i,ox,oy};SSE.c.set(id,E);MGLA.n=SSE.c.size;return E}}
/* a tile is drawn with the atlas moved to it: the picture's own code draws at 0,0 to W,H as before */
{const _d=sseDraw;sseDraw=function(E){if(!E||!E.ma)return _d.apply(this,arguments);const x=E.x;x.setTransform(1,0,0,1,E.ox,E.oy);try{return _d.apply(this,arguments)}finally{x.setTransform(1,0,0,1,0,0)}}}
try{window.MGL_HOOKS={atlas:()=>({on:mglAtOn(),tiles:[...SSE.c.values()].filter(E=>E.ma).length,w:MGLA.cv?MGLA.cv.width:0,h:MGLA.cv?MGLA.cv.height:0})}}catch(e){}
/* ===== end of task MGL ===== */
