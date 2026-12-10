#!/usr/bin/env python3
"""task PMX3b (Ilja, 10 Dec 17:12): Pan & Send (CC 115) opens and closes the Mixer instead of Tap Tempo; Tap Tempo taps again.
Re-runnable: python3 tools/edits/pmx3_pan_mixer.py index.html"""
import sys
p = sys.argv[1]; s = open(p).read()
R = [
("[110,111],[112,113],[114,115]],", "[110,111],[112,113],[114]],/* 115 = Pan & Send glows for the open Mixer (task PMX3b) */"),
("PMX.TAP=3;PMX.tp=", "/* task PMX3b (Ilja, 10 Dec 17:12): the Mixer button is Pan & Send now (CC 115), Tap Tempo taps the tempo again. Pan & Send glows\n   while the Mixer is open; closing the Mixer in the app (X) brings it back to its normal light. Shift + Pan & Send = the old pan mode. */\nPMX.TAP=115;PMX.tp="),
("if(!d||!pmxTapOwn(d)){if(T.d&&T.d.p1&&CTL.devs.get(T.d.id)===T.d&&!ctlOff(T.d)){T.d.p1.btn.set(PMX.TAP,1);p1Raw(T.d,[0xB0,PMX.TAP,1])}T.d=null;T.sent=-1;return}",
 "if(!d||!pmxTapOwn(d)){const o=T.d;T.d=null;T.sent=-1;if(o&&o.p1&&CTL.devs.get(o.id)===o&&!ctlOff(o)){o.p1.btn.set(PMX.TAP,1);p1Raw(o,[0xB0,PMX.TAP,1]);try{P1M.sent={};p1Btns(o)}catch(e){}}return}"),
("function pmxTap(){if(!PMX.tp.tm)pmxTapTick()}\n",
 "function pmxTap(){if(!PMX.tp.tm)pmxTapTick()}\n/* the mapping's own light for Pan & Send must not cover the glow: after every button repaint the current shade goes out again */\n{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);const T=PMX.tp;if(T.tm&&T.d===d&&T.sent>=0){try{P1M.sent[PMX.TAP]=T.sent;p1Raw(d,[0xB0,PMX.TAP,T.sent])}catch(e){}}return r}}\n"),
("if(p1b(d).shift)return _m.apply(this,arguments);/* Shift + Tap Tempo: tap the tempo */",
 "if(p1b(d).shift)return _m.apply(this,arguments);/* Shift + Pan & Send: the pan mode as before */"),
]
n = 0
for a, b in R:
    if b in s: continue
    assert s.count(a) == 1, a[:70]
    s = s.replace(a, b); n += 1
open(p, 'w').write(s); print('changed', n)
