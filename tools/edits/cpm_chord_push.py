#!/usr/bin/env python3
"""task CPM (Ilja, 14 Dec 2026): Chord memory moves into the Push panel (Chords tab), split pads (chord rows on top, note rows below),
chord sets with their own settings, pins, the hold-Note sets page, pad colours and effects.
Replaces the task CMB block with tools/edits/cmb_block.js and adds the Chords tab to the Push panel (task PPV code, small anchored edits).
Re-runnable on a fresh index.html: python3 tools/edits/cpm_chord_push.py index.html"""
import sys,os,re
p=sys.argv[1];s=open(p).read()
B=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cmb_block.js')).read()
a=s.index('/* ===== task CMB (Ilja');b=s.index('/* ===== end of task CMB ===== */')+len('/* ===== end of task CMB ===== */')
s=s[:a]+B.rstrip('\n')+s[b:]
if 'task CPM' in s[s.index('const P1PCSS'):s.index('/* ===== task CMB (Ilja')]:print('cmb block replaced, panel already patched');open(p,'w').write(s);sys.exit()
def rep(old,new):
  global s
  assert s.count(old)==1,('anchor',old[:80],s.count(old));s=s.replace(old,new)
# 1. the third tab (with its power mark) and its page
rep("""p1pSeg('tab',[['arp','Arpeggiator'],['sc','Scales']],'What to set','p1pTabs').replace('>Arpeggiator<','><i class="p1pPw" data-p="arp" title="Arpeggiator on or off (Repeat)"></i>Arpeggiator<').replace('>Scales<','><i class="p1pPw" data-p="sc" title="Scales on or off"></i>Scales<')""",
 """p1pSeg('tab',[['arp','Arpeggiator'],['sc','Scales'],['cm','Chords']],'What to set','p1pTabs').replace('>Arpeggiator<','><i class="p1pPw" data-p="arp" title="Arpeggiator on or off (Repeat)"></i>Arpeggiator<').replace('>Scales<','><i class="p1pPw" data-p="sc" title="Scales on or off"></i>Scales<').replace('>Chords<','><i class="p1pPw" data-p="cm" title="Chords on the pads on or off (Shift + Note)"></i>Chords<')/* task CPM */""")
rep("""        '<div class="p1pR"><span>Voicing</span>'+p1pSeg('pvo',KBS_VO,'Voicing')+'</div></div></section></div></div>';""",
 """        '<div class="p1pR"><span>Voicing</span>'+p1pSeg('pvo',KBS_VO,'Voicing')+'</div></div>'+
       '<div class="p1pT" data-t="cm" hidden><div class="cmbIn"></div></div></section></div></div>';/* task CPM: the chord memory builder */""")
# 2. power mark click
rep("""p1pAct(p1pDev(),pw.dataset.p==='arp'?'arp':'scales')""","""(pw.dataset.p==='cm'?cmbOnOff():p1pAct(p1pDev(),pw.dataset.p==='arp'?'arp':'scales'))""")
# 3. the tab is the Push's page
rep("""  if(g==='tab'){UI.p1pTab=v==='sc'?'sc':'arp';saveUIq();""","""  if(g==='tab'&&v==='cm'){UI.p1pTab='cm';saveUIq();try{cmbTabOn(d)}catch(e){console.error('Fortuan chord memory',e)}return}/* task CPM */
  if(g==='tab'){UI.p1pTab=v==='sc'?'sc':'arp';saveUIq();""")
rep("""  const tab=UI.p1pTab==='sc'?'sc':'arp';if(S0.tab!==tab)""","""  const tab=UI.p1pTab==='sc'||UI.p1pTab==='cm'?UI.p1pTab:'arp';if(S0.tab!==tab)""")
rep("""const pk=d&&d.p1?(d.p1.scales?'s':'')+(prpShown(d)?'a':''):'';if(pk!==P1P.pk){const was=P1P.pk;P1P.pk=pk;if(was!=null&&d){const tb=d.p1.scales?'sc':prpShown(d)?'arp':null;""",
 """const cmA=(()=>{try{return cmbAct(d)}catch(e){return false}})(),pk=d&&d.p1?(d.p1.scales?'s':'')+(prpShown(d)?'a':'')+(cmA?'c':''):'';if(pk!==P1P.pk){const was=P1P.pk;P1P.pk=pk;if(was!=null&&d){const tb=d.p1.scales?'sc':prpShown(d)?'arp':cmA?'cm':null;""")
rep("""{const on={arp:!!(PRP.on&&(!d||PRP.d===d)),sc:!!(d&&d.p1&&(d.p1.scales||d.p1.scOn))};""","""{const on={arp:!!(PRP.on&&(!d||PRP.d===d)),sc:!!(d&&d.p1&&(d.p1.scales||d.p1.scOn)),cm:(()=>{try{return cmbEn()&&cmbCfg().on}catch(e){return false}})()};""")
# 4. the panel's pads show the chord grid (or the chord sets page)
rep("""  const pads=B.querySelectorAll('.p1pPads i');for(let y=0;y<8;y++)for(let x=0;x<8;x++){const el=pads[(7-y)*8+x];if(!el)continue;let c;
    const sw=d&&P1W.d===d&&P1W.sh.get(36+y*8+x);if(sw){c=kbpCol(sw)}""","""  const cmP=(()=>{try{return cmbAct(d)||cmbBrOn(d)}catch(e){return false}})()/* task CPM */;
  const pads=B.querySelectorAll('.p1pPads i');for(let y=0;y<8;y++)for(let x=0;x<8;x++){const el=pads[(7-y)*8+x];if(!el)continue;let c;
    const sw=d&&P1W.d===d&&P1W.sh.get(36+y*8+x);if(cmP&&!sw){c=cmbPC(d,x,y)}else if(sw){c=kbpCol(sw)}""")
rep("""    if(el.dataset.c!==c){el.dataset.c=c;el.style.background=c;el.classList.toggle('pl',c==='#5cff8a')}}""","""    if(el.dataset.c!==c){el.dataset.c=c;el.style.background=c;el.classList.toggle('pl',c==='#5cff8a')}}
  try{cmbPadTxt(pads,cmP,d);if(UI.p1pTab==='cm')cmbTabPaint()}catch(e){}/* task CPM: chord names on the pads, the Chords tab */""")
open(p,'w').write(s);print('ok')
