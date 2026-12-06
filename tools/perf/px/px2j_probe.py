#!/usr/bin/env python3
"""Task PX 2j: which ways of moving a meter keep Chromium off its 'Layerize' path, and which parts of the playing frame trigger it.
Runs tools/perf/layerize_bisect.py with the experiment sets of run 13 (cloud, 4k playing, Settings + devices open, on a copy of
index.html with tools/perf/px/px2h_edit.py applied). Each set prints Commit / Layerize / Paint / style as ms a second = ms each x a second.

  python3 tools/perf/px/px2j_probe.py meters  --index /tmp/h.html   # the mixer's fader meters: clip-path vs other mechanisms
  python3 tools/perf/px/px2j_probe.py knockin --index /tmp/h.html   # mixer closed: one part of the playing frame at a time
  python3 tools/perf/px/px2j_probe.py knockout --index /tmp/h.html  # mixer closed: the full frame minus groups of parts

Results of run 13 (6 Dec 2026, ms a commit, cloud): see docs/perf/plan.md (PX 2j). In short: only PAINT-ONLY changes (a custom
property inside a background of a box that keeps its bounds, as px2h does) avoid Layerize. Composited transforms (a wrapper moved
by translate or scale with the bar counter-moved, peak lines on their own layers) and layout changes inside a fixed box (border
widths) make it WORSE (16 to 25 ms a commit against 8), because every extra layer makes the layer list longer and it is still redone."""
import argparse, os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
BIS = os.path.join(HERE, '..', 'layerize_bisect.py')
CSS = lambda t: "{const st=document.createElement('style');st.textContent='%s';document.head.appendChild(st)};" % t
NEUT_U, NEUT_S = CSS('.fm u{clip-path:none!important}'), CSS('.fm s{display:none!important}')
MIX = "frame0=function(now){FRN++;trackMeters(.008);drawMixer()};"
SETS = {
 'meters': (MIX, {
   'base': '0',
   'neut': NEUT_U + NEUT_S,
   # a wrapper (overflow hidden) moved by a composited translate, the bar counter-moved
   'wrapT': NEUT_U + NEUT_S + CSS('.pxw{display:block;flex:none;height:100%;overflow:hidden;will-change:transform}.fm .pxw u{will-change:transform}') +
     "{const W=[];for(const u of document.querySelectorAll('#mixWin .fm u')){const w=document.createElement('span');w.className='pxw';u.parentElement.insertBefore(w,u);w.appendChild(u);W.push([w,u])}"
     "const t=()=>{for(const[w,u] of W){const c=(Math.random()*100).toFixed(1);w.style.transform='translateY('+c+'%)';u.style.setProperty('transform','translateY(-'+c+'%)','important')}requestAnimationFrame(t)};t()};",
   # peak lines on their own layers, moved by translate
   'sComp': NEUT_U + CSS('.fm s{bottom:0!important;display:block!important;will-change:transform}') +
     "{const t=()=>{for(const s of document.querySelectorAll('#mixWin .fm s'))s.style.transform='translateY(-'+(Math.random()*300).toFixed(1)+'px)';requestAnimationFrame(t)};t()};",
   # the cut as a transparent top border of a fixed box (layout inside the box, bounds unchanged)
   'border': NEUT_S + CSS('.fm u{clip-path:none!important;box-sizing:border-box!important;border-top:0 solid transparent;background-clip:padding-box!important;background-origin:border-box!important}') +
     "{const U=[...document.querySelectorAll('#mixWin .fm u')];const t=()=>{for(const u of U)u.style.borderTopWidth=(Math.random()*200).toFixed(1)+'px';requestAnimationFrame(t)};t()};",
   # the cut as a custom property inside the background (paint only): the px2h way
   'paint': NEUT_S + CSS('.fm u{clip-path:none!important;background:linear-gradient(to bottom,transparent var(--pxc,0%),#3ecf8e var(--pxc,0%))!important}') +
     "{const U=[...document.querySelectorAll('#mixWin .fm u')];const t=()=>{for(const u of U)u.style.setProperty('--pxc',(Math.random()*100).toFixed(1)+'%');requestAnimationFrame(t)};t()};",
   # the cut as a custom property inside a mask image (keeps any design's background)
   'mask': NEUT_S + CSS('.fm u{clip-path:none!important;-webkit-mask-image:linear-gradient(to bottom,transparent var(--pxc,0%),#000 var(--pxc,0%))!important;mask-image:linear-gradient(to bottom,transparent var(--pxc,0%),#000 var(--pxc,0%))!important}') +
     "{const U=[...document.querySelectorAll('#mixWin .fm u')];const t=()=>{for(const u of U)u.style.setProperty('--pxc',(Math.random()*100).toFixed(1)+'%');requestAnimationFrame(t)};t()};",
   # peak lines: a fixed full-height box with the line painted at a custom property (the px2h way)
   'sPaint': NEUT_U + CSS('.fm s{top:-4px!important;bottom:0!important;height:auto!important;display:block!important;background:linear-gradient(to top,transparent var(--pxp,0%),#fff var(--pxp,0%),#fff calc(var(--pxp,0%) + 1.5px),transparent calc(var(--pxp,0%) + 1.5px))!important}') +
     "{const t=()=>{for(const s of document.querySelectorAll('#mixWin .fm s'))s.style.setProperty('--pxp',(Math.random()*100).toFixed(1)+'%');requestAnimationFrame(t)};t()};",
 }),
 'knockin': ("document.getElementById('mixWin').hidden=true;", {
   'all': '0', 'floor': 'frame0=function(now){FRN++};',
   'clk': 'frame0=function(now){FRN++;paTick(now);refSync(false);clockTick(now)};',
   'rd': "frame0=function(now){FRN++;const b=curDisp();ltTx($('#posBars'),barsStr(b));ltTx($('#posTime'),stClk(secOf(b)));dsT1Tick(b)};",
   'arrd': 'frame0=function(now){FRN++;drawArr(true);drawMap(true);drawPR()};',
   'glow': 'frame0=function(now){FRN++;patNow();playGlow()};',
   'atom': 'frame0=function(now){FRN++;drawAtom(performance.now());hxTick()};',
   'mtr': 'frame0=function(now){FRN++;meters(.008);trackMeters(.008);miniMeter()};',
   'viz': 'frame0=function(now){FRN++;drawViz();drawKick();drawPads();drawIV();drawIBLive();drawGridLink()};',
 }),
}
A = 'UI.follow=false;'
B = 'meters=function(){};trackMeters=function(){};miniMeter=function(){};'
C = 'drawViz=function(){};drawKick=function(){};drawPads=function(){};drawIV=function(){};drawIBLive=function(){};drawGridLink=function(){};'
D = 'drawArr=function(){};drawMap=function(){};drawPR=function(){};'
E = 'playGlow=function(){};patNow=function(){};drawAtom=function(){};hxTick=function(){};dsT1Tick=function(){};ltTx=function(){};'
N = 'function(){}'
# everything of the playing frame stubbed except clockTick (the playhead moves) and drawArr/drawMap/drawPR: the 'onlyClk' set of run 13
ONLY = ("document.getElementById('mixWin').hidden=true;UI.follow=false;" + ''.join('%s=%s;' % (f, N) for f in (
    'meters trackMeters miniMeter drawViz drawKick drawPads drawIV drawIBLive drawGridLink playGlow patNow drawAtom hxTick dsT1Tick ltTx '
    'paTick refSync locSecs vnWinDraw').split()))
