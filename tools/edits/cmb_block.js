/* ===== task CMB (Ilja, 11 Dec 17:43 and 18:45; task CPM 14 Dec 05:10): Chord memory, played on the Push's pads. The pads are split in two
   halves that are tied together: the TOP rows hold chords (1 to 4 rows of 8, Ilja picks the split), the BOTTOM rows play loose notes that
   always fit the chord you hold (or held last), so a wrong note cannot happen: only the chord's notes, the whole scale with the chord's notes
   lit, or Strum (each pad strums the held chord from its note). Each half has its own settings (top: voicing, inversion, strum; bottom:
   what the pads play, octave, strum speed and direction). A chord set (a "strip") keeps its chords AND its settings, has its own name and can
   be pinned; hold Note on the Push for the chord sets page (pinned sets on the display and the top 3 pad rows, the rest on the pads below;
   tap a pad = load it, Shift + pad = pin or unpin). The builder lives in the Push panel's Chords tab (task CPM: moved there from its own
   button, the big window stays for the palette and when no Push is connected). On the Push: Shift + Note turns the chords on or off; hold a
   chord pad and turn knobs 1-4 for its root, type, inversion and octave (an empty pad makes a chord); Shift + chord pad stores the chord you
   played last (Scales chords, a MIDI keyboard, the computer keys); Delete + chord pad clears it.
   CPU (docs/perf/cpu-rules.md): event driven only (no loop, no canvas, no light layer of its own); pads and display go through the Push's own
   painters and caches, the panel tab and window repaint only when their signature changes; strums are one-shot timeouts per note (as task
   PST). UI.cmbX=false switches the whole feature off.
   State: UI.cmb {on, p, ps:[{name, pin, ch:[32 x {r,q,o,inv}|null], cfg:{rows,vo,cs,fit,mo,ms,sd}}], ct, mt}.
   Live notes: keys cmb:c#<i> (chord), cmb:m:<pad>[#j] (bottom pads).
   task CPS (Ilja, 14 Dec 05:31): 48 built-in chord sets (CMB_LIB, 6 families of 8; docs/chord-sets.md says why these). They are data only,
   read when first shown, never saved: they come after the user's own sets in every list (index >= UI.cmb.ps.length), can be pinned
   (UI.cmb.bp, by name) and are never changed: the first edit makes the user's own copy (cmbOwn). A set can carry its own key and scale for
   the note pads (cfg.kr, cfg.ks; '' = the Push's scale), 'Safe scale' moves a note that clashes with the held chord (a semitone above one
   of its notes) onto that chord note, and Transpose moves a whole set. UI.cmbLibX=false hides the built-in sets. ===== */
const CMB={hold:new Map(),cur:-1,sel:0,last:null,snd:null,w:null,gen:0,br:new Map()},
  CMB_Q=[['maj','','Major',[0,4,7]],['min','m','Minor',[0,3,7]],['7','7','7th',[0,4,7,10]],['maj7','maj7','Major 7th',[0,4,7,11]],['m7','m7','Minor 7th',[0,3,7,10]],
    ['dim','dim','Diminished',[0,3,6]],['m7b5','m7b5','Half-diminished',[0,3,6,10]],['dim7','dim7','Diminished 7th',[0,3,6,9]],['aug','aug','Augmented',[0,4,8]],
    ['sus2','sus2','Sus 2',[0,2,7]],['sus4','sus4','Sus 4',[0,5,7]],['7sus4','7sus4','7th sus 4',[0,5,7,10]],['6','6','6th',[0,4,7,9]],['m6','m6','Minor 6th',[0,3,7,9]],
    ['add9','add9','Add 9',[0,4,7,14]],['madd9','madd9','Minor add 9',[0,3,7,14]],['9','9','9th',[0,4,7,10,14]],['maj9','maj9','Major 9th',[0,4,7,11,14]],
    ['m9','m9','Minor 9th',[0,3,7,10,14]],['5','5','Power',[0,7]],
    /* task CPS: the colours soul, jazz, gospel and house sets need (the 13th and minor 11th leave the fifth out, as players do) */
    ['69','69','6/9',[0,4,7,9,14]],['mmaj7','mMaj7','Minor major 7th',[0,3,7,11]],['7b9','7b9','7th flat 9',[0,4,7,10,13]],['7#9','7#9','7th sharp 9',[0,4,7,10,15]],
    ['7#5','7#5','7th sharp 5',[0,4,8,10]],['9sus4','9sus4','9th sus 4',[0,5,7,10,14]],['13','13','13th',[0,4,10,14,21]],['m11','m11','Minor 11th',[0,3,10,14,17]],['maj7#11','maj7#11','Major 7th sharp 11',[0,4,7,11,18]]],
  CMB_NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'],CMB_N=32,
  CMB_D={rows:2,vo:'close',cs:0,fit:'chord',mo:0,ms:40,sd:'up',kr:0,ks:''},CMB_NF=['C','Db','D','Eb','E','F','Gb','G','Ab','A','Bb','B'],
  /* task CPS: a set's own scale for the note pads: name -> [steps, semitones up to the major key with the same notes (for flat or sharp names)] */
  CMB_SC={major:[[0,2,4,5,7,9,11],0],minor:[[0,2,3,5,7,8,10],3],dorian:[[0,2,3,5,7,9,10],10],mixolydian:[[0,2,4,5,7,9,10],5],lydian:[[0,2,4,6,7,9,11],7],phrygian:[[0,1,3,5,7,8,10],8],
    'harmonic minor':[[0,2,3,5,7,8,11],3],'phrygian dominant':[[0,1,4,5,7,8,10],8],'major pentatonic':[[0,2,4,7,9],0],'minor pentatonic':[[0,3,5,7,10],3],blues:[[0,3,5,6,7,10],3]},
  CMB_VO=[['close','Close'],['drop2','Drop 2'],['open','Open'],['bass','+ Bass']],
  CMB_FIT=[['chord','Chord notes'],['scale','Scale'],['safe','Safe scale'],['strum','Strum']];
/* ---- task CPS: the built-in chord sets. Data only: [name, key and note-pad scale, 'chord rows, voicing, chord strum ms, note pads, note
   octave, note strum ms, direction, inversion (a = voice leading, 0 = root position)', chord rows 1 and 2 (row 3 where it has its own)].
   A chord: root, type as shown on the pads, @octave and ^inversion where they differ, then its job: h home, f home family, s away
   (subdominant), d tension (dominant), c borrowed colour, x passing or secondary dominant. The job is the pad colour, the same in every set.
   Row 1 is always in scale order (pad 1 = home, 4 = the fourth, 5 = the fifth ...), row 2 is the same step with a richer chord, or a
   progression played left to right. Rows 3 and 4 are made from the key when a set does not bring them: borrowed and secondary chords,
   then row 1 as low fifths for the left hand. docs/chord-sets.md explains each choice. ---- */
const CMB_LIBG=[['Pop & songs','#ff5cc8'],['Soul, jazz & gospel','#ff9a3c'],['Hip-hop & beats','#b583ff'],['House & dance','#2fd6d0'],['Techno, trance & bass','#4c8dff'],['Score & world','#9be84a']],
  CMB_FN={h:'#4c8dff',f:'#2fd6d0',s:'#3ecf8e',d:'#ff9a3c',c:'#b583ff',x:'#ff5cc8'},
  CMB_PCN={C:0,'C#':1,Db:1,D:2,'D#':3,Eb:3,E:4,F:5,'F#':6,Gb:6,G:7,'G#':8,Ab:8,A:9,'A#':10,Bb:10,B:11},
  CMB_LIB=[
  /* Pop & songs */
  ['Pop four','C major pentatonic','2,close,0,scale,0,40,up,a','C.h Dm.s Em.f F.s G.d Am.f Bb.c Gsus4.d/Cmaj7.h Dm7.s Em7.f Fmaj7.s G7.d Am7.f Fm.c E7.x'],
  ['Pop minor','A minor pentatonic','2,close,0,scale,0,40,up,a','Am.h Bdim.s C.f Dm.s Em.d F.f G.f E.d/Am7.h Bm7b5.s Cmaj7.f Dm7.s Em7.d Fmaj7.f Gadd9.f E7.d'],
  ['Ballad','Eb major','2,open,25,safe,0,40,up,a','Eb.h Fm.s Gm.f Ab.s Bb.d Cm.f Db.c Bbsus4.d/Ebadd9.h Fm7.s Gm7.f Abmaj7.s Bb7sus4.d Cm7.f Abm.c G7.x'],
  ['Royal road','F major pentatonic','2,close,10,scale,0,40,up,a','F.h Gm.s Am.f Bb.s C.d Dm.f Eb.c A7.x/Bbmaj7.s C7.d Am7.f Dm7.f Gm7.s C7sus4.d Fmaj7.h A7.x'],
  ['Indie dream','D major pentatonic','2,open,20,scale,0,40,up,a','D.h Em.s F#m.f G.s A.d Bm.f C.c Asus4.d/Dadd9.h Em7.s F#m7.f Gmaj7.s A7sus4.d Bm7.f Cmaj7.c Gm.c'],
  ['Rock power','E blues','2,close,0,scale,0,40,up,0','E5@3.h G5.f A5.s B5.d C5.c D5.c F5@3.x Bb5.x/Em@3.h G.f A.s Bm.d C.c D.c Asus4.s E7#9@3.h'],
  ['Folk & country','G major pentatonic','2,open,30,scale,0,40,up,a','G.h Am.s Bm.f C.s D.d Em.f F.c D7.d/G7.x A7.x B7.x Cadd9.s Dsus4.d Em7.f Gsus4.h E7.x'],
  ['Anthem','A major pentatonic','2,open,0,chord,0,40,up,a','A.h Bm.s C#m.f D.s E.d F#m.f G.c Esus4.d/Asus2.h Bm7.s C#m7.f Dadd9.s Eadd9.d F#m7.f Dmaj7.s Dm.c'],
  /* Soul, jazz & gospel */
  ['Neo-soul','C dorian','2,drop2,20,safe,0,40,up,a','Cm9.h Dm7.s Ebmaj9.f F9.s Gm7.d Abmaj7.c Bbmaj7.f Dbmaj7.x/Fm9.s Bb13.d Ebmaj9.f Abmaj9.s Dm7b5.s G7#9.d Cm11.h Db9.x'],
  ['Jazz ii-V-I','C major','2,drop2,15,safe,0,40,up,a','Dm9.s G13.d Cmaj9.h A7b9.x Dm7.s Db7.x C69.h Fmaj7.s/Bm7b5.s E7#9.d Am9.f Fmaj7#11.s Em7.f A7.x Ebdim7.x G9sus4.d'],
  ['Jazz blues','F blues','2,close,10,scale,0,40,up,a','F13.h Bb9.s Bdim7.x Cm9.x F7#5.x D7b9.x Gm9.s C13.d/F7.h Bb7.s C7.d F9.h Bb13.s C7#9.d Gb7.x F69.h'],
  ['Gospel','Ab major pentatonic','2,bass,10,scale,0,40,up,a','Abmaj7.h Bbm7.s Cm7.f Dbmaj7.s Eb9sus4.d Fm7.f Gb.c Eb7.d/Ab7.x Adim7.x C7#9.x Ddim7.x Dbm6.c F7b9.x Bb9.x Ab69.h'],
  ['R&B slow jam','Db major','2,open,25,safe,0,40,up,a','Dbmaj9.h Ebm9.s Fm7.f Gbmaj9.s Ab9sus4.d Bbm9.f Bmaj7.c Ab13.d/Gbmaj7.s Fm7.f Ebm7.s Dbmaj7.h Bbm7.f Ab9sus4.d Gbm6.c F7#9.x'],
  ['Funk','E minor pentatonic','2,close,0,scale,0,40,up,a','E9.h F#m7.s G13.c A9.s B7#9.d C#m7b5.c D9.c E7#9.h/Em9.h F#m7.s Gmaj7.f A13.s Bm7.d C#m7b5.c Dmaj7.f B7#9.d'],
  ['Bossa nova','D major','2,drop2,15,safe,0,40,up,a','Dmaj9.h E9.x Em9.s Eb9.x A13.d F#m7.f B7b9.x Gmaj7.s/Bm9.f Em9.s C#m7b5.s F#7b9.d Bm6.f Gmaj7.s Cmaj7.c A9sus4.d'],
  ['Motown soul','G major pentatonic','2,close,10,scale,0,40,up,a','G.h Am7.s Bm7.f C.s D7.d Em.f F.c D9sus4.d/G6.h Gmaj7.h G7.x Cmaj7.s Cm6.c A7.x D7#5.d E7.x'],
  /* Hip-hop & beats */
  ['Lofi','C major','2,drop2,30,safe,0,40,up,a','Cmaj9.h Dm9.s Em7.f Fmaj9.s G13.d Am9.f Bbmaj7.c Abmaj7.c/Fmaj9.s E7#9.x Am9.f Gm9.x C9.x Fm6.c Dm7b5.c G7b9.d'],
  ['Boom bap','A minor pentatonic','2,close,10,scale,0,40,up,a','Am9.h Bm7b5.s Cmaj7.f Dm9.s Em7.d Fmaj7.f G7.f E7#9.d/Am6.h Bbmaj7.x Cmaj9.f Dm7.s E7b9.d Fmaj7#11.f F#m7b5.x AmMaj7.h'],
  ['Trap','F minor pentatonic','2,close,0,scale,0,40,up,a','Fm.h Gb.c Ab.f Bbm.s Cm.d Db.f Eb.f C.d/Fmadd9.h Gbmaj7.c Abmaj7.f Bbm7.s Cm7.d Dbmaj7.f Ebadd9.f Edim.x'],
  ['Drill','E harmonic minor','2,close,0,safe,0,40,up,a','Em.h F.c G.f Am.s Bm.d C.f D.f B.d/Emadd9.h Fmaj7.c Gmaj7.f Am7.s Bm7.d Cmaj7.f D#dim7.x B7b9.d'],
  ['Phonk','D phrygian','2,close,0,safe,0,40,up,0','Dm.h Eb.c F.f Gm.s Am.d Bb.f Cm.c A.d/D5@3.h Eb5@3.c F5@3.f G5.s A5.d Bb5.f C5.c Ab5.x'],
  ['Emo trap','B minor pentatonic','2,open,35,scale,0,40,up,a','Bm.h C#m7b5.s D.f Em.s F#m.d G.f A.f F#.d/Bmadd9.h C#m7b5.s Dadd9.f Em9.s F#m7.d Gmaj7.f Aadd9.f F#7.d'],
  ['Trapsoul','Bb minor','2,open,25,safe,0,40,up,a','Bbm9.h Cm7b5.s Dbmaj9.f Ebm9.s Fm7.d Gbmaj9.f Ab9sus4.f F7#9.d/Gbmaj7.f Ab.f Bbm7.h Dbmaj7.f Ebm7.s F7#5.d Bmaj7.c Bbm11.h'],
  ['West coast','G minor pentatonic','2,close,10,scale,1,40,up,a','Gm9.h Am7.s Bbmaj7.f C9.s Dm7.d Ebmaj7.c F9.f D7#9.d/Gm7.h Gm6.h Gm11.h C13.s Cm9.c Eb9.x A7#9.x D7#5.d'],
  /* House & dance */
  ['Deep house','A minor pentatonic','2,close,0,chord,0,40,up,0','Am7.h Bm7.c Cmaj7.f Dm7.s Em7.d Fmaj7.f G6.f Dm9.s/Am9.h Bm9.c Cm9.x Dm9.s Em9.d Fm9.x F#m9@3.x Gm9.c'],
  ['Piano house','Bb major pentatonic','2,bass,0,scale,0,40,up,a','Bb.h Cm.s Dm.f Eb.s F.d Gm.f Ab.c Fsus4.d/Bbmaj7.h Cm7.s Dm7.f Ebmaj7.s F7sus4.d Gm7.f Ebm6.c D7.x'],
  ['Nu-disco','F# dorian','2,close,0,safe,0,40,up,a','F#m7.h G#m7.s Amaj7.f B9.s C#m7.d Dmaj7.c E.f C#7#9.d/F#m9.h Bm9.c Amaj9.f B13.s E9sus4.f Dmaj9.c D#m7b5.x C#7#5.d'],
  ['UK garage','C minor pentatonic','2,close,0,chord,0,40,up,a','Cm9.h Dm7b5.s Ebmaj9.f Fm9.s Gm7.d Abmaj9.f Bb9sus4.f G7#9.d/Cm7^0.h Dbmaj7^0.x Ebm7^0.x Fm7^0.s Gbmaj7^0.x Gm7^0.d Abm7^0.x Bbm7^0.x'],
  ['Progressive','E minor pentatonic','2,open,0,scale,0,40,up,a','Em.h F#m7b5.s G.f Am.s Bm.d C.f D.f Bsus4.d/Emadd9.h F#m7.c Gadd9.f Am9.s Bm7.d Cmaj9.f Dadd9.f B7sus4.d'],
  ['Future bass','F# major pentatonic','2,open,0,chord,0,40,up,a','F#maj9.h G#m9.s A#m7.f Bmaj9.s C#9sus4.d D#m9.f Emaj7.c C#.d/Bmaj7.s C#add9.d A#m7.f D#m7.f Bm6.c A#7#5.x D#m11.f F#69.h'],
  ['Amapiano','G minor','2,close,10,safe,0,40,up,a','Gm9.h Am7b5.s Bbmaj9.f Cm9.s Dm7.d Ebmaj9.f F9sus4.f D7#9.d/Ebmaj7.f F6.f Gm7.h Bbmaj7.f Cm7.s D7#5.d Abmaj7.x Gm11.h'],
  ['Afro house','B dorian','2,close,0,safe,0,40,up,a','Bm7.h C#m7.c D6.f Em9.s F#m7.d Gmaj7.f A6.f F#7sus4.d/Bm11.h C#m7b5.s Dmaj9.f Em7.s F#7#9.d Gmaj7#11.f Aadd9.f E9.c'],
  /* Techno, trance & bass */
  ['Techno drone','A phrygian','1,close,0,scale,0,40,up,0','Am.h Bb.c Cm.x Dm.s Em.d F.f Gm.c A5.h/Am7.h Bbmaj7.c Cm7.x Dm7.s Em7b5.d Fmaj7.f Gm7.c Asus4.h'],
  ['Melodic techno','C minor','2,open,0,strum,0,90,up,a','Cm.h Ddim.s Eb.f Fm.s Gm.d Ab.f Bb.f G.d/Cmadd9.h Dm7b5.s Ebmaj7.f Fm9.s Gm7.d Abmaj9.f Bbadd9.f Gsus4.d'],
  ['Trance','A minor','2,open,0,strum,1,60,up,a','Am.h Bm7b5.s C.f Dm.s Em.d F.f G.f E.d/Amadd9.h Bm7b5.s Cadd9.f Dm9.s Em7.d Fadd9.f Gsus4.f Esus4.d'],
  ['Bass music','F minor pentatonic','1,close,0,scale,-1,40,up,0','F5@2.h Gb5@2.c Ab5@2.f Bb5@2.s C5@3.d Db5@3.f Eb5@3.f B5@2.x/Fm@3.h Gb@3.c Ab@3.f Bbm@3.s Cm.d Db.f Eb.f C.d'],
  ['Liquid DnB','D minor','2,open,10,safe,0,40,up,a','Dm9.h Em7b5.s Fmaj9.f Gm9.s Am7.d Bbmaj9.f C9sus4.f A7#9.d/Bbmaj7.f C6.f Dm7.h Fmaj7.f Gm7.s A7#5.d Ebmaj7.x Dm11.h'],
  ['Synthwave','C# minor','2,open,0,strum,0,120,up,a','C#m.h D#dim.s E.f F#m.s G#m.d A.f B.f G#.d/C#madd9.h D#m7.c Emaj7.f F#.c G#sus4.d Amaj7.f Badd9.f G#7.d'],
  ['Dub techno','C minor pentatonic','1,close,0,chord,0,40,up,0','Cm9.h Dbm9.x Ebm9.x Fm9.s Gm9.d Abm9.x Bbm9.c Bm9.x/Cm7.h Cm6.h Cm11.h C7sus4.h Fm7.s Fm6.s Gm7.d Gm11.d'],
  ['Rave stabs','E minor pentatonic','2,close,0,chord,0,40,up,0','Em.h F.c G.f Am.s Bm.d C.f D.f Bb.x/E.x F#.x G.f A.x B.d C.f D.f Eb.x'],
  /* Score & world */
  ['Cinematic epic','D minor','3,bass,0,chord,0,40,up,a','Dm.h Edim.s F.f Gm.s Am.d Bb.f C.f A.d/Dmadd9.h Em7b5.s Fmaj7.f Gm7.s Asus4.d Bbmaj7.f Cadd9.f A7.d/Bbm.x F#m.x Fm.x Eb.c G.c Ab.x Db.x D5@3.h'],
  ['Film piano','G minor','2,open,40,safe,0,40,up,a','Gm.h Am7b5.s Bb.f Cm.s Dm.d Eb.f F.f D.d/Gmadd9.h Am7b5.s Bbadd9.f Cm9.s Dm7.d Ebmaj7.f Fadd9.f D7sus4.d'],
  ['Ambient lydian','C lydian','2,open,60,scale,0,40,up,a','Cadd9.h D.c Em7.f F#m7b5.c Gmaj7.d Am9.f Bm7.f D6.c/Cmaj7#11.h Csus2.h C69.h Dadd9.c Em9.f G69.d Am11.f Bm11.f'],
  ['Ambient drone','D major pentatonic','2,open,80,scale,0,40,up,a','Dsus2.h Em7.s Gsus2.s Asus4.d A7sus4.d Bm7.f Csus2.c D5.h/Dadd9.h D69.h Gadd9.s G69.s Aadd9.d Bm11.f Cmaj7.c Cadd9.c'],
  ['Reggaeton','F# minor pentatonic','2,close,0,scale,0,40,up,a','F#m.h G#dim.s A.f Bm.s C#m.d D.f E.f C#.d/F#m7.h G#m7b5.s Amaj7.f Bm7.s C#7.d Dmaj7.f E6.f C#7b9.d'],
  ['Afrobeats','E major pentatonic','2,close,20,scale,0,40,up,a','E.h F#m.s G#m.f A.s B.d C#m.f D.c B7.d/Emaj7.h F#m7.s G#m7.f Amaj7.s B9sus4.d C#m7.f A6.s E69.h'],
  ['Flamenco','E phrygian dominant','2,close,45,scale,0,40,up,a','E.h F.c G.f Am.s Bm7b5.x C.f Dm.s E7.h/E7b9.h Fmaj7.c G7.f Am7.s Fmaj7#11.c C7.x Dm6.s Esus4.h'],
  ['Reggae','G major pentatonic','2,close,0,scale,0,40,up,a','G.h Am.s Bm.f C.s D.d Em.f F.c D7.d/Em7.f Am7.s Bm7.f Cmaj7.s D7sus4.d Dm7.c Fmaj7.c G7.x']];
