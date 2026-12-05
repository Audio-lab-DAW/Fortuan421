"""task XT-EX8: Assistant tools make_theme, make_device, edit_device. Re-runnable: python3 tools/edits/taskXT_EX8.py [index.html]"""
import sys, re, os
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskXT_EX8_block.js'), encoding='utf-8').read()
if 'ASSISTANT TOOLS FOR THEMES, DEVICES AND SCRIPTS (v' in s:
    print('already applied'); sys.exit(0)
a = "async function aiGetSample(){"
m = re.search(r"const VERSION='(\d+)\.(\d+)'", s); v = '%s.%03d' % (m.group(1), int(m.group(2)) + 1)
assert s.count(a) == 1
s = s.replace(a, BLK.replace('(v0.697,', '(v%s,' % v) + a)
b = "Never invent track ids. Keep replies plain text"
assert s.count(b) == 1
s = s.replace(b, "Never invent track ids. To make a theme, a device or a script for the user, call make_theme or make_device with the file text; it only fills the Workshop's Make tab and the user presses the button to add it, so say that. Keep replies plain text")
s = s.replace(m.group(0), "const VERSION='%s'" % v, 1)
open(P, 'w', encoding='utf-8').write(s)
print('ok', v)
