#!/usr/bin/env python3
"""Task PA 3: the end of the arrangement's full draw (drawArr) placed the track header column, its glass and its caption on
every frame: three document queries ($('#hdrcol'), $('#hglass'), $('#hdrcol .cap'), a selector match each) and one inside
the headers ('.mhdr'), then about fifteen inline style writes, almost all with the value they already had (a write parses
the CSS text again even when nothing changes). Now the elements are kept (paDomQ: checked to be still in place, looked up
again when not, and every 120 frames anyway) and a style is written only when its value changed (paSet: compares with what
it wrote last AND with what the element holds now, so a write by any other code is never hidden). Same values, same order.
Re-runnable:  python3 tools/perf/pa/pa3.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 3)' in s:
    print('already in'); sys.exit(0)
for nm in ('paDomQ', 'paSet', 'PAQ'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'

# 1. the helpers, right before PA 2's paDockH
a = "const PADH={T:null,B:null,t:0,b:0,ok:0,f:-1,n:0,re:0};\n"
assert s.count(a) == 1, 'anchor PADH'
s = s.replace(a, a +
  "/* (task PA 3) kept elements and unchanged style writes skipped, for the arrangement's per-frame placing of the header column.\n"
  "   paDomQ(root,sel): root.querySelector(sel), kept while the element is still inside root (looked up again every 120 frames anyway).\n"
  "   paSet(el,prop,v): el.style.setProperty(prop,v) unless it holds exactly what was written last (what it read back then, now). */\n"
  "const PAQ=new Map();\n"
  "function paDomQ(root,sel){const k=sel,o=PAQ.get(k);if(o&&o.r===root&&o.e&&o.e.isConnected&&FRN-o.f<120&&(root===document||root.contains(o.e)))return o.e;\n"
  "  const e=root===document&&sel[0]==='#'&&!/[ .\\[:>]/.test(sel.slice(1))?document.getElementById(sel.slice(1)):root.querySelector(sel);PAQ.set(k,{r:root,e,f:FRN});return e}\n"
  "function paSet(el,prop,v){const st=el.style,m=el.__paS||(el.__paS={}),o=m[prop];if(o&&o[0]===v&&st.getPropertyValue(prop)===o[1])return;st.setProperty(prop,v);m[prop]=[v,st.getPropertyValue(prop)]}\n", 1)

# 2. lane A's drawArr tail (the header column, its glass and caption, the headers' variables)
REP = [
 ("const hc=$('#hdrcol');hc.style.top=TY+'px';", "const hc=paDomQ(document,'#hdrcol');paSet(hc,'top',TY+'px');/* task PA 3 */"),
 (",gl=$('#hglass'),cp=$('#hdrcol .cap');gl.style.top=gt+'px';gl.style.height=Math.max(0,gb-gt)+'px';gl.style.display=gb-gt>1?'':'none';",
  ",gl=paDomQ(document,'#hglass'),cp=paDomQ(hc,'.cap');paSet(gl,'top',gt+'px');paSet(gl,'height',Math.max(0,gb-gt)+'px');paSet(gl,'display',gb-gt>1?'':'none');"),
 ("cp.style.top=top0+'px';const hid=top0+capH<=0;cp.style.display=hid?'none':'';cp.style.clipPath=top0<0?`inset(${-top0}px 0 0 0)`:''}",
  "paSet(cp,'top',top0+'px');const hid=top0+capH<=0;paSet(cp,'display',hid?'none':'');paSet(cp,'clip-path',top0<0?`inset(${-top0}px 0 0 0)`:'')}"),
 ("hdrin.style.transform=`translate3d(0,${(-Math.round(V.y*dp)/dp).toFixed(3)}px,0)`}",
  "paSet(hdrin,'transform',`translate3d(0,${(-Math.round(V.y*dp)/dp).toFixed(3)}px,0)`)}"),
 ("hdrin.style.setProperty('--th',V.th+'px');{const m=mshOf();hdrin.style.setProperty('--msh',m+'px');{const mh=hdrin.querySelector('.mhdr');if(mh)mh.style.top=(TOTH+MSY0)+'px'}",
  "paSet(hdrin,'--th',V.th+'px');{const m=mshOf();paSet(hdrin,'--msh',m+'px');{const mh=paDomQ(hdrin,'.mhdr');if(mh)paSet(mh,'top',(TOTH+MSY0)+'px')}"),
 ("hdrin.style.setProperty('--lh',LH+'px');hdrin.style.setProperty('--mh',Math.max(4,V.th-7)+'px');",
  "paSet(hdrin,'--lh',LH+'px');paSet(hdrin,'--mh',Math.max(4,V.th-7)+'px');"),
]
for old, new in REP:
    assert s.count(old) == 1, 'anchor: ' + old[:60]
    s = s.replace(old, new, 1)
open(f, 'w', encoding='utf-8').write(s)
print('PA 3 in')
