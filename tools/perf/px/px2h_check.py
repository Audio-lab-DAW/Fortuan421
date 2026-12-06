#!/usr/bin/env python3
"""Task PX 2h: the track header meters keep a fixed box. The bar, its veil and its peak line are painted inside a box that covers the
   meter slot (custom properties --pxh, --pxv, --pxp) instead of changing height, box-shadow, bottom and display. This test draws the
   same levels both ways on the same header meter and compares the pixels, checks that the boxes keep their size while playing, and
   that UI.pxMeter=false keeps the old way.
   Not a gate test (PX 2h is measured, not applied): run it on a copy with px2h_edit.py applied.
   python3 tools/perf/px/px2h_check.py [index.html] [out dir]   (first run: gradients differ by up to 7/255 in a few rows, Skia's gradient length)"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ui-tests', 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
SETUP = r"""(()=>{window.__tm=trackMeters;trackMeters=function(){};/* hold the meters still */
  const v=document.querySelector('#hdrin .hdr .vm');if(!v)return 'no meter';const I=v.querySelectorAll('i');if(I.length<2)return 'no bars';
  for(const i of I){let b=i.querySelector('b');if(!b){b=document.createElement('b');i.appendChild(b)}if(b._pxm==null)pxMark(b)}
  v.id='pxT';return 'ok'})()"""
def put(mode, h, veil, pk, ov=False, col=None):
    return r"""(()=>{const v=document.getElementById('pxT');for(const i of v.querySelectorAll('i')){const b=i.querySelector('b');let u=b._u;
      if(!u||!u.isConnected){u=b._u=document.createElement('u');i.appendChild(u);u._b=null}
      b.classList.toggle('pxm',%(nw)s);u.classList.toggle('pxm',%(nw)s);u.classList.remove('pxo');u.classList.toggle('ov',%(ov)s);
      for(const p of ['height','box-shadow','background','--pxh','--pxv','--pxg','bottom','display','--pxp'])b.style.removeProperty(p),u.style.removeProperty(p);
      const col=%(col)s;
      if(%(nw)s){b.style.setProperty('--pxh','%(h)s');if(%(veil)s)b.style.setProperty('--pxv','%(veil)spx');u.style.setProperty('--pxp','%(pk)s');if(col)b.style.setProperty('--pxg','linear-gradient('+col+','+col+')')}
      else{b.style.height='%(h)s';if(%(veil)s)b.style.boxShadow='inset 0 %(veil)spx 0 0 '+INM.VEIL;u.style.bottom='%(pk)s';if(col)b.style.setProperty('background',col,'important')}}return 1})()""" % dict(
        nw='true' if mode == 'new' else 'false', h=h, veil=veil, pk=pk, ov='true' if ov else 'false', col=json.dumps(col))
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxH==='function'&&typeof pxPk==='function'&&typeof pxBg==='function'"), 'the fixed-box meter functions are there')
    ok(R(SETUP) == 'ok', 'a header meter to draw on')
    el = pg.locator('#pxT')
    diffs = []
    for (h, veil, pk, ov, col) in [('62.5%', 6, '80.0%', False, None), ('97.5%', 0, '99.0%', True, None), ('20.0%', 3.5, '35.5%', False, '#e8d33a'), ('0.0%', 0, '1.0%', False, None)]:
        R(put('old', h, veil, pk, ov, col)); pg.wait_for_timeout(120); a = el.screenshot()
        R(put('new', h, veil, pk, ov, col)); pg.wait_for_timeout(120); c = el.screenshot()
        diffs.append(a == c)
        if a != c and len(sys.argv) > 2:
            open(os.path.join(sys.argv[2], 'px2h_old_%s.png' % h), 'wb').write(a); open(os.path.join(sys.argv[2], 'px2h_new_%s.png' % h), 'wb').write(c)
    ok(all(diffs), 'the same pixels both ways (level, veil, peak line, over, level colour)', diffs)
    R("(()=>{trackMeters=window.__tm;return 1})()")
    R("(()=>{if(!play.on)start();return 1})()"); pg.wait_for_timeout(2500)
    BX = "(()=>[...document.querySelectorAll('#hdrin .vm i b, #hdrin .vm i u')].slice(0,8).map(e=>e.offsetTop+','+e.offsetHeight).join('|'))()"
    MS = "(()=>[...document.querySelectorAll('#hdrin .vm i b')].map(b=>b.style.getPropertyValue('--pxh')).join('|'))()"
    b1, m1 = R(BX), R(MS); pg.wait_for_timeout(500); b2, m2 = R(BX), R(MS)
    ok(R("play.on") and b1 == b2 and m1 != m2, 'playing: the meters move, their boxes stay', (b1[:60], m1[:60]))
    ok(R("document.querySelectorAll('#hdrin .vm i b[style*=\"height\"]').length") == 0, 'no bar height written while playing')
    R("(()=>{stop();return 1})()")
    ok(R("(()=>{UI.pxMeter=false;const b=document.createElement('b');pxH(b,'50%');const r=b.style.height==='50%'&&!b.classList.contains('pxm');delete UI.pxMeter;return r})()"), 'UI.pxMeter=false: the old way')
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
