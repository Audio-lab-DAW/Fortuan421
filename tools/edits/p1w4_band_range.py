#!/usr/bin/env python3
"""task P1W4 (Ilja, 10 Dec 2026): the octave wave is a 3-line band along the diagonal (centre line full colour, the line before and
after it a dimmer shade), one line per frame (14 ms ticks). Octave down may go past the lowest notes like octave up goes past the top:
the octave can step down while the top-right pad still has a note (pads below note 0 are dark and silent). Console line of P1W3 removed.
Run: python3 tools/edits/p1w4_band_range.py index.html"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'task P1W4' in s:
    print('already applied'); sys.exit(0)
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, (s.count(old), old[:70])
    s = s.replace(old, new)
# octave range helper, right after p1Pad
rep("function p1PadCol(x,y,o,held,tc){",
    "/* task P1W4: an octave can be chosen while at least one pad has a note: the bottom-left pad at most 127, the top-right pad at least 0 */\n"
    "function p1OctOk(n,o){o=Object.assign({},o||p1S(),{oct:n});return n>=-10&&n<=10&&p1Pad(0,0,o).m<=127&&p1Pad(7,7,o).m>=0}\n"
    "function p1PadCol(x,y,o,held,tc){")
rep("set(P1.CC.oct_up,12*(o.oct+2)+(PR.root|0)<=127?(st.scales?1:4):0);set(P1.CC.oct_dn,o.oct>0?(st.scales?1:4):0);",
    "set(P1.CC.oct_up,p1OctOk(o.oct+1,o)?(st.scales?1:4):0);set(P1.CC.oct_dn,p1OctOk(o.oct-1,o)?(st.scales?1:4):0);")
rep("else if(i===7){const n=clamp(o.oct+dir,0,8);if(12*(n+1)+(PR.root|0)<=127)p1Set('oct',n)}",
    "else if(i===7){const n=o.oct+dir;if(p1OctOk(n,o))p1Set('oct',n)}")
rep("nx=clamp(o.oct+k,0,8);if(nx!==o.oct&&12*(nx+1)+(PR.root|0)<=127){",
    "nx=o.oct+k;if(p1OctOk(nx,o)){")
# the band
rep("""  if(fx.k==='up'||fx.k==='dn'){const s=fx.k==='up'?(x+y)/14:(14-x-y)/14,w=.24,f=-w+(1+2*w)*ms/fx.ms;return Math.max(0,1-Math.abs(s-f)/w)}""",
    """  if(fx.k==='up'||fx.k==='dn'){const s=fx.k==='up'?x+y:14-x-y,f=-1.5+17*ms/fx.ms,dd=Math.abs(s-f);return dd<.5?1:dd<1.5?.4:0}/* task P1W4: a band of 3 diagonal lines, the centre one brightest */""")
rep("const P1W={T:25,", "const P1W={T:14,")
rep("ms:k==='acc'?200:k==='sc'?260:230}", "ms:k==='acc'?200:k==='sc'?260:250}")
import re
m = re.search(r"try\{console\.info\('\[Push cue\]'.*?\*/", s)
assert m, 'console line'
s = s[:m.start()] + s[m.end():]
open(p, 'w', encoding='utf-8').write(s)
print('ok')
