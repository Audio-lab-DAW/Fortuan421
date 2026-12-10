# task MXG: Mixer frost follows Transparency + Frosting, no forced layout per redraw, Glass dark tint slider. Usage: python3 tools/edits/taskMXG.py index.html
import sys, os
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
B = open(os.path.join(os.path.dirname(__file__), 'taskMXG_block.js'), encoding='utf-8').read()
if '/* ===== task MXG' not in s:
    a = 'if(!pr3FrRaf)pr3FrRaf=requestAnimationFrame(pr3FrLoop);\n'
    assert s.count(a) == 1, 'anchor'
    s = s.replace(a, a + B.rstrip('\n') + '\n')
card = '<div class="gcard ge">'
if 'id="setGDark"' not in s:
    assert s.count(card) == 1, 'card'
    new = ('<div class="gcard gdk"><span class="gic"><svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="8"/><path d="M12 4a8 8 0 0 1 0 16z" fill="currentColor" opacity=".5"/></svg></span>'
           '<div class="gbd"><b>Dark tint</b><small>Darkens the frosted glass, the shapes behind stay visible</small><div class="row trow"><span>None</span><input type="range" id="setGDark" min="0" max="90" step="1" aria-label="Dark tint"><span>Dark</span><output id="setGDarkO"></output></div></div></div>')
    s = s.replace(card, new + card)
reg = '{"id":"glassTrans",'
if '"id":"glassDark"' not in s:
    i = s.index(reg); j = s.index('\n', i)
    s = s[:j+1] + '{"id":"glassDark","l":"Glass dark tint","pg":"glass","b":"Glass","sc":"app","k":"UI.gDark","c":"#setGDark","t":"range","d":"0","w":"glass dark tint darker shade frosting","own":"glass"},\n' + s[j+1:]
open(F, 'w', encoding='utf-8').write(s)
print('ok')
