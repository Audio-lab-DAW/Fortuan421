#!/usr/bin/env python3
"""Task DVA 4 (the user, 7 Dec 2026, 01:06: "a mix of 4 and 5 ... all the ticks on the bottom, but not the 4:2:1 ... much more smaller slices, where the text is much more readable"):
the Fractal title on the side bar as heavy italic letters cut into fine shifted slices, over a measuring scale. Ice blue, no glow.
Run from the repository root: python3 tools/edits/taskDVA4.py   (asserts unique anchors; re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task DVA 4' in s: sys.exit('already applied')

def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:90])
    s = s.replace(a, b)

def span(a, z, new):
    global s
    assert s.count(a) == 1, (s.count(a), a[:90]); assert s.count(z) == 1, (s.count(z), z[:90])
    i, j = s.index(a), s.index(z); assert i < j
    s = s[:i] + new + s[j:]

span("function crkMark(){", "function crkMarks(){", r"""function crkMark(){/* task DVA 4 (the user, 7 Dec 2026): heavy italic letters cut into five fine slices, every other one shifted a little (readable, no glow), over a measuring scale with a longer tick every fifth; ice blue (task DVA 2) */
  const W=124,c='#7fe7ff',n=5,y0=2.9,h=13.2/n;let cl='',tx='',tk='';
  for(let i=0;i<n;i++){cl+='<clipPath id="frws'+i+'"><rect x="0" y="'+(y0+i*h).toFixed(2)+'" width="'+W+'" height="'+(h-.45).toFixed(2)+'"/></clipPath>';
    tx+='<g clip-path="url(#frws'+i+')"><text x="'+(i%2?1.9:2.6)+'" y="15.6" font-family="Inter,-apple-system,system-ui,sans-serif" font-weight="900" font-style="italic" font-size="16.5" letter-spacing="2.3" fill="'+c+'">FRACTAL</text></g>'}
  for(let i=0;i<31;i++)tk+='M'+(2+i*4)+' 21.6v-'+(i%5?1.7:3.2);
  return '<svg class="frwm" viewBox="0 0 '+W+' 22" width="'+W+'" height="22" role="img" aria-label="Fractal"><defs>'+cl+'</defs>'+tx+'<path d="'+tk+'" stroke="'+c+'" stroke-width=".8" opacity=".55" fill="none"/></svg>'}
""")
rep("#fxin svg.frwm{display:block;height:22px;width:100px}", "#fxin svg.frwm{display:block;height:22px;width:124px}")
rep("#fxin .dev.du.ds>.devh>span.frwmh svg.frwm{position:absolute;left:50%;top:0;width:100px;height:22px;transform-origin:0 0;transform:rotate(-90deg) translate(-100px,-11px)}",
    "#fxin .dev.du.ds>.devh>span.frwmh svg.frwm{position:absolute;left:50%;top:0;width:124px;height:22px;transform-origin:0 0;transform:rotate(-90deg) translate(-124px,-11px)}")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
