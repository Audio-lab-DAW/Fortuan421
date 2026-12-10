# task TNT (10 Dec, Ilja): (1) the track headers get half the Dark tint, everything else keeps the full tint; (2) Frosting range wider:
# Light and Regular less blurry, Heavy unchanged. Usage: python3 tools/edits/taskTNT.py index.html
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
R = [
 # engine: panel option gain (brightness multiplier of the panel's picture, default 1)
 ("uniform float rad,band,amt,dpr,sq,lr,clr;", "uniform float rad,band,amt,dpr,sq,lr,clr,gn;"),
 ("c=mix(vec3(L),c,face.x)*face.y+face.z;c=mix(c,tint.rgb,tint.a);}' +", "c=mix(vec3(L),c,face.x)*face.y+face.z;c=mix(c,tint.rgb,tint.a);c*=gn;}' +"),
 ("        if (u.clr) { var t0 = t && p.clear > 0", "        if (u.gn) gl.uniform1f(u.gn, p.gain != null ? +p.gain : 1);   /* task TNT: panel option gain */\n        if (u.clr) { var t0 = t && p.clear > 0"),
 ("'clear', 'rimEdges'].forEach(function (k) {", "'clear', 'rimEdges', 'gain'].forEach(function (k) {"),
 # Frosting: Heavy stays 5 levels, Regular 4 -> 3, Light 3 -> 2 (no unblurred mix anywhere since GF 4, so all stay frosted)
 ("var BLUR = { light: 3, regular: 4, heavy: 5 };", "var BLUR = { light: 2, regular: 3, heavy: 5 };   /* task TNT (Ilja 10 Dec: wider range, Light and Regular less blurry) */\n  /* was */ void { light: 3, regular: 4, heavy: 5 };"),
 # blur flicker while moving a window: page copies near the window are kept painted and watched ahead (pre-rendered), a copy that was
 # not watched is repainted before a window reaches it, so the glass never shows a missing or stale copy for a few frames
 ("  for(const T of UVP.T){if(!T.R||!T.el)continue;if(!W.some(it=>glfOvl(it.R,T.R)))continue;T.hit=true;T.covT=now;uvPWatch(T);",
  "  for(const T of UVP.T){if(!T.R||!T.el)continue;if(!W.some(it=>glfOvl(tntGrow(it.R),T.R)))continue;T.hit=true;T.covT=now;uvPWatch(T);/* task TNT: also copies near a window (pre-rendered) */"),
 ("(play.on&&T.cv?UVP.dtPlay:UVP.dt)){T.want=true;if(!UVP.q)UVP.q=setTimeout(uvPRun,0)}if(!T.cv)continue;\n    const key='p:'+T.k;",
  "(play.on&&T.cv?UVP.dtPlay:UVP.dt)){T.want=true;if(!UVP.q)UVP.q=setTimeout(uvPRun,0)}if(!T.cv||!W.some(it=>glfOvl(it.R,T.R)))continue;\n    const key='p:'+T.k;"),
 ("function uvPWatch(T){if(T.mo)return;", "function uvPWatch(T){if(T.mo)return;if(T.cv)T.dirty=true;/* task TNT: not watched for a while, so it may be stale */"),
 ("function gxFr(){try{return{light:1,regular:1.8,heavy:3}[gleBlur()]||1}", "function gxFr(){try{return{light:.6,regular:1.2,heavy:3}/* task TNT, was 1, 1.8, 3 */[gleBlur()]||1}"),
]
for a, b in R:
    if b in s: continue
    assert s.count(a) == 1, a[:50]
    s = s.replace(a, b)
B = r"""/* task TNT: how far around a window page copies are kept ready (CSS px) */
function tntGrow(R){const m=TNT_M;return[R[0]-m,R[1]-m,R[2]+2*m,R[3]+2*m]}
const TNT_M=320;
/* ===== task TNT (10 Dec, Ilja: "have the tint 50% less tinted just for the tracks. All the rest can stay extra tinted") =====
   Dark tint darkens all glass with one brightness filter per glass canvas. The track headers' glass (docked panel 'hglass') is lifted inside
   the engine by (1 - tint/2) / (1 - tint), so after the filter it ends at half the tint. No extra drawing pass. */
function tntGain(){const v=Math.max(0,Math.min(90,+(UI.gDark??0)||0))/100;return v>0?(1-v/2)/(1-v):1}
function tntApply(){const g=GLE.g;if(!g||!g.hasPanel||!g.hasPanel('hglass'))return;const k=tntGain();if(TNT.k===k&&TNT.g===g)return;TNT.k=k;TNT.g=g;g.updatePanel('hglass',{gain:k})}
const TNT={k:null,g:null};
{const _s=gleSync;gleSync=function(){const r=_s.apply(this,arguments);try{if(GLE.g&&GLE.g.hasPanel('hglass')&&TNT.k!==tntGain())tntApply();else if(GLE.g!==TNT.g)tntApply()}catch(e){}return r}}
{const _d=mxgDk;mxgDk=function(){const r=_d.apply(this,arguments);try{TNT.k=null;tntApply()}catch(e){}return r}}
/* ===== end task TNT ===== */
"""
a = '/* ===== end task MXE ===== */\n'
if '/* ===== task TNT' not in s:
    assert s.count(a) == 1
    s = s.replace(a, a + B)
open(F, 'w', encoding='utf-8').write(s); print('ok')
