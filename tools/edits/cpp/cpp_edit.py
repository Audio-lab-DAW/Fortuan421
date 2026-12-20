#!/usr/bin/env python3
"""task CPP: insert tools/edits/cpp/cpp_block.js at the end of the app's main block in index.html (just before the closing brace
   that comes before the #bUndo move), so it shares the app's scope (UI, NBE, peaks, dsBandJob...). Re-runnable."""
import os, sys, re
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
F = sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, 'index.html')
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cpp_block.js'), encoding='utf-8').read()
s = re.sub(r'/\* ===== task CPP \(Ilja.*?/\* ===== end task CPP ===== \*/\n', '', s, flags=re.S)
a = s.index("\n}\n\n{const u=document.querySelector('#bUndo')")
s = s[:a + 1] + blk + s[a + 1:]
open(F, 'w', encoding='utf-8').write(s)
print('CPP block inserted at', a + 1)
