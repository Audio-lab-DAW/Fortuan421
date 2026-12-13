# Lane GNX: piano roll Generate window (cheat sheet)

Proposal page: https://claude.ai/artifact/EeDbwsdvwT7VBSXavqn18w (source /mnt/project-files/generate/proposal.html).

## Done: stage 1 (v1.372)
- Block tools/edits/gnx/gnx_block.js, inserted by tools/edits/gnx/gnx_edit.py right after the FT-F15 generators line `FT_HOOKS.generators={open:ftgOpen,...}`.
- It wraps ftgBuild / ftgPaint / ftgRun / ftgClose / ftgOpen. Off: `UI.gnxX=false` (reopen the window) gives the FT-F15 window back.
- State: `GNX` (g genre, role, kitL, prev preview, G genre table, ROLES, RH melody rhythms, ME melody role defaults), `FTG.kit` (5 layers), new fields on FTG.eu / FTG.me / FTG.tr.
- Length: `FTG.eu.len` / `FTG.me.len` stay "times one step"; slider 0..1000 is log from 0.05 to 16 beats (gnxLenFrom / gnxLenTo / gnxLenTxt).
- Chords: gnxChordAt(clip, beat) = song chord track (ftcAt) first, else the genre progression in the piano roll key (minor tonic; major keys use the relative minor).
- Preview: gnxPrevOn / gnxPrevOff(keep). Writes into the clip and loops it; Stop, close or another clip restore the old notes and the loop; Generate = keep with one undo step.
- Hook: FT_HOOKS.generators.gnx {state, make, eu, me, chordAt, preset, prevOn, prevOff, transform, lenFrom, lenTxt}.
- Test: tools/ui-tests/taskGNX.py (AL_CHROME=/usr/bin/google-chrome locally; 24 checks).

## Ilja's decisions (14 Dec)
- Play previews before writing; the Chords tab also writes the song's chord track; Length reaches several bars.
- Genres: 11 now (House, Techno, Eurotechno, Trap, Phonk, Drum & bass, Afrobeats, Lo-fi hip-hop, Pop, Psytrance, Hardcore / hardstyle); later Trance, Dubstep, UK garage, Hip-hop (boom bap), R&B / neo-soul, Amapiano, Reggaeton, Synthwave, Ambient / cinematic.

## Done: stage 2 (v1.373, task GNC)
- Block tools/edits/gnx/gnc_block.js + gnc_edit.py (patches the GNX code for the 'ch' kind, then inserts after the prGen title line). Test tools/ui-tests/taskGNC.py.
- FTG.ch {prog g0|g1|c:<id>|track|memory, bpc, ext tri|7|9|sus2|sus4, voi lead|block|spread|drop2, rh whole|push|stab|strum|arp|euclid, oct, len, mode, song}. Added 7ths are diatonic (gncQual(q,ext,r)).
- gncSongChords writes S.chords over the clip (same undo step). Own presets in localStorage 'fortuan.gnx.presets', listed as u:<i> under My presets; GNX.urole.

## Done: stage 3 (v1.376, task GNM)
- Match tab: block tools/edits/gnx/gnm_block.js + gnm_edit.py (patches GNX for the 'ma' kind, inserts after the GNC hooks line). Test tools/ui-tests/taskGNM.py (synthetic 8-bar vocal, 8/8 chords, key change).
- Source = any clip (FTG.ma.src 'trackId:clipId'). MIDI: notes per beat. Audio: a2dAnalyseBuf once per clip (cache GNX.mt by signature); rms is in dB (frames above max-30 dB), salience normalised per frame (>.35 of max) + f0 pitch class.
- Keys per bar: Krumhansl on a 5-bar window, Viterbi pen .35. Chords per FTG.ma.rate bars: templates (triads, 7ths if q7), diatonic bonus, Viterbi pen .1. Makes pad/keys/stab/bass/counter melody (only where the source rests); writes S.chords.

## Next
- Ideas: Basic Pitch (Apache 2.0) for polyphonic audio, chord strip drawn above the source clip, counter melody that also answers phrases.
