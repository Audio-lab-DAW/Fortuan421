/* ===== task CRO (16 Dec 2026, Ilja): a repeated clip stays ONE clip when it is moved.
   Ilja: after pulling a clip out with the repeat tab and then grabbing the right part, the repeats split off, overlapped the first
   one and showed as two clips. Cause: the block move put each clip at max(0, start + delta) on its own, so when the chain started
   at the song start (beat 0) and was dragged left, the first repeat stayed at 0 while the later ones moved on, the seam opened and
   the chain fell apart (the first part kept its name, the moved part drew its own header and link). Fixed in the block move
   itself (the whole block stops at the song start, the same rule the arrow-key nudge already had), so a selection of several
   clips also keeps its spacing. Here: the arrow-key nudge carries the whole chain even when only one repeat is selected.
   Only an explicit cut (scissors, split, "Make this repeat a single clip") makes separate clips. No per-frame cost. */
{const _m=ajMove;ajMove=function(){try{const ids=new Set([...SELCS,...(selC&&!SELCS.size?[selC]:[])]);let add=0;
    for(const t of S.tracks)for(const c of t.clips)if(c.rg&&ids.has(c.id))for(const q of crpChain(t,c))if(!ids.has(q.id)){ids.add(q.id);add++}
    if(add){SELCS.clear();for(const id of ids)SELCS.add(id)}}catch(er){console.error('Fortuan clip repeats',er)}return _m.apply(this,arguments)}}
/* ===== end of task CRO ===== */
