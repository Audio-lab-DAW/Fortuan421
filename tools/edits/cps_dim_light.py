#!/usr/bin/env python3
"""task CPS (Ilja, 14 Dec 2026): the light under Arpeggiator, Scales and Chords a little dimmer (about 30% less):
data-lsp-pow=".7" on the lit controls of those tabs (seg buttons, Hold latch, style and octave buttons, rate keys).
Re-runnable: python3 tools/edits/cps_dim_light.py index.html tools/edits/ppv_block.js"""
import sys
for p in sys.argv[1:]:
  s=open(p).read()
  if 'task CPS dim' in s: print(p,'already');continue
  def rep(o,n):
    global s
    assert s.count(o)==1,(p,o[:60],s.count(o));s=s.replace(o,n)
  rep("""+(tip?' title="'+esc(tip)+'"':'')+'>'+esc(t)+'</button>').join('')+'</div>';""","""+(tip?' title="'+esc(tip)+'"':'')+(/^(vc|at|strip)$/.test(g)?'':' data-lsp-pow=".7"')+'>'+esc(t)+'</button>').join('')+'</div>';/* task CPS dim: a lit choice in the Arpeggiator, Scales and Chords tabs is a softer lamp (Ilja, 14 Dec) */""")
  rep("""class="p1pLatch" data-a="hold" title=""","""class="p1pLatch" data-lsp-pow=".7" data-a="hold" title=""")
  rep("""'<button type="button" data-v="'+v+'" title="'+esc(t)+'" aria-label="'+esc(t)+'">'+p1pStyIcon(v)""","""'<button type="button" data-lsp-pow=".7" data-v="'+v+'" title="'+esc(t)+'" aria-label="'+esc(t)+'">'+p1pStyIcon(v)""")
  rep("""'<button type="button" data-v="'+n+'" title="'+n+(n>1?' octaves':' octave')+'">'""","""'<button type="button" data-lsp-pow=".7" data-v="'+n+'" title="'+n+(n>1?' octaves':' octave')+'">'""")
  rep("""/^data-a="(scales|arp|accent|octdn|octup)"/.test(attr)?' data-lsp-pow=".6"':'')""","""/^data-a="(scales|arp|accent|octdn|octup)"/.test(attr)?' data-lsp-pow=".6"':/^data-v=/.test(attr)?' data-lsp-pow=".7"':'')""")
  open(p,'w').write(s);print(p,'ok')