/* one built-in set, read from its line the first time it is asked for */
function cmbLibSet(k){const got=CMB.lib||(CMB.lib=[]);if(got[k])return got[k];const L=CMB_LIB[k];if(!L)return null;
  const kp=L[1].split(' '),kr=CMB_PCN[kp[0]],ks=kp.slice(1).join(' '),f=L[2].split(','),inv=f[7]==='0'?0:'a',ch=Array(CMB_N).fill(null),fn=Array(CMB_N).fill(''),pc={};
  const tok=(t,i)=>{const m=/^([A-G][#b]?)([^@^.]*)(?:@(\d))?(?:\^(\d))?(?:\.(\w))?$/.exec(t);if(!m)return;const r=CMB_PCN[m[1]],Q=CMB_Q.find(q=>q[1]===m[2])||CMB_Q.find(q=>q[0]===m[2]);if(r==null||!Q)return;
    ch[i]={r,q:Q[0],o:m[3]?+m[3]:r>=7?3:4,inv:m[4]?+m[4]:inv};fn[i]=m[5]||''};
  const rows=L[3].split('/');rows.forEach((R,y)=>R.trim().split(/\s+/).forEach((t,x)=>{if(x<8&&t!=='-')tok(t,y*8+x)}));
  /* row 3: borrowed and secondary chords of the key; row 4: row 1 as fifths an octave down */
  const minor=CMB_SC[ks][0].includes(3)&&!CMB_SC[ks][0].includes(4),put=(i,st,q,o,iv,j)=>{const r=((kr+st)%12+12)%12;ch[i]={r,q,o:o==null?(r>=7?3:4):o,inv:iv};fn[i]=j};
  if(rows.length<3)(minor?[[1,'maj7','c'],[5,'maj','c'],[7,'7','d'],[0,'maj','c'],[5,'m6','s'],[0,'mmaj7','h'],[9,'m7b5','x'],[11,'dim7','x']]:[[5,'m6','c'],[8,'maj7','c'],[10,'maj','c'],[3,'maj7','c'],[2,'7','x'],[4,'7','x'],[9,'7','x'],[6,'m7b5','x']]).forEach(([st,q,j],x)=>put(16+x,st,q,null,'a',j));
  for(let x=0;x<8;x++){const c=ch[x];if(c){ch[24+x]={r:c.r,q:'5',o:Math.max(2,c.o-1),inv:0};fn[24+x]=fn[x]}}
  for(let i=0;i<CMB_N;i++)if(ch[i]&&CMB_FN[fn[i]])pc[36+(7-(i>>3))*8+(i&7)]={c:CMB_FN[fn[i]]};
  const s={name:L[0],bi:true,g:k>>3,ch,cfg:{rows:+f[0],vo:f[1],cs:+f[2],fit:f[3],mo:+f[4],ms:+f[5],sd:f[6],kr,ks},pc,fn};
  Object.defineProperty(s,'pin',{get(){const c=UI.cmb;return!!(c&&c.bp&&c.bp[L[0]])},set(v){const c=cmbCfg();if(!c.bp||typeof c.bp!=='object')c.bp={};if(v)c.bp[L[0]]=1;else delete c.bp[L[0]]}});
  return got[k]=s}
const cmbEn=()=>UI.cmbX!==false;
const cmbQ=q=>CMB_Q.find(x=>x[0]===q)||CMB_Q[0];
/* note names: flats when the set's own key is a flat key (Eb, not D#) */
const cmbFl=cf=>{const sc=cf&&cf.ks&&CMB_SC[cf.ks];return!!sc&&[5,10,3,8,1].includes(((cf.kr|0)+sc[1])%12)};
const cmbNNs=cf=>cmbFl(cf)?CMB_NF:CMB_NN;
const cmbKeyTxt=cf=>cf&&cf.ks&&CMB_SC[cf.ks]?cmbNNs(cf)[(cf.kr|0)%12]+' '+cf.ks:'';
const cmbName=(c,cf)=>c?cmbNNs(cf||cmbSt())[((c.r|0)%12+12)%12]+cmbQ(c.q)[1]:'';
const cmbMk=(r,q,o)=>({r:((r|0)%12+12)%12,q:q||'maj',o:o==null?4:o,inv:'a'});
function cmbDef(){const ch=Array(CMB_N).fill(null);[[0,'maj'],[7,'maj'],[9,'min'],[5,'maj'],[2,'min'],[4,'min'],[7,'sus4'],[11,'dim']].forEach(([r,q],i)=>ch[i]=cmbMk(r,q));
  [[0,'maj7'],[7,'7'],[9,'m7'],[5,'maj7'],[2,'m7'],[4,'m7'],[7,'7sus4'],[11,'m7b5']].forEach(([r,q],i)=>ch[8+i]=cmbMk(r,q));return{name:'Pop in C',pin:true,ch,cfg:Object.assign({},CMB_D)}}
function cmbCfg(){const c=UI.cmb=UI.cmb&&typeof UI.cmb==='object'?UI.cmb:{};for(const[k,v]of[['on',false],['p',0],['ct',''],['mt','']])if(c[k]==null)c[k]=v;/* filled in place: callers keep the same object */
  if(!Array.isArray(c.ps)||!c.ps.length)c.ps=[cmbDef()];
  for(const s of c.ps){if(!Array.isArray(s.ch))s.ch=[];while(s.ch.length<CMB_N)s.ch.push(null);s.ch.length=CMB_N;if(typeof s.name!=='string')s.name='Chord set';
    /* settings live in each set (task CPM); a set from v1.206 takes the old global ones */
    if(!s.cfg||typeof s.cfg!=='object')s.cfg=Object.assign({},CMB_D,c.fit?{fit:c.fit,rows:1}:{rows:1});for(const k in CMB_D)if(s.cfg[k]==null)s.cfg[k]=CMB_D[k]}
  delete c.fit;c.p=Math.max(0,Math.min(c.ps.length+(cmbLibOn()?CMB_LIB.length:0)-1,c.p|0));return c}
/* every set by its index: the user's own first, then the built-in ones (task CPS) */
const cmbLibOn=()=>UI.cmbLibX!==false;
const cmbCount=()=>cmbCfg().ps.length+(cmbLibOn()?CMB_LIB.length:0);
function cmbSet(i){const c=cmbCfg(),n=c.ps.length;return i<n?c.ps[i]:cmbLibSet(i-n)}
/* name, pin and family of a set without reading its chords */
function cmbMeta(i){const c=cmbCfg(),n=c.ps.length;if(i<n)return{name:c.ps[i].name,pin:!!c.ps[i].pin,g:-1};const L=CMB_LIB[i-n];return L?{name:L[0],pin:!!(c.bp&&c.bp[L[0]]),g:(i-n)>>3}:null}
const cmbStrip=()=>cmbSet(cmbCfg().p);
/* the set to change: a built-in set is never changed, the first edit makes the user's own copy and goes on in it */
function cmbOwn(){const c=cmbCfg(),s=cmbSet(c.p);if(!s.bi)return s;const n={name:('My '+s.name).slice(0,24),pin:false,ch:s.ch.map(x=>x&&Object.assign({},x)),cfg:Object.assign({},s.cfg),pc:JSON.parse(JSON.stringify(s.pc||{}))};
  c.ps.push(n);c.p=c.ps.length-1;try{toast('“'+s.name+'” is built in. You now play your own copy: '+n.name)}catch(e){}return n}
const cmbSt=()=>cmbStrip().cfg;
const cmbRows=()=>Math.max(1,Math.min(4,cmbSt().rows|0));
function cmbSave(){saveUIq()}
/* the sets in the order the Push shows them: pinned first (in their own order), then the rest */
/* task CPS: then the built-in sets, starting on a new pad row, one family of 8 per row (null = an empty pad), each always in the same place */
function cmbOrder(){const n=cmbCfg().ps.length,N=cmbCount(),a=[],b=[];for(let i=0;i<N;i++){if(cmbMeta(i).pin)a.push(i);else if(i<n)b.push(i)}
  const O=a.concat(b);if(N>n){while(O.length%8)O.push(null);for(let i=n;i<N;i++)O.push(i)}return O}
/* is the chord grid on the pads of this Push now (Note view; Scales, Session, the browser, the Mixer and the arpeggiator page keep their pads) */
function cmbAct(d){if(!cmbEn()||!d||!d.p1||!cmbCfg().on)return false;const st=d.p1;try{if(ctlOff(d)||ML.on||st.scales||st.ses||st.br||st.pmxA)return false;if(typeof prpShown==='function'&&prpShown(d))return false}catch(e){return false}return true}
/* the chord sets page (hold Note) */
const cmbBrOn=d=>!!(d&&CMB.br.get(d)&&CMB.br.get(d).open);
/* the tracks: the chosen one, else the armed or selected instrument tracks (like the pads) */
function cmbTr(k){const c=cmbCfg(),id=k==='c'?c.ct:c.mt,t=id&&S.tracks.find(x=>x.id===id&&x.kind==='inst');return t?[t]:p1Track()}
function cmbVoice(key,m,v,ts){if(LIVE.has(key)||!ts.length||m<0||m>127)return;const hs=ts.map(t=>({t,h:voiceOn(t,m-24,v)})),b=play.on&&!play.counting?curDisp():null;LIVE.set(key,{p:m-24,v,hs,b});try{flashArm()}catch(e){}}
/* plays notes now or spread in time (strum): one timeout per note, a token stops the ones not played yet */
function cmbSpread(keys,ns,v,ts,ms,tok){ns.forEach((m,j)=>{if(!ms||!j)cmbVoice(keys[j],m,v,ts);else setTimeout(()=>{if(!tok.dead)cmbVoice(keys[j],m,v,ts)},j*ms)})}
/* a chord's notes (pad numbers, as the Push uses: MIDI): root in its octave, the inversion moves the lowest notes up an octave; Auto
   (voice leading) takes the inversion and octave whose notes sit closest to the chord played before; then the set's voicing */
function cmbNotes(c){if(!c)return[];const I=cmbQ(c.q)[3],base=12*((c.o|0)+1)+(c.r|0),at=k=>{const a=I.map(i=>base+i);for(let j=0;j<k;j++)a[j]+=12;return a.sort((x,y)=>x-y)};
  let a;if(c.inv!=='a'||!CMB.lastV)a=at(c.inv==='a'?0:Math.min(c.inv|0,I.length-1));
  else{const L=CMB.lastV;let bc=1e9;for(let k=0;k<I.length;k++)for(const sh of[-12,0]){const b=at(k).map(x=>x+sh),cost=b.reduce((t,x)=>t+Math.min(...L.map(y=>Math.abs(x-y))),0)+Math.abs(b[0]-base)*.05;if(cost<bc){bc=cost;a=b}}}
  return cmbVo(a)}
function cmbVo(a){const vo=cmbSt().vo;a=a.slice();if(vo==='drop2'&&a.length>=3){const x=a.splice(a.length-2,1)[0];a.unshift(x-12)}else if(vo==='open'&&a.length>=3){a[1]+=12;a.sort((x,y)=>x-y)}else if(vo==='bass')a.unshift(a[0]-12);return a}
function cmbStop(){const s=CMB.snd;if(!s)return;CMB.snd=null;s.tok.dead=true;for(const k of s.keys)noteOff(k)}
function cmbPlay(i,v){cmbStop();const c=cmbStrip().ch[i];if(!c)return;const ns=cmbNotes(c).filter(m=>m>=0&&m<=127),ts=cmbTr('c'),keys=ns.map((m,j)=>'cmb:c#'+j),tok={dead:false};
  CMB.lastV=ns;CMB.snd={i,v,keys,tok};cmbSpread(keys,ns,v,ts,Math.max(0,Math.min(250,+cmbSt().cs||0)),tok)}
/* the chord the bottom pads follow: the one held, else the one held last, else the set's first */
function cmbHarm(){const s=cmbStrip(),n=cmbRows()*8;if(CMB.cur>=0&&CMB.cur<n&&s.ch[CMB.cur])return s.ch[CMB.cur];return s.ch.slice(0,n).find(Boolean)||null}
/* a bottom pad (x, y counted from the bottom row): its note or null (dark, silent). Chord notes and Strum: each row climbs by half the
   chord's notes, so the rows overlap like fourths; Scale: the Push's own layout, out-of-key pads silent. */
function cmbMel(x,y){const c=cmbHarm(),o=p1S(),cf=cmbSt();if(!c)return null;const pc=new Set(cmbQ(c.q)[3].map(i=>((c.r|0)+i)%12));
  if(cf.fit==='scale'||cf.fit==='safe'){let m;const sc=cf.ks&&CMB_SC[cf.ks];
    /* the set's own scale (task CPS): every pad is in key, each row starts 3 scale steps up (2 in a five-note scale), like the Push's fourths */
    if(sc){const L=sc[0].length,k=y*(L>5?3:2)+x;m=12*(o.oct+2+(cf.mo|0))+(cf.kr|0)+12*Math.floor(k/L)+sc[0][k%L]}
    else{const p=p1Pad(x,y,o);if(!p.in)return null;m=p.m+12*(cf.mo|0)}
    /* Safe scale: a note a semitone above a chord note (the "avoid note") plays that chord note instead */
    if(cf.fit==='safe'&&!pc.has(m%12)&&pc.has((m+11)%12))m--;
    if(m<0||m>127)return null;return{m,root:m%12===(c.r|0),ct:pc.has(m%12)}}
  const T=[...pc].map(q=>((q-(c.r|0))%12+12)%12).sort((a,b)=>a-b),n=T.length,k=y*Math.max(1,Math.ceil(n/2))+x,at=j=>12*(o.oct+2+(cf.mo|0))+(c.r|0)+12*Math.floor(j/n)+T[j%n],m=at(k);
  if(m<0||m>127)return null;const r={m,root:k%n===0,ct:true};if(cf.fit==='strum'){r.ns=[];for(let j=0;j<n;j++){const q=at(k+j);if(q<=127)r.ns.push(q)}if(cf.sd==='down')r.ns.reverse()}return r}
function cmbMelOff(e){if(!e)return;if(e.tok)e.tok.dead=true;for(const k of e.ks)noteOff(k)}
function cmbMelAll(st){if(st&&st.cmbM&&st.cmbM.size){for(const e of st.cmbM.values())cmbMelOff(e);st.cmbM.clear()}}
/* ---- pad looks (Ilja, 14 Dec 05:15): right-click a pad = its own colour, an effect (rainbow, breathing in 3 speeds, flashing in 3 speeds)
   and a brightness, kept in the chord set (s.pc, by pad note 36-99). Breathing and flashing are the Push's own LED animations (Push 1 manual,
   0-based MIDI channel: pulse 6-10 = 1/24 to 1/2 note, blink 11-15; same as task PSS's clip pulse), so they cost nothing here; only Rainbow steps the LED colour, ~10 a second, with
   one timeout that stops when no rainbow pad is showing. On screen the effects are a static mark (no animation, no layer). ---- */
const CMB_FX=[['none','None'],['rainbow','Rainbow'],['br1','Breathe slow'],['br2','Breathe medium'],['br3','Breathe fast'],['fl1','Flash slow'],['fl2','Flash medium'],['fl3','Flash fast']],
  CMB_FXCH={br1:10,br2:8,br3:6,fl1:15,fl2:13,fl3:11},CMB_BRI=[[1,'Full'],[.6,'Medium'],[.3,'Low']],
  CMB_COLS=[['#ff4d4d','Red'],['#ff9a3c','Orange'],['#ffd23c','Yellow'],['#9be84a','Lime'],['#3ecf8e','Green'],['#2fd6d0','Cyan'],['#4c8dff','Blue'],['#7d5cff','Indigo'],['#b583ff','Violet'],['#ff5cc8','Pink'],['#ffffff','White']];
const cmbPS=n=>{const s=cmbStrip(),p=s.pc&&s.pc[n];return p&&(p.c||p.fx&&p.fx!=='none'||p.b!=null&&p.b<1)?p:null};
function cmbDim(hex,b){const m=/^#?([0-9a-f]{6})$/i.exec(String(hex||''));if(!m)return hex;if(b==null||b>=1)return'#'+m[1];const n=parseInt(m[1],16),f=v=>Math.round(v*b).toString(16).padStart(2,'0');return'#'+f(n>>16)+f((n>>8)&255)+f(n&255)}
function cmbHue(n){const h=((performance.now()/4000+(n-36)*.03)%1+1)%1,f=k=>{const t=(k+h*12)%12,v=.5-.5*Math.max(-1,Math.min(t-3,9-t,1));return Math.round(v*255).toString(16).padStart(2,'0')};return'#'+f(0)+f(8)+f(4)}
function cmbPads(d){const st=d.p1,s=cmbStrip(),h=CMB.hold.get(d),R=cmbRows(),M=st.cmbM||(st.cmbM=new Map()),tc=p1Col((cmbTr('c')[0]||{}).color),tm=p1Col((cmbTr('m')[0]||{}).color),hot=c=>c===21?3:21,dm=c=>c>=4?c+1:c/* task CPK: idle pads one palette step dimmer, so a pad being played (full) stands out */;
  const A=st.cmbAn||(st.cmbAn=new Map());let rb=false;
  const put=(n,c,isHot)=>{let an=0;const ps=c&&!isHot?cmbPS(n):null;
      if(ps){const x=(n-36)%8,y=(n-36)>>3;if(ps.fx==='rainbow'){rb=true;c=p1Col(cmbDim(cmbHue(n),ps.b))}else c=p1Col(cmbDim(ps.c||cmbPC(d,x,y,1),ps.b));an=CMB_FXCH[ps.fx]||0}
      if(st.led.get(n)!==c||(A.get(n)|0)!==an){st.led.set(n,c);A.set(n,an);p1Send(d,[0x90,n,c]);if(an&&c)p1Send(d,[0x90|an,n,c])}};
  if(cmbBrOn(d)){A.clear();return cmbBrPads(d,(n,c)=>{if(st.led.get(n)!==c){st.led.set(n,c);p1Send(d,[0x90,n,c])}})}
  for(let r=0;r<R;r++)for(let x=0;x<8;x++){const i=r*8+x,c=s.ch[i],ht=h===i;put(36+(7-r)*8+x,!c?0:ht?hot(tc):i===CMB.cur?3:dm(tc),ht||i===CMB.cur)/* task CPS: the chord played last stays white over its pad colour */}
  const held=new Set([...M.values()].map(e=>e.m));
  for(let y=0;y<8-R;y++)for(let x=0;x<8;x++){const p=cmbMel(x,y),ht=!!p&&held.has(p.m);put(36+y*8+x,!p?0:ht?hot(tm):p.root?dm(tm):p.ct?3:1,ht)}
  if(rb)cmbRbKick();try{p1pSoon()}catch(e){}}
/* the rainbow's one timeout: repaints the chord grid's pads (only changed LEDs are sent) while a rainbow pad shows on some Push */
function cmbRbKick(){if(CMB.rbT)return;CMB.rbT=setTimeout(()=>{CMB.rbT=0;let any=false;for(const d of CTL.devs.values())if(d.p1&&cmbAct(d)&&!cmbBrOn(d)){any=true;try{cmbPads(d)}catch(e){}}if(!any)return},100)}
/* the right-click menu of a pad (panel pads, the big window's chord slots) */
function cmbPadMenu(x,y,n){const s=cmbStrip(),p=(s.pc||{})[n]||{},own=()=>{const t=cmbOwn();return t.pc||(t.pc={})},set=(k,v)=>{const pc=own(),q=pc[n]||(pc[n]={});q[k]=v;if(!q.c&&(!q.fx||q.fx==='none')&&(q.b==null||q.b>=1))delete pc[n];cmbSave();for(const d of CTL.devs.values())if(d.p1)d.p1.led.clear();cmbRefresh()};
  const px=(n-36)%8,py=(n-36)>>3,R=cmbRows(),i=(7-py)*8+px,what=py>=8-R?(s.ch[i]?'Chord '+(i+1)+' · '+cmbName(s.ch[i]):'Chord '+(i+1)+' (empty)'):'Note pad · row '+(py+1)+', column '+(px+1);
  openMenu(x,y,[{head:what},
    {label:'Colour',kids:[{label:'Automatic',check:!p.c,act:()=>set('c','')},...CMB_COLS.map(([c,l])=>({label:l,dot:c,check:p.c===c,act:()=>set('c',c)})),
      {label:'Any colour…',act:()=>{const inp=document.createElement('input');inp.type='color';inp.value=p.c||'#4c8dff';inp.style.cssText='position:fixed;left:-99px;top:0;opacity:0';document.body.appendChild(inp);inp.addEventListener('input',()=>set('c',inp.value));inp.addEventListener('change',()=>inp.remove());inp.click()}}]},
    {label:'Effect',kids:CMB_FX.map(([v,l])=>({label:l,check:(p.fx||'none')===v,act:()=>set('fx',v)}))},
    {label:'Brightness',kids:CMB_BRI.map(([v,l])=>({label:l,check:(p.b==null?1:p.b)===v,act:()=>set('b',v)}))},'-',
    {label:'Reset this pad',dis:!(s.pc||{})[n],act:()=>{delete own()[n];set('x',0)}},{label:'Reset every pad of this set',dis:!Object.keys(s.pc||{}).length,act:()=>{cmbOwn().pc={};cmbSave();for(const d of CTL.devs.values())if(d.p1)d.p1.led.clear();cmbRefresh()}}])}
document.addEventListener('contextmenu',e=>{const el=e.target.closest&&e.target.closest('#p1pWin .p1pPads>i,#cmbWin .cmbPads>i');if(!el||!cmbEn())return;let n;
  if(el.classList.contains('cmbN'))n=+el.dataset.n;else if(el.classList.contains('cmbS')){const i=+el.dataset.i;n=36+(7-(i>>3))*8+(i&7)}else{const d=p1pDev();if(!d||!cmbAct(d))return;const j=[...el.parentNode.children].indexOf(el);n=36+(7-(j>>3))*8+(j&7)}
  e.preventDefault();e.stopPropagation();const z=ZOOM||1;cmbPadMenu(e.clientX/z,e.clientY/z,n)},true);
/* the panel's pads (task CPM): the same picture in screen colours; called from the Push panel's pad painter */
function cmbPC(d,x,y,raw){const s=cmbStrip(),R=cmbRows(),hex=t=>{const c=String((t||{}).color||'').trim();return/^#?[0-9a-f]{6}$/i.test(c)?c.replace(/^#?/,'#'):'#4c8dff'};
  if(cmbBrOn(d)){if(cmbBrG())return cmbPCG(d,x,y);const O=cmbBrO(d),j=(7-y)*8+x,i=O[j],c=cmbCfg();if(i==null)return'#0d0e12';const M=cmbMeta(i);return i===c.p?'#5cff8a':M.pin&&M.g<0||j<cmbBrPinN(d)?cmbDim('#f5c84c',.5):M.g>=0?cmbDim(CMB_LIBG[M.g][1],.5):'#4a4e5a'}
  const n=36+y*8+x,ps=raw?null:cmbPS(n),look=c=>!ps?c:ps.fx==='rainbow'?'linear-gradient(135deg,#ff4d4d,#ffd23c,#3ecf8e,#4c8dff,#b583ff)':cmbDim(ps.c||c,ps.b);
  if(y>=8-R){const i=(7-y)*8+x,c=s.ch[i];return!c?'#14151a':CMB.hold.get(d)===i?'#5cff8a':i===CMB.cur?'#e8ebf2':look(cmbDim(hex(cmbTr('c')[0]),.6))}
  const p=cmbMel(x,y);if(!p)return'#0d0e12';const M=d.p1&&d.p1.cmbM;if(M)for(const e of M.values())if(e.m===p.m)return'#5cff8a';return look(p.root?cmbDim(hex(cmbTr('m')[0]),.6):p.ct?'#a4a9b3':'#34373f')}
/* chord names (or set names on the chord sets page) written on the panel's pads; only changed ones are touched */
function cmbPadTxt(pads,on,d){const s=cmbStrip(),R=cmbRows(),br=on&&cmbBrOn(d),O=br?cmbBrO(d):null,c=cmbCfg();
  for(let j=0;j<64;j++){const el=pads[j];if(!el)continue;const y=7-(j>>3);let t='';
    if(br){if(cmbBrG())t=cmbTxtG(d,j);else{const i=O[j];if(i!=null)t=p1Short(cmbMeta(i).name,9)}}else if(on&&y>=8-R)t=cmbName(s.ch[j]);
    if((el.dataset.cn||'')!==t){if(t)el.dataset.cn=t;else delete el.dataset.cn}
    const ps=on&&!br?cmbPS(36+y*8+(j&7)):null,fx=ps&&ps.fx&&ps.fx!=='none'&&ps.fx!=='rainbow'?ps.fx:'';if((el.dataset.fx||'')!==fx){if(fx)el.dataset.fx=fx;else delete el.dataset.fx}}}
/* the display: chord names of the row in use on the bottom line (over their pads), the set's name and tracks on the line above; holding a
   chord pad: its root, type, inversion and octave over knobs 1-4 */
function cmbLine(d,i,txt){if(cmbBrOn(d))return cmbBrLine(d,i);const s=cmbStrip(),h=CMB.hold.get(d),R=cmbRows(),rw=Math.min(R-1,Math.max(0,Math.floor(((h!=null?h:CMB.cur)|0)/8)));
  if(i===3)return p1Cell8(s.ch.slice(rw*8,rw*8+8).map((c,x)=>c?p1Nm(cmbName(c),rw*8+x===CMB.cur):'  -'));
  if(h!=null){const c=s.ch[h],iv=c&&(c.inv==='a'?'Auto':['Root','1st','2nd','3rd','4th'][c.inv|0]);
    if(i===0)return p1Cell8(['Root','Type','Invert','Octave','','','','Chord '+(h+1)]);
    if(i===1)return c?p1Cell8([cmbNNs(cmbSt())[c.r|0],cmbQ(c.q)[1]||'Major',iv,String(c.o),'','','',cmbName(c)]):p1Cell8(['-','-','-','-','','','','Empty']);
    return p1Cell([c?'Turn to change':'Turn knob 1: add','Shift+pad: store','Delete+pad: clear','Set: '+s.name])}
  if(i===2)return p1Cell(['Set: '+s.name,'Chords: '+((cmbTr('c')[0]||{}).name||'-'),'Notes: '+((cmbTr('m')[0]||{}).name||'-'),R>1?'Row '+(rw+1)+' of '+R:'Hold Note: sets']);
  return txt}
function cmbRefresh(d){try{if(d){p1Disp(d);p1Pads(d)}else p1All()}catch(e){}cmbWinPaint();try{cmbSetsPaint();cmbdPaint()}catch(e){}}
/* ---- the chord sets page: hold Note (task CPM). Pinned sets on the display (3 lines of 8, over the top 3 pad rows), the rest on the
   lower pads. Tap a pad = load that set (chords on); Shift + pad = pin or unpin; let go of Note = back. ---- */
const CMB_HOLD_MS=()=>Math.max(250,+UI.p1hold||0);/* longer than Repeat/Scales (180): a quick Note tap must stay a tap */
/* task CPK (Ilja, 14 Dec 06:17): on the sets page knob 1 steps through the groups (My sets, then the six families), knob 2 through all
   sets one by one; each step loads the set. Every other knob is dead while Note is held. */
function cmbBrKnob(d,i,raw){const st=d.p1,A=st.cmbK||(st.cmbK=[]),dl=raw<64?raw:raw-128;A[i]=(A[i]||0)+dl;if(Math.abs(A[i])<2)return;const dir=Math.sign(A[i]);A[i]=0;if(cmbBrG()){cmbBrKnobG(d,i,dir);return}/* task CPB */
  const c=cmbCfg(),N=cmbCount(),n=c.ps.length,M=cmbMeta(c.p);if(!M)return;let to;
  if(i===1)to=(c.p+dir+N)%N;
  else{const gs=[];if(n)gs.push(-1);if(N>n)for(let g=0;g<(N-n+7>>3);g++)gs.push(g);const k=gs.indexOf(M.g),g=gs[(k+dir+gs.length)%gs.length];to=g<0?0:n+g*8}
  if(to!==c.p)cmbLoad(to,d)}
/* what the page shows: the order, scrolled by whole pad rows with the Octave buttons (task CPS: more sets than pads) */
function cmbBrO(d){const b=CMB.br.get(d),O=cmbOrder(),mx=Math.max(0,Math.ceil(O.length/8)-3);if(b)b.off=Math.max(0,Math.min(mx,b.off|0));return b&&b.off?O.slice(b.off*8):O}
/* how many pads at the start of the shown page are the pinned ones */
function cmbBrPinN(d){const b=CMB.br.get(d);let n=0;for(let i=0,N=cmbCount();i<N;i++)if(cmbMeta(i).pin)n++;return Math.max(0,n-8*((b&&b.off)|0))}
function cmbBrLine(d,i){if(cmbBrG())return cmbBrLineG(d,i);const c=cmbCfg(),O=cmbBrO(d),b=CMB.br.get(d);
  if(i<3)return p1Cell8(O.slice(i*8,i*8+8).map(k=>k==null?'':p1Nm(cmbMeta(k).name,k===c.p)).concat(Array(8).fill('')).slice(0,8));
  let np=0;const N=cmbCount();for(let k=0;k<N;k++)if(cmbMeta(k).pin)np++;const M=cmbMeta(c.p);return p1Cell(['Knob 1 Group',M&&M.g>=0?CMB_LIBG[M.g][0]:'My sets','Knob 2 Set',(M?M.name:'')+' '+(c.p+1)+'/'+N])}
function cmbBrPads(d,put){if(cmbBrG())return cmbBrPadsG(d,put);const c=cmbCfg(),O=cmbBrO(d),pn=cmbBrPinN(d);for(let j=0;j<64;j++){const i=O[j],n=36+(7-(j>>3))*8+(j&7),M=i==null?null:cmbMeta(i);put(n,!M?0:i===c.p?21:(j<pn||M.pin&&M.g<0?13:M.g>=0?p1Col(CMB_LIBG[M.g][1]):1)+(j<pn||M.pin&&M.g<0||M.g>=0?1:0))}/* task CPK: the chosen set is the only pad at full brightness (Push palette: colour+1 = the dimmer step of the same hue) */try{p1pSoon()}catch(e){}}
/* ---- task CPB (Ilja, 14 Dec 06:52: "not easy to pick ... not a very good overview"): the sets page in groups, the default. Like the
   browsers of Push 2/3, Maschine and the MPC (a category first, then what is in it, the chosen one marked, favourites and recent at hand):
   top pad row = 8 groups (Favourites = pinned + recently used, My sets, the six families), each in its colour, the open one bright;
   the 5 rows below = the open group's sets (Octave scrolls when a group has more than 40); the bottom row = the loaded set's first 8
   chords, to try them before letting go of Note. Display: line 1 the group names over their pads, lines 2-3 the full set names of the
   shown row (each name wraps over two lines under its pad), line 4 the loaded set's chords over the bottom pads. Knob 1 = group,
   knob 2 = set inside the group. UI.cmbBrL='grid' brings back the old page (everything at once). No loop, no timer: repaints on events. ---- */
const cmbBrG=()=>UI.cmbBrL!=='grid';
const CMB_BRG=[['Favs','Favourites','#ffd23c'],['My sets','My sets','#e8ebf2'],['Pop','Pop & songs'],['Soul/Jz','Soul, jazz & gospel'],['Hip-hop','Hip-hop & beats'],['House','House & dance'],['Techno','Techno, trance & bass'],['Score','Score & world']];
const cmbGrpCol=g=>g<2?CMB_BRG[g][2]:(CMB_LIBG[g-2]||['','#4a4e5a'])[1];
/* recently loaded sets, by name ('u:' your own, 'b:' built in) so they survive reordering */
function cmbRecKey(i){const c=cmbCfg(),n=c.ps.length;return i<n?'u:'+c.ps[i].name:'b:'+((CMB_LIB[i-n]||[''])[0])}
function cmbRecIdx(k){const c=cmbCfg(),n=c.ps.length;k=String(k||'');if(k.startsWith('u:')){const j=c.ps.findIndex(s=>s.name===k.slice(2));return j<0?null:j}
  if(!cmbLibOn())return null;const j=CMB_LIB.findIndex(L=>L[0]===k.slice(2));return j<0?null:n+j}
function cmbRecent(){return(Array.isArray(cmbCfg().rc)?cmbCfg().rc:[]).map(cmbRecIdx).filter(i=>i!=null)}
function cmbRecAdd(i){const c=cmbCfg(),k=cmbRecKey(i);c.rc=[k].concat((Array.isArray(c.rc)?c.rc:[]).filter(x=>x!==k)).slice(0,8)}
/* a group's sets (null = an empty pad): Favourites = pinned ones, then from the next pad row the recent ones not pinned */
function cmbGrpItems(g){const c=cmbCfg(),n=c.ps.length,N=cmbCount();
  if(g===0){const P=cmbOrder().filter(i=>i!=null&&cmbMeta(i).pin),R=cmbRecent().filter(i=>!P.includes(i));if(!R.length)return P;const a=P.slice();while(a.length%8)a.push(null);return a.concat(R)}
  if(g===1){const a=[];for(let i=0;i<n;i++)a.push(i);return a}
  const a=[],s=n+(g-2)*8;for(let i=s;i<s+8&&i<N;i++)a.push(i);return a}
const cmbGrpOf=i=>{const M=cmbMeta(i);return!M?1:M.g<0?1:M.g+2};
const cmbGrpN=()=>2+(cmbLibOn()?CMB_LIBG.length:0);
/* what pad j (0 = top left, row by row) of the groups page is */
function cmbBrCell(d,j){const b=CMB.br.get(d)||{},y=j>>3,x=j&7;if(y===0)return x<cmbGrpN()?{k:'g',g:x}:null;
  if(y===7){const c=cmbStrip().ch[x];return c?{k:'t',x}:null}if(y===6)return null;
  const A=cmbGrpItems(b.g|0),i=A[((b.off|0)+y-1)*8+x];return i==null?null:{k:'s',i}}
function cmbBrRows(d){const b=CMB.br.get(d);if(!b)return;const mx=Math.max(0,Math.ceil(cmbGrpItems(b.g|0).length/8)-5);b.off=Math.max(0,Math.min(mx,b.off|0))}
/* the open group: open it (no set is loaded; tap a set for that) */
function cmbBrGrp(d,g){const b=CMB.br.get(d);if(!b)return;b.g=g;b.off=0;try{d.p1.led.clear()}catch(e){}cmbRefresh(d)}
/* a pad pressed (on) or let go (off) on the groups page; the panel's pads use the same */
function cmbBrTap(d,j,on,sh,v){const C=cmbBrCell(d,j),b=CMB.br.get(d);if(!b)return;
  if(!on){if(b.t2!=null&&b.t2===j){b.t2=null;cmbStop();cmbRefresh(d)}return}
  if(!C)return;if(C.k==='g'){cmbBrGrp(d,C.g);return}
  if(C.k==='s'){if(sh)cmbPin(C.i);else{(b.lg||(b.lg={}))[b.g|0]=C.i;cmbLoad(C.i,d)}return}
  b.t2=j;CMB.cur=C.x;cmbPlay(C.x,v||100);cmbRefresh(d)}
/* a set name over two display lines of 8 (the chosen one starts with the Push's arrow) */
function cmbWrap2(t,sel){t=String(t||'').replace(/[^\x20-\x7E]/g,'');const w1=sel?7:8;let a=t,b='';
  if(t.length>w1){const sp=t.lastIndexOf(' ',w1);const k=sp>0?sp:w1;a=t.slice(0,k);b=t.slice(k).trim();if(b.length>8)b=p1Short(b,8)}
  if(sel&&b.length>7)b=p1Short(b,7);return[(sel?P1GL.sel:'')+a.slice(0,w1),(sel?P1GL.sel:'')+b]}/* task PIB: the arrow on both lines = one lit bar two lines tall */
function cmbBrLineG(d,i){const c=cmbCfg(),b=CMB.br.get(d)||{},g=b.g|0,G=cmbGrpN();
  if(i===0)return p1Cell8(CMB_BRG.map((x,k)=>k>=G?'':p1Nm(x[0],k===g)));
  if(i===3){const s=cmbStrip();return p1Cell8(s.ch.slice(0,8).map(x=>x?cmbName(x):''))}
  cmbBrRows(d);const A=cmbGrpItems(g),off=b.off|0;let r=0;const at=A.indexOf(c.p);if(at>=0&&(at>>3)>=off&&(at>>3)<off+5)r=(at>>3)-off;
  const row=A.slice((off+r)*8,(off+r)*8+8);if(!A.length)return i===1?p1Cell(['No sets here yet',g===0?'Shift + pad pins':'Make your own in','','']):p1Cell(['',g===0?'a set':'the Chords tab','','']);
  return p1Cell8(Array.from({length:8},(_,x)=>{const k=row[x];if(k==null)return'';const w=cmbWrap2(cmbMeta(k).name,k===c.p);return w[i-1]}))}
function cmbBrPadsG(d,put){const c=cmbCfg(),b=CMB.br.get(d)||{},tc=p1Col((cmbTr('c')[0]||{}).color);cmbBrRows(d);
  for(let j=0;j<64;j++){const n=36+(7-(j>>3))*8+(j&7),C=cmbBrCell(d,j);let v=0;
    if(C&&C.k==='g'){const has=cmbGrpItems(C.g).some(x=>x!=null),pc=p1Col(cmbGrpCol(C.g));v=C.g===(b.g|0)?pc:has?(pc>=4?pc+1:1):0}
    else if(C&&C.k==='s'){const M=cmbMeta(C.i);v=C.i===c.p?21:M.pin?14:M.g>=0?p1Col(CMB_LIBG[M.g][1])+1:1}
    else if(C&&C.k==='t')v=b.t2===j?21:C.x===CMB.cur?3:(tc>=4?tc+1:tc);
    put(n,v)}try{p1pSoon()}catch(e){}}
function cmbPCG(d,x,y){const j=(7-y)*8+x,C=cmbBrCell(d,j),b=CMB.br.get(d)||{},c=cmbCfg();if(!C)return'#0d0e12';
  if(C.k==='g')return C.g===(b.g|0)?cmbGrpCol(C.g):cmbGrpItems(C.g).some(k=>k!=null)?cmbDim(cmbGrpCol(C.g),.4):'#14151a';
  if(C.k==='s'){const M=cmbMeta(C.i);return C.i===c.p?'#5cff8a':M.pin?cmbDim('#f5c84c',.5):M.g>=0?cmbDim(CMB_LIBG[M.g][1],.5):'#4a4e5a'}
  return b.t2===j?'#5cff8a':C.x===CMB.cur?'#e8ebf2':'#3a3e48'}
function cmbTxtG(d,j){const C=cmbBrCell(d,j);if(!C)return'';if(C.k==='g')return CMB_BRG[C.g][0];if(C.k==='s')return p1Short(cmbMeta(C.i).name,9);return cmbName(cmbStrip().ch[C.x])}
/* knobs: 1 = the next group that has sets (loads the one you used there last, else its first), 2 = the next set inside the open group */
function cmbBrKnobG(d,i,dir){const b=CMB.br.get(d),c=cmbCfg();if(!b)return;const L=b.lg||(b.lg={});
  if(i===0){const G=cmbGrpN();let g=b.g|0;for(let k=0;k<G;k++){g=(g+dir+G)%G;if(cmbGrpItems(g).some(x=>x!=null))break}b.g=g;b.off=0;const A=cmbGrpItems(g).filter(x=>x!=null);
    const to=A.includes(L[g])?L[g]:A[0];if(to!=null&&to!==c.p)cmbLoad(to,d);else cmbRefresh(d);return}
  const A=cmbGrpItems(b.g|0).filter(x=>x!=null);if(!A.length)return;const k=A.indexOf(c.p),to=A[k<0?0:(k+dir+A.length)%A.length];L[b.g|0]=to;
  const at=cmbGrpItems(b.g|0).indexOf(to)>>3;if(at<(b.off|0))b.off=at;else if(at>=(b.off|0)+5)b.off=at-4;if(to!==c.p)cmbLoad(to,d)}
function cmbBrOpen(d,on){const b=CMB.br.get(d);if(!b)return;if(b.open===on)return;b.open=on;if(on){if(b.g==null){b.g=cmbGrpOf(cmbCfg().p);b.off=0}/* task CPB: open on the loaded set's group */cmbMelAll(d.p1);CMB.hold.delete(d);cmbStop()}try{d.p1.led.clear()}catch(e){}cmbRefresh(d)}
function cmbLoad(i,d){const c=cmbCfg(),M=cmbMeta(i);if(!M)return;cmbStop();if(d)cmbMelAll(d.p1);c.p=i;cmbRecAdd(i);CMB.cur=-1;CMB.sel=0;CMB.lastV=null;if(!c.on)c.on=true;cmbSave();try{const k=cmbKeyTxt(cmbSt());toast('Chord set: '+M.name+(k?' · '+k:''))}catch(e){}cmbRefresh()}
function cmbPin(i){if(!cmbMeta(i))return;const s=cmbSet(i);s.pin=!s.pin;cmbSave();cmbRefresh()}
/* the whole set up or down by semitones: every chord and the set's own key (a built-in set becomes the user's copy first) */
function cmbTrans(n){const s=cmbOwn();for(const ch of s.ch)if(ch){const p=Math.max(0,Math.min(107,(ch.o|0)*12+(ch.r|0)+n));ch.o=Math.floor(p/12);ch.r=p%12}s.cfg.kr=(((s.cfg.kr|0)+n)%12+12)%12;CMB.lastV=null;cmbSave();
  for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}}
/* the chord played last anywhere (2 notes or more held at once, the strip's own notes left out), for Shift + chord pad and the window */
function cmbSeen(){let ps=null;for(const[k,L]of LIVE){if(typeof k==='string'&&k.startsWith('cmb:'))continue;if(L&&L.p!=null)(ps||(ps=[])).push((L.p|0)+24)}if(ps&&ps.length>=2)CMB.last=[...new Set(ps)].sort((a,b)=>a-b)}
{const _s=LIVE.set;LIVE.set=function(k){const r=_s.apply(this,arguments);try{if(cmbEn()&&!(typeof k==='string'&&k.startsWith('cmb:')))cmbSeen()}catch(e){}return r}}
/* notes -> chord: the root and type whose notes match best (all of them first), the octave of its root as played */
function cmbDetect(ms){if(!ms||ms.length<2)return null;const pc=new Set(ms.map(m=>m%12)),lo=ms[0];let best=null,bs=-1e9;
  for(const r of pc)for(const Q of CMB_Q){const qs=new Set(Q[3].map(i=>(r+i)%12));let hit=0,miss=0;for(const p of pc)qs.has(p)?hit++:miss++;const sc=hit*3-miss*4-(qs.size-hit)*2+(r===lo%12?1:0);if(sc>bs){bs=sc;best={r,q:Q[0]}}}
  if(!best)return null;let rm=ms.find(m=>m%12===best.r);if(rm==null)rm=lo;const inv=ms.findIndex(m=>m%12===best.r);return{r:best.r,q:best.q,o:Math.max(0,Math.min(8,Math.floor(rm/12)-1)),inv:inv>0?Math.min(inv,cmbQ(best.q)[3].length-1):0}}
function cmbStore(i){const c=cmbDetect(CMB.last);if(!c){toast('Play a chord first (two notes or more), then store it.');return false}cmbOwn().ch[i]=c;cmbSave();toast('Chord '+(i+1)+': '+cmbName(c));return true}
function cmbOnOff(on){const c=cmbCfg();on=on==null?!c.on:!!on;if(c.on===on)return;c.on=on;cmbSave();if(!on){cmbStop();CMB.hold.clear();for(const d of CTL.devs.values())if(d.p1)cmbMelAll(d.p1)}
  for(const d of CTL.devs.values())if(d.prof&&d.prof.id==='push1'&&d.p1){d.p1.led.clear()}cmbRefresh();toast('Chords '+(on?'on: '+cmbStrip().name:'off'))}
/* the Push panel's Chords tab = the Push's chord page: Scales and the arpeggiator's page step aside (the arpeggiator keeps running) */
function cmbTabOn(d){if(d&&d.p1&&!ctlOff(d)){d.p1.scales=false;d.p1.ses=false;if(typeof PRP!=='undefined'&&PRP.d===d)PRP.pg=false;try{P1M.sent={}}catch(e){}}if(!cmbCfg().on)cmbOnOff(true);else{for(const x of CTL.devs.values())if(x.p1)x.p1.led.clear();cmbRefresh()}}
function cmbEnc(d,i,raw){const st=d.p1,A=st.cmbA||(st.cmbA=[]),dl=raw<64?raw:raw-128;A[i]=(A[i]||0)+dl;if(Math.abs(A[i])<3)return;const dir=Math.sign(A[i]);A[i]=0;
  const h=CMB.hold.get(d);if(h==null||i>3)return;const s=cmbOwn();let c=s.ch[h];if(!c){c=s.ch[h]=cmbMk(PR.root|0,'maj');CMB.cur=h}
  else if(i===0)c.r=(c.r+dir+12)%12;else if(i===1){const j=CMB_Q.findIndex(x=>x[0]===c.q);c.q=CMB_Q[(j+dir+CMB_Q.length)%CMB_Q.length][0];if(c.inv!=='a')c.inv=Math.min(c.inv|0,cmbQ(c.q)[3].length-1)}
  else if(i===2){const L=['a',...cmbQ(c.q)[3].map((x,k)=>k)],j=L.indexOf(c.inv);c.inv=L[Math.max(0,Math.min(L.length-1,(j<0?0:j)+dir))]}else c.o=Math.max(0,Math.min(8,(c.o|0)+dir));
  cmbSave();if(CMB.snd&&CMB.snd.i===h){CMB.lastV=null;cmbPlay(h,CMB.snd.v)}cmbRefresh(d)}
function cmbMsg(d,a,_m,self){const st=d.p1,s=a[0],c=s&0xf0;if(!cmbEn()||!st||s>=0xF0||ML.on)return _m.apply(self,[d,a]);
  /* Note: Shift + Note = chords on/off; a held Note (no Shift) = the chord sets page while held. The press itself still goes to the Push. */
  if(c===0xB0&&a[1]===P1.CC.note){let sh=false;try{sh=!!p1b(d).shift}catch(e){}
    if(a[2]>0){if(sh){if(!cmbCfg().on){st.ses=false;st.scales=false}cmbOnOff();return}
      const b={open:false,t:0,off:0};CMB.br.set(d,b);b.t=setTimeout(()=>{if(CMB.br.get(d)===b)cmbBrOpen(d,true)},CMB_HOLD_MS());return _m.apply(self,[d,a])}
    const b=CMB.br.get(d);if(b){clearTimeout(b.t);CMB.br.delete(d);if(b.open){b.open=true;cmbBrOpen(d,false);try{d.p1.led.clear();p1Paint(d)}catch(e){}return}}return _m.apply(self,[d,a])}
  if(cmbBrOn(d)){if(cmbBrG()&&(c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){const n=a[1]-36,j=(7-(n>>3))*8+(n&7);let sh=false;try{sh=!!p1b(d).shift}catch(e){}let v=100;try{v=p1Vel(a[2],p1S())}catch(e){}cmbBrTap(d,j,c===0x90&&a[2]>0,sh,v);return}/* task CPB */
    if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){if(c===0x90&&a[2]>0){const n=a[1]-36,j=(7-(n>>3))*8+(n&7),i=cmbBrO(d)[j];if(i!=null){let sh=false;try{sh=!!p1b(d).shift}catch(e){}if(sh)cmbPin(i);else cmbLoad(i,d)}}return}
    if(c===0xA0)return;
    /* task CPK: knobs 1 and 2 pick the group and the set; the other knobs, their touch and the volume/tempo/swing knobs do nothing */
    if(c===0xB0&&P1.ENC.includes(a[1])){const k=P1.ENC.indexOf(a[1]);if(k<2)cmbBrKnob(d,k,a[2]);return}
    if(c===0xB0&&(a[1]===79||a[1]===14||a[1]===15))return;
    if((c===0x90||c===0x80)&&a[1]<8)return;
    /* task CPS: Octave down / up scroll the page by one pad row */
    if(c===0xB0&&(a[1]===P1.CC.oct_dn||a[1]===P1.CC.oct_up)){if(a[2]>0){const b=CMB.br.get(d);b.off=(b.off|0)+(a[1]===P1.CC.oct_dn?1:-1);if(cmbBrG())cmbBrRows(d);else cmbBrO(d);try{d.p1.led.clear()}catch(e){}cmbRefresh(d)}return}
    return _m.apply(self,[d,a])}
  if(!cmbAct(d)){cmbMelAll(st);return _m.apply(self,[d,a])}
  if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){const n=a[1],x=(n-36)%8,y=(n-36)>>3,on=c===0x90&&a[2]>0,o=p1S(),M=st.cmbM||(st.cmbM=new Map()),R=cmbRows();
    if(y>=8-R){const i=(7-y)*8+x,b=p1b(d);if(on){if(b.del){b.delUsed=true;cmbOwn().ch[i]=null;if(CMB.cur===i)CMB.cur=-1;cmbSave();toast('Chord '+(i+1)+' cleared');cmbRefresh(d);return}
        CMB.sel=i;if(b.shift){if(cmbStore(i)){CMB.cur=i}cmbRefresh(d);return}
        CMB.hold.set(d,i);if(cmbStrip().ch[i]){CMB.cur=i;cmbPlay(i,p1Vel(a[2],o))}cmbRefresh(d)}
      else if(CMB.hold.get(d)===i){CMB.hold.delete(d);if(CMB.snd&&CMB.snd.i===i)cmbStop();cmbRefresh(d)}return}
    if(on){const p=cmbMel(x,y);if(!p)return;if(M.has(n))cmbMelOff(M.get(n));const v=p1Vel(a[2],o),ts=cmbTr('m');
      if(p.ns){const ks=p.ns.map((m,j)=>'cmb:m:'+n+'#'+j),tok={dead:false};cmbSpread(ks,p.ns,v,ts,Math.max(5,Math.min(250,+cmbSt().ms||40)),tok);M.set(n,{ks,m:p.m,tok})}
      else{const k='cmb:m:'+n;cmbVoice(k,p.m,v,ts);M.set(n,{ks:[k],m:p.m})}}
    else{const e=M.get(n);if(e){M.delete(n);cmbMelOff(e)}}cmbPads(d);return}
  if(c===0xA0)return;/* pad pressure follows the Push's own grid, not the strip's notes */
  if(c===0xB0&&P1.ENC.includes(a[1])&&CMB.hold.get(d)!=null){cmbEnc(d,P1.ENC.indexOf(a[1]),a[2]);return}
  return _m.apply(self,[d,a])}
/* put on last (after every Push block), so the chords see the pads first and paint over the note grid */
setTimeout(()=>{try{const pf=CTL.profs.find(p=>p.id==='push1');if(!pf)return;const _m=pf.msg,_y=pf.bye,_dt=pf.detach;
  pf.msg=function(d,a){try{return cmbMsg(d,a,_m,this)}catch(e){console.error('Fortuan chord memory',e);return _m.apply(this,arguments)}};
  const gone=function(d){try{CMB.hold.delete(d);CMB.br.delete(d);if(d&&d.p1)cmbMelAll(d.p1);cmbStop()}catch(e){}};
  if(typeof _y==='function')pf.bye=function(d){gone(d);return _y.apply(this,arguments)};if(typeof _dt==='function')pf.detach=function(d){gone(d);return _dt.apply(this,arguments)};
  const _p=p1Pads;p1Pads=function(d){if((cmbAct(d)||cmbBrOn(d))&&!(typeof PBR!=='undefined'&&PBR.fl&&PBR.fl.has(d)))return cmbPads(d);if(d&&d.p1&&d.p1.cmbAn&&d.p1.cmbAn.size)d.p1.cmbAn.clear();return _p.apply(this,arguments)};
  const _l=p1Line;p1Line=function(d,i,txt){if(cmbAct(d)||cmbBrOn(d))try{txt=cmbLine(d,i,txt)}catch(e){}return _l.call(this,d,i,txt)};
  /* the Note button's release must reach us: drop the guard's echo entry for it (the trap task PHM 3 found) */
  try{const _g=ctlGuard;ctlGuard=function(d,a){try{if(d&&d.p1&&a&&a.length===3&&(a[0]&0xf0)===0xB0&&a[1]===P1.CC.note&&CTL.echo)CTL.echo.delete(ctlEK(a))}catch(e){}return _g.apply(this,arguments)}}catch(e){}
 }catch(e){console.error('Fortuan chord memory',e)}},0);
/* ---- the builder: in the Push panel's Chords tab (compact) and the big window (palette, or no Push) ---- */
const CMB_CSS=`#cmbWin.fwin{background:#101116!important;border-color:rgba(255,255,255,.2);min-width:908px;min-height:506px}/* task CMW: solid, never see-through */
#cmbWin>.fwh{background:#16171d!important}#cmbWin>.fwb{background:linear-gradient(#131419,#0c0d11);overflow:hidden}
.cmbx{position:relative;height:100%;box-sizing:border-box;overflow:hidden;font-size:12px;color:#d9dce6}
.cmbW{display:grid;grid-template-columns:max-content minmax(0,1fr);grid-template-rows:auto minmax(0,1fr);gap:10px 12px;padding:10px 12px 12px;align-items:start;height:100%;box-sizing:border-box}
.cmbx button,.cmbx select,.cmbx input[type=text]{height:26px;padding:0 9px;border-radius:7px;border:1px solid rgba(255,255,255,.14);background:rgba(255,255,255,.05);color:inherit;font:inherit;cursor:pointer;min-width:0}
.cmbx input[type=text]{cursor:text}.cmbx button:hover{background:rgba(255,255,255,.1)}.cmbx button.on{color:#fff;border-color:rgba(122,162,255,.7);background:rgba(122,162,255,.2)}
.cmbTop{grid-column:1/-1;display:flex;gap:6px;align-items:center;min-width:0}.cmbTop .cmbNm{flex:1 1 120px}.cmbTop select{flex:0 1 170px}
.cmbx .cmbPow{display:inline-flex;align-items:center;gap:7px;padding:0 10px 0 6px}.cmbx .cmbPow>i{width:26px;height:14px;border-radius:7px;background:#2b2e37;position:relative;flex:none}
.cmbx .cmbPow>i::after{content:'';position:absolute;left:2px;top:2px;width:10px;height:10px;border-radius:50%;background:#8d93a3}
.cmbx .cmbPow[aria-checked=true]>i{background:#2a9c63}.cmbx .cmbPow[aria-checked=true]>i::after{left:14px;background:#fff}
.cmbx .cmbPin[aria-checked=true]{color:#f5c84c;border-color:rgba(245,200,76,.5)}.cmbx .cmbIc{width:28px;padding:0}
.cmbL{display:flex;flex-direction:column;gap:8px}.cmbPw{display:flex;gap:6px}
.cmbRail{width:58px;display:flex;flex-direction:column;padding:6px 0;box-sizing:border-box;font:600 9.5px/1.2 Futura,"Futura PT","Avenir Next",Avenir,"Century Gothic",sans-serif;letter-spacing:.08em;text-transform:uppercase}
.cmbRail>span{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:3px;text-align:center;border-left:3px solid var(--c);border-radius:3px;color:var(--c);box-sizing:border-box}
.cmbRail>span small{font:400 9px/1.2 var(--ffu,inherit);letter-spacing:0;text-transform:none;color:#8d93a3}
.cmbRail>.cmbDv{height:6px;flex:none;position:relative;cursor:ns-resize;touch-action:none}.cmbRail>.cmbDv::before{content:'';position:absolute;inset:-7px 0;}
.cmbRail>.cmbDv::after{content:'';position:absolute;left:3px;right:4px;top:0;height:6px;border-radius:3px;background:radial-gradient(circle,rgba(255,255,255,.55) 1px,transparent 1.2px) 0 0/5px 3px #262932}
.cmbRail>.cmbDv:hover::after,.cmbRail>.cmbDv.drag::after{background-color:#3a4050}
.cmbPads{position:relative;display:grid;grid-template-columns:repeat(8,52px);grid-template-rows:repeat(8,38px);gap:6px;padding:6px;border-radius:7px;background:#07080b}
.cmbPads>i{position:relative;min-height:0;border-radius:3px;background:#23252c;display:flex;align-items:center;justify-content:center;overflow:hidden;font-style:normal;cursor:pointer;touch-action:none;user-select:none;-webkit-user-select:none}
.cmbPads>i>b{font:600 11px/1 var(--ffu,inherit);color:rgba(0,0,0,.8);white-space:nowrap;pointer-events:none}.cmbPads>i.dk>b{color:#7d8392;font-weight:500}.cmbPads>i.cmbN>b{font-size:10px;font-weight:500}
.cmbPads>i.sel{outline:2px solid #fff;outline-offset:1px}.cmbPads>i.on{outline:2px solid rgba(92,255,138,.5);outline-offset:1px}
.cmbPads>i[data-fx]::before{position:absolute;right:3px;top:2px;font:600 9px/1 var(--ffu,inherit);color:rgba(0,0,0,.7);pointer-events:none}.cmbPads>i[data-fx^=br]::before{content:'≈'}.cmbPads>i[data-fx^=fl]::before{content:'✦'}
.cmbPads>u{position:absolute;left:6px;right:6px;height:2px;border-radius:1px;background:rgba(255,255,255,.3);pointer-events:none}
.cmbR{display:flex;flex-direction:column;gap:10px;min-width:0;max-height:100%;overflow:auto;scrollbar-width:thin}.cmbR>*{flex:none}
.cmbCard{position:relative;display:flex;flex-direction:column;gap:8px;padding:9px 10px 10px;border-radius:10px;background:linear-gradient(#17181e,#101116);border:1px solid rgba(255,255,255,.075);min-width:0}
.cmbCard>h4{margin:0;display:flex;align-items:baseline;gap:8px;font:600 10px/1 Futura,"Futura PT","Avenir Next",Avenir,"Century Gothic",sans-serif;letter-spacing:.08em;text-transform:uppercase;color:#8d93a3}
.cmbCard>h4>b{font:600 20px/1 var(--ffu,inherit);letter-spacing:0;text-transform:none;color:#fff}.cmbCard>h4>em{font:400 11px/1 var(--ffu,inherit);font-style:normal;letter-spacing:0;text-transform:none;margin-left:auto}
.cmbKeys{display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:2px;height:44px}
.cmbx .cmbKeys>button{height:44px;padding:0 0 4px;border-radius:0 0 4px 4px;display:flex;align-items:flex-end;justify-content:center;font-size:10px;background:#d5d8df;color:#16171d;border-color:#000}
.cmbx .cmbKeys>button.bk{height:28px;background:#1b1d24;color:#a4a9b3;border-color:rgba(255,255,255,.14)}.cmbx .cmbKeys>button:hover{background:#fff}.cmbx .cmbKeys>button.bk:hover{background:#2b2e37}
.cmbx .cmbKeys>button.on{background:#7aa2ff;color:#fff;border-color:#7aa2ff}
.cmbMood{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:5px}
.cmbx .cmbMood>button,.cmbx .cmbFit>button{height:auto;padding:6px 4px;display:flex;flex-direction:column;align-items:center;gap:3px;line-height:1.1}
.cmbx .cmbMood>button>b,.cmbx .cmbFit>button>b{font-weight:600;font-size:12px}.cmbx .cmbMood>button>small,.cmbx .cmbFit>button>small{font-size:9.5px;color:#8d93a3;white-space:nowrap}
.cmbx button.on>small{color:#c9d6ff}.cmbFit{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:5px}
.cmbFit>button>svg{width:40px;height:20px;display:block}.cmbFit>button>svg rect{fill:#3a3e4a}.cmbFit>button>svg rect.h{fill:#7aa2ff}.cmbFit>button>svg rect.w{fill:#e8ebf2}
.cmbBt{display:flex;gap:6px;flex-wrap:wrap}.cmbBt>button{flex:1 1 auto}
.cmbx details{border-radius:10px;border:1px solid rgba(255,255,255,.075);background:rgba(255,255,255,.02)}
.cmbx summary{padding:8px 10px;cursor:pointer;color:#8d93a3;font:600 10px/1 Futura,"Futura PT","Avenir Next",Avenir,"Century Gothic",sans-serif;letter-spacing:.08em;text-transform:uppercase;user-select:none}
.cmbx summary:hover{color:#d9dce6}.cmbAdv{display:grid;grid-template-columns:max-content minmax(0,1fr);gap:6px 10px;align-items:center;padding:2px 10px 10px}
.cmbAdv>i{grid-column:1/-1;font:600 9.5px/1 var(--ffu,inherit);font-style:normal;color:#8d93a3;margin-top:4px}.cmbAdv>span{color:#a4a9b3;white-space:nowrap}
.cmbAdv .seg{display:flex;gap:3px;flex-wrap:wrap}.cmbAdv .seg>button{flex:1 1 0;padding:0 6px;height:24px}.cmbAdv .seg>b{min-width:22px;text-align:center;align-self:center}
.cmbAdv .cmbRg{display:grid;grid-template-columns:minmax(0,1fr) 44px;gap:6px;align-items:center}.cmbAdv .cmbRg output{text-align:right;color:#a4a9b3}.cmbAdv select{width:100%}
.cmbx button[disabled]{opacity:.35;cursor:default}
#p1pWin .p1pPads>i[data-cn]{display:flex;align-items:center;justify-content:center;overflow:hidden}
#p1pWin .p1pPads>i[data-cn]::after{content:attr(data-cn);font:600 10px/1 var(--ffu);color:rgba(0,0,0,.78);white-space:nowrap;pointer-events:none}
#p1pWin .cmbIn{display:flex;flex-direction:column;gap:3px;min-width:0}
#p1pWin .cmbIn .p1pR{grid-template-columns:46px minmax(0,1fr);gap:4px;font-size:9.5px;line-height:1;white-space:nowrap;min-height:19px}
#p1pWin .cmbIn .seg button,#p1pWin .cmbIn .cmbRw>button,#p1pWin .cmbIn select,#p1pWin .cmbIn input[type=text]{height:19px;min-height:19px;font-size:9.5px;padding:0 3px;min-width:0}
#p1pWin .cmbIn .cmbRw{display:flex;gap:3px;min-width:0;align-items:center}#p1pWin .cmbIn .cmbRw>select{flex:1 1 0}#p1pWin .cmbIn .cmbRw>b{flex:none;min-width:18px;text-align:center;color:#e8ebf2}
#p1pWin .cmbIn .cmbRw>button{flex:none;min-width:21px}#p1pWin .cmbIn .cmbG{display:flex;flex-direction:column;gap:3px;padding-left:5px;border-left:2px solid var(--cmbc,#4c8dff)}
#p1pWin .cmbIn .cmbG>i{font:var(--fw6) 9px/1 var(--ffu);font-style:normal;color:var(--cmbc,#4c8dff);letter-spacing:.04em;text-transform:uppercase}
#p1pWin .cmbIn .p1pRg{grid-template-columns:minmax(0,1fr) 34px}#p1pWin .cmbIn button[disabled]{opacity:.35}
body.fxmin #p1pWin .p1pPads>i[data-cn]::after{font-weight:500}
#p1pWin .p1pPads>i[data-fx]{position:relative}#p1pWin .p1pPads>i[data-fx]::before{position:absolute;right:3px;top:2px;font:600 9px/1 var(--ffu);color:rgba(0,0,0,.7);pointer-events:none}
#p1pWin .p1pPads>i[data-fx^=br]::before{content:'≈'}#p1pWin .p1pPads>i[data-fx^=fl]::before{content:'✦'}
#p1pWin .p1pPads>i[data-fx$="1"]::before{opacity:.55}#p1pWin .p1pPads>i[data-fx$="3"]::before{font-size:11px}`;
function cmbCss(){if(document.getElementById('cmbCss'))return;const st=document.createElement('style');st.id='cmbCss';st.textContent=CMB_CSS;document.head.appendChild(st)}
function cmbTrOpts(sel,lab){return'<option value="">'+(lab||'Selected track')+'</option>'+S.tracks.filter(t=>t.kind==='inst').map(t=>'<option value="'+esc(t.id)+'"'+(t.id===sel?' selected':'')+'>'+esc(t.name)+'</option>').join('')}
/* the palette command and the big window: with a Push the panel's Chords tab opens instead (the builder moved there, task CPM) */
function cmbOpen(big){if(!big)try{const d=p1pDev();if(d){p1pOpen();p1pSet(d,'tab','cm');p1pSoon();return document.getElementById('p1pWin')}}catch(e){}
  cmbCss();const vw=innerWidth/ZOOM,vh=innerHeight/ZOOM,w=fwin('cmbWin','Chord memory',{x:Math.round(Math.max(20,vw/2-440)),y:Math.round(Math.max(60,vh*.12)),w:908,h:506},()=>{cmbStopMouse()});
  if(CMB.w!==w){CMB.w=w;const B=w.querySelector('.fwb');B.innerHTML='<div class="cmbx"><div class="cmbW"></div></div>';const X=B.firstChild.firstChild;cmbWire(X);cmbWinWire(X)}
  if(!CMB.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){CMB.lsp=true;try{LSP_HOOKS.material('#cmbWin .cmbCard','matte');LSP_HOOKS.relief('#cmbWin .cmbPads',-2);LSP_HOOKS.relief('#cmbWin .cmbKeys>button,#cmbWin .cmbDv',0);LSP_HOOKS.room({sel:'#cmbWin .cmbx',lit:'#cmbWin button.on,#cmbWin .cmbPow[aria-checked="true"]'})}catch(e){}}
  if(w.offsetWidth<908)w.style.width='908px';if(w.offsetHeight<506)w.style.height='506px';/* a size saved by the old, smaller window */
  w.hidden=false;CMB.wsig='';cmbWinPaint();return w}
/* ---- the big window (task CMW, Ilja 14 Dec 05:51: "way more like the pads themselves, like the real Push ... easy for someone who
   doesn't know chords ... remove all the text on the bottom ... non-transparent"): the 8 x 8 pads as on the Push (chord rows on top, note
   rows below, drag the grip between them to move the split), and beside them the picked pad in plain words (a note, a mood) with the
   musical settings folded under "More settings". Event driven only: it repaints when its signature changes, nothing runs while closed. ---- */
const CMB_MOOD=[['maj','Happy'],['min','Sad'],['maj7','Dreamy'],['m7','Mellow'],['7','Bluesy'],['sus4','Floating'],['dim','Tense'],['5','Strong']];
function cmbSetRows(v){v=Math.max(1,Math.min(4,v|0));if(cmbSt().rows===v)return;cmbOwn().cfg.rows=v;CMB.cur=-1;if(CMB.sel>=v*8)CMB.sel=0;for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}cmbSave();cmbRefresh()}
/* a hidden button with the action, clicked: one path (cmbWire) for the menu's items too */
function cmbDo(a){const X=CMB.w&&CMB.w.querySelector('.cmbW');if(!X)return;const b=document.createElement('button');b.hidden=true;b.dataset.a=a;X.appendChild(b);b.click();b.remove()}
function cmbWinWire(X){
  X.addEventListener('pointerdown',e=>{if(e.button)return;
    const dv=e.target.closest('.cmbDv');
    if(dv){e.preventDefault();const y0=e.clientY,r0=cmbRows(),z=ZOOM||1,mv=ev=>cmbSetRows(r0+Math.round((ev.clientY-y0)/(44*z))),
        up=()=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true)};
      addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true);return}
    const kb=e.target.closest('[data-w=root],[data-w=q]');
    if(kb&&X.contains(kb)){/* a note or a mood: set it and hear it while the mouse is down */const st=cmbOwn(),i=CMB.sel,v=kb.dataset.v;let ch=st.ch[i];if(!ch)ch=st.ch[i]=cmbMk(st.cfg.ks?st.cfg.kr|0:PR.root|0,'maj');
      if(kb.dataset.w==='root')ch.r=+v;else{ch.q=v;if(ch.inv!=='a')ch.inv=Math.min(ch.inv|0,cmbQ(ch.q)[3].length-1)}CMB.cur=i;CMB.lastV=null;cmbSave();cmbPlay(i,.8);CMB.mouse=i;cmbRefresh();return}
    const s=e.target.closest('.cmbPads>i');if(!s)return;e.preventDefault();
    if(s.classList.contains('cmbS')){const i=+s.dataset.i;CMB.sel=i;if(cmbStrip().ch[i]){CMB.cur=i;cmbPlay(i,.8);CMB.mouse=i}cmbRefresh();return}
    const n=+s.dataset.n,p=cmbMel((n-36)%8,(n-36)>>3);if(!p)return;cmbStopMouse();const ts=cmbTr('m'),tok={dead:false};let ks;
    if(p.ns){ks=p.ns.map((m,j)=>'cmb:w:'+n+'#'+j);cmbSpread(ks,p.ns,.8,ts,Math.max(5,Math.min(250,+cmbSt().ms||40)),tok)}else{ks=['cmb:w:'+n];cmbVoice(ks[0],p.m,.8,ts)}
    CMB.wm={n,m:p.m,ks,tok};cmbWinPaint()});
  if(!CMB.upW){CMB.upW=1;const up=()=>{if(CMB.mouse!=null||CMB.wm)cmbStopMouse()};addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true)}
  X.addEventListener('click',e=>{const b=e.target.closest('[data-w]');if(!b||!X.contains(b))return;e.stopPropagation();const w=b.dataset.w;
    if(w==='menu'){const z=ZOOM||1,c=cmbCfg();openMenu(e.clientX/z,e.clientY/z+8,[{label:'New chord set',act:()=>cmbDo('new')},{label:'Copy this set',act:()=>cmbDo('dup')},{label:'Delete this set',dis:c.ps.length<2||!!cmbStrip().bi,act:()=>cmbDo('del')},'-',
        {label:'Fill with the chords of the song key',act:()=>cmbDo('fill')}]);return}});
  X.addEventListener('toggle',e=>{if(e.target.tagName==='DETAILS')CMB.adv=e.target.open},true)}
