/* ===== v0.000 (task UP20, lane U via task API, polish pass round 5: the new device panels, Proxima Centauri's Plain view).
   Found at 2194x1139 at 1.75x, dark and Light: in the Plain view's top row the 'plays in 421Thalamus only' note (194 px, no shrink)
   squeezed the Cockpit / Plain switch to 20 px per button ("Co", "Pl") and Preview ran into the note; the row now wraps: the switch
   and Preview keep the width of their words and the note goes on its own line under them when it does not fit beside. The amplifiers'
   Selected row (Bend, Lattice, Beam in 112 px) cut "Lattice"; its buttons now take their width from their words (2 px side room).
   Black Hole (open and folded) and Quasar (open and folded) clean; finder hits there are dimmed controls by design (Orbit Period
   while Orbit is off, Spiral time on Note, Omicron's unselected amplifiers). Lane AS4 is complete: this is an override, its code is unchanged. */
{const st=document.createElement('style');st.id='upCss20';st.textContent=
'#fxin .as4d .as4cv{flex-wrap:wrap;row-gap:4px}#fxin .as4d .as4cv>.as4seg,#fxin .as4d .as4cv>.as4hear{flex:none}#fxin .as4d .as4cv>.as4seg>.smtg{flex:none;white-space:nowrap}'+
'#fxin .as4d .as4cv>.as4cn{flex:1 1 150px;min-width:0}'+
'#fxin .as4d :not(.as4cv)>.as4seg>.smtg{flex:1 1 auto;padding:0 2px;white-space:nowrap}';
document.head.appendChild(st)}
/* ===== end of task UP20 ===== */
