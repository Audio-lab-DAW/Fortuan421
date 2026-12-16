# task MFB: Mixer channel icons + group box, bridge and folder tab. Usage: python3 tools/edits/mfb/apply.py index.html
# Replaces an older MFB block in place; puts the block at the end of the page's last main script if mcwRelayout must exist first.
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
B = open(os.path.join(os.path.dirname(__file__), 'block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
i = s.find('/* ===== task MFB')
if i >= 0:
    end_mark = "console.error('Fortuan mixer group tops',e)}return r}}\n"
    j = s.index(end_mark, i) + len(end_mark)
    while True:  # older blocks may carry extra wrapper lines after the renderMixer one
        k = s.find('\n', j)
        line = s[j:k+1]
        if line.startswith('{const _mfF=mxFit') or line.startswith("if(typeof mcwRelayout==='function'){const _mr="): j = k + 1
        else: break
    s = s[:i] + s[j:]
# after MCW so mcwRelayout exists when wrapped
a = '/* ===== task MCW (Ilja, 16 Dec 2026)'
m = s.index(a)
e = s.index("{const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);try{mcwSheet();", m)
e = s.index('\n', e) + 1
s = s[:e] + B + s[e:]
assert s.count('/* ===== task MFB') == 1
open(F, 'w', encoding='utf-8').write(s)
print('ok')
