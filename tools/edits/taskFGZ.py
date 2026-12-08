"""task FGZ: replace task FGR's fader-cap refraction block with the frosted caps (taskFGZ_block.js). Idempotent."""
import re, sys, os
here = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
blk = open(os.path.join(here, 'taskFGZ_block.js'), encoding='utf-8').read().rstrip('\n')
s = re.sub(r'/\* task FGR \(7 Dec.*?\nsetTimeout\(\(\)=>\{try\{fgrBuild\(\);fgrCss\(\)\}catch\(e\)\{console.error\(\'AudioLab fader glass\',e\)\}\},60\);\n', '', s, flags=re.S)
s = re.sub(r'/\* task FGZ \(8 Dec.*?\nsetTimeout\(\(\)=>\{try\{const sv=document.getElementById\(\'fgrSvg\'\).*?\'AudioLab fader frost\',e\)\}\},60\);\n', '', s, flags=re.S)
A = "transform:perspective(70px) rotateX(calc((var(--lfg,.5) - .5) * -26deg))!important;transition:transform .12s linear}';\n document.head.appendChild(st)}\n"
assert s.count(A) == 1, 'anchor'
s = s.replace(A, A + blk + '\n')
open(P, 'w', encoding='utf-8').write(s); print('FGZ ok')
