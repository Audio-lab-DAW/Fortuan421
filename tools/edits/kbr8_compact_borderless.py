# for: task KBR 8 (Ilja, 7 Dec 2026 01:19): compact keeps the piano rows and is borderless; only a grip / Full size / pin tab sticks out at the top right
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 8' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
rep("function kbBody(m,u,rows){if(m==='pianoC')return[19*u,u*1.25];","const kbKH=(m,rows)=>m==='pianoC'?(rows>1?1.45:1.7):(rows>1?2.6:4);\nfunction kbBody(m,u,rows){")
rep("if(m==='piano'){const kh=u*(rows>1?2.6:4);","if(/^piano/.test(m)){const kh=u*kbKH(m,rows);")
rep("rows=m==='piano'?kbNR():1,ch=kbChrome(ov)","rows=/^piano/.test(m)?kbNR():1,ch=kbChrome(ov)")
rep("rows:m==='piano'?kbNR():1,u:kbUnit(m)}","rows:/^piano/.test(m)?kbNR():1,u:kbUnit(m)}")
rep("const uW=x=>m==='piano'?(x-cx)/cols:m==='pianoC'?(x-cx)/19:(x-cx),uH=y=>m==='piano'?(y-cy-(rows-1)*6)/((rows>1?2.6:4)*rows):m==='pianoC'?(y-cy)/1.25:",
    "const uW=x=>/^piano/.test(m)?(x-cx)/cols:(x-cx),uH=y=>/^piano/.test(m)?(y-cy-(rows-1)*6)/(kbKH(m,rows)*rows):")
rep("dbl=mode==='piano'&&!cmp&&kbNR()===2,nr=mode==='piano'&&!cmp?kbNR():1,","dbl=mode==='piano'&&kbNR()===2,nr=mode==='piano'?kbNR():1,")
rep("ov.classList.toggle('kbstrip',cmp&&mode==='piano');","ov.classList.toggle('kbstrip',cmp&&mode==='piano');ov.classList.toggle('kbcmpw',cmp);")
rep("T0=UI.kbPin?24:0,","T0=(UI.kbPin||UI.kbCompact)?24:0,")
css=r'''{const st=document.createElement('style');st.textContent=['/* task KBR 8: compact = borderless keys, the tab (grip, Full size, pin) sticks out at the top right */',
 '#kbov.kbcmpw.kbcmpw{overflow:visible!important;padding:0!important;background:transparent!important;border:0!important;box-shadow:0 10px 28px rgba(0,0,0,.45)!important;border-radius:8px}',
 '#kbov.kbcmpw::before,#kbov.kbcmpw::after{display:none!important}',
 '#kbov.kbcmpw .kbbody{border-radius:8px;overflow:hidden;gap:3px;background:rgba(10,11,14,.88)}#kbov.kbcmpw.kbpinned{background:rgba(var(--gtr2),.32)!important;box-shadow:none!important}#kbov.kbcmpw.kbpinned .kbbody{background:transparent}',
 '#kbov.kbcmpw.kbcmpw .kbh{position:absolute!important;right:10px;bottom:100%;height:24px!important;margin:0!important;padding:0 3px 0 9px;gap:6px!important;justify-content:flex-end!important;border-radius:9px 9px 0 0;background:rgb(var(--gtr2));border:1px solid rgba(255,255,255,.16);border-bottom:0;cursor:grab}',
 '#kbov.kbcmpw .kbh>:not(.kbgrip):not(.kbpin):not(.kbc){display:none!important}#kbov.kbcmpw .kbgrip{width:16px!important;height:12px!important;background-size:5px 4px!important}',
 '#kbov.kbcmpw .kbh .kbpin{height:20px;min-height:20px!important;min-width:22px;padding:0}#kbov.kbcmpw .kbk2 i small{display:none}#kbov.kbcmpw.kbcmpw .kbh>.kbc.kbc{display:inline-flex!important}'].join('');document.head.appendChild(st)}
'''
b="const KBMINI={qwerty:340,pads:256};"
rep(b,b+"\n"+css)
open(P,'w',encoding='utf-8').write(s);print('ok')
