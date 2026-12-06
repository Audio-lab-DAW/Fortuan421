#!/usr/bin/env python3
"""Task PX 2h: the track header meters keep a fixed box (no Layerize every frame).
Before (PX 2g, style_trace --eval, cloud 4k): Chromium's 'Layerize' (its whole layer assignment, 8 to 13 ms each commit) ran every
frame because the header meters' bars (.vm i b, .tdm b) changed HEIGHT and their peak lines (u) changed BOTTOM and DISPLAY every frame:
a box whose bounds move makes Chromium redo the layer list; a box that keeps its bounds and only repaints takes the cheap path.
Now: the bar (b.pxm) and its peak line (u.pxm) cover the whole meter slot, always. What shows is painted inside that fixed box:
  - the bar: a background layer sized to the level (--pxh, the same half-pixel-step percentage as before) at the bottom, with the
    meter gradient's stops in px of the same --mh (140px for the device strip's meter), so every colour sits where it sat;
  - the veil (INM.veil, RMS): a second layer, the top --pxv px of the bar in INM.VEIL (was an inset box-shadow of the same size);
  - the level colour design (hfdCss.dyn): one colour for the bar (--pxg, was an inline background);
  - the peak line: a 1.5 px band at --pxp from the bottom, white, red when over (class ov), hidden with class pxo.
Same pixels, same timing (same writes on the same frames, as custom properties instead of height/bottom/display/box-shadow).
Switch: UI.pxMeter=false before the bars are built (or a reload) = as before.
Re-runnable:  python3 tools/perf/px/px2h_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2h)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxH', 'pxBg', 'pxMark', 'pxMCss', 'pxPk', 'PXM'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
EDITS = [
    # trackMeters: the bar's level (header bar and the device strip's bar of the selected track)
    ("const hs=ltMh(bars[ci],v);/* task LT H15 B3: half-pixel steps */if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;bars[ci].style.height=hs}",
     "const hs=ltMh(bars[ci],v);/* task LT H15 B3: half-pixel steps */if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;pxH(bars[ci],hs)/* task PX 2h */}"),
    ("const bb=tb.children[ci]&&tb.children[ci].firstChild;if(bb&&bb._h!==hs){bb._h=hs;bb.style.height=hs}if(bb)mPk(bb,db)",
     "const bb=tb.children[ci]&&tb.children[ci].firstChild;if(bb&&bb._h!==hs){bb._h=hs;pxH(bb,hs)}if(bb)mPk(bb,db)"),
    # the peak line
    ("if(u._b!==ps){u._b=ps;u.style.display=ps?'':'none';if(ps)u.style.bottom=ps;u.classList.toggle('ov',b._pv>=-.1)}}",
     "if(u._b!==ps){u._b=ps;if(b._pxm){pxPk(u,ps,b._pv>=-.1);return}/* task PX 2h */u.style.display=ps?'':'none';if(ps)u.style.bottom=ps;u.classList.toggle('ov',b._pv>=-.1)}}"),
    # the level colour design
    ("for(const b of hd.querySelectorAll('.vm b')){b.style.removeProperty('background');b._dc=null}",
     "for(const b of hd.querySelectorAll('.vm b')){pxBg(b,null);b._dc=null}"),
    ("if(b._dc!==c){b._dc=c;b.style.setProperty('background',c,'important')}}return r}}",
     "if(b._dc!==c){b._dc=c;pxBg(b,c)}}return r}}"),
]
for a, b in EDITS:
    assert s.count(a) == 1, 'anchor moved: ' + a[:80]
for need in ("veil(el,y){/* the veil is an inset shadow along the top of the bar itself",
             "const q=y>0?Math.round(y*2)/2:0,o=el._iv;if(q===o)return;if(o!=null&&q&&o&&Math.abs(q-o)<1.5&&FRN-(el._ivf||0)<3)return;el._iv=q;el._ivf=FRN;INM.n++;el.style.boxShadow=q?`inset 0 ${q}px 0 0 ${INM.VEIL}`:''},",
             "function lvStops(){", "function lvCss(){const k=mtrO().col;if(lvCss.k===k)return;lvCss.k=k;const stops=lvStops().map(([d,c])=>c+' '+(dbN(d)*100).toFixed(1)+'%')",
             "background-size:100% var(--mh,60px)!important;background-position:bottom!important;background-repeat:no-repeat!important}.tdm b{background-size:100% 140px!important}"):
    assert s.count(need) >= 1, 'anchor moved: ' + need[:60]
for a, b in EDITS:
    s = s.replace(a, b, 1)
a = "{const _r=window.requestAnimationFrame;window.requestAnimationFrame=function(cb){if(typeof cb==='function'&&!cb.name&&typeof LTP!=='undefined'&&LTP.rec){try{Object.defineProperty(cb,'name',{value:pxAnonTag(cb),configurable:true})}catch(e){}}return _r.call(window,cb)}}\n"
assert s.count(a) == 1, 'anchor: end of PX 2f'
blk = r"""/* ===== (task PX 2h) the track header meters keep a fixed box (see tools/perf/px/px2h_edit.py): their bars and peak lines no longer
   change height, bottom or display every frame (that made Chromium redo its layer assignment, 'Layerize', every frame); the level, the
   veil and the peak line are painted inside a box that covers the meter slot. Same pixels, same writes. UI.pxMeter=false = as before. ===== */
