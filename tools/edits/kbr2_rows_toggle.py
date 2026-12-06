# for: task KBR 2 (Ilja, 6 Dec 2026 21:19: "I cannot get the piano in two rows when I'm sliding, so let's make it a button at the top")
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 2' in s: print('already applied');sys.exit(0)
def rep(a,b):
  global s
  assert s.count(a)==1,(s.count(a),a[:80]);s=s.replace(a,b)
rep('<button class="kbc" data-kc="1"></button>','<button class="kbrows" aria-pressed="false"></button><button class="kbc" data-kc="1"></button>')
rep("if(e.target.closest('.kbpow')){kbPower(!!UI.kbOff);return}",
    "if(e.target.closest('.kbrows')){UI.kbRows=UI.kbRows===2?1:2;saveUI();kbDraw();kbApply(ov);return}if(e.target.closest('.kbpow')){kbPower(!!UI.kbOff);return}")
rep("  const ol=qs('.kbol');if(ol)ol.textContent=nname(base);",
    "  const ol=qs('.kbol');if(ol)ol.textContent=nname(base);kbRowsBtn(qs('.kbrows'));")
# corners on the Piano snap rows too (Ilja dragged the corners), the key size follows the width
rep("if(m==='piano'&&vert){/* top or bottom edge on the Piano: snap between one and two rows, same key size */const SN=34;if(S.rows===1&&h>S.h+SN)rows=2;else if(S.rows===2&&h<S.h-SN)rows=1;else rows=S.rows}",
    "if(m==='piano'&&!horz){/* top or bottom edge or a corner on the Piano: snap between one and two rows (task KBR 2: corners too) */const SN=34;if(S.rows===1&&h>S.h+SN)rows=2;else if(S.rows===2&&h<S.h-SN)rows=1;else rows=S.rows;if(!vert)u=(w-cx)/(rows===2?12:19)*(rows===S.rows?1:0)||S.u}")
JS=r'''/* task KBR 2: a toggle in the head for one or two rows on the Piano (dragging the edge still snaps too) */
const KBR1='<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="5" width="13" height="6" rx="1.2" fill="none" stroke="currentColor" stroke-width="1.4"/><path d="M5.8 5.5v5M10.2 5.5v5" stroke="currentColor" stroke-width="1.1"/></svg>',
  KBR2='<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="1.8" width="13" height="5.4" rx="1.2" fill="none" stroke="currentColor" stroke-width="1.4"/><rect x="1.5" y="8.8" width="13" height="5.4" rx="1.2" fill="none" stroke="currentColor" stroke-width="1.4"/><path d="M5.8 2.2v4.6M10.2 2.2v4.6M5.8 9.2v4.6M10.2 9.2v4.6" stroke="currentColor" stroke-width="1.1"/></svg>';
function kbRowsBtn(b){if(!b)return;const two=UI.kbRows===2;if(b._r===two)return;b._r=two;b.innerHTML=(two?KBR2:KBR1)+`<span>${two?'2 rows':'1 row'}</span>`;b.setAttribute('aria-pressed',String(two));b.title=two?'Two rows: click for one long row':'One row: click for two rows (upper and lower keys stacked)';b.setAttribute('aria-label',b.title)}
{const st=document.createElement('style');st.textContent='#kbov .kbrows{display:inline-flex;align-items:center;justify-content:center;gap:5px;flex:none;min-width:26px;padding:0 7px}#kbov .kbrows span{font:var(--fw6) var(--fs1) var(--ffu)}#kbov .kbrows[aria-pressed=true]{color:#8fe3ff;border-color:rgba(76,201,240,.5)}#kbov:not([data-kbm=piano]) .kbrows{display:none}#kbov.kbn2 .kbrows span{display:none}';document.head.appendChild(st)}
'''
anchor="const typing=e=>{const tg=e.target;"
rep(anchor,JS+anchor)
open(P,'w',encoding='utf-8').write(s);print('ok')
