/* ===== task GX (10 Dec 2026, Ilja: "one blur engine for everywhere, the same, CPU light"): the glass engines as one system =====
   One look and one settings path for every glass surface: the docked panels (#glassCv), the devices panel (.dvgCv) and the floating windows,
   sheets and menus (.glfCv layers) follow the same level, lens, frosting, UI size and the same clear-mix table (GF_K) at once (gxApply).
   They stay three outputs of the same engine code because they sit at three depths of the page; one shared WebGL canvas would need a
   full-size copy on the graphics card for every output and frame.
   GX.info() = what runs. */
const GX={};
/* Pre-rendered style for the page copies behind windows (UVP): a copy is painted from each element's computed style. The values it reads are kept
   per element while its class, inline style and parent's values stay the same, so a repaint after a text change (clock, meters, values) reads
   no styles again. A full repaint (every UVP.fullEvery ms, or after a scroll or a bigger change) reads everything fresh. UI.gxCs=false = old. */
const GXCS={ep:0,id:0,full:0,every:8,n:{hit:0,miss:0},P:['display','visibility','opacity','backgroundColor','borderTopLeftRadius','backgroundImage','borderTopWidth','borderTopColor','color','fontStyle','fontWeight','fontSize','fontFamily','paddingLeft','overflow']};
function gxCS(e){const gcs=GXCS.real;if(!(e instanceof HTMLElement))return gcs(e);const p=e.parentElement,pk=p&&p._gxk?p._gxk:'',k=GXCS.ep+'|'+e.className+'|'+(e.getAttribute('style')||'')+'|'+(e.hidden?1:0)+'|'+pk;
  if(e._gxq===k&&e._gxs){GXCS.n.hit++;return e._gxs}GXCS.n.miss++;const cs=gcs(e),o={};for(const q of GXCS.P)o[q]=cs[q];e._gxs=o;e._gxq=k;e._gxk='s'+(++GXCS.id);return o}
{const _pp=uvPPaint;uvPPaint=function(T,regs){if(UI.gxCs===false)return _pp.apply(this,arguments);if(!regs&&++GXCS.full%GXCS.every===0)GXCS.ep++;GXCS.real=window.getComputedStyle;window.getComputedStyle=gxCS;try{return _pp.apply(this,arguments)}finally{window.getComputedStyle=GXCS.real}}}
/* the blur size of the small 2D blurs (track header strip over the ruler) per Frosting, Light = as before */
function gxFr(){try{return{light:1,regular:1.8,heavy:3}[gleBlur()]||1}catch(e){return 1}}
/* one settings path: level, lens and frosting reach the devices glass at once too (before, only on its next hover or scroll) */
function gxApply(){try{const g=DVG.g;if(g){const lv=GLE.lv==='light'?'light':'glass';if(DVG.lv!==GLE.lv){DVG.lv=GLE.lv;g.setLevel(lv)}if(DVG.lens!==gleLens()){DVG.lens=gleLens();g.setLensPreset(DVG.lens)}if(DVG.blur!==gleBlur()){DVG.blur=gleBlur();g.setBlurPreset(DVG.blur)}dvgDirty()}}catch(e){}
  try{GLF.cand=null}catch(e){}GXCS.ep++;dirty=true}
{const _ga=gleApply;gleApply=function(){const r=_ga.apply(this,arguments);gxApply();return r}}
/* a theme or UI size change reads every style fresh */
if(typeof tmApply==='function'){const _t=tmApply;tmApply=function(){GXCS.ep++;return _t.apply(this,arguments)}}
{const _s=applyScale;applyScale=function(){GXCS.ep++;return _s.apply(this,arguments)}}
GX.info=()=>{const E=[['docked panels',GLE.g],['devices panel',DVG.g],...GLF.L.map((L,i)=>['windows and menus, layer '+(i+1),L&&L.g])];
  return{level:GLE.lv,lens:gleLens(),frosting:gleBlur(),clear:{window:uvPClr('window'),headers:uvHgClr()},outputs:E.filter(x=>x[1]).map(([k,g])=>k+': '+g.info.width+'x'+g.info.height+' @'+g.info.dpr+(g.info.mode!=='gl'?' ('+g.info.mode+')':'')),
    styleCache:{on:UI.gxCs!==false,...GXCS.n}}};
/* ===== end of task GX ===== */
