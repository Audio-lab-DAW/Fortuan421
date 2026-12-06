# for: task KBR 5 (Ilja, 6 Dec 2026 23:53): compact sizes resize too (corners scale the strip and the Pads / QWERTY minis; each keeps its shape)
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 5' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
rep("const KBF={piano:{min:22,max:60,def:34},","const KBF={pianoC:{min:18,max:48,def:24},qwertyC:{min:300,max:760,def:340},padsC:{min:256,max:440,def:256},piano:{min:22,max:60,def:34},")
rep("const kbMd=()=>UI.kbMode||'piano';","const kbMd=()=>UI.kbMode||'piano',kbMK=()=>kbMd()+(UI.kbCompact?'C':'');")
rep("function kbBody(m,u,rows){if(m==='piano')","function kbBody(m,u,rows){if(m==='pianoC')return[19*u,u*1.25];if(m==='qwertyC')return[u,u/3.3];if(m==='padsC')return[u,u];if(m==='piano')")
rep("const f=UI.kbCompact&&m!=='piano'?{min:KBMINI[m],max:KBMINI[m]}:m==='piano'&&rows>=2","const f=m==='piano'&&rows>=2")
rep("function kbApply(ov){ov=ov||$('#kbov');if(!ov)return;const m=kbMd();if(UI.kbCompact&&m==='piano')return;const rows=m==='piano'&&!UI.kbCompact?kbNR():1,ch=kbChrome(ov),d=kbDims(ov,m,UI.kbCompact?KBMINI[m]:kbUnit(m),rows,ch);",
    "function kbApply(ov){ov=ov||$('#kbov');if(!ov)return;const m=kbMK(),rows=m==='piano'?kbNR():1,ch=kbChrome(ov),d=kbDims(ov,m,kbUnit(m),rows,ch);")
rep("function kbFit(ov,w,h,k){const m=kbMd();if(UI.kbCompact)return m==='piano'?[Math.max(460,w),ov.offsetHeight]:[ov.offsetWidth,ov.offsetHeight];const ch=kbChrome(ov),[cx,cy]=ch;",
    "function kbFit(ov,w,h,k){/* task KBR 5: the compact sizes scale too, each with its own shape and size */const m=kbMK(),ch=kbChrome(ov),[cx,cy]=ch;")
rep("const uW=x=>m==='piano'?(x-cx)/cols:(x-cx),uH=y=>m==='piano'?(y-cy-(rows-1)*6)/(3.1*rows):m==='qwerty'?(y-cy)*3.3:(y-cy);",
    "const uW=x=>m==='piano'?(x-cx)/cols:m==='pianoC'?(x-cx)/19:(x-cx),uH=y=>m==='piano'?(y-cy-(rows-1)*6)/(3.1*rows):m==='pianoC'?(y-cy)/1.25:/^qwerty/.test(m)?(y-cy)*3.3:(y-cy);")
rep("if(UI.kbCompact&&kbMd()==='piano'){ov._h=ov.offsetHeight;ov.style.height='auto';if(ov.offsetWidth<460)ov.style.width='460px'}kbDraw();kbApply(ov);","kbDraw();kbApply(ov);")
rep("if(UI.kbCompact&&UI.kbMode==='piano'&&ov.offsetWidth<460)ov.style.width='460px';","")
# the compact strip is drawn at the size the window gives it (no fixed 30 px body, no auto height)
rep("ov.classList.toggle('cmp',cmp&&mode==='piano');","ov.classList.toggle('kbstrip',cmp&&mode==='piano');")
JS="""{const st=document.createElement('style');st.textContent='#kbov.kbstrip .kbinfo{display:none}#kbov.kbstrip .kbk2 i em{font-size:var(--fs1);margin-bottom:1px}#kbov.kbstrip .kbk2 i small{display:none}';document.head.appendChild(st)}
"""
rep("const KBMINI={qwerty:340,pads:256};","const KBMINI={qwerty:340,pads:256};\n"+JS)
open(P,'w',encoding='utf-8').write(s);print('ok')
