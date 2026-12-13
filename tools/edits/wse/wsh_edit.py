# for: task WSH (stage 3 of the stretching engine: Complex High, Ilja 13 Dec 2026). Run after wse_edit.py; re-runnable.
# Swaps in the rebuilt core (wse.js from wse.cpp + wse_high.h: Light/Normal sample-identical, new export _wseRenderHigh) and adds
# the High quality chip: c.warp.q 'h', render key '|qh', marked heavy (3 bars) with its expected wait.
import sys, os, re
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
D = os.path.dirname(os.path.abspath(__file__))
s = open(P, encoding='utf-8').read()
if "M._wseRenderHigh" in s:
    print('already applied'); sys.exit(0)
def rep(old, new, n=1):
    global s
    c = s.count(old)
    assert c == n, (c, old[:120])
    s = s.replace(old, new)

core = open(os.path.join(D, 'wse.js'), encoding='utf-8').read()
assert '</script' not in core.lower() and '<!--' not in core and '_wseRenderHigh' in core
# 1. the core: everything between the #wseCore comment and </script>
m = re.search(r'(<script type="text/plain" id="wseCore">/\*.*?\*/\n)(.*?)(\n</script>)', s, re.S)
assert m and 'WSEMod' in m.group(2)
head = m.group(1).replace(' from tools/edits/wse/wse.cpp */', ' from tools/edits/wse/wse.cpp (+ wse_high.h, Complex High: our own code) */')
s = s[:m.start()] + head + core + m.group(3) + s[m.end():]

# 2. page side
rep("rate:{cx:.024,cxl:.016,", "rate:{cx:.024,cxl:.016,cxh:.034,")
rep("return w&&w.mode==='cx'?(w.q==='l'?'|ql':'')+", "return w&&w.mode==='cx'?(w.q==='l'?'|ql':w.q==='h'?'|qh':'')+")
rep("m==='cx'?'Complex'+(q==='l'?' Light':''):'Smooth'", "m==='cx'?'Complex'+(q==='l'?' Light':q==='h'?' High':''):'Smooth'")
rep("return m==='cx'?(q==='l'?'cxl':'cx'):(m||'')", "return m==='cx'?(q==='l'?'cxl':q==='h'?'cxh':'cx'):(m||'')")
# High is always shown as heavy (3 bars), whatever the measured speed
rep("const r=WSE.rate[wseRk(m,q)]||.01,n=r<.012?1:r<.04?2:3,", "const r=WSE.rate[wseRk(m,q)]||.01,n=m==='cx'&&q==='h'?3:r<.012?1:r<.04?2:3,")
rep("if(w.q!=='l')delete w.q;toast('Complex'+(w.q==='l'?' Light':'')+': keeps the pitch and the sound of voices, chords and full mixes. '",
    "if(w.q!=='l'&&w.q!=='h')delete w.q;toast('Complex'+(w.q==='l'?' Light':w.q==='h'?' High':'')+(w.q==='h'?': heavy render; every attack stays sharp and a busy bass line keeps its punch when slowed down. ':': keeps the pitch and the sound of voices, chords and full mixes. ')")
rep("{chips:[['Light','l'],['Normal','']].map(([n,q])=>{const r=WSE.rate[q?'cxl':'cx'],x=d*r;return{label:n+(d?' · '+(x<1?'<1':Math.round(x))+' s':''),on:(w.q||'')===q,tip:n+': '+wseCost('cx',q,d),",
    "{chips:[['Light','l'],['Normal',''],['High','h']].map(([n,q])=>{const r=WSE.rate[wseRk('cx',q)],x=d*r;return{label:n+(d?' · '+(x<1?'<1':Math.round(x))+' s':''),on:(w.q||'')===q,tip:n+': '+(q==='h'?'heavy. Every attack stays sharp and a busy bass line (drums with bass, psy, techno) keeps its punch when slowed down. ':'')+wseCost('cx',q,d),")
# 3. worker side
rep("return wseCx(M,d.chs,d.sr,d.pts,0,0,true,d.q==='l')}", "return wseCx(M,d.chs,d.sr,d.pts,0,0,true,d.q==='l'?1:d.q==='h'?2:0)}")
rep("M._wseRender(ip,C,N,stride,op,outN,mp,pts.length,st||0,fm||0,fk&&sh?1:0,cheap?1:0,sr);",
    "if(cheap===2&&!sh&&M._wseRenderHigh)M._wseRenderHigh(ip,C,N,stride,op,outN,mp,pts.length,sr);else M._wseRender(ip,C,N,stride,op,outN,mp,pts.length,st||0,fm||0,fk&&sh?1:0,cheap===2?0:cheap?1:0,sr);")
# 4. the block comment
rep("   Quality: Light (cheaper preset) or Normal.", "   Quality: Light (cheaper preset), Normal or High (task WSH, tools/edits/wse/wse_high.h: attacks kept at speed 1 where slowed down,\n   a busy bass line under 400 Hz stretched in the time domain; about 1.7x Normal's render time).")
open(P, 'w', encoding='utf-8').write(s)
print('ok')
