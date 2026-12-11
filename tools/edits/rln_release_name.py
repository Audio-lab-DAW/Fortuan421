#!/usr/bin/env python3
"""Task RLN (Ilja, 11 Dec 2026): each beta (1.0, 2.0, ...) gets a Mexican-themed release name.
One setting next to VERSION: RELEASE_NAME (empty until Ilja picks one). rlnTag() gives ' · Name' or ''.
Shown wherever the version shows: top-bar version, About (both), Settings version line, start screen, window title.
Text is set once when those open: no per-frame cost. Usage: python3 tools/edits/rln_release_name.py index.html"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
if 'function rlnTag' in s:
    print('already applied'); sys.exit(0)
R = [
 ("const VERSION='", None),  # anchor check only
 ("{const n=document.getElementById('navVer');if(n)n.textContent='v'+VERSION}",
  "\n/* task RLN: the beta's release name (Mexico theme, Ilja picks it; empty = nothing extra is shown). Set it here only. */\n"
  "const RELEASE_NAME='';function rlnTag(){return RELEASE_NAME?' · '+RELEASE_NAME:''}\n"
  "{const n=document.getElementById('navVer');if(n)n.textContent='v'+VERSION+rlnTag()}"),
 ("<div class=\"abg\"><div><span>Version</span><b>${VERSION}</b></div>",
  "<div class=\"abg\"><div><span>Version</span><b>${VERSION}</b></div>${RELEASE_NAME?'<div><span>Release</span><b>'+esc(RELEASE_NAME)+'</b></div>':''}"),
 ("const info=[['Version',VERSION]", "const info=[['Version',VERSION],...(RELEASE_NAME?[['Release',RELEASE_NAME]]:[])"),
 ("Digital audio workstation · Version '+VERSION+'</div>", "Digital audio workstation · Version '+VERSION+esc(rlnTag())+'</div>"),
 ("g('genVer').textContent='Fortuan 4:2:1 v'+VERSION+(D?", "g('genVer').textContent='Fortuan 4:2:1 v'+VERSION+rlnTag()+(D?"),
 ("el.querySelector('.wsVer').textContent='Digital audio workstation · v'+VERSION", "el.querySelector('.wsVer').textContent='Digital audio workstation · v'+VERSION+rlnTag()"),
 ("const full=/Fortuan 4[-:]2[-:]1 Alpha/i.test(n)?'Fortuan 4:2:1 ('+VERSION+') Alpha':n+' '+VERSION;",
  "const full=/Fortuan 4[-:]2[-:]1 Alpha/i.test(n)?'Fortuan 4:2:1 ('+VERSION+rlnTag()+') Alpha':n+' '+VERSION+rlnTag();"),
 # the Settings line already carries the name; 'full' carries it too, so drop the second copy
 (r"g.textContent=g.textContent.replace(/^Fortuan 4:2:1 v[\d.]+/,full);",
  r"g.textContent=g.textContent.replace(/^Fortuan 4:2:1 v[\d.]+/,full).replace(full+rlnTag(),full);"),
]
for a, b in R:
    c = s.count(a)
    if c != 1: sys.exit('anchor count %d: %s' % (c, a[:60]))
    if b is not None: s = s.replace(a, b)
open(p, 'w', encoding='utf-8').write(s)
print('RLN applied')
