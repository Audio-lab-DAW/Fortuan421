#!/usr/bin/env python3
"""Task SPB: puts tools/edits/taskSPB_block.js into index.html right after the transport's Capture/Keyboard groups (re-run after a rebase)."""
import io, os, re
P='index.html';s=io.open(P,encoding='utf-8').read()
blk=io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'taskSPB_block.js'),encoding='utf-8').read()
A="/* ===== task SPB (Ilja, 8 Dec 2026, 21:48)";E="/* ===== end task SPB ===== */\n"
if A in s:
    a=s.index(A);b=s.index(E)+len(E);s=s[:a]+blk+s[b:]
else:
    K="TRM.splice(pi+1,0,['cap','Capture',()=>[document.getElementById('capgrp')]],['kbd','Keyboard piano',()=>[document.getElementById('kbdgrp')]])}"
    assert s.count(K)==1
    i=s.index(K)+len(K);j=s.index('\n',i)+1;assert s[j:j+40].startswith(' setTimeout(()=>{try{trApply()}'),s[j:j+40];j=s.index('\n',j)+1
    s=s[:j]+blk+s[j:]
io.open(P,'w',encoding='utf-8',newline='').write(s);print('ok')