/* one set of handlers for both places: data-a = action, data-o = set-wide value, data-k = selected chord's value, data-cg / data-cr = the set's settings */
function cmbWire(X){
  X.addEventListener('click',e=>{const b=e.target.closest('[data-a],[data-cg]>button');if(!b||!X.contains(b))return;e.stopPropagation();const c=cmbCfg(),i=CMB.sel;let s=cmbStrip();const own=()=>s=cmbOwn();
    const g=b.parentNode.dataset&&b.parentNode.dataset.cg;
    if(g){const v=b.dataset.v;if(g==='inv'){if(!s.ch[i])return;const ch=own().ch[i];ch.inv=v==='a'?'a':+v;CMB.lastV=null}else if(g==='oc'){if(!s.ch[i])return;const ch=own().ch[i];ch.o=Math.max(0,Math.min(8,(ch.o|0)+(+v)))}
      else{own().cfg[g]=g==='rows'||g==='mo'?+v:v;if(g==='rows'){CMB.cur=-1;for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}}}cmbSave();cmbRefresh();return}
    const a=b.dataset.a;
    if(a==='pow')cmbOnOff();else if(a==='new'){c.ps.push({name:'Chord set '+(c.ps.length+1),pin:false,ch:Array(CMB_N).fill(null),cfg:Object.assign({},s.cfg)});c.p=c.ps.length-1;CMB.cur=-1;CMB.sel=0}
    else if(a==='dup'){c.ps.push({name:(s.name+' copy').slice(0,24),pin:false,ch:s.ch.map(x=>x&&Object.assign({},x)),cfg:Object.assign({},s.cfg),pc:JSON.parse(JSON.stringify(s.pc||{}))});c.p=c.ps.length-1}
    else if(a==='trD'||a==='trU'){cmbTrans(a==='trU'?1:-1);cmbRefresh();return}
    else if(a==='del'){if(s.bi){toast('Built-in sets stay. Unpin it, or copy it and change the copy.');return}if(c.ps.length<2){toast('This is the only chord set. Clear its chords instead.');return}if(!confirm('Delete the chord set “'+s.name+'”?'))return;c.ps.splice(c.p,1);c.p=Math.max(0,c.p-1);CMB.cur=-1}
    else if(a==='pin')s.pin=!s.pin;else if(a==='big'){cmbOpen(true);return}else if(a==='sets'){cmbBrToggle();return}
    else if(a==='cap'){cmbStore(i);CMB.cur=i}else if(a==='clr'){own().ch[i]=null;if(CMB.cur===i)CMB.cur=-1}
    else if(a==='add'){own().ch[i]=cmbMk(s.cfg.ks?s.cfg.kr|0:PR.root|0,'maj');CMB.cur=i}
    else if(a==='mvL'||a==='mvR'){const j=i+(a==='mvL'?-1:1);if(j<0||j>=CMB_N)return;own();[s.ch[i],s.ch[j]]=[s.ch[j],s.ch[i]];CMB.sel=j;if(CMB.cur===i)CMB.cur=j;else if(CMB.cur===j)CMB.cur=i}
    else if(a==='fill')cmbFill();else return;cmbSave();cmbRefresh()});
  X.addEventListener('change',e=>{const x=e.target,c=cmbCfg();let s=cmbStrip();e.stopPropagation();if(x.dataset.k&&!s.ch[CMB.sel])return;if(x.dataset.k||x.dataset.cr||x.dataset.cg)s=cmbOwn();
    if(x.dataset.o==='p'){c.p=+x.value;CMB.cur=-1;CMB.sel=0;CMB.lastV=null;for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}}else if(x.dataset.o){c[x.dataset.o]=x.value}
    else if(x.dataset.k){const ch=s.ch[CMB.sel];if(!ch)return;const k=x.dataset.k;ch[k]=k==='q'?x.value:k==='inv'&&x.value==='a'?'a':+x.value;if(ch.inv!=='a')ch.inv=Math.min(ch.inv|0,cmbQ(ch.q)[3].length-1);CMB.lastV=null}
    else if(x.dataset.cr){s.cfg[x.dataset.cr]=+x.value}else if(x.dataset.cg){s.cfg[x.dataset.cg]=x.dataset.cg==='rows'||x.dataset.cg==='mo'||x.dataset.cg==='kr'?+x.value:x.value;if(x.dataset.cg==='kr'||x.dataset.cg==='ks')for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}}else return;cmbSave();cmbRefresh()});
  X.addEventListener('input',e=>{e.stopPropagation();const t=e.target;if(t.dataset.cr){cmbOwn().cfg[t.dataset.cr]=+t.value;const o=t.parentNode.querySelector('output');if(o)o.textContent=cmbMsTxt(+t.value);cmbSave();return}
    if(t.classList.contains('cmbNm')){const was=cmbStrip().bi;cmbOwn().name=t.value.slice(0,24)||'Chord set';cmbSave();try{p1All()}catch(x){}if(!was)for(const o of document.querySelectorAll('select[data-o=p] option:checked'))o.textContent=(cmbStrip().pin?'★ ':'')+cmbStrip().name}});
  X.addEventListener('keydown',e=>e.stopPropagation())}
