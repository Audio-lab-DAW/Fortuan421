"""Task XT-DL13: USER SCRIPTS, RUN ONCE with guard rails. Re-runnable.  python3 tools/edits/taskXT_DL13.py [index.html]"""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(HERE, 'taskXT_DL13_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
MARK = '/* ===================== USER SCRIPTS, RUN ONCE (v0.'
if MARK in s:
    a = s.index(MARK); b = s.index('XT_HOOKS.scriptRun=', a); b = s.index('\n', b) + 1
    s = s[:a] + B + s[b:]; print('block replaced')
else:
    a0 = s.index("XT_HOOKS.snippets={"); assert s.count("XT_HOOKS.snippets={") == 1
    a1 = s.index('\n', a0) + 1
    s = s[:a1] + B + s[a1:]
    m = re.search(r"const VERSION='0\.(\d+)'", s); assert m
    s = s.replace(m.group(0), "const VERSION='0.%d'" % (int(m.group(1)) + 1), 1)
open(P, 'w', encoding='utf-8').write(s)
