/* task WFX stage 24 (Ilja 16 Dec 2026, 02:13-02:19): right-click > Warp did nothing and the menu showed the old "Warp off" row. Cause: with
   Extra light (its Look switch) or Live mode's heaviest tier the page runs at the Lightest stop (body.fxmin), and the warp view and its menu row
   were switched off there (wzOk/wqOk). The warp view is editing, not decoration, so it now works at every Performance stop.
   The Warp row's count: "Warp 3" for three picked clips, "Warp · 3 linked" for a linked group (was "Warp 3 clips" / "Warp 3 linked clips"). */
{const _l=wgmLab;wgmLab=function(c){const r=wgmCount(c);if(!r)return _l.apply(this,arguments);return r.k==='lnk'?'Warp · '+r.n+' linked':'Warp '+r.n}}
/* ===== end task WFX stage 24 ===== */
