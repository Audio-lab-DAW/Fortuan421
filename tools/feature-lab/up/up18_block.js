/* ===== v0.000 (task UP18, lane U, polish pass round 3, area 2: track headers, the arrangement, clips).
   Found at 2194x1139 at 1.75x, dark and Light, headers 30 to 160 px (taskUP_2 and taskUP_10 still pass; clips, ruler, group bars clean):
   - A return track's name was hidden: the RETURN badge in front of it took the whole 71 px name box, so the header read "RETURN..." and
     never "Plate reverb". The badge is gone from the name (the return arrow in the colour strip and the header's picture already mark it);
     the name shows.
   - A cut track name ("Vocals (or...", "Reverse c...") had only "Double-click to rename" as its tooltip: it now shows the full name first.
   - Keyboard focus on a header below the visible rows (Tab, or a control focused by code) scrolled the header column by itself
     (#hdrclip is overflow hidden but still scrolls on focus): the headers moved 1300 px away from their lanes until a reload. That
     scroll now becomes the arrangement's own vertical scroll (V.y), so headers and lanes stay together and the focused row shows. */
{const st=document.createElement('style');st.id='upCss18';st.textContent="#hdrin .hdr.kret .nm::before{content:none!important;display:none!important}";document.head.appendChild(st)}
function upNmTip(e){try{const n=e.target&&e.target.closest&&e.target.closest('#hdrin .nm');if(!n)return;if(n.dataset.upT===undefined)n.dataset.upT=n.title||'';const base=n.dataset.upT,tx=n.textContent.trim(),cut=n.scrollWidth>n.clientWidth+1,ret=n.closest('.hdr.kret');
 const want=cut||ret?(ret?'Return track: ':'')+tx+(base?' ('+base.charAt(0).toLowerCase()+base.slice(1)+')':''):base;if(n.title!==want)n.title=want}catch(x){}}
document.addEventListener('pointerover',upNmTip,true);
function upHdrScroll(){const hc=document.getElementById('hdrclip');if(!hc)return;const d=hc.scrollTop;if(!d)return;hc.scrollTop=0;try{V.y+=d;clampV();dirty=true}catch(x){}}
{const hc=document.getElementById('hdrclip');if(hc)hc.addEventListener('scroll',upHdrScroll,{passive:true})}
/* ===== end of task UP18 ===== */