#!/usr/bin/env python3
"""Task LSP 5 (Ilja, 6 Dec 2026, 23:51): the chosen glass button has no glow halo of its own any more; the light engine alone shows that it is lit.
Patches this task's own lspGlow block. Run from the repository root: python3 tools/edits/taskLSP5.py   (re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 5' in s: sys.exit('already applied')
a = "let c=S+'{box-shadow:0 0 2px 0 '+mix(40)+',0 0 5px 0 '+mix(16)+','+\n  'inset 0 1px 0"
b = "let c=S+'{box-shadow:'+/* task LSP 5: no glow halo round the button, the light engine shows that it is lit */\n  'inset 0 1px 0"
assert s.count(a) == 1, s.count(a)
s = s.replace(a, b, 1)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
