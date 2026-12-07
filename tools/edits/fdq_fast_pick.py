"""Fast fader and meter design pick (7 Dec 2026, the user: "when you have music playing in the background and you change the
fader meter design, it does skip a bit"). Re-runnable: inserts the fdq block after the lfFdT live fix in index.html."""
import sys, os
P = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
MARK = '/* fdq: fast fader and meter design pick'
if MARK in s:
    print('already in'); sys.exit(0)
ANCHOR = " const _c=fdPopClose;fdPopClose=function(){if(performance.now()-lfFdT<400)return;return _c.apply(this,arguments)}}\n"
assert s.count(ANCHOR) == 1, 'anchor not found once'
BLOCK = r"""/* fdq: fast fader and meter design pick (7 Dec 2026, the user: picking a design while a song plays made playback skip for about half
   a second). mxsSet('fd') used to run the whole mixer settings chain: mxsApply with its wrappers (pan rebuild, master pin, cables),
   mxsSync over every settings control, then mxFit (several fit passes that write and read layout in turn, cables twice) and mxAutoW:
   150 to 250 ms of forced layout on the main thread, longer than the 0.15 s look-ahead of the note scheduler. A design only restyles
   the inside of each fader (.fdN .mxf, absolutely placed), never a strip's size, so the pick now only swaps the design class on the
   mixer, the track-header design and the pickers' marks; the light engine is told after the frame. Every other setting still takes
   the full path. */
function fdqPick(n){n=clamp(Math.round(+n)||1,1,FDS.length);UI.mxs=Object.assign({},UI.mxs||{},{fd:n});saveUI();
  const w=document.getElementById('mixWin');
  if(w){for(let i=1;i<=FDS.length;i++)if(w.classList.contains('fd'+i)!==(i===n))w.classList.toggle('fd'+i,i===n);
    if(w._fd!==n){w._fd=n;for(const u of w.querySelectorAll('.fm u')){u.style.removeProperty('background');u._dc=null}}}
  try{fdCssUp()}catch(e){}try{hfdCss()}catch(e){console.error('AudioLab header design',e)}
  for(const el of document.querySelectorAll('[data-fd]'))if(el.classList.contains('on')!==(+el.dataset.fd===n))el.classList.toggle('on',+el.dataset.fd===n);
  for(const b of document.querySelectorAll('.fdsel')){if(b.dataset.n===String(n))continue;b.dataset.n=n;const p=b.querySelector('.fdselp'),t=b.querySelector('.fdselt b');if(p)p.innerHTML=fdPrev(n);if(t)t.textContent=n+'  '+(FDS[n-1]?FDS[n-1].n:'');
    if(n===9)for(const u of b.querySelectorAll('.fdp.fd9 .fm u'))u.style.setProperty('background',mcolAt(-7),'important')}
  dirty=true;clearTimeout(fdqPick.t);fdqPick.t=setTimeout(()=>{try{window.LSP_HOOKS&&LSP_HOOKS.refresh&&LSP_HOOKS.refresh()}catch(e){}},120)}
{const _s=mxsSet;mxsSet=function(k,v){if(k==='fd')return fdqPick(v);return _s.apply(this,arguments)}}
"""
s = s.replace(ANCHOR, ANCHOR + BLOCK, 1)
open(P, 'w', encoding='utf-8').write(s)
print('inserted')