const cmbMsTxt=v=>v>0?v+' ms':'Off';
function cmbStopMouse(){const m=CMB.wm;if(m){CMB.wm=null;m.tok.dead=true;for(const k of m.ks)noteOff(k)}if(CMB.mouse!=null){CMB.mouse=null;cmbStop();cmbRefresh()}else if(m)cmbWinPaint()}
/* the chords of the project key: row 1 = I to vii and V7, row 2 = the key's seventh chords and V sus4 */
function cmbFill(){const sc=SCALES[PR.scale],r0=PR.root|0;if(!sc||sc.length!==7){toast('Fill from key needs a 7-note key (major, minor, dorian ...). Pick one in the piano roll or Scales.');return}
  const s=cmbOwn(),st=(k,n)=>{const a=[0,2,4,6].slice(0,n).map(j=>sc[(k+j)%7]+(k+j>=7?12:0)-sc[k]).join();return a};
  const T={'0,4,7':'maj','0,3,7':'min','0,3,6':'dim','0,4,8':'aug'},F={'0,4,7,11':'maj7','0,3,7,10':'m7','0,4,7,10':'7','0,3,6,10':'m7b5','0,3,6,9':'dim7','0,3,7,11':'m7','0,4,8,11':'maj7'};
  for(let k=0;k<7;k++){s.ch[k]=cmbMk(r0+sc[k],T[st(k,3)]||'maj');s.ch[8+k]=cmbMk(r0+sc[k],F[st(k,4)]||'maj7')}const v=(r0+sc[4])%12;s.ch[7]=cmbMk(v,'7');s.ch[15]=cmbMk(v,'7sus4');CMB.cur=-1;
  toast('Filled with the chords of '+CMB_NN[r0]+' '+PR.scale)}
