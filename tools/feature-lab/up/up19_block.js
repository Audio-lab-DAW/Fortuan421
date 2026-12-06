/* ===== v0.000 (task UP19, lane U, polish pass round 3, area 3: the mixer, strips, pans with the stereoscope, meters).
   Found at 2194x1139 at 1.75x, dark and Light (the mixer stays dark in Light): the master's Mono / Dim / L<->R / Loss row gave each
   button an equal quarter of the 124 px row with no side room, so "Mono" (30 px of text in 27) and "L<->R" were cut and the labels
   touched the button edges; the buttons now take their width from their text with 1 px of room each and 2 px gaps. The output picker under the sends cut
   "Kick & Bass" to "Kick & ..." in an 84 px strip (the name had 52 px of the 62 it needs): its padding, gaps and dot are 1 to 2 px
   tighter and the name 0.2 px narrower spaced, so two-word bus names fit; longer names keep their ellipsis and the picker's tooltip.
   The cable legend's Selected only and Clashes toggles were 4.45:1 (opacity .7): now AA (.8). Strips, sends, pans (Auto, Slider, Half,
   Full), the per-channel pictures (Waveform, Level meters, Spectrum, Stereo field, Fun) and the master's stereoscope otherwise clean;
   the Guard reset's 1.9:1 is its disabled state (Guard off). */
{const st=document.createElement('style');st.id='upCss19';st.textContent=
'#mixWin .mx.master .mxmon{gap:2px!important}#mixWin .mx.master .mxmon button{flex:1 1 auto!important;width:auto;padding:0 1px!important;white-space:nowrap}'+
'#mixWin .mxout{gap:3px!important;padding:2px 3px!important}#mixWin .mxout i{width:5px!important;height:5px!important;margin-right:-1px}#mixWin .mxout span{letter-spacing:-.2px}'+
'#mixWin .cablg .cl2:not(.on){opacity:.82!important}';
document.head.appendChild(st)}
/* ===== end of task UP19 ===== */
