# for: task KBR 7 (Ilja, 7 Dec 2026 01:10): the compact button is just a small grey "Compact" text (lit on hover), no icon that reads as rows
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 7' in s: print('already applied');sys.exit(0)
a="c.innerHTML=(cmp?KBFULL:KBCMP)+`<span>${cmp?'Full':'Compact'}</span>`;"
assert s.count(a)==1
s=s.replace(a,"c.innerHTML=`<span>${cmp?'Full size':'Compact'}</span>`;")
css="{const st=document.createElement('style');st.textContent='/* task KBR 7 */#kbov .kbh .kbc{min-height:18px!important;height:18px;padding:0 7px!important;border-radius:5px;background:transparent!important;border:1px solid rgba(255,255,255,.1)!important;box-shadow:none!important;color:#7d818c!important;opacity:.7;transition:opacity .12s,color .12s,background-color .12s}#kbov .kbh .kbc span{display:inline!important;font:var(--fw6) 10px/1 var(--ffu)!important;letter-spacing:.02em}#kbov .kbh .kbc:hover{opacity:1;color:#e6e8ee!important;background:rgba(255,255,255,.1)!important;border-color:rgba(255,255,255,.22)!important}';document.head.appendChild(st)}\n"
b="const KBMINI={qwerty:340,pads:256};"
assert s.count(b)==1
s=s.replace(b,b+"\n"+css)
open(P,'w',encoding='utf-8').write(s);print('ok')