/* the set picker: pinned sets first, marked with a star */
function cmbSetOpts(){const c=cmbCfg(),n=c.ps.length,N=cmbCount(),o=k=>{const M=cmbMeta(k);return'<option value="'+k+'"'+(k===c.p?' selected':'')+'>'+(M.pin?'★ ':'')+esc(M.name)+'</option>'},mine=[],pins=[];
  for(let k=0;k<N;k++){const M=cmbMeta(k);if(k<n)(M.pin?pins:mine).push(k);else if(M.pin)pins.push(k)}
  let h=pins.concat(mine).map(o).join('');/* pinned and own sets first, then the built-in ones by family (task CPS) */
  for(let g=0;n+g*8<N;g++){h+='<optgroup label="'+esc(CMB_LIBG[g][0])+'">';for(let k=n+g*8;k<Math.min(N,n+g*8+8);k++)if(!cmbMeta(k).pin)h+=o(k);h+='</optgroup>'}return h}
function cmbWinPaint(){cmbTabPaint();const w=CMB.w;if(!w||w.hidden||!w.isConnected)return;const X=w.querySelector('.cmbW');if(!X)return;const c=cmbCfg(),s=cmbStrip(),cf=s.cfg,R=cmbRows();if(CMB.sel>=R*8)CMB.sel=0;
  const i=CMB.sel,ch=s.ch[i],held=CMB.snd?CMB.snd.i:-1,wm=CMB.wm?CMB.wm.m:-1,tk=k=>{const q=String((cmbTr(k)[0]||{}).color||'').trim();return/^#?[0-9a-f]{6}$/i.test(q)?q.replace(/^#?/,'#'):'#4c8dff'};
  const sig=JSON.stringify([c,i,CMB.cur,held,wm,!!CMB.adv,PR.root,PR.scale,S.tracks.map(t=>t.kind==='inst'?t.id+t.name+t.color:'').join(),p1Track().map(t=>t.id).join()]);if(sig===CMB.wsig)return;CMB.wsig=sig;
  const ae=document.activeElement,keepNm=ae&&ae.classList&&ae.classList.contains('cmbNm')&&X.contains(ae);
  const NN=cmbNNs(cf),dark=h=>{const m=/^#([0-9a-f]{6})$/i.exec(h);if(!m)return false;const n=parseInt(m[1],16);return(n>>16)*.3+((n>>8)&255)*.59+(n&255)*.11<90},D={};
  let pads='';for(let y=7;y>=0;y--)for(let x=0;x<8;x++){const n=36+y*8+x,ps=cmbPS(n),fx=ps&&ps.fx&&ps.fx!=='none'&&ps.fx!=='rainbow'?' data-fx="'+ps.fx+'"':'';let col=cmbPC(D,x,y);
    if(y>=8-R){const j=(7-y)*8+x,q=s.ch[j],on=held===j;if(on)col='#5cff8a';
      pads+='<i class="cmbS'+(q?'':' e')+(j===i?' sel':'')+(j===CMB.cur?' cur':'')+(on?' on':'')+(dark(col)?' dk':'')+'" role="button" data-i="'+j+'" style="background:'+col+'"'+fx+' title="'+(q?esc(cmbName(q))+': hold to hear it':'Empty pad')+'"><b>'+(q?esc(cmbName(q)):'+')+'</b></i>'}
    else{const p=cmbMel(x,y),on=!!p&&p.m===wm;if(on)col='#5cff8a';
      pads+='<i class="cmbN'+(on?' on':'')+(dark(col)?' dk':'')+'" role="button" data-n="'+n+'" style="background:'+col+'"'+fx+'><b>'+(p?NN[p.m%12]:'')+'</b></i>'}}
  const opt=(L,v)=>L.map(([a,b])=>'<option value="'+a+'"'+(String(a)===String(v)?' selected':'')+'>'+esc(b)+'</option>').join('');
  const seg=(g,L,v,dis)=>'<div class="seg" data-cg="'+g+'" role="group">'+L.map(([a,b])=>'<button type="button" data-v="'+a+'"'+(String(a)===String(v)?' class="on"':'')+(dis?' disabled':'')+'>'+esc(b)+'</button>').join('')+'</div>';
  const mood=ch&&CMB_MOOD.find(m=>m[0]===ch.q),inMood=q=>CMB_MOOD.some(m=>m[0]===q);
  const pic={chord:[0,2,4,7,9,11],scale:[0,1,2,3,4,5,6,7,8,9,10,11],strum:[0,2,4]},fitPic=k=>'<svg viewBox="0 0 40 20" aria-hidden="true">'+Array.from({length:12},(_,j)=>{const x=1+(j%6)*6.5,y=j<6?11:2;
      return k==='strum'?(j<6?'<rect class="'+(j<3?'h':'')+'" x="'+(4+j*6)+'" y="'+(13-j*2)+'" width="4" height="'+(5+j*2)+'" rx="1"/>':''):'<rect class="'+(k==='chord'?'h':[0,2,4,7,9,11].includes(j)?'h':k==='safe'?'':'w')+'" x="'+x+'" y="'+y+'" width="5" height="7" rx="1"/>'}).join('')+'</svg>';
  const card1='<section class="cmbCard"><h4>Pad '+(i+1)+(ch?'<b>'+esc(cmbName(ch))+'</b><em>'+esc((mood?mood[1]+' · ':'')+cmbQ(ch.q)[2])+'</em>':'<em>Empty: pick a note to add a chord</em>')+'</h4>'+
    '<div class="cmbKeys" role="group" aria-label="Note">'+NN.map((nm,k)=>'<button type="button" data-w="root" data-v="'+k+'" class="'+(nm.length>1?'bk':'')+(ch&&ch.r===k?' on':'')+'">'+nm+'</button>').join('')+'</div>'+
    '<div class="cmbMood" role="group" aria-label="Mood">'+CMB_MOOD.map(([q,l])=>'<button type="button" data-w="q" data-v="'+q+'"'+(ch&&ch.q===q?' class="on"':'')+'><b>'+l+'</b><small>'+esc(cmbQ(q)[2])+'</small></button>').join('')+'</div>'+
    '<div class="cmbBt"><button type="button" data-a="cap" title="Play a chord on any keyboard or the Push, then press this">Use what I just played</button><button type="button" data-a="clr"'+(ch?'':' disabled')+'>Clear</button></div></section>';
  const card2='<section class="cmbCard"><h4>Bottom pads play</h4><div class="cmbFit" data-cg="fit" role="group">'+[['chord','Chord notes','Never wrong'],['scale','Whole key','All notes'],['safe','Safe key','Clashes fixed'],['strum','Strum','Whole chord']].map(([a,b,t])=>
      '<button type="button" data-v="'+a+'"'+(cf.fit===a?' class="on"':'')+'>'+fitPic(a)+'<b>'+b+'</b><small>'+t+'</small></button>').join('')+'</div></section>';
  const adv='<details'+(CMB.adv?' open':'')+'><summary>More settings</summary><div class="cmbAdv">'+
    '<i>This chord pad</i>'+
    '<span>Chord type</span><select data-k="q" aria-label="Chord type"'+(ch?'':' disabled')+'>'+opt(CMB_Q.map(q=>[q[0],q[2]]),ch?ch.q:'')+'</select>'+
    '<span>Lowest note</span>'+seg('inv',[['a','Auto'],...cmbQ((ch||{}).q)[3].map((x,k)=>[k,['Root','1st','2nd','3rd','4th'][k]])],ch?ch.inv:'',!ch)+
    '<span>Higher / lower</span><div class="seg" data-cg="oc"><button type="button" data-v="-1"'+(ch?'':' disabled')+'>Lower</button><b>'+(ch?ch.o:'')+'</b><button type="button" data-v="1"'+(ch?'':' disabled')+'>Higher</button></div>'+
    '<span>Move pad</span><div class="seg"><button type="button" data-a="mvL">←</button><button type="button" data-a="mvR">→</button></div>'+
    '<i>All chord pads</i>'+
    '<span>Spread</span>'+seg('vo',CMB_VO,cf.vo)+
    '<span>Strum</span><div class="cmbRg"><input type="range" min="0" max="250" step="5" data-cr="cs" value="'+(cf.cs|0)+'" aria-label="Chord strum"><output>'+cmbMsTxt(cf.cs|0)+'</output></div>'+
    '<span>Plays on</span><select data-o="ct" aria-label="Chords track">'+cmbTrOpts(c.ct)+'</select>'+
    '<i>Bottom pads</i>'+
    '<span>Higher / lower</span>'+seg('mo',[-2,-1,0,1,2].map(v=>[v,(v>0?'+':'')+v]),cf.mo|0)+
    (cf.fit==='strum'?'<span>Strum speed</span><div class="cmbRg"><input type="range" min="5" max="250" step="5" data-cr="ms" value="'+(cf.ms|0)+'" aria-label="Note pad strum speed"><output>'+(cf.ms|0)+' ms</output></div><span>Strum</span>'+seg('sd',[['up','Up'],['down','Down']],cf.sd):'')+
    '<span>Key</span><div class="seg"><select data-cg="ks" aria-label="Key of the note pads" style="flex:1.6 1 0;width:auto">'+opt([['','Same as the Push'],...Object.keys(CMB_SC).map(k=>[k,k[0].toUpperCase()+k.slice(1)])],cf.ks||'')+'</select>'+(cf.ks?'<select data-cg="kr" aria-label="Key note" style="flex:1 1 0;width:auto">'+opt(NN.map((n,k)=>[k,n]),cf.kr|0)+'</select>':'')+'</div>'+
    '<span>Plays on</span><select data-o="mt" aria-label="Notes track">'+cmbTrOpts(c.mt)+'</select>'+
    '<i>Whole set</i>'+
    '<span>Move all</span><div class="seg"><button type="button" data-a="trD" title="Every chord and the key one step down">Lower</button><button type="button" data-a="trU" title="Every chord and the key one step up">Higher</button></div></div></details>';
  const sc=X.querySelector('.cmbR'),scT=sc?sc.scrollTop:0;
  X.innerHTML='<div class="cmbTop"><button type="button" class="cmbPow" data-a="pow" role="switch" aria-checked="'+!!c.on+'" title="Chords on the Push’s pads (also Shift + Note on the Push)"><i></i>On the Push</button>'+
    '<select data-o="p" aria-label="Chord set">'+cmbSetOpts()+'</select><input class="cmbNm" type="text" maxlength="24" aria-label="Chord set name" value="'+esc(s.name)+'">'+
    '<button type="button" class="cmbPin cmbIc" data-a="pin" role="switch" aria-checked="'+!!s.pin+'" title="Pin: pinned sets come first on the Push (hold Note)">★</button><button type="button" class="cmbIc" data-w="menu" title="New, copy, delete, fill" aria-label="More">⋯</button></div>'+
    '<div class="cmbL"><div class="cmbPw"><div class="cmbRail"><span style="--c:'+tk('c')+';height:'+(R*44-6)+'px">Chords</span><div class="cmbDv" title="Drag: how many rows are chords"></div><span style="--c:'+tk('m')+';flex:1">Notes<small>fit the chord</small></span></div>'+
    '<div class="cmbPads">'+pads+'<u style="top:'+(6+R*44-4)+'px"></u></div></div></div>'+
    '<div class="cmbR">'+card1+card2+adv+'</div>';
  if(scT)X.querySelector('.cmbR').scrollTop=scT;
  if(keepNm){const n=X.querySelector('.cmbNm');n.focus();n.setSelectionRange(n.value.length,n.value.length)}
  try{if(CMB.lsp)LSP_HOOKS.touch()}catch(e){}}
/* the Push panel's Chords tab: compact, the panel's own pads are the chord slots (tap one to pick it) */
function cmbTabPaint(){const X=document.querySelector('#p1pWin .p1pT[data-t="cm"] .cmbIn');if(!X||X.closest('.p1pT').hidden)return;if(!X.dataset.w){X.dataset.w=1;cmbCss();cmbWire(X)}
  const c=cmbCfg(),s=cmbStrip(),cf=s.cfg,i=CMB.sel,ch=s.ch[i],R=cmbRows(),hex=t=>{const q=String((t||{}).color||'').trim();return/^#?[0-9a-f]{6}$/i.test(q)?q.replace(/^#?/,'#'):'#4c8dff'};
  const sig=JSON.stringify([c,i,S.tracks.map(t=>t.kind==='inst'?t.id+t.name+t.color:'').join(),p1Track().map(t=>t.id).join(),cmbBrOn(p1pDev())]);if(sig===X.dataset.sig)return;X.dataset.sig=sig;
  if(X.contains(document.activeElement)&&document.activeElement.matches('input[type=text],select'))return;/* never pull a select or the name field from under the mouse */
  const seg=(g,L,v,dis)=>'<div class="seg" data-cg="'+g+'" role="group">'+L.map(([a,b,t])=>'<button type="button" data-v="'+a+'"'+(String(a)===String(v)?' class="on"':'')+(t?' title="'+esc(t)+'"':'')+(dis?' disabled':'')+' data-lsp-pow=".7">'+esc(b)+'</button>').join('')+'</div>';/* task CPS: a lit choice here is a softer lamp (Ilja, 14 Dec: a little dimmer under Arpeggiator, Scales and Chords) */
  const opt=(L,v)=>L.map(([a,b])=>'<option value="'+a+'"'+(String(a)===String(v)?' selected':'')+'>'+esc(b)+'</option>').join('');
  const row=(l,h,t)=>'<div class="p1pR"'+(t?' title="'+esc(t)+'"':'')+'><span>'+l+'</span>'+h+'</div>';
  const chordRow=ch?'<div class="cmbRw"><select data-k="r" aria-label="Root">'+opt(cmbNNs(cf).map((n,k)=>[k,n]),ch.r)+'</select><select data-k="q" aria-label="Type">'+opt(CMB_Q.map(q=>[q[0],q[2]]),ch.q)+'</select>'+
      '<span class="seg" data-cg="oc"><button type="button" data-v="-1" title="Octave down">−</button></span><b title="Octave">'+ch.o+'</b><span class="seg" data-cg="oc"><button type="button" data-v="1" title="Octave up">+</button></span><button type="button" data-a="clr" title="Clear this chord">✕</button></div>'
    :'<div class="cmbRw"><button type="button" data-a="add" style="flex:1">Add chord</button><button type="button" data-a="cap" style="flex:1" title="The chord you played last (2 notes or more)">Use last played</button></div>';
  X.innerHTML=
    row('Set','<div class="cmbRw"><select data-o="p" aria-label="Chord set" style="flex:1.3 1 0">'+cmbSetOpts()+'</select><input type="text" class="cmbNm" maxlength="24" aria-label="Chord set name" value="'+esc(s.name)+'" style="flex:1 1 0">'+
      '<button type="button" data-a="sets" class="'+(cmbBrOn(p1pDev())?'on':'')+'" title="Chord sets page on the pads (the same as holding Note on the Push): click a set to load it, drag it to move it, Shift + click pins it">Sets</button><button type="button" data-a="pin" class="'+(s.pin?'on':'')+'" title="Pin: pinned sets come first when you hold Note on the Push">★</button><button type="button" data-a="new" title="New chord set">＋</button><button type="button" data-a="dup" title="Copy this set">⧉</button><button type="button" data-a="del" title="Delete this set">🗑</button><button type="button" data-a="big" title="Big window">⤢</button></div>')+
    row('Split',seg('rows',[1,2,3,4].map(k=>[k,k+' + '+(8-k),k+' chord row'+(k>1?'s':'')+' on top, '+(8-k)+' note rows below']),R),'Pad rows: chords on top + notes below')+
    '<div class="cmbG" style="--cmbc:'+hex(cmbTr('c')[0])+'"><i>Top: chords</i>'+
      row('Chord '+(i+1),chordRow,'Tap a chord pad to pick it')+
      row('Invert',seg('inv',[['a','Auto','Voice leading: the inversion closest to the chord before'],...cmbQ((ch||{}).q)[3].map((x,k)=>[k,['Root','1st','2nd','3rd','4th'][k]])],ch?ch.inv:'',!ch))+
      row('Voicing',seg('vo',CMB_VO,cf.vo))+
      row('Strum','<div class="p1pRg"><input type="range" min="0" max="250" step="5" data-cr="cs" value="'+(cf.cs|0)+'" aria-label="Chord strum"><output>'+cmbMsTxt(cf.cs|0)+'</output></div>','Chord pads: notes spread in time, lowest first (Off = together)')+'</div>'+
    '<div class="cmbG" style="--cmbc:'+hex(cmbTr('m')[0])+'"><i>Bottom: notes</i>'+
      row('Play',seg('fit',CMB_FIT.map(([a,b])=>[a,{chord:'Chord',scale:'Scale',safe:'Safe',strum:'Strum'}[a],{chord:'Only the held chord’s notes',scale:'The whole scale, the chord’s notes lit',safe:'Safe scale: the scale, but a note that clashes with the held chord plays the chord note next to it',strum:'Each pad strums the held chord from its note'}[a]]),cf.fit))+
      row('Key','<div class="cmbRw"><select data-cg="ks" aria-label="Scale of the note pads" style="flex:1.6 1 0">'+opt([['','Push scale'],...Object.keys(CMB_SC).map(k=>[k,k[0].toUpperCase()+k.slice(1)])],cf.ks||'')+'</select>'+(cf.ks?'<select data-cg="kr" aria-label="Key">'+opt(cmbNNs(cf).map((n,k)=>[k,n]),cf.kr|0)+'</select>':'')+
        '<button type="button" data-a="trD" title="Transpose: every chord and the key a semitone down">−</button><button type="button" data-a="trU" title="Transpose: every chord and the key a semitone up">+</button></div>','The note pads’ scale (Scale and Safe); − and + move the whole set to another key')+
      row('Octave',seg('mo',[-2,-1,0,1,2].map(v=>[v,(v>0?'+':'')+v]),cf.mo|0))+
      (cf.fit==='strum'?row('Strum','<div class="cmbRw"><div class="p1pRg" style="flex:1"><input type="range" min="5" max="250" step="5" data-cr="ms" value="'+(cf.ms|0)+'" aria-label="Note pad strum speed"><output>'+(cf.ms|0)+' ms</output></div>'+seg('sd',[['up','↑','Up'],['down','↓','Down']],cf.sd)+'</div>','Each note pad strums the held chord from its note: speed and direction'):'')+'</div>'+
    row('Tracks','<div class="cmbRw"><select data-o="ct" aria-label="Chords track">'+cmbTrOpts(c.ct,'Chords: selected')+'</select><select data-o="mt" aria-label="Notes track">'+cmbTrOpts(c.mt,'Notes: selected')+'</select><button type="button" data-a="fill" title="Put the chords of the project key on the first two rows">Fill</button></div>')}
try{XT_CMD_DYN.set('view.chordMemory',{id:'view.chordMemory',g:'view',l:'Chord memory (chords on the Push pads)',run:()=>{cmbOpen();return true}});XT_CMD.map=null;XT_CMD.n=-1}catch(e){}
/* ---- task CPM 3 (Ilja, 14 Dec 05:49): the chord sets page also opens from the Push window (the Sets button in its Chords tab, it stays
   until pressed again), and there a set can be grabbed with the mouse and dropped on another pad: it moves there; dropped among the pinned
   sets it becomes pinned, dropped after them it is unpinned. A click without moving loads the set, Shift + click pins it. ---- */
function cmbBrToggle(){const d=p1pDev();if(!d)return;const b=CMB.br.get(d);if(b&&b.open){CMB.br.delete(d);cmbBrOpen(d,false);CMB.br.delete(d);try{d.p1.led.clear();p1Paint(d)}catch(e){}}
  else{const n={open:false,t:0,panel:true};CMB.br.set(d,n);cmbBrOpen(d,true)}cmbRefresh();try{p1pSoon()}catch(e){}}
function cmbReorder(j,j2){const c=cmbCfg(),n=c.ps.length,A=cmbOrder(),i=A[j];/* task CPS: only your own sets move; the page also holds padding and the built-in sets (index >= ps.length) */if(i==null||i>=n||j===j2||A[j2]!=null&&A[j2]>=n)return false;const O=A.filter(k=>k!=null&&k<n);j=O.indexOf(i);j2=A[j2]==null?O.length:O.indexOf(A[j2]);const was=!!c.ps[i].pin,bi=c.p>=n,cur=c.ps[c.p];O.splice(j,1);const P=O.filter(k=>c.ps[k].pin).length;
  j2=Math.max(0,Math.min(O.length,j2));c.ps[i].pin=j2<P?true:j2===P?was:false;O.splice(j2,0,i);c.ps=O.map(k=>c.ps[k]);if(!bi)c.p=Math.max(0,c.ps.indexOf(cur));cmbSave();cmbRefresh();return true}
document.addEventListener('pointerdown',e=>{const el=e.target.closest&&e.target.closest('#p1pWin .p1pPads>i');if(!el||e.button)return;const d=p1pDev();if(!d||!cmbBrOn(d))return;
  if(cmbBrG()){e.preventDefault();e.stopPropagation();const j=[...el.parentNode.children].indexOf(el);cmbBrTap(d,j,true,e.shiftKey,100);/* task CPB: no dragging on the groups page */
    const up=()=>{removeEventListener('pointerup',up,true);cmbBrTap(d,j,false)};addEventListener('pointerup',up,true);return}
  e.preventDefault();e.stopPropagation();const P=el.parentNode,idx=x=>[...P.children].indexOf(x),j=idx(el),sh=e.shiftKey;let over=el;el.classList.add('cmbDrag');
  const mv=ev=>{const t=document.elementFromPoint(ev.clientX,ev.clientY),q=t&&t.closest&&t.closest('#p1pWin .p1pPads>i');if(q!==over){if(over&&over!==el)over.classList.remove('cmbDrop');over=q;if(q&&q!==el)q.classList.add('cmbDrop')}};
  const up=ev=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);el.classList.remove('cmbDrag');if(over)over.classList.remove('cmbDrop');
    const O=cmbOrder();if(over&&over!==el)cmbReorder(j,Math.min(idx(over),O.length-1));else if(over===el&&O[j]!=null){if(sh)cmbPin(O[j]);else cmbLoad(O[j],d)}};
  addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true)},true);
