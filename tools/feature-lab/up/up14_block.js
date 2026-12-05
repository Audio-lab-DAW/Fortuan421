/* ===== v0.000 (task UP14, lane U, polish pass round 2, area 6: Settings, every tab, the MIDI controllers tab, the Assistant).
   Found at 2194x1139 at 1.75x, dark and Light: Appearance > Glass: the Diffraction (lens) and Frosting choices sat in the 34 px third
   column of the .pmr grid (the glass rows have three cells, not four) and spilled left over their own label ("Diffraction (lens)Off");
   the glass rows now get a column that fits them. Layout > Panels: the visualizer place menu was held at 150 px and read
   "Docked at the botto"; it now fits its choice. Light: the little track header in Appearance > Track controls and in the Track
   controls window kept the Light theme's navy name and pan ink (copied from #hdrin by the header editor) on its dark #17181d strip,
   about 1.1:1, now light ink; the chosen ready-made layout there (white on #4c8dff, 3.2:1) is the deeper Settings blue. */
{const st=document.createElement('style');st.id='upCss14';st.textContent=
'#glBox .pmr.glr{grid-template-columns:28px minmax(0,1fr) auto}'+
'#setBody .stfv select#layVizDock{flex:0 0 auto;width:auto;min-width:150px;max-width:100%}'+
':is(html.uvink,html.uvinks) body:not(.thx) :is(#hczNone,.hczM).hczM .hdr.hdr :is(.nm,output){color:#e6e8ee!important}'+
'html body #hczEd#hczEd#hczEd .zpg.lfhgtabs .zpb.on{background:#326cd4!important}';
document.head.appendChild(st)}
/* ===== end of task UP14 ===== */
