/* ===== v0.000 (task UP13, lane U, polish pass round 2, area 5: piano roll, Sing to notes, clip launcher, take lanes, spectral editor).
   Found at 2194x1139 at 1.75x, dark and Light: the piano roll's lane picker (#prLane, "Velocity") sat on top of the velocity lane's
   right end and covered the tops of the last bars there (loud notes could not be grabbed under it); it now sits in the piano roll's
   tool bar after Feel (marked override of prLanePos, lane A's code untouched; it falls back to the old place when the bar is missing).
   Light: the take and automation lane headers (.lhd) kept the dark theme's #c9ccd4 on their darkened row, about 3.5:1, now white;
   the header's lanes button when on (.lnb.on, "5" takes) was light yellow on a 22 % yellow over cream, about 1.3:1, now on a dark chip
   like the header's other buttons. Sing to notes, the launcher and the spectral editor stay clean (taskUP_5 all ok). */
{const st=document.createElement('style');st.id='upCss13';st.textContent=
'html.tm-light body:not(.thx) #hdrin .lhd{color:#fff;text-shadow:0 1px 1px rgba(0,0,0,.35)}'+
'html.tm-light body:not(.thx) #hdrin .hdr .lnb.on{background:#2e2b25!important}'+
'#prLane.up13tb{position:static!important;top:auto!important;left:auto!important;align-self:center;margin-left:4px}';
document.head.appendChild(st)}
{const _pp=prLanePos;prLanePos=function(gh){const s=document.getElementById('prLane'),pr=document.getElementById('pr'),bar=pr&&pr.querySelector('.prbar');
  if(!s||!bar){if(s)s.classList.remove('up13tb');return _pp.apply(this,arguments)}
  if(s.parentElement!==bar){const sp=bar.querySelector(':scope>.sp');bar.insertBefore(s,sp||null);s.classList.add('up13tb')}
  if(s.value!==(PR.lane||'vel'))s.value=PR.lane||'vel'}}
/* ===== end of task UP13 ===== */
