#!/usr/bin/env python3
"""Task BTS: Samples and Chords leave the device browser. Idempotent: python3 tools/edits/bts/apply.py [index.html]"""
import sys, os
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if 'task BTS (Ilja' in s: print('BTS already applied'); sys.exit(0)
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, ('anchor count', s.count(a), a[:90])
    s = s.replace(a, b)
blk = open(os.path.join(H, 'bts_block.js'), encoding='utf-8').read()
rep("/* ===== end task CLN ===== */", "/* ===== end task CLN ===== */\n" + blk.rstrip('\n'))
# the chord lane's own menu opens the chord sets
rep("{label:'Chord window…',act:()=>ftcOpen()},'-',{label:'Clear all chords'", "{label:'Chord window…',act:()=>ftcOpen()},{label:'Chord sets…',sub:'Your saved sets of chords',act:()=>{try{BTS_HOOKS.chords()}catch(e){}}},'-',{label:'Clear all chords'")
# the piano roll's Grid group holds the Sets button next to the Chord menu
rep("['grid','Grid',['prSnapL','prScaleL','prLock','prChordL']]", "['grid','Grid',['prSnapL','prScaleL','prLock','prChordL','prChSets']]")
open(F, 'w', encoding='utf-8').write(s); print('BTS applied')
