"""task CPX 2 (10 Dec 2026, Ilja 21:41): Capture button without the word, mini clip stops when playing stops, width in bars.
Swaps the CPX block in index.html for the new tools/edits/cpx_block.js. Needs the old block text as argv[1]."""
import sys,os
H='index.html';s=open(H,encoding='utf-8').read()
old=open(sys.argv[1],encoding='utf-8').read();new=open(os.path.join(os.path.dirname(__file__),'cpx_block.js'),encoding='utf-8').read()
if new in s: raise SystemExit('already applied')
assert s.count(old)==1
s=s.replace(old,new);open(H,'w',encoding='utf-8').write(s);print('ok')
