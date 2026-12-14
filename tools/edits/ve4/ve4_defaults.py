#!/usr/bin/env python3
"""Task VE4 (14 Dec 2026, Ilja: "fully integrated, no half-baked stuff"): tasks VE1 (value versus edit, UI.veGest) and VE5 (recording,
override and learn from events, UI.veEvt) ON by default, after ve1_test.py, ve5_test.py and ve4_test.py (with 421Thalamus values by handle)
came back clean. Also VE5's cross-check: with value versus edit on, a hand set counts as the edit for its follow-ups (other parameters a hand
move drags along, such as macro targets), as changed() did before. Changes the two blocks in place in index.html (their block files in
tools/edits/ve1 and ve5 carry the same text). Idempotent: python3 tools/edits/ve4/ve4_defaults.py [index.html]"""
import sys, os
D = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, '..', '..', '..', 'index.html')
R = [
 ("function veGestOn(){try{return UI.veGest===true&&UI.veReg!==false}catch(e){return false}}",
  "function veGestOn(){try{return UI.veGest!==false&&UI.veReg!==false}catch(e){return false}}   /* ON by default since task VE4 (v1.43x, Ilja's 14 Dec rule: fully integrated); UI.veGest=false = emergency fallback */"),
 ("   VALUE VS EDIT (UI.veGest===true, OFF by default):", "   VALUE VS EDIT (ON by default since task VE4; UI.veGest=false = the emergency fallback):"),
 ("UI.veGest=true: value versus edit. UI.veX=false", "UI.veGest=false: no value versus edit (fallback). UI.veX=false"),
 ("function ve5On(){try{return UI.veEvt===true&&UI.veReg!==false}catch(e){return false}}",
  "function ve5On(){try{return UI.veEvt!==false&&UI.veReg!==false}catch(e){return false}}   /* ON by default since task VE4 (Ilja's 14 Dec rule); UI.veEvt=false = emergency fallback */"),
 ("   SWITCH    UI.veEvt===true (OFF by default; needs UI.veReg on).", "   SWITCH    ON by default since task VE4 (Ilja, 14 Dec: fully integrated; needs UI.veReg on); UI.veEvt=false is the emergency fallback."),
 ("VE5.ed=VE.chg!==VE5.xchg;VE5.xchg=VE.chg;",
  "VE5.ed=VE.chg!==VE5.xchg||VE5.hc!==VE5.xhc;VE5.xchg=VE.chg;VE5.xhc=VE5.hc;/* task VE4: with value versus edit on (default), a hand set is the edit for its follow-ups (macro targets moved by macFollow/macApply) */"),
 ("N.hand++;", "N.hand++;VE5.hc++;"),
 ("const VE5={on:false,", "const VE5={hc:0,xhc:0,on:false,"),
]
s = open(P, encoding='utf-8').read()
for a, b in R:
    if b in s: continue
    assert s.count(a) == 1, (a, s.count(a)); s = s.replace(a, b)
open(P, 'w', encoding='utf-8').write(s)
print('ve4 defaults ok')
