# task UPD2 (Ilja, 11 Dec 2026): redo the "is ready" window (logo, New update available, Update now, 3 short
# bullets, light engine) and a silent save instead of the Save and restart question. Run in the repo root.
import re,base64,io
from PIL import Image
s=open('index.html',encoding='utf-8').read()
def sub(a,b):
    global s
    assert s.count(a)==1,(a[:70],s.count(a))
    s=s.replace(a,b)
# 1 logo: the rings icon (tile cropped from desktop/build/icon.png), always (no old picker pictures)
im=Image.open('desktop/build/icon.png').convert('RGBA').crop((100,100,924,924)).resize((160,160),Image.LANCZOS)
b=io.BytesIO();im.save(b,'WEBP',quality=92);uri='data:image/webp;base64,'+base64.b64encode(b.getvalue()).decode()
s,n=re.subn(r"const UYWLOGO='data:image/webp;base64,[^']*'","const UYWLOGO='"+uri+"'",s);assert n==1
sub("async function uywPic(){if(UYW.pic!=null)return UYW.pic;","async function uywPic(){return'';if(UYW.pic!=null)return UYW.pic;")
# 2 window text and bullets (page updates only; the new-app variants keep their steps)
sub("""if(!app){title=`Fortuan 4:2:1 ${esc(to)} is ready`;sub='The new version is downloaded and checked.';
    steps=['Restart now: Fortuan 4:2:1 saves your open projects, restarts its window in about a second and opens them again as they were.','Later: keep working. The new version starts the next time you open Fortuan 4:2:1.'];
    btn=[B('later','Later','Keep working. The new version starts the next time you open Fortuan 4:2:1. This window does not open again for this version.'),B('go','Restart now','Save the open projects and restart with version '+to,1)]}""",
"""if(!app){title='New update available';sub='Your open songs are saved and come back as they were.';steps=null;
    btn=[B('later','Later','Keep working. The new version starts the next time you open Fortuan 4:2:1. This window does not open again for this version.'),B('go','Update now','Save everything in the background, restart with version '+to+' and open your songs again',1)]}""")
sub("""${notes?(()=>{/* task HF1: newest first (update-notes.txt has the newest line on top), at most 8 */const L=notes.split(/\\n+/).map(x=>x.trim()).filter(Boolean),sh=L.slice(0,8);return`<div class="uywsec"><h5>What is new</h5><ul class="uywnl">${sh.map(x=>`<li>${esc(x)}</li>`).join('')}${L.length>sh.length?`<li class="more">and ${L.length-sh.length} earlier change${L.length-sh.length>1?'s':''}</li>`:''}</ul></div>`})():''}
    ${rel.length?`<div class="uywsec"><h5>Recent releases</h5><ul class="uywrl">${rel.map(x=>`<li title="Click to read all of it"><b>${esc(x.v)}</b><span>${esc(x.t)}</span></li>`).join('')}</ul></div>`:''}
    <div class="uywsec"><h5>What to do</h5><ol class="uywst">${steps.map(s=>`<li>${esc(s)}</li>`).join('')}</ol>${note?`<p class="uywnote" title="macOS keeps a copy of app icons and sometimes shows the old one until you log in again">${esc(note)}</p>`:''}</div></div>""",
"""${notes&&!steps?(()=>{/* task UPD2: three very short points (newest first: update-notes.txt has the newest line on top) */const sh=notes.split(/\\n+/).map(x=>x.trim().replace(/^v?\\d+(\\.\\d+)+:?\\s*/,'').split(/(?<=[.!?])\\s/)[0].replace(/\\.$/,'')).filter(Boolean).slice(0,3).map(x=>x.length>64?x.slice(0,62).replace(/\\s+\\S*$/,'')+'…':x);return sh.length?`<div class="uywsec"><h5>New</h5><ul class="uywnl">${sh.map(x=>`<li>${esc(x)}</li>`).join('')}</ul></div>`:''})():''}
    ${steps?`<div class="uywsec"><h5>What to do</h5><ol class="uywst">${steps.map(s=>`<li>${esc(s)}</li>`).join('')}</ol>${note?`<p class="uywnote" title="macOS keeps a copy of app icons and sometimes shows the old one until you log in again">${esc(note)}</p>`:''}</div>`:''}</div>""")
sub("const notes=String(i.notes||'').trim(),R=Array.isArray(UYW.rel)?UYW.rel:[];\n  const rel=R.filter(n=>updCmp(n.v,i.to)<=0).slice(0,5);","const notes=String(i.notes||'').trim();")
# 3 light engine: the window is a room, its buttons are lit (once, when first opened)
sub("  UYW.open=true;UYW.ob=uywBusy();uywBadge(false);uywPaint();",
"  UYW.open=true;UYW.ob=uywBusy();uywBadge(false);uywPaint();\n  if(!UYW.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){UYW.lsp=true;try{LSP_HOOKS.material('#uywM .uyww','matte');LSP_HOOKS.room({sel:'#uywM .uyww',lit:'button.pri'})}catch(e){}}")
# 4 other 'Restart now' labels
s=s.replace("B('updzGo','Restart now',1)","B('updzGo','Update now',1)")
s=s.replace("restarts into it when you click Restart now.","restarts into it when you click Update now.")
sub("if(!(await updApply(i.to,false))){uywBusyBtn('go','Restart now',1)","if(!(await updApply(i.to,false))){uywBusyBtn('go','Update now',1)")
sub("uywBusyBtn('go','Restarting…')","uywBusyBtn('go','Updating…')")
# 5 silent save: no question, every open song goes to the app's own storage and the Time Machine
a=s.index("  const D=updzDirty();\n  if(D.length){updzSay('ask'")
e=s.index("  updzSay('go','Restarting into version '")
s=s[:a]+"""  /* task UPD2: no question. Every open song goes to the app's own storage (they reopen as they were) and a Time Machine snapshot, file or no file */
  updzSay('go','Updating to version '+vv+'…');
  try{const D=updzDirty();for(const p of D){try{await tmSnap('before','Before update',p.id)}catch(e){}}saveProjects()}catch(e){}
"""+s[e:]
s=s.replace("  updzSay('go','Restarting into version '+vv+'…');UPDZ.go=Date.now();","  UPDZ.go=Date.now();")
open('index.html','w',encoding='utf-8').write(s)
