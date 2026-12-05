#!/usr/bin/env python3
"""task QA 18 (lane A, for lane B's settings table): Settings controls added after ST-S4 get their table rows (ST-S4's rule:
every stored control in the window is in STT), named in XT_SET_NS (lane H's rule, docs/settings-ids.md).
Recording: the ST15 metronome rows; Project: PF P3 to P5 file options; Navigation and Editing: ST17 Clock and Snap; Audio: the v0.455
live fix's Dual buffer switch as a second control of playBuf. The Count-in length had an 'else' id (metronome.countInBars) in XT_SET_OWN:
it keeps that id, now on its table row, and leaves XT_SET_OWN so it is listed once.  python3 tools/edits/taskQA_18.py index.html"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'; s = open(p, encoding='utf-8').read()
A = "try{for(const r of ST11.ROWS)if(!STX.has(r.id)){const x=Object.assign({},r);STT.push(x);STX.set(x.id,x)}"
assert s.count(A) == 1, 'anchor'
i = s.index(A); j = s.index('\n', i)
if 'QA18_ROWS' not in s:
    R = r'''
/* task QA 18 (lane A, in lane B's settings table): rows for Settings controls added after ST-S4, so search, marks, reset and the Workshop know them */
const QA18_ROWS=[
 {id:'metroOn',l:'Metronome on',pg:'recording',b:'Count-in and metronome',sc:'project',k:'S.click',c:'#st15On',t:'check',h:'The click plays with the song. Kept in the project; the metronome button in the transport bar does the same.',w:'metronome click on off tick'},
 {id:'countIn',l:'Count-in before playing and recording',pg:'recording',b:'Count-in and metronome',sc:'app',k:'UI.countIn',c:'#st15CI',t:'check',d:false,h:'Bars of clicks before the song starts playing or recording.',w:'count-in count in precount pre-roll'},
 {id:'countBars',l:'Count-in length',pg:'recording',b:'Count-in and metronome',sc:'app',k:'UI.countBars',c:'#st15Bars',t:'select',d:'1',h:'How many bars the count-in lasts.',w:'count in bars length pre roll metronome'},
 {id:'clickPlay',l:'Click while the song plays',pg:'recording',b:'Count-in and metronome',sc:'app',k:'UI.clickPlay',c:'#st15Pl',t:'check',d:true,h:'The metronome clicks during playback.',w:'metronome click playback'},
 {id:'clickRec',l:'Click while recording',pg:'recording',b:'Count-in and metronome',sc:'app',k:'UI.clickRec',c:'#st15Rc',t:'check',d:true,h:'The metronome clicks while you record.',w:'metronome click recording'},
 {id:'clickCount',l:'Click during the count-in',pg:'recording',b:'Count-in and metronome',sc:'app',k:'UI.clickCount',c:'#st15Cn',t:'check',d:true,h:'The count-in is heard as clicks.',w:'metronome click count-in'},
 {id:'pfBakApp',l:'Keep the backups of earlier saves in the app\'s folder',pg:'files',b:'Autosave',sc:'app',k:'UI.pfBakApp',c:'#pfBakApp',t:'check',d:false,h:'On: earlier saves are kept in the app\'s own folder. Off: next to the song.',w:'backups earlier saves folder versions'},
 {id:'pfHist',l:'Save the undo history and the Time Machine\'s versions in the file',pg:'files',b:'Autosave',sc:'app',k:'UI.pfHist',c:'#pfHist',t:'check',d:true,h:'The song file keeps its undo history and earlier versions, so they are there after reopening.',w:'undo history time machine versions file'},
 {id:'pfSamples',l:'Samples from files',pg:'files',b:'Autosave',sc:'app',k:'UI.pfSamples',c:'#pfSmp',t:'select',d:'smart',h:'Smart: small library samples are linked, everything else is inside the file. Or always inside, or always linked.',w:'samples embed link collect file size'},
 {id:'pfPics',l:'Save a picture of the song into the file',pg:'files',b:'Autosave',sc:'app',k:'UI.pfPics',c:'#pfPics',t:'check',d:true,h:'A picture of the song (title, BPM, key, length, tracks) for Finder and Explorer previews.',w:'picture preview thumbnail quick look finder'},
 {id:'pfFicon',l:'Song icon in Finder',pg:'files',b:'Autosave',sc:'app',k:'UI.pfFicon',c:'#pfFicon',t:'select',d:'auto',h:'Automatic: Finder shows the picture through the Quick Look extension; otherwise the song gets its own icon.',w:'finder icon mac song icon'},
 {id:'pfPngNext',l:'Also save the picture next to the song as a .png file',pg:'files',b:'Autosave',sc:'app',k:'UI.pfPngNext',c:'#pfPngNext',t:'check',d:false,h:'Writes the song\'s picture as a .png beside the song file.',w:'png picture next to song'},
 {id:'pfUndoKeep',l:'Undo steps kept in the file',pg:'files',b:'Autosave',sc:'app',k:'UI.pfUndoKeep',c:'#pfUndoKeep',t:'select',d:'40',h:'How many undo steps the song file keeps.',w:'undo steps history file'},
 {id:'clockFmt',l:'Time clock shows',pg:'nav',b:'Clock',sc:'app',k:'UI.clkF',c:'#st17Clk',t:'select',d:'hms',h:'How the time clock in the transport bar is written.',w:'clock time format timecode minutes seconds'},
 {id:'arrSnap',l:'Arrangement snap',pg:'editing',b:'Snap',sc:'app',k:'UI.arSnap',c:'#st17Snap',t:'select',d:'auto',h:'The grid that clips, loop edges and the playhead lock to in the arrangement.',w:'snap grid arrangement bar beat quantize'},
 {id:'playBufSw',l:'Dual buffer',pg:'audio',b:'Audio driver',sc:'app',k:'UI.ltPlayBuf',c:'#lfDualChk',t:'check',same:'playBuf',w:'dual buffer live buffer'}];
try{for(const r of QA18_ROWS)if(!STX.has(r.id)){STT.push(r);STX.set(r.id,r)}
 if(typeof XT_SET_NS==='object'&&XT_SET_NS)Object.assign(XT_SET_NS,{metroOn:'recording.metronomeOn',countIn:'recording.countIn',countBars:'metronome.countInBars',clickPlay:'recording.clickPlay',clickRec:'recording.clickRec',clickCount:'recording.clickCount',
  pfBakApp:'project.backupsInApp',pfHist:'project.saveHistory',pfSamples:'project.samples',pfPics:'project.pictures',pfFicon:'project.finderIcon',pfPngNext:'project.pngNext',pfUndoKeep:'project.undoKept',clockFmt:'navigation.clockFormat',arrSnap:'editing.arrangementSnap'});
 if(typeof XT_SET_OWN==='object'){const k=XT_SET_OWN.findIndex(o=>o.id==='metronome.countInBars');if(k>=0)XT_SET_OWN.splice(k,1)}}catch(e){console.error('Fortuan 4:2:1 settings rows (QA 18)',e)}
/* end of task QA 18 rows */'''
    s = s[:j] + R + s[j:]
open(p, 'w', encoding='utf-8').write(s); print('ok')
