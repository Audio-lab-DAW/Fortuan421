"""task XT-EX9: import card, checksum, optional signature. Re-runnable: python3 tools/edits/taskXT_EX9.py [index.html]"""
import sys, re, os
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskXT_EX9_block.js'), encoding='utf-8').read()
if 'SHARING: IMPORT CARD, CHECKSUM' in s:
    print('already applied'); sys.exit(0)
m = re.search(r"const VERSION='(\d+)\.(\d+)'", s); v = '%s.%03d' % (m.group(1), int(m.group(2)) + 1)
a = "FT_HOOKS.snapshots={list:ftsnList,"
assert s.count(a) == 1
s = s.replace(a, BLK.replace('(v0.702,', '(v%s,' % v) + a)
k1 = "const known={format:1,formatVersion:1,id:1,name:1,author:1,mode:1,colors:1,background:1,glass:1,clips:1,layout:1};"
assert s.count(k1) == 1; s = s.replace(k1, k1.replace('layout:1}', 'layout:1,integrity:1}'))
k2 = "known={format:1,formatVersion:1,id:1,name:1,kind:1,author:1,version:1,params:1,blocks:1,wires:1,display:1,layout:1,presets:1,minApp:1,script:1};"
assert s.count(k2) == 1; s = s.replace(k2, k2.replace('script:1}', 'script:1,integrity:1}'))
css = "#xtThCard ul{margin:4px 0 8px;padding-left:18px;font-size:var(--fs2)}"
assert s.count(css) == 1
s = s.replace(css, css + "#xtThCard .xticv{list-style:none;padding-left:0}#xtThCard .xticv li{padding:3px 0 3px 18px;position:relative}#xtThCard .xticv li:before{position:absolute;left:0;font-weight:700}#xtThCard .xticok:before{content:'\\2713';color:#4cd08a}#xtThCard .xticwarn:before{content:'!';color:var(--tm-warn,#e8b04a)}#xtThCard .xticbad:before{content:'\\2715';color:#ff8a7a}")
s = s.replace(m.group(0), "const VERSION='%s'" % v, 1)
open(P, 'w', encoding='utf-8').write(s)
print('ok', v)
