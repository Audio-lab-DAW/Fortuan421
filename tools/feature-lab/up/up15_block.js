/* ===== v0.000 (task UP15, lane U, polish pass round 2, area 7: notifications, dialogs, menus).
   Found at 2194x1139 at 1.75x, dark and Light (the round-1 checks of taskUP_7 still pass; this round adds the bell's list, the browsers,
   the New project and metronome windows, the keys sheet and the clip menu):
   - The bell's Recent notifications list cut each message at 90 characters mid-word with no ellipsis ("Lighter graphics keep Fo",
     "a track or empty space for opti"). The rows now show the whole message (wrapped; the
     time line under it stays). Lane F's ovnLog stays as it is: this wraps it and fills in the full text it already keeps in OVN.log.
   - Its times were 2.8:1 (sub-line opacity .6), and on read rows 1.7:1 (live fix lfSeen dims the whole row to .5). Read rows stay
     quieter (no card fill, softer name, brighter on hover as before), but every text reaches AA.
   - The Instrument and Effects Browsers cut long descriptions with an ellipsis and no way to read the rest: a cut one gets its whole
     text as a tooltip on hover (set on pointerover, nothing runs while idle). The chosen category's count was 4.1:1, now AA.
   - Metronome setup: the chosen Start/Stop button (white on #3b78e0) was 4.2:1, now the Settings blue of UP6 (5.4:1). */
{const up15Base=ovnLog;ovnLog=function(){const L=(typeof OVN!=='undefined'&&OVN.log?OVN.log.slice(-12).reverse():[]).map(o=>o&&o.text||'');const r=up15Base.apply(this,arguments);
  try{if(ctxm.classList.contains('ovnLogM'))L.forEach((t,i)=>{const b=ctxm.querySelector('[data-i="'+(i+1)+'"] .mlab'),n=b&&[...b.childNodes].find(x=>x.nodeType===3);if(n&&t&&n.textContent!==t){n.textContent=t;b.title=t}})}catch(e){}return r}}
document.addEventListener('pointerover',e=>{const s=e.target&&e.target.closest&&e.target.closest('#ib .ibc small');if(!s)return;
  if(s.scrollWidth>s.clientWidth+1){if(!s.title)s.title=s.textContent}else if(s.title)s.removeAttribute('title')},true);
{const st=document.createElement('style');st.id='upCss15';st.textContent=
 '#ctxm.ovnLogM>button[data-i] .msub{opacity:1!important;color:#9a9daa}'+
 '#ctxm.ovnLogM>button[data-i].lfSeen{opacity:1;background:transparent!important}'+
 '#ctxm.ovnLogM>button[data-i].lfSeen .mlab{color:#b4b7c2}'+
 '#ctxm.ovnLogM>button[data-i].lfSeen:hover .mlab{color:#dcdee6}'+
 '#ib [data-dsc].on small{color:#c3c8d6}'+
 '#mset .seg button.on{background:#3168cc}';
 document.head.appendChild(st)}
/* ===== end of task UP15 ===== */
