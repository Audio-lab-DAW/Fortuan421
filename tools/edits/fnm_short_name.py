#!/usr/bin/env python3
"""task FNM: shown text says 'Fortuan', not 'Fortuan 4:2:1'. Idempotent. usage: fnm_short_name.py [index.html]
Left alone on purpose: 'Fortuan 4:2:1 Alpha' and 'Fortuan 4:2:1 (' (product / window title), file-format
metadata (app:'Fortuan 4:2:1', name:'Fortuan 4:2:1' in DAWproject, REM COMMENT), aria-labels of the logo
(the logo itself shows 4 : 2 : 1), the nbNameFix regex."""
import re, sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
KEEP = ["app:'Fortuan 4:2:1'", "name:'Fortuan 4:2:1',version", "REM COMMENT", 'aria-label="Fortuan 4:2:1', "'aria-label','Fortuan 4:2:1'",
        "Fortuan 4[-:]2[-:]1 Alpha", "writer:{app:", "RN_NAME=", "rnTitle", "task RN", "Fortuan 4:2:1 ('+VERSION", "Fortuan 4:2:1 Alpha"]
RX = re.compile(r"Fortuan 4:2:1(?! Alpha| \(|\w)(?:\b)")
n = 0
out = []
for line in s.split('\n'):
    if 'Fortuan 4:2:1' in line:
        def rep(m):
            global n
            a = max(0, m.start() - 40); ctx = line[a:m.end() + 40]
            if any(k in ctx for k in KEEP): return m.group(0)
            n += 1; return 'Fortuan'
        line = re.sub(r"Fortuan 4:2:1(?! Alpha)(?! \((?:VERSION|'\+VERSION))", rep, line)
    out.append(line)
t = '\n'.join(out)
t = t.replace("the mark of Fortuan: three moons", "the mark of Fortuan: three moons")
open(p, 'w', encoding='utf-8').write(t)
print('replaced', n)
