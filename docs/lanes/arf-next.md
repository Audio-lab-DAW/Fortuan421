# Task ARF cheat sheet (assistant: fix-it list, reference track match, energy map)
- Block: tools/edits/arf/arf_block.js, applied by tools/edits/arf/arf_edit.py (re-runnable; anchor after the last assistant block: AXR, else AXS, AXC, ASG, APX). Wrappers only.
- Test: tools/ui-tests/taskARF.py [index.html] [screenshot prefix] (AL_CHROME=/usr/bin/google-chrome; about 3 minutes, it measures two songs).
- Notes with every threshold: docs/assistant/reference-energy-fixit.md. Off: UI.arfX=false.
- Skills in AIS (placed just ahead of `apx` in AIS.list, behind asg/amk/atb, which keep their places): `arf-fix`, `arf-ref`, `arf-nrg`. Tools: fixit_list, fixit_apply, fixit_undo, reference_match, energy_map.
- One tick-off engine for all three. A card lives on the message: `m.arf={kind:'fix'|'ref'|'nrg',items:[...]}`; an item is plain data
  `{n,lvl,t,fix,ops:[...],why,bar?,st,rev,hard,ul,sg,by}`. `arfDo(card,n,inTurn)` = one undo step (aiPush once), `arfUndo(card,n)` = plain undo while it is the
  newest edit, otherwise only its own values (`rev`) with a new undo step; items with clips or the master chain (`ARF_HARD`) only by plain undo.
  Done is derived: `arfDone(it)` checks the song (`arfHolds`), so an undo in the app opens the item again.
- Operations (`ARF_OPS`): trim, vol, hp, bell, shelf, imager, lim (values) and silence, hit, ramp, master (through AIT.silence_range, add_fx_hit, automate, APX_HOOKS.master).
  Track EQ moves go on the assistant's Pro EQ of the track (apx flag); master tone on an own Pro EQ at the start of S.mfx (`arf` flag, master_song keeps it).
- Fix-it list: `arfMixItems(R)` reads AMX_HOOKS.analyze (bus, master, tracks peak/lufs/crest/lowShare/role, masks). By-ear items have no ops.
- Reference: the Reference tracks list (FT_HOOKS.reference: slots, addBuf, bands, refLoudest, select). `arfSpec(buf)` = LUFS, peak and 28 third-octave powers of mid and side;
  the mix is renderMix(48000) of AMX_HOOKS.window(16) after the master chain; the reference is its loudest stretch of the same length. `arfCompare` normalises both to their own
  loudness; `arfRefItems` traces a surplus to a track when one leads the band by 3 dB (per-track bands of the mix check). A dropped or picked file goes through `arfRefFile`
  (not switched on) and then a normal request. The card's A/B button is the panel's level-matched select.
- Energy: `arfEnergyData()` awaits NI_anEnsure and reads NI_HOOKS.energyArc.data() per bar, plus `arfPlays()` (who plays in which bar, from clips). `arfSegs` = the song's sections
  when they cover 80 %, else level blocks; classes lo / mid / hi / build. `arfEnergyItems` = the findings. Also sets the arc lane's reference curve (setRef).
- Report cards: a turn that put a card of ours on the message drops task AXR's plain mix card; AXR's Applied card (with Amount) stays for "fix 2".
- Ideas for later: bring a missing part back into a weaker second peak as an edit, a reference per section (drop against drop), a tick-off list for the export check,
  "fix all" with one undo, the energy map drawn over the arrangement.
