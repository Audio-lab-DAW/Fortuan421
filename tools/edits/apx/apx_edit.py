#!/usr/bin/env python3
"""Task APX: the assistant learns mixing and production skills (shared skill registry AIS, mix analyser AMX, seven skills).
Idempotent (the block is refreshed on a re-run): python3 tools/edits/apx/apx_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'apx_block.js'), encoding='utf8').read()
if '/* ===== task APX (Ilja' in s:
    i = s.index('/* ===== task APX (Ilja'); e = '/* ===== end task APX ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task ACM ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
def rep(a, b, name):
    global s
    if b in s: return
    if s.count(a) != 1: sys.exit(name + ' anchor not found once')
    s = s.replace(a, b)
# the assistant awaits a rule or tool that returns a Promise (the mix analyser renders audio)
rep("else{await new Promise(r=>setTimeout(r,350));m.t=aiLocal(text)}", "else{await new Promise(r=>setTimeout(r,350));m.t=await aiLocal(text)}", 'aiSend local')
rep("else if(e&&e.code==='not_granted'){AI.sample=null;m.t=aiLocal(text)}", "else if(e&&e.code==='not_granted'){AI.sample=null;m.t=await aiLocal(text)}", 'aiSend not_granted')
rep("msgs.push({role:'user',content:uses.map(u=>{let c,err=false;try{const f=Object.prototype.hasOwnProperty.call(AIT,u.name)&&AIT[u.name];if(!f)throw new Error('Unknown tool '+u.name);c=f(u.input||{})}catch(",
    "msgs.push({role:'user',content:await Promise.all(uses.map(async u=>{let c,err=false;try{const f=Object.prototype.hasOwnProperty.call(AIT,u.name)&&AIT[u.name];if(!f)throw new Error('Unknown tool '+u.name);c=f(u.input||{});if(c&&typeof c.then==='function')c=await c}catch(", 'asRun tools')
rep("if(err)b.is_error=true;return b})})}", "if(err)b.is_error=true;return b}))})}", 'asRun close')
# the shared registry owns the chat's quick chips (the ACM thread asked for this line)
rep("function acmChips(){const w=document.getElementById('aip')", "function acmChips(){if(window.AIS)return;const w=document.getElementById('aip')", 'acmChips')
open(P, 'w', encoding='utf8').write(s)
print('ok')
