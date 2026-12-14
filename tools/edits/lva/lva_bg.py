#!/usr/bin/env python3
"""Task LVA: pick the axolotl picture behind the assistant chat. python3 tools/edits/lva/lva_bg.py A   (A to F, see bg/opts.json; Ilja's pick is C, which the block moves down to the D view once the chat has messages),
then python3 tools/edits/lva/lva_edit.py. The pictures are baked by bg/bake.py from the water render (grey, see-through baked in)."""
import os, sys, json, base64, re
D = os.path.dirname(os.path.abspath(__file__)); k = (sys.argv[1] if len(sys.argv) > 1 else 'A').upper()
O = json.load(open(os.path.join(D, 'bg', 'opts.json')))[k]
uri = 'data:image/webp;base64,' + base64.b64encode(open(os.path.join(D, 'bg', k + '.webp'), 'rb').read()).decode()
p = os.path.join(D, 'lva_block.js'); s = open(p, encoding='utf8').read()
s, n = re.subn(r"const LVA_AX='[^']*'", lambda m: "const LVA_AX='" + uri + "'", s); assert n == 1
css = "  '#aip .aiax{position:absolute;%s;width:%dpx;height:%dpx;background:url('+LVA_AX+') no-repeat 0 0/100%% 100%%;pointer-events:none;z-index:0;transform-origin:50%% 52%%;transition:transform 3.2s cubic-bezier(.33,0,.2,1)}'+/* picture %s */\n" % (O['css'], O['w'], O['h'], k)
s, n = re.subn(r"  '#aip \.aiax\{position:absolute;[^\n]*\n", lambda m: css, s); assert n == 1
open(p, 'w', encoding='utf8').write(s); print('picture', k, O['title'])
