"""task DVA 5 (Ilja, 7 Dec 2026): device hide/show motion without jitter.
Run: python3 tools/edits/taskDVA5.py index.html  (idempotent; re-run on a fresh main)."""
import sys
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
if 'task DVA 5' in s:
    print('already in'); sys.exit(0)
def rep(a, b):
    global s
    assert s.count(a) == 1, ('anchor count', s.count(a), a[:80])
    s = s.replace(a, b)

# 1. the comment and the settle step before the new places are measured
rep("""   - 50 ms slower (the glide 200 ms), and the controls leave in 130 ms, like they come. ===== */""",
"""   - 50 ms slower (the glide 200 ms), and the controls leave in 130 ms, like they come.
   task DVA 5 (Ilja, 7 Dec 2026: "when you press the parameter button ... it still glitches out ... each half should be like one ... when you collapse a device,
   the other devices jitter back and forth"): measured frame by frame, the devices after the one that changes showed the new layout for a frame while the old
   parts were still fading out, then jumped back and glided (the fade adds a class to the device row, a watcher repaints the device parts on the next frame and
   the new state was already set). Now:
   - nothing repaints the device parts while the leaving parts fade (the repaint waits for the panel to be built, which happens right after);
   - the dial columns are widened BEFORE the new places are measured (they were widened a frame after the glide started, so everything moved a second time);
   - while the panel is built for the glide, the dials are fitted for real instead of from the remembered fit (a remembered fit could be another one,
     e.g. 8 dials in a row instead of 3 x 3, put right about a second later: the controls changed size after the glide had ended);
   - the controls' old slide-in (it grew the panel from zero width, so the device first got narrower, then wider, a new layout every frame) does not run
     under the glide any more;
   - while the panel is built for the glide, the dials are fitted for real instead of from the remembered fit (that could be another one, e.g. 8 dials
     in a row instead of 3 x 3, put right about a second later: the controls changed size after the glide had ended);
   - a part that comes back is not slid on its own any more: each half is one piece, the moving side carries it and it only fades in;
   - a device that gets wider opens like a drawer at the speed of the devices after it (its frame used to jump to the new width at once);
   - folding a device to its side bar and opening it again glides the same way. ===== */""")

# 2. settle widths before measuring
rep("""function dvaMove(F,before,fk){const L=[...fxin.querySelectorAll(':scope>.dev')];if(L.length!==F.n){dvaEnd();return}const D=L[F.i];try{if(D.querySelector(':scope>.devb>.dvrail'))dvRail(D)}catch(e){}""",
"""function dvaMove(F,before,fk){const L=[...fxin.querySelectorAll(':scope>.dev')];if(L.length!==F.n){dvaEnd();return}const D=L[F.i];try{lfKnFit()}catch(e){}try{if(D.querySelector(':scope>.devb>.dvrail'))dvRail(D)}catch(e){}""")

# 3. parts that come back only fade (the moving side carries them)
rep("""    else if(k[0]!=='d'){const s=k[0]==='b'&&e.matches(DVA.KN)?1:-1;DVA.an.push(e.animate({opacity:[0,1],translate:[(s*14)+'px 0px','0px 0px']},o));n++}}""",
"""    else if(k[0]!=='d'){DVA.an.push(e.animate({opacity:[0,0,1]},o));n++}}""")

# 4. wider: the frame opens like a drawer with the devices after it
rep("""    fxin.insertBefore(g,D);DVA.gh=g;DVA.an.push(g.animate({scale:['1 1',(8/(b0.w-a0.w+8)).toFixed(4)+' 1']},o));n++}""",
"""    fxin.insertBefore(g,D);DVA.gh=g;DVA.an.push(g.animate({scale:['1 1',(8/(b0.w-a0.w+8)).toFixed(4)+' 1']},o));n++}
  else if(b0&&a0&&a0.w>b0.w+1&&CSS.supports('clip-path','inset(0 1px 0 0 round 1px)')){const rr=getComputedStyle(D).borderTopRightRadius||'0px';
    DVA.an.push(D.animate({clipPath:['inset(-40px '+(a0.w-b0.w).toFixed(1)+'px -40px -40px round '+rr+')','inset(-40px 0px -40px -40px round '+rr+')']},o));n++}""")

# 5. no repaint of the device parts while the leaving parts fade
rep("""{const _a=lfFoldApply;lfFoldApply=function(o){const a=()=>_a.call(this,o);try{return dvaRun(o,a)}catch(e){console.error('AudioLab device motion',e);return a()}}}""",
"""{const _a=lfFoldApply;lfFoldApply=function(o){const a=()=>_a.call(this,o);try{return dvaRun(o,a)}catch(e){console.error('AudioLab device motion',e);return a()}}}
{const _p=lfFoldPaint;lfFoldPaint=function(){if(DVA.pend)return;return _p.apply(this,arguments)}}/* task DVA 5: the panel is painted once, when it is built after the fade */""")

# 6. the old slide-in of the controls (max-width from 0, a new layout every frame) and the remembered dial fit do not run under the glide
rep("""  const go=anim=>{dvaStop();const r=apply();if(anim)""",
"""  const go=anim=>{dvaStop();let r;DVA.mv=anim?1:0;try{r=apply()}finally{DVA.mv=0}if(anim)""")
rep("""{const _p=lfFoldPaint;lfFoldPaint=function(){if(DVA.pend)return;return _p.apply(this,arguments)}}""",
"""{const _p=lfFoldPaint;lfFoldPaint=function(){if(DVA.pend)return;return _p.apply(this,arguments)}}
{const _d=lfDuIn;lfDuIn=function(S){if(DVA.mv)return;return _d.apply(this,arguments)}}
{const _o=ltDuOn;ltDuOn=function(){try{if(DVA.mv)return false}catch(e){}return _o()}}/* the dials are fitted for real while the panel is built for the glide */""")

open(P, 'w', encoding='utf-8').write(s)
print('ok')