DIV = "const d=document.createElement('div');d.style.cssText='position:fixed;left:0;top:300px;width:3px;height:600px;background:#fff;z-index:5;pointer-events:none';document.body.appendChild(d);"
SETS['playhead'] = (ONLY, {
   'both': '0', 'phlOff': 'PHL.on=false;', 'noFlag': 'tmFlag=%s;' % N, 'phlOffNoFlag': 'PHL.on=false;tmFlag=%s;' % N,
   'wcPhNoFlag': CSS('#arrPhC,#arrPhJ{will-change:transform}') + 'tmFlag=%s;' % N,
   # with both off: a line moved by a compositor animation (no style writes) vs by a transform written every frame
   'waapi': 'PHL.on=false;tmFlag=%s;{%sd.animate([{transform:\'translateX(0px)\'},{transform:\'translateX(3000px)\'}],{duration:10000,iterations:Infinity})};' % (N, DIV),
   'mainT': 'PHL.on=false;tmFlag=%s;{%sd.style.willChange=\'transform\';const t=()=>{d.style.transform=\'translateX(\'+(performance.now()%%10000*.3).toFixed(1)+\'px)\';requestAnimationFrame(t)};t()};' % (N, DIV),
})
SETS['knockout'] = ("document.getElementById('mixWin').hidden=true;", {'A': A, 'AB': A + B, 'AC': A + C, 'ABC': A + B + C, 'ABCE': A + B + C + E, 'BCDE': B + C + D + E})

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('set', choices=sorted(SETS)); ap.add_argument('--index', required=True); ap.add_argument('--only', nargs='*')
    a = ap.parse_args(); pre, ex = SETS[a.set]
    names = a.only or list(ex)
    subprocess.run([sys.executable, BIS, '--index', a.index, '--pre', pre] + ['%s=%s' % (n, ex[n]) for n in names])

if __name__ == '__main__':
    main()
