#!/usr/bin/env python3
"""Task PX 2a: the status line steps aside while the export pill shows, now by a class on <body> (pxex) instead of a
   body:has() rule (which restyled every span of the page many times a second). Same picture: hidden while the pill shows,
   back when it hides, also for a pill made later; and no rule anchors :has() on <body> or <html> any more.
   python3 tools/ui-tests/taskPX_2a.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
VIS = "(()=>{const d=document.getElementById('dsStat');return d?getComputedStyle(d).visibility:'none'})()"
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxExSync==='function'"), 'pxExSync is there')
    ok(R("![...document.querySelectorAll('style')].some(s=>/(^|[},\\s])(html|body)[^\\s{},]*:has\\(/.test(s.textContent.replace(/\\/\\*[\\s\\S]*?\\*\\//g,'')))"), 'no :has() rule anchored on body or html')
    R("(()=>{const e=document.getElementById('exTop');if(e)e.hidden=true;return 1})()"); pg.wait_for_timeout(60)
    v0 = R(VIS); ok(v0 != 'none', 'the status line exists', v0)
    ok(not R("document.body.classList.contains('pxex')") and v0 == 'visible', 'no pill: the status line shows', v0)
    R("(()=>{exTop(.3,'PX test');return 1})()"); pg.wait_for_timeout(60)
    ok(R("document.body.classList.contains('pxex')") and R(VIS) == 'hidden', 'pill shown: the status line is hidden', R(VIS))
    R("(()=>{document.getElementById('exTop').hidden=true;return 1})()"); pg.wait_for_timeout(60)
    ok(not R("document.body.classList.contains('pxex')") and R(VIS) == 'visible', 'pill hidden: the status line is back', R(VIS))
    R("(()=>{document.getElementById('exTop').remove();return 1})()"); pg.wait_for_timeout(60)
    R("(()=>{exTop(.6,'PX test 2');return 1})()"); pg.wait_for_timeout(60)
    ok(R("document.body.classList.contains('pxex')") and R(VIS) == 'hidden', 'a pill made later is followed too', R(VIS))
    R("(()=>{document.getElementById('exTop').remove();return 1})()"); pg.wait_for_timeout(60)
    ok(not R("document.body.classList.contains('pxex')") and R(VIS) == 'visible', 'pill removed: the status line is back', R(VIS))
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
