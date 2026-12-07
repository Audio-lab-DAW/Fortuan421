# for: task KBR 6 (Ilja, 7 Dec 2026 00:59): taller single-row piano, shorter stacked rows, rows chosen from a drop-down on the Piano button (no rows switch)
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 6' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
rep("if(m==='piano'){const kh=u*3.1;return rows===2?[12*u,2*kh+6]:rows>2?[10*u,rows*kh+(rows-1)*6]:[19*u,kh]}",
    "if(m==='piano'){const kh=u*(rows>1?2.6:4);return rows===2?[12*u,2*kh+6]:rows>2?[10*u,rows*kh+(rows-1)*6]:[19*u,kh]}")
rep("uH=y=>m==='piano'?(y-cy-(rows-1)*6)/(3.1*rows)","uH=y=>m==='piano'?(y-cy-(rows-1)*6)/((rows>1?2.6:4)*rows)")
rep("m.innerHTML='<small>Rows</small>'+[1,2,3,4,5].map(n=>`<button data-rn=\"${n}\"${kbNR()===n?' class=\"on\"':''}>${n}</button>`).join('');",
    "m.innerHTML='<small>Piano rows</small>'+[1,2,3,4,5].map(n=>`<button data-rn=\"${n}\"${kbNR()===n?' class=\"on\"':''}><b>${n}</b>${n===1?'row':'rows'}</button>`).join('');")
rep('<button data-km="piano" title="Piano">','<button data-km="piano" title="Piano (the arrow picks how many rows)">')
rep("ov.addEventListener('click',e=>{const m=e.target.closest('[data-km]');if(m){",
    "ov.addEventListener('click',e=>{const m=e.target.closest('[data-km]');if(m&&m.dataset.km==='piano'&&(e.target.closest('.kbdd')||kbMd()==='piano')){/* task KBR 6: the Piano button's drop-down picks the rows */if(kbMd()!=='piano'){UI.kbMode='piano';saveUI();kbDraw();kbApply(ov)}kbRowsMenu(m);return}if(m){")
JS=r'''/* task KBR 6: the Piano button carries a drop-down arrow; the rows switch is gone */
function kbDDArrow(){const b=document.querySelector('#kbov [data-km=piano]');if(b&&!b.querySelector('.kbdd')){const i=document.createElement('i');i.className='kbdd';i.innerHTML='<svg viewBox="0 0 10 10" aria-hidden="true"><path d="M2 3.6 5 6.6 8 3.6" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg>';b.appendChild(i)}}
{const st=document.createElement('style');st.textContent=['#kbov .kbrows{display:none!important}',
 '#kbov .kbm [data-km=piano]{padding-right:4px!important}#kbov .kbdd{display:inline-grid;place-items:center;width:14px;height:18px;margin-left:-1px;border-left:1px solid rgba(255,255,255,.16);padding-left:3px;opacity:.85}#kbov .kbdd svg{width:10px!important;height:10px!important}#kbov .kbdd:hover{opacity:1}',
 '.kbrm{flex-direction:column;align-items:stretch;gap:2px;padding:5px;min-width:96px}.kbrm small{margin:2px 6px 4px}',
 '.kbrm button{display:flex;align-items:baseline;gap:6px;justify-content:flex-start;text-align:left;padding:3px 10px!important;min-height:24px;font:var(--fw5) var(--fs1) var(--ffu);border:0;background:transparent;border-radius:6px}.kbrm button b{min-width:10px;font-weight:var(--fw6)}.kbrm button:hover{background:rgba(255,255,255,.1)}'].join('');document.head.appendChild(st)}
'''
rep("const KBMINI={qwerty:340,pads:256};","const KBMINI={qwerty:340,pads:256};\n"+JS)
rep("kbRowsBtn(qs('.kbrows'));","kbRowsBtn(qs('.kbrows'));kbDDArrow();")
open(P,'w',encoding='utf-8').write(s);print('ok')
