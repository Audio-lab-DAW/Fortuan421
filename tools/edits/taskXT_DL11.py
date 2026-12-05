"""Task XT-DL11: CSS snippets with guard rails. Re-runnable.  python3 tools/edits/taskXT_DL11.py [index.html]"""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(HERE, 'taskXT_DL11_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
MARK = '/* ===================== CSS SNIPPETS (v0.'
if MARK in s:
    a = s.index(MARK); b = s.index('XT_HOOKS.snippets=', a); b = s.index('\n', b) + 1
    s = s[:a] + B + s[b:]; print('block replaced')
else:
    anc = "XT_HOOKS.console={mount:xtCnMount,draw:xtCnDraw,run:xtCnRun,note:xtCnNote,log:()=>XT_CMD_LOG.slice()};\n"
    assert s.count(anc) == 1
    s = s.replace(anc, anc + B)
    m = re.search(r"const VERSION='0\.(\d+)'", s); assert m
    s = s.replace(m.group(0), "const VERSION='0.%d'" % (int(m.group(1)) + 1), 1)
open(P, 'w', encoding='utf-8').write(s)
