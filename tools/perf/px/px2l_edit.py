#!/usr/bin/env python3
"""Task PX 2l (layout): the header pans' stereo fan (the 80 ms live-fix loop that draws .w9pf behind each header pan dial) read
each pan's box AFTER writing the previous one (moving the dot scope's canvas, s1Mark's classes and attributes), so Chromium
laid out and restyled the page for every visible header, twice a tick: the biggest forced layout of the frame
(style_trace --why: 'FORCED layout ?:55533', 24.6 times and 20.6 ms a second, cloud 4k). Now all boxes are read first,
then every visible pan is drawn exactly as before (pxW9One = the loop's old body). Same pixels, same order of drawing.
NOT APPLIED (run 6 Dec 20:40 UTC): forced layout gone, but the same layout ran in the frame; page work a second
725 -> 698 and, reversed, 727 -> 700 ms (noise). Kept as a record. Switch: UI.pxW9=false = as before (interleaved). Re-runnable:  python3 tools/perf/px/px2l_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2l)' in s:
    print('already in'); sys.exit(0)
assert not re.search(r'(function|const|let|var) pxW9One\b', s), 'pxW9One already defined'
old_head = "const hr=H.getBoundingClientRect();\n for(const p of H.querySelectorAll('.lfpw')){const r=p.getBoundingClientRect();if(r.bottom<hr.top||r.top>hr.bottom||!r.width)continue;"
body = ("if(p.firstElementChild&&p.firstElementChild.classList.contains('ufsc'))p.append(p.firstElementChild);/* the dot scope's canvas after the dial, so the fan finds the dial */const N=NODES.get(p.dataset.id),el=p.firstElementChild;if(!el)continue;let F=p._w9f||(p._w9f=new Float32Array(40)),live=false;\n"
        "  if(N&&N.aL&&N.aR)live=s1Field(N.aL,N.aR,F);if(!live){for(let k=0;k<40;k++)F[k]*=.7;if(p._w9q>8)continue;p._w9q=(p._w9q|0)+1}else p._w9q=0;\n"
        "  w9PanDraw(p,F,'#d3e0ff',p._w9q>7?0:Math.pow(.62,p._w9q|0));s1Mark(p,el,live&&N?s1Bal(N.aL,N.aR):null)}}catch(e){}},80);")
old = old_head + body
assert s.count(old) == 1, 'the stereo fan loop changed (live fix "the stereo field fan behind the header pan dial")'
nbody = body[:-len("}}catch(e){}},80);")].replace('continue', 'return')
new = ("const hr=H.getBoundingClientRect();const two=UI.pxW9!==false,V=[];/* (task PX 2l) all boxes read first, then the writes */\n"
       " for(const p of H.querySelectorAll('.lfpw')){const r=p.getBoundingClientRect();if(r.bottom<hr.top||r.top>hr.bottom||!r.width)continue;if(two)V.push(p);else pxW9One(p)}\n"
       " for(const p of V)pxW9One(p)}catch(e){}},80);\n"
       "/* (task PX 2l) one header pan's stereo fan, the loop's old body unchanged (continue -> return); tools/perf/px/px2l_edit.py */\n"
       "function pxW9One(p){" + nbody + "}")
s = s.replace(old, new, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
