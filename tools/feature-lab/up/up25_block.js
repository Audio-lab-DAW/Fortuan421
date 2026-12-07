/* ===== v0.000 (task UP25, lane U via task API, polish pass round 8, area 4: devices).
   Found at 2194x1139 at 1.75x (taskUP_12's dark screenshot): the track column at the left of the devices panel (.tdb3 .tdr2) holds
   pan, width, volume, the M/S/record/phase box, FX on and the Effects A/B box; with 4 px gaps it needs 207 px in a 204 px column,
   so the last item, the A/B box (overflow hidden), was squeezed and its 'A→B' copy button lost its bottom 3 px.
   The A/B box no longer shrinks and the gaps are 3 px. Override only. */
{const st=document.createElement('style');st.id='upCss25';st.textContent=
'#fxin .tdb3 .tdr2{gap:3px}#fxin .tdb3 .tdr2>.tdab{flex-shrink:0}';
document.head.appendChild(st)}
/* ===== end of task UP25 ===== */
