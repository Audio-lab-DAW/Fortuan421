#!/usr/bin/env python3
"""Task OPX: appends tools/edits/opx/opx_block.js at the end of index.html's main script block (idempotent: re-running replaces the block)."""
import os,sys
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.abspath(os.path.join(HERE,'..','..','..')); IDX=os.path.join(ROOT,'index.html')
s=open(IDX,encoding='utf-8').read(); blk=open(os.path.join(HERE,'opx_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task OPX (bench B1')
if a>=0:
    e='/* ===== end of task OPX ===== */\n'; b=s.index(e,a)+len(e); s=s[:a]+s[b:]
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor)!=1: sys.exit('OPX edit: end-of-main-block anchor')
s=s.replace(anchor,'\n'+blk.rstrip('\n')+anchor)
open(IDX,'w',encoding='utf-8').write(s); print('OPX edit applied')