/* ---- task CPM 2 (Ilja, 14 Dec 05:47, "you can do both"): chord sets in two more places.
   1. Settings > Record and MIDI > Chord sets: every set in a list (pinned first): pin, rename, move up/down, load, copy, delete, new.
   2. The browser drawer's fourth mode, Chords (Instruments | Effects | Samples | Chords): sets on the left, the chosen set's chord
      grid on the right (hold a chord to hear it, no Push needed), Load, Edit, Pin, Copy, Delete. Its own element #cmbd in the drawer's
      clip box (placed like task SBD's #sbd), because the instrument browser's handlers key on #ib.
   Both are plain DOM painted on open and after a change only: no loop, no timer, no canvas. ---- */
function cmbMove(i,dir){const c=cmbCfg(),j=i+dir;if(j<0||j>=c.ps.length)return;const bi=c.p>=c.ps.length,cur=c.ps[c.p];[c.ps[i],c.ps[j]]=[c.ps[j],c.ps[i]];if(!bi)c.p=c.ps.indexOf(cur);/* task CPS: a built-in set in use keeps its index */cmbSave();cmbRefresh()}
function cmbNew(from){const c=cmbCfg(),s=from?{name:from.name+' copy',pin:false,ch:from.ch.map(x=>x&&Object.assign({},x)),cfg:Object.assign({},from.cfg),pc:JSON.parse(JSON.stringify(from.pc||{}))}:{name:'Chord set '+(c.ps.length+1),pin:false,ch:Array(CMB_N).fill(null),cfg:Object.assign({},CMB_D)};if(c.p>=c.ps.length)c.p++;c.ps.push(s);cmbSave();return c.ps.length-1}
function cmbDel(i){const c=cmbCfg();if(c.ps.length<2){toast('This is the only chord set. Clear its chords instead.');return false}if(!confirm('Delete the chord set “'+c.ps[i].name+'”?'))return false;const bi=c.p>=c.ps.length,cur=c.ps[c.p];c.ps.splice(i,1);if(bi)c.p--;else{c.p=Math.max(0,c.ps.indexOf(cur));if(c.ps.indexOf(cur)<0)CMB.cur=-1}cmbSave();cmbRefresh();return true}
const cmbInfo=s=>{const R=Math.max(1,Math.min(4,s.cfg.rows|0)),n=s.ch.slice(0,R*8).filter(Boolean).length;return R+' + '+(8-R)+' · '+n+' chord'+(n===1?'':'s')+' · '+({chord:'chord notes',scale:'scale',strum:'strum'}[s.cfg.fit]||'')};
/* 1. the Settings card */
function cmbSetsCard(){let box=document.getElementById('cmbSets');if(!box){box=document.createElement('div');box.id='cmbSets';box.className='sbox';
    box.addEventListener('click',e=>{const b=e.target.closest('[data-cs]');if(!b)return;const i=+b.closest('[data-i]')?.dataset.i,a=b.dataset.cs,c=cmbCfg();
      if(a==='new'){const k=cmbNew();CMB.ssel=k}else if(a==='pin'){c.ps[i].pin=!c.ps[i].pin;cmbSave();cmbRefresh()}else if(a==='up'||a==='dn')cmbMove(i,a==='up'?-1:1);
      else if(a==='load')cmbLoad(i);else if(a==='dup')cmbNew(c.ps[i]);else if(a==='del')cmbDel(i);else if(a==='edit'){try{closeSet()}catch(x){}cmbLoad(i);cmbOpen()}cmbSetsPaint()});
    box.addEventListener('input',e=>{const t=e.target;if(!t.dataset.cn)return;const i=+t.closest('[data-i]').dataset.i;cmbCfg().ps[i].name=t.value.slice(0,24)||'Chord set';cmbSave();try{p1All()}catch(x){}});
    box.addEventListener('change',e=>{if(e.target.dataset.cbl!=null){UI.cmbBrL=e.target.value==='grid'?'grid':'';saveUIq();for(const d of CTL.devs.values())if(d.p1)d.p1.led.clear();cmbRefresh();return}/* task CPB */if(e.target.dataset.cn)cmbRefresh()});box.addEventListener('keydown',e=>e.stopPropagation())}
  return box}
