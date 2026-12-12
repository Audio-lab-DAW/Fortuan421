"""task SDL (12 Dec 2026, Ilja): the timing nudge row leaves the mixer strips; it is the Sample Delay device now.
Removes lane J's H29 mixer row (CSS, row, mount, renderMixer/changed/mxFit wrappers). Keeps the device panel's latency read-out."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
a=s.index("/* the row: ‹ number › and a thin centre-zero bar under it")
b=s.index("/* the channel strip's latency read-out (device panel) names the nudge too */")
assert a<b and b-a<20000
s=s[:a]+"/* task SDL (12 Dec 2026): the row on each mixer strip is gone (Ilja: frees mixer space and graphics); the nudge is the Sample Delay device (type 'sdly'). */\n"+s[b:]
# the mixer slots show the short names (one table, sdlShort)
old='<span class="sfn">${FXDEF[f.type].name}</span>'
assert s.count(old)==1
s=s.replace(old,'<span class="sfn">${esc(sdlFx(f.type))}</span>')
old="${logoSvg(t.inst.preset,12)}${esc(PRESETS[t.inst.preset]?PRESETS[t.inst.preset].name:'Instrument')}</div>"
assert s.count(old)==1
s=s.replace(old,"${logoSvg(t.inst.preset,12)}<span class=\"sfn\">${esc(sdlInst(t.inst.preset))}</span></div>")
open(p,'w',encoding='utf-8').write(s)
print('ok')
