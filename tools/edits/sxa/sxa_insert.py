#!/usr/bin/env python3
"""task SXA: insert sxa_block.js at the end of the main app block (after task CLV). Re-runnable."""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'sxa_block.js'),encoding='utf-8').read()
a='/* ===== task SXA (Ilja, 16 Dec 2026): the Settings window';b='/* ===== end of task SXA */'
if a in s:i=s.index(a);j=s.index(b,i)+len(b);s=s[:i]+blk.rstrip('\n')+s[j:]
else:
    k="/* ===== end task CLV ===== */\n}\n";assert s.count(k)==1;s=s.replace(k,"/* ===== end task CLV ===== */\n"+blk+"}\n")  # inside the app's main block, where UI and saveUI are in scope
open(p,'w',encoding='utf-8').write(s);print('ok')
