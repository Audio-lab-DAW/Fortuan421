# task UPDQ (8 Dec 2026): the "Save and restart now?" question over the update window
#  - drew without its own background (the glass copy sits under the update window), so its text and buttons lay on the
#    version table; now a solid sheet + dim backdrop while it sits above the update window, compact width, no empty icon box
#  - a third button: "Restart without saving" (like the quit question's "Don't save": the changes stay in the app's own
#    storage and the Time Machine, not in the song file)
# re-runnable: python3 tools/feature-lab/updq/updq_edit.py index.html tools/feature-lab/upd/upd_block.js
import sys
for p in sys.argv[1:]:
    s=open(p,encoding='utf-8').read()
    if 'task UPDQ' in s: print(p,'already'); continue
    a="restarts into version '+vv+' and opens your songs again.',[{label:'Cancel',v:null},{label:'Save and restart',v:'yes',cls:'pri'}])}"
    b=("restarts into version '+vv+' and opens your songs again. Restart without saving keeps the changes in Fortuan 4:2:1\\'s own storage and "
       "the Time Machine, but not in your song file.',[{label:'Cancel',v:null},{label:'Restart without saving',v:'nosave',cls:'updqNo'},{label:'Save and restart',v:'yes',cls:'pri'}])}")
    assert s.count(a)==1,(p,'a',s.count(a)); s=s.replace(a,b)
    a="    const cur=PJ.cur;for(const p of D){if(p.id!==PJ.cur)switchProject(p.id);"
    b="    if(a==='nosave'){if(updzBusy())return updzRestart(kind,v,run)}else{   /* task UPDQ: Restart without saving skips the file save */\n"+a
    assert s.count(a)==1,(p,'b'); s=s.replace(a,b)
    a="    if(updzBusy())return updzRestart(kind,v,run)}\n  updzSay('go',"
    b="    if(updzBusy())return updzRestart(kind,v,run)}}\n  updzSay('go',"
    assert s.count(a)==1,(p,'c'); s=s.replace(a,b)
    a="st.textContent='#cdlg.modal.updzTop,#cdlg.updzTop{z-index:2147480700!important}'"
    css=("#cdlg.modal.updzTop,#cdlg.updzTop{z-index:2147480700!important;background:rgba(4,5,8,.55)!important}"
         "#cdlg.updzTop>.sheet{width:min(500px,92vw)!important;height:auto!important;min-width:0!important;min-height:0!important;resize:none!important;"
         "background:rgb(var(--gtr2,18,19,24))!important;background-image:none!important;opacity:1!important;"
         "border:1px solid rgba(255,255,255,.16)!important;border-radius:14px!important;box-shadow:0 24px 70px rgba(0,0,0,.7)!important;"
         "padding:22px 22px 16px!important;display:grid!important;grid-template-rows:none!important;gap:8px!important;justify-items:start!important}"
         "#cdlg.updzTop>.sheet>*{position:static!important}"
         "#cdlg.updzTop .cdb{display:flex!important;flex-wrap:wrap;gap:8px!important;justify-content:flex-end!important;width:100%!important;margin-top:10px!important}"
         "#cdlg.updzTop .cdb>button:first-child{margin-right:auto}#cdlg.updzTop .cdk{justify-self:center}"
         "#cdlg .cdi[hidden]{display:none!important}")
    b="st.textContent='"+css+"'/* task UPDQ */"
    assert s.count(a)==1,(p,'d'); s=s.replace(a,b)
    open(p,'w',encoding='utf-8').write(s); print(p,'edited')
