#!/usr/bin/env python3
"""task CPT: the Pitch tool on the clip in the arrangement. Idempotent. Usage: python3 cpt_edit.py <repo>.
Inserts cpt_block.js right after the CPE block (needs CPE and CDV) and adds an "On the clip" button to the Pitch Editor device header."""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cpt_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task CPT (13 Dec 2026)';Z='/* ===== end of task CPT ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CPE ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
old='<button class="tdbtn cpebig" data-cpea="big"'
new='<button class="tdbtn cpeonc" data-cpea="clip" title="Edit the notes right on the clip in the arrangement (Pitch tool)">On the clip</button><button class="tdbtn cpebig" data-cpea="big"'
if new not in s:
    assert s.count(old)==1,'cpe header anchor';s=s.replace(old,new)
open(p,'w',encoding='utf-8').write(s);print('ok')
