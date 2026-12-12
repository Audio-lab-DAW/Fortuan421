#!/usr/bin/env python3
"""task CMB (Ilja, 11 Dec): Chord memory (chord strips on the Push's top row, melody pads that fit the held chord).
Re-runnable on a fresh index.html: python3 tools/edits/cmb_chord_memory.py index.html"""
import sys,os
p=sys.argv[1];s=open(p).read()
if 'task CMB (Ilja' in s: print('already there');sys.exit()
A='/* ===== end of task PMX ===== */'
assert s.count(A)==1
B=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cmb_block.js')).read()
s=s.replace(A,B+A);open(p,'w').write(s);print('ok')
