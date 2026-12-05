#!/usr/bin/env python3
"""The update window's 'Newest' tile (the user, 5 Dec 2026, 20:31: installed 0.721 but Newest 0.690).
Before: 'Newest' showed only the page the release gate last promoted (the release branch), while the native app had come with a
newer page from its native build, so the installed version looked newer than the newest one.
Now 'Newest' is the highest of: the release branch's page, the page of the newest native build (the Offered column) and the
installed page. Only the tile's text changes; what is offered and installed is decided as before.
Re-runnable:  python3 tools/perf/px/upn_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(the Newest tile)' in s:
    print('already in'); sys.exit(0)
assert not re.search(r'(function|const|let|var) upnNewest\b', s)
for need in ("const updV=v=>", "function updCmp(a,b)", "const NBU={r:null,", "d.querySelector('.updg').innerHTML=`<div><span>Installed</span><b>${esc(inst)}</b></div><div><span>Newest</span>"):
    assert s.count(need) == 1, 'anchor moved: ' + need
a = "/* ===== (task PX 1a) the frame scheduler, step 1"
assert s.count(a) == 1, 'anchor: the PX 1a block'
blk = r"""/* ===== (the Newest tile) the update window's 'Newest' is the highest of the release branch's page, the newest native build's page and the
   installed page (the user, 5 Dec: 'installed 0.721, newest 0.690 cannot be'); see tools/perf/px/upn_edit.py. Decisions unchanged. ===== */
function upnNewest(){const dl=document.getElementById('updDlg');if(!dl||UPD.busy)return;const g=dl.querySelector('.updg>div:nth-child(2)>b');if(!g)return;
  const r=UPD.r||{},o=typeof NBU!=='undefined'&&NBU.r&&NBU.r.offered;let v=r.latest?updV(r.latest):'';
  for(const c of[o&&o.page,r.installed||VERSION]){const x=c?updV(String(c)):'';if(/^\d+\.\d+/.test(x)&&(!v||updCmp(x,v)>0))v=x}
  if(v&&g.textContent!==v)g.textContent=v}
try{const _upN=updPaint;updPaint=function(){const ret=_upN.apply(this,arguments);try{upnNewest()}catch(e){}return ret}}catch(e){console.error('Newest tile',e)}
"""
s = s.replace(a, blk + a, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
