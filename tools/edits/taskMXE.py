# task MXE: the Mixer back on the glass engine (same as Settings), every frame. Usage: python3 tools/edits/taskMXE.py index.html
import sys, os
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
B = open(os.path.join(os.path.dirname(__file__), 'taskMXE_block.js'), encoding='utf-8').read()
if '/* ===== task MXE' not in s:
    a = '/* ===== end task MXG ===== */\n'
    assert s.count(a) == 1, 'anchor'
    s = s.replace(a, a + B.rstrip('\n') + '\n')
a = "over:'flats',clear:uvPClr(it.k)};\n      if(L.ids.has(it.id))g.updatePanel(it.id,d);"
if 'MXE_HOOKS.panel' not in s:
    assert s.count(a) == 1, 'glf anchor'
    s = s.replace(a, "over:'flats',clear:uvPClr(it.k)};try{if(window.MXE_HOOKS&&MXE_HOOKS.panel)MXE_HOOKS.panel(it,d)}catch(e){}/* task MXE */\n      if(L.ids.has(it.id))g.updatePanel(it.id,d);")
# engine: panel option rimEdges (which edges carry the rim light; default all), so two touching panels can read as one piece
R1 = ("uniform vec4 rc,tint,rimp,ed;", "uniform vec4 rc,tint,rimp,ed,rk;")
R2 = ("'float rim=1.-smoothstep(0.,rimp.x,-d);c+=rim*(rimp.y+rimp.z*lit);' +", "'float rim=1.-smoothstep(0.,rimp.x,-d);{vec2 dq=hb-abs(l);rim*=dq.y<dq.x?(l.y<0.?rk.x:rk.z):(l.x<0.?rk.w:rk.y);}c+=rim*(rimp.y+rimp.z*lit);' +")
R3 = ("gl.uniform1f(u.sq, p.sq); m = p.em; gl.uniform4f(u.ed, m & 1, m >> 1 & 1, m >> 2 & 1, m >> 3 & 1);", "gl.uniform1f(u.sq, p.sq); m = p.em; gl.uniform4f(u.ed, m & 1, m >> 1 & 1, m >> 2 & 1, m >> 3 & 1);\n        /* task MXE: rimEdges = which edges carry the rim light (letters t r b l; default all) */\n        if (u.rk) { var rE = p.rimEdges == null ? 'trbl' : String(p.rimEdges); gl.uniform4f(u.rk, rE.indexOf('t') >= 0 ? 1 : 0, rE.indexOf('r') >= 0 ? 1 : 0, rE.indexOf('b') >= 0 ? 1 : 0, rE.indexOf('l') >= 0 ? 1 : 0); }")
R4 = ("'lensX', 'lensY', 'clear'].forEach(function (k) {", "'lensX', 'lensY', 'clear', 'rimEdges'].forEach(function (k) {")
for a, b in (R1, R2, R3, R4):
    if b not in s:
        assert s.count(a) == 1, a[:40]
        s = s.replace(a, b)
open(F, 'w', encoding='utf-8').write(s); print('ok')
