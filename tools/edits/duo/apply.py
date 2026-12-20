#!/usr/bin/env python3
"""task DUO (Ilja, 20 Dec 2026): Chord memory becomes its own mode, Chord Match.
1. Puts tools/edits/cmb_block.js (the task CMB block) into index.html.
2. Push window: four tabs Arpeggiator | Scales | Chords | Chord Match. The Chords tab holds the chords-on-scale-pads settings (task PCH,
   moved out of the Scales tab) with its own power mark; Chord Match is the old Chords tab (id 'cm').
Re-runnable on a fresh index.html: python3 tools/edits/duo/apply.py index.html"""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p).read()
B=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','cmb_block.js')).read()
a=s.index('/* ===== task CMB (Ilja');e='/* ===== end of task CMB ===== */';b=s.index(e)+len(e)
s=s[:a]+B.rstrip('\n')+s[b:]
def rep(old,new):
  global s
  if s.count(new)==1 and s.count(old)==0:return
  assert s.count(old)==1,('anchor',old[:90],s.count(old));s=s.replace(old,new)
rep("""p1pSeg('tab',[['arp','Arpeggiator'],['sc','Scales'],['cm','Chords']],'What to set','p1pTabs').replace('>Arpeggiator<','><i class="p1pPw" data-p="arp" title="Arpeggiator on or off (Repeat)"></i>Arpeggiator<').replace('>Scales<','><i class="p1pPw" data-p="sc" title="Scales on or off"></i>Scales<').replace('>Chords<','><i class="p1pPw" data-p="cm" title="Chords on the pads on or off (Shift + Note)"></i>Chords<')/* task CPM */""",
 """p1pSeg('tab',[['arp','Arp'],['sc','Scales'],['ch','Chords'],['cm','Chord Match']],'What to set','p1pTabs').replace('>Arp<','><i class="p1pPw" data-p="arp" title="Arpeggiator on or off (Repeat)"></i>Arp<').replace('>Scales<','><i class="p1pPw" data-p="sc" title="Scales on or off"></i>Scales<').replace('>Chords<','><i class="p1pPw" data-p="ch" title="Chords: every pad plays the chord of its note in the scale, on or off"></i>Chords<').replace('>Chord Match<','><i class="p1pPw" data-p="cm" title="Chord Match on or off (Shift + Note): chords on the top pads, notes that match them below"></i>Chord Match<')/* task CPM, task DUO */""")
rep("""        /* task PCH: chords inside Scales (the Push's 9th knob on the Scales page; Shift + 9th knob = inversion) */
        '<div class="p1pR"><span>Chords</span>""","""        '</div><div class="p1pT" data-t="ch" hidden>'+/* task DUO: the Chords tab (task PCH settings; still the Push's 9th knob on the Scales page, Shift + 9th knob = inversion) */
        '<div class="p1pR"><span>Chords</span>""")
rep("""(pw.dataset.p==='cm'?cmbOnOff():p1pAct(p1pDev(),pw.dataset.p==='arp'?'arp':'scales'))""","""(pw.dataset.p==='cm'?cmbOnOff():pw.dataset.p==='ch'?cmbPchTog(p1pDev()):p1pAct(p1pDev(),pw.dataset.p==='arp'?'arp':'scales'))/* task DUO */""")
rep("""  if(g==='tab'){UI.p1pTab=v==='sc'?'sc':'arp';saveUIq();""","""  if(g==='tab'){UI.p1pTab=v==='sc'?'sc':v==='ch'?'ch':'arp';saveUIq();/* task DUO: Chords tab */""")
rep("""  const tab=UI.p1pTab==='sc'||UI.p1pTab==='cm'?UI.p1pTab:'arp';""","""  const tab=UI.p1pTab==='sc'||UI.p1pTab==='cm'||UI.p1pTab==='ch'?UI.p1pTab:'arp';""")
rep("""cm:(()=>{try{return cmbEn()&&cmbCfg().on}catch(e){return false}})()};for(const x of B.querySelectorAll('.p1pPw'))""","""cm:(()=>{try{return cmbEn()&&cmbCfg().on}catch(e){return false}})(),ch:(()=>{try{return cmbPchOn()}catch(e){return false}})()/* task DUO */};for(const x of B.querySelectorAll('.p1pPw'))""")
# the shown name elsewhere (window tab names, About lists)
rep("cmbWin:{name:'Chord memory',row:'.cmbTop'}","cmbWin:{name:'Chord Match',row:'.cmbTop'}")
rep("['presets','Chord memory','Store named chords in a strip, play them from the top row of the Push, and the melody pads fit the chord you hold.','',1,'Chords in a strip, melody pads follow']",
 "['presets','Chord Match','Chords on the top pads of the Push, notes that always match the held chord below, each half on its own instrument; 80 presets.','',1,'Chords on top, matching notes below']")
rep("['presets','Chord memory','Chord strips, the pads follow along']","['presets','Chord Match','Chords on top, matching notes below']")
# task CMH (Ilja, 21 Dec: "fix the chord match button"): the tab rules lived in the lazily added Chord Match style, so before the tab was
# opened 'Chord Match' wrapped onto two lines. They now sit in the Push window's own style: one line, the label shrinks before it wraps.
rep(".p1pR .seg button,.p1pTabs button{flex:1 1 0;min-width:0;padding:0 3px;min-height:22px;height:22px;font:var(--fw6) var(--fs1) var(--ffu)}",
 ".p1pR .seg button,.p1pTabs button{flex:1 1 0;min-width:0;padding:0 3px;min-height:22px;height:22px;font:var(--fw6) var(--fs1) var(--ffu)}.p1pTabs button{white-space:nowrap;overflow:hidden;text-overflow:clip;flex:1 1 auto!important;display:inline-flex;align-items:center;justify-content:center;gap:4px}.p1pTabs button[data-v=\"cm\"]{flex-grow:1.6!important;letter-spacing:-.01em}.p1pTabs button>.p1pPw{flex:none}")
open(p,'w').write(s);print('ok')
