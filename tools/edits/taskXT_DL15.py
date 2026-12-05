"""task XT-DL15: Assistant tools write_rules, write_macro, write_script. Re-runnable: python3 tools/edits/taskXT_DL15.py [index.html]"""
import sys, re, os
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskXT_DL15_block.js'), encoding='utf-8').read()
if 'ASSISTANT TOOLS write_rules, write_macro, write_script (v' in s:
    print('already applied'); sys.exit(0)
a = "async function aiGetSample(){"
m = re.search(r"const VERSION='(\d+)\.(\d+)'", s); v = '%s.%03d' % (m.group(1), int(m.group(2)) + 1)
assert s.count(a) == 1
s = s.replace(a, BLK.replace('(v0.739,', '(v%s,' % v) + a)
b = "call make_theme or make_device with the file text; it only fills the Workshop's Make tab and the user presses the button to add it, so say that."
assert s.count(b) == 1
s = s.replace(b, b + " To hide, move or rename buttons call write_rules, for a macro write_macro, for a script write_script: each shows the user a card with Accept and changes nothing before it; look up ids with find first, never guess them.")
s = s.replace(m.group(0), "const VERSION='%s'" % v, 1)
open(P, 'w', encoding='utf-8').write(s)
print('ok', v)
