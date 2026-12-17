"""task VPW: puts tools/edits/vpw/vpw_block.js right after task VRC's block (same scope: it wraps vrcHead), replacing an earlier
copy, and lets the instrument/effect browser (#ib) keep plug-in windows on screen (task NB's nbZSync).
python3 tools/edits/vpw/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'vpw_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task VPW (');END='/* ===== end task VPW ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    V='/* ===== end task VRC ===== */\n';assert s.count(V)==1,'VRC anchor';i=s.index(V)+len(V);s=s[:i]+blk+s[i:]
# nbZSync: plug-in windows hide only for a sheet that is not the browser; the browser does not push plug-in frames below it
o1="function nbZSync(){const m=nbSheetOpen(),on=!!m;if(on===NBZ.on)return;NBZ.on=on;"
n1=("/* task VPW: plug-in windows hide only while a sheet other than the instrument/effect browser (#ib, docked) is open */\n"
    "function nbZPlug(){let p=false;for(const m of document.querySelectorAll('.modal'))if(m.id!=='ib'&&!m.hidden&&m.getClientRects().length){p=true;break}\n"
    "  if(p===NBZ.pb)return;NBZ.pb=p;const A=nbApi();if(NBE.on&&A)A.cmd('editor',{action:p?'behind':'front'}).catch(()=>{})}\n"
    "function nbZSync(){const m=nbSheetOpen(),on=!!m;nbZPlug();if(on===NBZ.on)return;NBZ.on=on;")
if o1 in s: s=s.replace(o1,n1)
else: assert 'function nbZPlug()' in s,'nbZSync anchor'
o2="if(!el||el===m||el.classList.contains('modal')||el.id==='tip'||el.id==='ctxm'||el.id==='toast')continue;"
n2="if(!el||el===m||el.classList.contains('modal')||el.id==='tip'||el.id==='ctxm'||el.id==='toast'||(m.id==='ib'&&el.classList.contains('nbpf')))continue;"
if o2 in s: s=s.replace(o2,n2)
else: assert n2 in s,'nbZ lower anchor'
o3="  const A=nbApi();if(NBE.on&&A)A.cmd('editor',{action:on?'behind':'front'}).catch(()=>{})}\ntry{new MutationObserver(ms=>"
n3="  }\ntry{new MutationObserver(ms=>"
if o3 in s: s=s.replace(o3,n3)
else: assert 'function nbZPlug()' in s,'nbZ send anchor'
open(f,'w',encoding='utf-8').write(s);print('task VPW block in place')
