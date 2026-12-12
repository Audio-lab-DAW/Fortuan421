/*LGF-B*/ /* task LGF round B (Ilja, 12 Dec 18:44): the top of the arrangement like Logic. The loop bar and the time bar under it are the same height;
   the section strip is hidden until the small Sections button next to Tracks, left of the ruler turns it on (then it is transparent with a thin line under it, its "1 beat = ms" goes with it);
   the Follow button floats under the ruler; the playhead marker fills the time bar and the line starts at the marker. */
function lgfSecOn(){return !!UI.lgfSec}
function lgfSecSet(on){UI.lgfSec=on?1:undefined;try{saveUI()}catch(e){}SECH=on?19:0;lgfSecPaint();dirty=true;TMFX=-1e9;try{layoutRows()}catch(e){}}
function lgfSecPaint(){const b=document.getElementById('bSecs');if(!b)return;const on=lgfSecOn();b.classList.toggle('on',on);b.setAttribute('aria-pressed',on?'true':'false');b.title=on?'Hide the section strip':'Show the section strip: drag in it to mark intro, drop, chorus…'}
function lgfSecMount(){if(document.getElementById('bSecs'))return;const hc=document.querySelector('#hdrcol .cap');if(!hc)return;const b=document.createElement('button');b.id='bSecs';b.type='button';b.setAttribute('aria-label','Sections');
  b.innerHTML='<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="4" width="6" height="8" rx="1.5" fill="none" stroke="currentColor" stroke-width="1.3"/><rect x="8.5" y="4" width="6" height="8" rx="1.5" fill="none" stroke="currentColor" stroke-width="1.3"/></svg>';
  {const tn=[...hc.childNodes].find(n=>n.nodeType===3&&/Tracks/.test(n.textContent));if(tn)tn.after(b);else hc.prepend(b)}b.addEventListener('pointerdown',e=>e.stopPropagation());b.addEventListener('click',e=>{e.stopPropagation();lgfSecSet(!lgfSecOn())});lgfSecPaint()}
SECH=lgfSecOn()?19:0;setTimeout(lgfSecMount,0);setTimeout(lgfSecMount,1500);
{const st=document.createElement('style');st.textContent='#bSecs{position:relative;margin-left:6px;height:16px;width:20px;justify-content:center;display:inline-flex;vertical-align:middle;align-items:center;gap:4px;padding:0 3px;border-radius:5px;border:1px solid rgba(255,255,255,.08);background:rgba(255,255,255,.03);color:#8a90a0;font:500 10.5px Inter,system-ui,sans-serif;pointer-events:auto;cursor:pointer;z-index:3}#bSecs svg{width:12px;height:12px}#bSecs:hover{color:#d6dae3;background:rgba(255,255,255,.07)}#bSecs.on{color:#e8f1ff;border-color:rgba(255,255,255,.2)}';document.head.appendChild(st)}
/* the Follow button and the jump arrows under the ruler win over clips under them */
addEventListener('pointerdown',e=>{if(e.target!==arr||e.button!==0)return;const{x,y}=arrPt(e);if(FB&&x>=FB.x-1&&x<=FB.x+FB.w+1&&y>=FB.y-1&&y<=FB.y+FB.h+1){e.preventDefault();e.stopImmediatePropagation();setFollow(!UI.follow);dirty=true}},true);
addEventListener('contextmenu',e=>{if(e.target!==arr)return;const{x,y}=arrPt(e);if(FB&&x>=FB.x-1&&x<=FB.x+FB.w+1&&y>=FB.y-1&&y<=FB.y+FB.h+1){e.preventDefault();e.stopImmediatePropagation();followMenu(e.clientX,e.clientY)}},true);
/*LGF-B-END*/
