#!/usr/bin/env python3
"""Task CPD 3 (the user, 6 Dec 2026, 22:42): Fractal's Draw keeps the drawing: a new stroke changes only the part it
covers, the rest stays; only Reset clears it. While drawing or dragging, the engine and the knobs are updated once per
frame (not on every pointer event), so drawing fast does not stutter. Needs task CPD 2 (v0.830).
Run on a fresh index.html: python3 tools/edits/cpd3_fractal_keepdraw.py index.html"""
import sys
path = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(path, encoding='utf-8').read()
if 'task CPD 3' in s:
    print('already applied'); sys.exit(0)
def rep(old, new):
    global s
    if s.count(old) != 1: raise SystemExit(f'anchor found {s.count(old)} times: {old[:90]!r}')
    s = s.replace(old, new)
rep("function crkFdEnc(pts,G){const a=pts[0][0],",
    "/* task CPD 3: base is the drawing before this stroke (levels 0..1, or null): outside the stroke it stays as it was */\nfunction crkFdEnc(pts,G,base){const a=pts[0][0],")
rep("let v=0;if(x>=a0&&x<=b0){let y;", "let v=base?Math.round(base[i]*100):0;if(x>=a0&&x<=b0){let y;")
rep("e.stopImmediatePropagation();e.preventDefault();pushUndo();const pts=[[x0,y0]];\n  const go=ev=>{",
    "e.stopImmediatePropagation();e.preventDefault();pushUndo();const pts=[[x0,y0]],base=h?null:crkFdA(o.fd);let raf=0;\n  /* task CPD 3: the engine, the knobs and the save once per frame */const flush=()=>{raf=0;if(push)push();try{paintAll(fxin)}catch(er){}changed(false)};\n  const go=ev=>{")
rep("pts.push([x,y]);o.fd=crkFdEnc(pts,G)}if(push)push();try{paintAll(fxin)}catch(er){}changed(false)};",
    "pts.push([x,y]);o.fd=crkFdEnc(pts,G,base)}if(!raf)raf=requestAnimationFrame(flush)};")
rep("removeEventListener('pointercancel',up,true);CRKDRAG.delete(owner);renderFx()};",
    "removeEventListener('pointercancel',up,true);if(raf){cancelAnimationFrame(raf);flush()}CRKDRAG.delete(owner);renderFx()};")
rep("const CRKPENH='Draw anything from left to right: you hear it as you draw. Draw again to change it';",
    "const CRKPENH='Draw left to right, over any part to change it';")
open(path, 'w', encoding='utf-8').write(s)
print('ok')
