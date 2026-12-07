"""task FGR: insert the fader-cap refraction block after the Glass disc block (live fix 6 Dec). Idempotent: replaces an older FGR block."""
import re, sys, os
here = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
blk = open(os.path.join(here, 'taskFGR_block.js'), encoding='utf-8').read().rstrip('\n')
s = re.sub(r'/\* task FGR \(7 Dec.*?\nsetTimeout\(\(\)=>\{try\{fgrBuild\(\);fgrCss\(\)\}catch\(e\)\{console.error\(\'AudioLab fader glass\',e\)\}\},60\);\n', '', s, flags=re.S)
A = "transform:perspective(70px) rotateX(calc((var(--lfg,.5) - .5) * -26deg))!important;transition:transform .12s linear}';\n document.head.appendChild(st)}\n"
assert s.count(A) == 1, 'anchor'
s = s.replace(A, A + blk + '\n')
open(P, 'w', encoding='utf-8').write(s); print('FGR ok')
