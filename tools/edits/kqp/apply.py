"""task KQP (Ilja, 17 Dec 2026: "The QWERTY keyboard doesn't work now when I try to press any buttons. And it's also showing
the Ableton push while it's off."). Run on a fresh index.html: python3 tools/edits/kqp/apply.py index.html
1) While the browser drawer (task IBX) is open, the note keys play the keyboard piano on the track again (they went to the
   old hidden preview piano, or nowhere). Arrows, Enter, Esc and Space stay the browser's; a text field keeps its typing.
   The search box no longer takes the keys by itself when the drawer opens while the keyboard piano is on (click it to type).
2) The keyboard piano's Push button hides when no Push or pad controller is connected (a CSS rule beat its hidden attribute).
"""
import sys, re
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'task KQP' in s:
    sys.exit('already applied')

def one(old, new):
    global s
    n = s.count(old)
    if n != 1:
        sys.exit('anchor found %d times: %s' % (n, old[:80]))
    s = s.replace(old, new)

# 1a: the old browser preview piano (#ibTry, hidden in IBX) no longer eats the computer keys
one("document.addEventListener('keydown',e=>{if($('#ib').hidden||e.metaKey||e.ctrlKey||e.repeat||",
    "document.addEventListener('keydown',e=>{if($('#ib').hidden||kqpIbx()||e.metaKey||e.ctrlKey||e.repeat||")
one("document.addEventListener('keyup',e=>{if($('#ib').hidden)return;const i=kbOn()",
    "document.addEventListener('keyup',e=>{if($('#ib').hidden||kqpIbx())return;const i=kbOn()")
# 1b: the keyboard piano's own handler lets note keys through while the drawer is open
one("if(!$('#ib').hidden||e.metaKey||e.ctrlKey||e.altKey||typing(e)||(typeof DSM",
    "if(!$('#ib').hidden&&!kqpPass(e)||e.metaKey||e.ctrlKey||e.altKey||typing(e)||(typeof DSM")
# helpers + search-box focus rule + Push button CSS, just before the handler's typing helper
anchor = "const typing=e=>{const tg=e.target;return tg.isContentEditable||"
one(anchor, r"""/* ===== task KQP (Ilja, 17 Dec 2026): the QWERTY piano plays while the browser drawer is open; Push button only with a Push ===== */
function kqpIbx(){return !!(document.body&&document.body.classList.contains('ibx'))}
function kqpPlays(){return kbOn()&&!UI.kbOff}
/* a note key (letters, digits, punctuation of the piano rows) passes the open drawer; arrows, Enter, Esc, Space, Tab stay the browser's */
function kqpPass(e){if(!kqpIbx()||!kqpPlays())return false;if(UI.kbMode==='pads'&&typeof PADC!=='undefined'&&PADC.has(e.code))return true;return kbsO(e.code)!=null}
{let kqpPt=0,kqpTab=0;addEventListener('pointerdown',()=>{kqpPt=performance.now()},true);addEventListener('keydown',e=>{if(e.key==='Tab')kqpTab=performance.now()},true);
 /* the drawer puts the focus in its search box when it opens; with the keyboard piano on that swallowed every key, so a focus the
    person did not ask for (no click, no Tab just before) is let go and the keys play; a click in the box still types */
 document.addEventListener('focusin',e=>{const g=e.target;if(!g||g.id!=='dsbQ'||!kqpIbx()||!kqpPlays()||g.value)return;const t=performance.now();if(t-kqpPt<400||t-kqpTab<400)return;setTimeout(()=>{if(document.activeElement===g&&!g.value)g.blur()},0)},true)}
{const st=document.createElement('style');st.textContent='#kbov .seg.kbm [data-km="push"][hidden]{display:none!important}';document.head.appendChild(st)}
/* end task KQP */
""" + anchor)
open(p, 'w', encoding='utf-8').write(s)
print('KQP applied')