function cmbSetsPaint(){const box=document.getElementById('cmbSets');if(!box||!box.isConnected)return;const c=cmbCfg(),a=document.activeElement;if(a&&box.contains(a)&&a.dataset.cn)return;
  box.innerHTML='<h4>Chord sets</h4><p class="cmbSH">Your chord sets for the Push’s chord pads: each keeps its chords, its pad split, both halves’ settings and its pad colours. Pinned sets come first when you hold Note on the Push.</p><label class="cmbSH">Hold Note on the Push shows <select data-cbl="1"><option value=""'+(cmbBrG()?' selected':'')+'>Groups: families on the top pads, then their sets</option><option value="grid"'+(cmbBrG()?'':' selected')+'>Everything at once</option></select></label><div class="cmbSL">'+
    c.ps.map((s,i)=>'<div class="cmbSR'+(i===c.p?' cur':'')+'" data-i="'+i+'"><button type="button" data-cs="pin" class="cmbSP'+(s.pin?' on':'')+'" aria-pressed="'+!!s.pin+'" title="Pin: first on the Push (hold Note)">★</button>'+
      '<input type="text" data-cn="1" maxlength="24" value="'+esc(s.name)+'" aria-label="Name"><small>'+esc(cmbInfo(s))+'</small>'+
      '<button type="button" data-cs="up" title="Move up"'+(i?'':' disabled')+'>↑</button><button type="button" data-cs="dn" title="Move down"'+(i<c.ps.length-1?'':' disabled')+'>↓</button>'+
      '<button type="button" data-cs="load" title="Use this set on the Push now">'+(i===c.p?'In use':'Load')+'</button><button type="button" data-cs="edit" title="Edit its chords">Edit</button><button type="button" data-cs="dup" title="Copy">Copy</button><button type="button" data-cs="del" title="Delete">Delete</button></div>').join('')+
    '</div><button type="button" data-cs="new">New chord set</button>'}
