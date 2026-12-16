# task MFB: Mixer channel icons + group folder tab and bridge. Usage: python3 tools/edits/mfb/apply.py index.html
import sys, os
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
B = open(os.path.join(os.path.dirname(__file__), 'block.js'), encoding='utf-8').read()
if '/* ===== task MFB' not in s:
    a = "{const _rmG=renderMixer;renderMixer=function(){const r=_rmG.apply(this,arguments);try{mxgSync()}catch(e){console.error('Fortuan mixer groups',e)}return r}}\n"
    assert s.count(a) == 1, 'anchor'
    s = s.replace(a, a + B.rstrip('\n') + '\n')
open(F, 'w', encoding='utf-8').write(s)
print('ok')
