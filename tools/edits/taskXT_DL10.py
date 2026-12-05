"""Task XT-DL10: Workshop command console. Re-runnable.  python3 tools/edits/taskXT_DL10.py [index.html]"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(HERE, 'taskXT_DL10_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
MARK = '/* ===================== WORKSHOP COMMAND CONSOLE (v0.'
if MARK in s:
    a = s.index(MARK); b = s.index('XT_HOOKS.console=', a); b = s.index('\n', b) + 1
    s = s[:a] + B + s[b:]; print('block replaced')
else:
    anc = "XT_HOOKS.customise={build:xtCfBuild,read:xtCfRead,save:xtCfSave,open:xtCfOpen,apply:xtCfApply,keys:xtCfKeys};\n"
    assert s.count(anc) == 1
    s = s.replace(anc, anc + B)
    a1 = "XT_CMD_LOG.push(e);while(XT_CMD_LOG.length>xtV('workshop.consoleLines',50))XT_CMD_LOG.shift();return e.ok}"
    assert s.count(a1) == 1
    s = s.replace(a1, "XT_CMD_LOG.push(e);while(XT_CMD_LOG.length>xtV('workshop.consoleLines',50))XT_CMD_LOG.shift();if(typeof xtCnPing==='function')xtCnPing();return e.ok}")
    a2 = "e.preventDefault();e.stopImmediatePropagation();a.run();return}}"
    assert s.count(a2) == 1
    s = s.replace(a2, "e.preventDefault();e.stopImmediatePropagation();a.run();if(typeof xtCnNote==='function')xtCnNote(a,'key');return}}")
    n = s.count("querySelector('.xtmk')")
    assert n == 5, n
    s = s.replace("querySelector('.xtmk')", "querySelector('.xtwb>.xtmk')")  # a Controls row also has class xtmk: Make never mounted after it
    import re
    m = re.search(r"const VERSION='0\.(\d+)'", s); assert m
    s = s.replace(m.group(0), "const VERSION='0.%d'" % (int(m.group(1)) + 1), 1)
open(P, 'w', encoding='utf-8').write(s)
