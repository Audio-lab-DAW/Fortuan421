# task HVW (10 Dec, Ilja): in help view (tutorial mode) the areas drawn on the song view canvas (clips, ruler, sections, loudness map) were
# found by position alone, so a clip behind the Mixer or any other window still lit up and showed its tip. Now such an area counts only
# where the song view itself is the top thing under the pointer. Usage: python3 tools/edits/taskHVW.py index.html
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
R = [
 ("  for(const v of tutVirt())list.push(v);\n",
  "  for(const v of tutVirt())if(hvwSeen(v.r))list.push(v);\n"),
 ("/* areas that are drawn on canvas, so they have no element of their own */\nfunction tutVirt(){",
  "/* areas that are drawn on canvas, so they have no element of their own */\n"
  "/* task HVW: a canvas area counts only where the song view is the top thing (no window, sheet, menu or panel over it) */\n"
  "function hvwOk(h){return !!(h&&(h===arr||h.closest&&h.closest('#main')&&!h.closest('.fwin,.modal,.sheet,.pop,#ctxm,#hdrcol')))}\n"
  "function hvwSeen(r){for(const[a,b] of[[.5,.5],[.2,.5],[.8,.5],[.5,.2],[.5,.8]]){if(hvwOk(document.elementFromPoint(r.left+r.width*a,r.top+r.height*b)))return true}return false}\n"
  "function tutVirt(){"),
 ("let el=tutTarget(e.target);if(!el&&TUT.els){const v=TUT.els.find(a=>a.virt&&",
  "let el=tutTarget(e.target);if(!el&&TUT.els&&hvwOk(e.target)){const v=TUT.els.find(a=>a.virt&&"),
]
for a, b in R:
    if b in s: continue
    assert s.count(a) == 1, a[:50]
    s = s.replace(a, b)
open(F, 'w', encoding='utf-8').write(s); print('ok')
