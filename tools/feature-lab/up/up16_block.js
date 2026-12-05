/* ===== v0.000 (task UP16, lane U, polish pass round 2, area 8: mastering page, export windows, racks).
   Found at 2194x1139 at 1.75x, dark and Light (the round-1 checks of taskUP_8 still pass: Mastering page, album export menu,
   export page, export pill):
   - Rack (lane C's ftF33): the chosen chain's Pan bar put its value chip ("C", "L30") on the bar's centre line, so the white zero
     tick stuck out above and below the letter (it read as "Ç"). In the rack the chip now sits at the bar's right end, like the
     Level bar's chip sits at its left end; the centre line stays visible.
   - Rack: the device cards' knob rows had 2 px between a value and the next row's name ("-10.0 dB" right on "Release"); now 7 px.
   - Light: the rack's lit buttons (a device's power, chain M/S) had dark ink on the Light theme's deeper blue (3.8:1); white now (5.2:1). */
{const st=document.createElement('style');st.id='upCss16';st.textContent=
 '.ftrk-st .hb.pan output{left:auto!important;right:4px!important;transform:none!important}'+
 '.ftrk .ftrk-kn{row-gap:7px}'+
 'html.tm-light .ftrk button.on{color:#fff}';
 document.head.appendChild(st)}
/* ===== end of task UP16 ===== */