/* 2. the drawer */
function cmbdBuild(){if(CMB.d)return CMB.d;cmbCss();try{sbdCss()}catch(e){}const el=document.createElement('div');el.id='cmbd';el.hidden=true;
  el.innerHTML='<div class="cmbdS" role="dialog" aria-label="Chord sets"><div class="sbdBar"><div class="sbdSeg" role="tablist" aria-label="What to browse"><button data-cmbm="inst">Instruments</button><button data-cmbm="fx">Effects</button><button data-cmbm="smp">Samples</button><button class="on" data-cmbm="cmb">Chords</button></div>'+
    '<input type="search" data-s="q" placeholder="Search chord sets" aria-label="Search chord sets" spellcheck="false" autocomplete="off"><span class="sp" style="flex:1"></span><button class="sbdB" data-a="new">New set</button><button class="sbdB ico" data-a="x" title="Close (Esc)" aria-label="Close">✕</button></div>'+
    '<div class="cmbdB"><div class="cmbdL" data-s="list"></div><div class="cmbdR" data-s="det"></div></div></div>';
  document.body.appendChild(el);CMB.d=el;
  el.addEventListener('click',e=>{const t=e.target,c=cmbCfg();let b;
    if(b=t.closest('[data-cmbm]')){const m=b.dataset.cmbm;if(m==='cmb')return;cmbdClose(true);try{document.body.classList.add('sbdSwap');if(m==='smp')sbdOpen();else sbdMode(m)}catch(x){console.error('Fortuan chord sets',x)}finally{document.body.classList.remove('sbdSwap')}return}
    if(b=t.closest('[data-a]')){const a=b.dataset.a,i=CMB.dsel;
      if(a==='x')cmbdClose();else if(a==='new')CMB.dsel=cmbNew();else if(a==='load')cmbLoad(i);else if(a==='pin'){c.ps[i].pin=!c.ps[i].pin;cmbSave();cmbRefresh()}
      else if(a==='dup')CMB.dsel=cmbNew(c.ps[i]);else if(a==='del'){if(cmbDel(i))CMB.dsel=c.p}else if(a==='edit'){cmbLoad(i);cmbdClose();cmbOpen()}cmbdPaint();return}
    if(b=t.closest('.cmbdI')){CMB.dsel=+b.dataset.i;cmbdPaint()}});
  el.addEventListener('dblclick',e=>{const b=e.target.closest('.cmbdI');if(b)cmbLoad(+b.dataset.i)});
  el.addEventListener('pointerdown',e=>{const b=e.target.closest('.cmbdC');if(!b||e.button)return;const c=cmbCfg(),i=CMB.dsel,k=+b.dataset.k;if(!c.ps[i]||!c.ps[i].ch[k])return;
    const p0=c.p;c.p=i;CMB.cur=k;cmbPlay(k,.8);c.p=p0;CMB.mouse=k;b.classList.add('on');try{b.setPointerCapture(e.pointerId)}catch(x){}});
  const up=e=>{const b=e.target.closest&&e.target.closest('.cmbdC');if(b)b.classList.remove('on');if(CMB.mouse!=null){CMB.mouse=null;cmbStop()}};el.addEventListener('pointerup',up);el.addEventListener('pointercancel',up);
  el.addEventListener('input',e=>{const t=e.target;if(t.dataset.s==='q'){CMB.dq=t.value;cmbdPaint(1)}else if(t.dataset.s==='nm'){const s=cmbCfg().ps[CMB.dsel];if(s){s.name=t.value.slice(0,24)||'Chord set';cmbSave();const r=el.querySelector('.cmbdI.sel b');if(r)r.textContent=s.name;try{p1All()}catch(x){}}}});
  el.addEventListener('keydown',e=>{e.stopPropagation();if(e.key==='Escape'){e.preventDefault();cmbdClose()}});el.addEventListener('keyup',e=>e.stopPropagation());
  el.addEventListener('contextmenu',e=>{const b=e.target.closest('.cmbdC');if(!b)return;e.preventDefault();e.stopPropagation();const c=cmbCfg(),k=+b.dataset.k,z=ZOOM||1;if(CMB.dsel!==c.p)cmbLoad(CMB.dsel);cmbPadMenu(e.clientX/z,e.clientY/z,36+(7-(k>>3))*8+(k&7))});
  return el}
function cmbdPlace(){const el=CMB.d,m=$('#ib');if(!el||!m)return;const v=UI.ibView;UI.ibView='list';try{ibxPlace()}finally{UI.ibView=v}for(const p of['--ibxL','--ibxT','--ibxW','--ibxH'])el.style.setProperty(p,m.style.getPropertyValue(p))}
function cmbdOpen(){if(!cmbEn())return false;const el=cmbdBuild(),ibm=$('#ib'),swap=(ibm&&!ibm.hidden)||(typeof SBD!=='undefined'&&SBD.open);
  if(swap){document.body.classList.add('sbdSwap');try{if(typeof SBD!=='undefined'&&SBD.open)sbdClose(true);if(ibm&&!ibm.hidden){if(chgOn())chooseIB();else ibm.hidden=true}}catch(e){if(ibm)ibm.hidden=true}}
  try{if($('#fx').classList.contains('collapsed'))devHide(false)}catch(e){}
  CMB.dOpen=true;if(CMB.dsel==null||!cmbCfg().ps[CMB.dsel])CMB.dsel=cmbCfg().p<cmbCfg().ps.length?cmbCfg().p:0;/* task CPS: the drawer lists your own sets; the built-in ones are on the Push's sets page and in the panel */cmbdPlace();el.hidden=false;if(swap){void el.offsetWidth;document.body.classList.remove('sbdSwap')}cmbdPaint();
  if(!CMB.dl&&window.LSP_HOOKS&&LSP_HOOKS.room){CMB.dl=1;try{LSP_HOOKS.material('#cmbd>.cmbdS','matte');LSP_HOOKS.room({sel:'#cmbd>.cmbdS',lit:'#cmbd .sbdSeg button.on',own:true,matte:true})}catch(e){}}
  const q=el.querySelector('[data-s=q]');if(q&&!kbOn())try{q.focus({preventScroll:true})}catch(e){}return true}
function cmbdClose(quick){if(!CMB.dOpen)return;CMB.dOpen=false;const el=CMB.d;if(!el)return;const a=document.activeElement;if(a&&el.contains(a))a.blur();if(quick)document.body.classList.add('sbdSwap');el.hidden=true;if(quick){void el.offsetWidth;document.body.classList.remove('sbdSwap')}if(CMB.mouse!=null){CMB.mouse=null;cmbStop()}}
function cmbdPaint(listOnly){const el=CMB.d;if(!el||!CMB.dOpen)return;const c=cmbCfg(),q=(CMB.dq||'').trim().toLowerCase(),O=cmbOrder().filter(i=>i!=null&&i<c.ps.length&&(!q||c.ps[i].name.toLowerCase().includes(q))),L=el.querySelector('[data-s=list]');
  L.innerHTML=O.length?O.map(i=>{const s=c.ps[i];return'<div class="cmbdI'+(i===CMB.dsel?' sel':'')+'" data-i="'+i+'" title="Click to look, double-click to load"><i>'+(s.pin?'★':'')+'</i><b>'+esc(s.name)+'</b><small>'+(i===c.p?'in use · ':'')+esc(cmbInfo(s))+'</small></div>'}).join(''):'<p class="cmbdE">No chord set fits the search.</p>';
  if(listOnly)return;const s=c.ps[CMB.dsel],D=el.querySelector('[data-s=det]');if(!s){D.innerHTML='';return}const R=Math.max(1,Math.min(4,s.cfg.rows|0)),cf=s.cfg;
  D.innerHTML='<div class="cmbdH"><input type="text" data-s="nm" maxlength="24" value="'+esc(s.name)+'" aria-label="Chord set name"><button class="sbdB'+(s.pin?' on':'')+'" data-a="pin" title="Pinned sets come first when you hold Note on the Push">★ Pin</button>'+
    '<button class="sbdB" data-a="load" title="Use this set on the Push (chords on)"'+(CMB.dsel===c.p&&c.on?' disabled':'')+'>'+(CMB.dsel===c.p&&c.on?'In use':'Load')+'</button><button class="sbdB" data-a="edit">Edit</button><button class="sbdB" data-a="dup">Copy</button><button class="sbdB" data-a="del">Delete</button></div>'+
    '<div class="cmbdG">'+s.ch.slice(0,R*8).map((x,k)=>'<div class="cmbdC'+(x?'':' e')+'" data-k="'+k+'" title="'+(x?'Hold to hear it; right-click for its pad colour':'Empty')+'"'+(x&&s.pc&&s.pc[36+(7-(k>>3))*8+(k&7)]&&s.pc[36+(7-(k>>3))*8+(k&7)].c?' style="border-color:'+esc(s.pc[36+(7-(k>>3))*8+(k&7)].c)+'"':'')+'>'+(x?esc(cmbName(x)):'')+'</div>').join('')+'</div>'+
    '<p class="cmbdF">Pads: '+R+' chord row'+(R>1?'s':'')+' on top, '+(8-R)+' note rows below · voicing '+esc((CMB_VO.find(v=>v[0]===cf.vo)||['',''])[1])+(cf.cs?' · chord strum '+cf.cs+' ms':'')+' · note pads: '+esc((CMB_FIT.find(v=>v[0]===cf.fit)||['',''])[1])+(cf.fit==='strum'?' '+cf.ms+' ms '+(cf.sd==='down'?'down':'up'):'')+(cf.mo?' · octave '+(cf.mo>0?'+':'')+cf.mo:'')+'</p>'}
const CMB_CSS2=`#cmbd{position:fixed;z-index:9000;left:var(--ibxL,0px);top:var(--ibxT,120px);width:var(--ibxW,100vw);height:var(--ibxH,420px);overflow:hidden;pointer-events:none;visibility:visible;transition:visibility 0s;color:#eceef4;font:500 12px/1.3 Inter,system-ui,sans-serif}
#cmbd[hidden]{display:block;visibility:hidden;transition:visibility 0s .2s}
#cmbd>.cmbdS{position:absolute;inset:0;display:grid;grid-template-rows:46px minmax(0,1fr);border-radius:14px 14px 0 0;border:1px solid rgba(255,255,255,.12);border-bottom:0;background:#0c0e13;pointer-events:auto;transform:translate3d(0,102%,0);transition:transform .2s cubic-bezier(.2,.75,.25,1)}
#cmbd:not([hidden])>.cmbdS{transform:none}#cmbd[hidden]>.cmbdS{pointer-events:none}body.sbdSwap #cmbd,body.sbdSwap #cmbd>.cmbdS{transition:none!important}
#cmbd input[type=search],#cmbd input[type=text]{background:rgba(0,0,0,.42);color:#eceef4;border:1px solid rgba(255,255,255,.1);border-radius:9px;height:30px;padding:0 10px;font:500 12px/1 Inter,system-ui,sans-serif;box-sizing:border-box;outline:0}
#cmbd .sbdB{height:28px;padding:0 12px;border-radius:8px;border:1px solid rgba(255,255,255,.12);background:rgba(255,255,255,.05);color:#d8dce6;font:600 12px/1 Inter,system-ui,sans-serif;cursor:pointer}#cmbd .sbdB.on{color:#ffd23c;border-color:rgba(255,210,60,.5)}#cmbd .sbdB[disabled]{opacity:.45;cursor:default}
#cmbd .cmbdB{display:grid;grid-template-columns:minmax(200px,28%) minmax(0,1fr);min-height:0}
#cmbd .cmbdL{overflow:auto;border-right:1px solid rgba(255,255,255,.07);padding:6px}
#cmbd .cmbdI{display:grid;grid-template-columns:16px minmax(0,1fr);grid-template-rows:auto auto;column-gap:6px;padding:6px 8px;border-radius:8px;cursor:pointer}#cmbd .cmbdI:hover{background:rgba(255,255,255,.04)}
#cmbd .cmbdI.sel{background:#2b3244}#cmbd .cmbdI i{grid-row:1/3;color:#ffd23c;font-style:normal}#cmbd .cmbdI b{font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#cmbd .cmbdI small{color:#8d93a3;font-size:10.5px}
#cmbd .cmbdE{color:#8d93a3;padding:10px}#cmbd .cmbdR{display:flex;flex-direction:column;gap:10px;padding:10px 14px;overflow:auto;min-width:0}
#cmbd .cmbdH{display:flex;gap:6px;align-items:center;flex-wrap:wrap}#cmbd .cmbdH input{flex:1 1 160px;min-width:0}
#cmbd .cmbdG{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:6px}
#cmbd .cmbdC{height:40px;display:flex;align-items:center;justify-content:center;border-radius:6px;border:1px solid rgba(255,255,255,.12);background:rgba(76,141,255,.16);font:600 14px/1 Inter,system-ui,sans-serif;cursor:pointer;touch-action:none;user-select:none}
#cmbd .cmbdC.e{background:rgba(255,255,255,.02);cursor:default}#cmbd .cmbdC.on{background:rgba(92,255,138,.32);border-color:#5cff8a}#cmbd .cmbdF{color:#8d93a3;margin:0}
#cmbSets .cmbSH{color:var(--tm-mut,#8d93a0);margin:0 0 8px;font-size:11.5px}#cmbSets .cmbSL{display:flex;flex-direction:column;gap:4px;max-height:300px;overflow:auto;margin-bottom:8px}
#cmbSets .cmbSR{display:grid;grid-template-columns:28px minmax(110px,1fr) minmax(0,1.2fr) repeat(2,28px) repeat(4,auto);gap:5px;align-items:center;padding:3px 4px;border-radius:7px}
#cmbSets .cmbSR.cur{background:rgba(76,141,255,.12)}#cmbSets .cmbSR small{color:var(--tm-mut,#8d93a0);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#cmbSets .cmbSR input{min-width:0}
#p1pWin .p1pPads>i.cmbDrag{outline:2px dashed #ffd23c;outline-offset:1px;cursor:grabbing}#p1pWin .p1pPads>i.cmbDrop{outline:2px solid #fff;outline-offset:1px}
#cmbSets .cmbSP.on{color:#ffd23c}#cmbSets button[disabled]{opacity:.35}`;
setTimeout(()=>{try{if(!cmbEn())return;{const st=document.createElement('style');st.id='cmbCss2';st.textContent=CMB_CSS2;document.head.appendChild(st)}
  /* Settings: a sub-page Chord sets on the Record and MIDI tab */
  if(typeof SFB==='object'&&SFB.T){const _as=SFB.assign;SFB.assign=function(){try{const box=cmbSetsCard(),sec=SFB.sec('midi');if(sec&&box.parentNode!==sec){sec.appendChild(box);delete box.dataset.sfbS}cmbSetsPaint()}catch(e){}return _as.apply(this,arguments)};
    const g=SFB.T.find(t=>t[0]==='record');if(g&&!g[3].some(s=>s[0]==='chords'))g[3].push(['chords','Chord sets','midi',['#cmbSets']])}
  /* the drawer: Chords in both switches; the other modes opening close it */
  const seg=document.querySelector('#ibxBar .ibxseg');if(seg&&!seg.querySelector('[data-cmbm]')){const b=document.createElement('button');b.dataset.cmbm='cmb';b.title='Your chord sets for the Push';b.textContent='Chords';seg.appendChild(b);b.addEventListener('click',e=>{e.stopPropagation();cmbdOpen()})}
  document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#sbd .sbdSeg [data-cmbm]');if(b){e.stopPropagation();cmbdOpen()}},true);
  {const _so=sbdOpen;sbdOpen=function(){if(CMB.dOpen)cmbdClose(true);return _so.apply(this,arguments)};try{SBD_HOOKS.open=sbdOpen}catch(e){}
   const seg2=()=>{const s=document.querySelector('#sbd .sbdSeg');if(s&&!s.querySelector('[data-cmbm]')){const b=document.createElement('button');b.dataset.cmbm='cmb';b.title='Your chord sets for the Push';b.textContent='Chords';s.appendChild(b)}};
   const _sb=sbdBuild;sbdBuild=function(){const r=_sb.apply(this,arguments);try{seg2()}catch(e){}return r};seg2()}
  {const pre=()=>{if(CMB.dOpen)cmbdClose(true)};const _ob=openBrowser,_of=openFxBrowser,_co=chgOpen;openBrowser=function(){pre();return _ob.apply(this,arguments)};openFxBrowser=function(){pre();return _of.apply(this,arguments)};chgOpen=function(){pre();return _co.apply(this,arguments)}}
  addEventListener('resize',()=>{if(CMB.dOpen)cmbdPlace()});
  try{XT_CMD_DYN.set('browser.chords',{id:'browser.chords',g:'view',l:'Chord sets (browser drawer)',run:()=>{cmbdOpen();return true}});XT_CMD.map=null;XT_CMD.n=-1}catch(e){}
 }catch(e){console.error('Fortuan chord sets',e)}},0);
/* ===== end of task CMB ===== */
