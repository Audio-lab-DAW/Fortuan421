#!/usr/bin/env python3
"""Task PX 2a (style): no page-wide restyle from one :has() rule.
Found with tools/perf/style_trace.py: the rule `body:has(#exTop:not([hidden])) #dsStat` (the status line steps aside while the
export pill shows) made <body> the anchor of a :has() selector. Chromium keeps ONE invalidation set for all :has() rules, and
other rules put the tag names span and select in it, so every change inside the page that could touch a :has() (a hidden
attribute, a class in a :has() argument: about 14 times a second while playing) restyled every span and select of the page
(about 1400 elements each time), and the next canvas font change or box read in the frame paid for it at once.
Now a class on <body> (pxex) says the same thing, set by a small observer on the pill's hidden attribute. Same picture.
Re-runnable:  python3 tools/perf/px/px2a_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2a)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxExSync', 'pxExWatch'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
assert s.count('body:has(') == 1, 'exactly one body:has rule expected'
a = "'#exTop{top:1px;height:24px}body:has(#exTop:not([hidden])) #dsStat{visibility:hidden}'+"
assert s.count(a) == 1, 'anchor up8 rule'
s = s.replace(a, "'#exTop{top:1px;height:24px}body.pxex #dsStat{visibility:hidden}'+/* task PX 2a: was body:has(#exTop:not([hidden])), which restyled every span of the page many times a second; pxExSync sets the class */", 1)
a = "/* ===== end task RN ===== */\n</script>"
assert s.count(a) == 1, 'anchor end of the main script'
blk = r"""
/* ===== (task PX 2a) the export pill's "status line steps aside" as a class, not a body:has() rule (see tools/perf/px/px2a_edit.py) ===== */
function pxExSync(){const e=document.getElementById('exTop'),b=document.body,on=!!e&&!e.hidden;if(b.classList.contains('pxex')!==on)b.classList.toggle('pxex',on);return e}
function pxExWatch(){let seen=null;const at=new MutationObserver(pxExSync),look=()=>{const e=pxExSync();if(e&&e!==seen){seen=e;at.disconnect();at.observe(e,{attributes:true,attributeFilter:['hidden']})}};
  new MutationObserver(look).observe(document.body,{childList:true});look()}
try{pxExWatch()}catch(e){console.error('task PX 2a',e)}
"""
s = s.replace(a, "/* ===== end task RN ===== */" + blk + "</script>", 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