const PXM={k:null,st:null,n:0};
function pxMCss(){const k=(typeof lvCss!=='undefined'&&lvCss.k)+'|'+INM.VEIL;if(PXM.k===k&&PXM.st&&PXM.st.isConnected)return;PXM.k=k;
  const L=lvStops(),st=L.map(([d,c])=>c+' calc(var(--pxs) * '+((+(dbN(d)*100).toFixed(1))/100).toFixed(4)+')').join(','),last=L[L.length-1][1];
  /* the stops in px of the same height as before (--mh, 140px in the device strip), ending where the old gradient image ended */
  const css='.vm i b.pxm{--pxs:var(--mh,60px)}.tdm b.pxm{--pxs:140px}.vm i b.pxm,.tdm b.pxm{--pxg:linear-gradient(to top,'+st+','+last+' var(--pxs),transparent var(--pxs))}'+
   '.vm i b.pxm,.tdm i b.pxm,.tdm b.pxm{top:0!important;bottom:0!important;height:auto!important;box-shadow:none!important;background:linear-gradient(to bottom,'+INM.VEIL+' var(--pxv,0px),transparent var(--pxv,0px)) left bottom/100% var(--pxh,0%) no-repeat,var(--pxg) left bottom/100% var(--pxh,0%) no-repeat!important}'+
   '.vm i u.pxm,.tdm i u.pxm{--pxk:#fff;top:0!important;bottom:0!important;height:auto!important;display:block!important;background:linear-gradient(to top,transparent var(--pxp,0%),var(--pxk) var(--pxp,0%),var(--pxk) calc(var(--pxp,0%) + 1.5px),transparent calc(var(--pxp,0%) + 1.5px))!important}'+
   '.vm i u.pxm.ov,.tdm i u.pxm.ov{--pxk:#ff3b3b}.vm i u.pxm.pxo,.tdm i u.pxm.pxo{--pxk:transparent}';
  if(!PXM.st||!PXM.st.isConnected){PXM.st=document.createElement('style');PXM.st.id='pxMCss';document.head.appendChild(PXM.st)}PXM.st.textContent=css}
function pxMark(b){b._pxm=(typeof UI!=='undefined'&&UI.pxMeter===false)?0:1;if(!b._pxm)return;pxMCss();PXM.n++;const s=b.style;
  if(s.getPropertyValue('background')){s.removeProperty('background');if(b._dc)s.setProperty('--pxg','linear-gradient('+b._dc+','+b._dc+')')}
  if(s.boxShadow){s.boxShadow='';b._iv=null}if(b._h)s.setProperty('--pxh',b._h);s.removeProperty('height');b.classList.add('pxm')}
function pxH(b,h){if(b._pxm==null)pxMark(b);if(!b._pxm){b.style.height=h;return}pxMCss();b.style.setProperty('--pxh',h)}
function pxBg(b,c){if(b._pxm==null)pxMark(b);if(!b._pxm){if(c==null)b.style.removeProperty('background');else b.style.setProperty('background',c,'important');return}
  if(c==null)b.style.removeProperty('--pxg');else b.style.setProperty('--pxg','linear-gradient('+c+','+c+')')}
function pxPk(u,ps,ov){if(!u._pxm){u._pxm=1;u.style.removeProperty('bottom');u.style.removeProperty('display');u.classList.add('pxm')}
  if(ps)u.style.setProperty('--pxp',ps);u.classList.toggle('pxo',!ps);u.classList.toggle('ov',ov)}
{const _v=INM.veil;INM.veil=function(el,y){if(!el||!el._pxm)return _v.apply(this,arguments);/* the same steps as INM.veil, as a custom property */
  const q=y>0?Math.round(y*2)/2:0,o=el._iv;if(q===o)return;if(o!=null&&q&&o&&Math.abs(q-o)<1.5&&FRN-(el._ivf||0)<3)return;el._iv=q;el._ivf=FRN;INM.n++;
  if(q)el.style.setProperty('--pxv',q+'px');else el.style.removeProperty('--pxv')}}
{const _st=pxStat;pxStat=function(){const r=_st();r.meterBoxes=PXM.n;return r};PX_HOOKS.stat=pxStat}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
