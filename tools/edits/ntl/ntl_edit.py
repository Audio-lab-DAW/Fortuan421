#!/usr/bin/env python3
"""task NTL (Ilja 16 Dec 2026): notification level Off / Important / All. Re-runnable on a fresh index.html: python3 ntl_edit.py index.html"""
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task NTL' in s: print('already applied'); sys.exit(0)
A="NTQ.kind(o){const t=String(o.text||'');if(!NTQ.on())return'show';"
old_start=" kind(o){const t=String(o.text||'');if(!NTQ.on())return'show';\n"
assert old_start in s
new_start=""" lvl(){try{if(UI.ntfLvl==='off'||UI.ntfLvl==='all'||UI.ntfLvl==='imp')return UI.ntfLvl;return UI.ntfQ===false?'all':'imp'}catch(e){return'imp'}},
 /* task NTL: at the Important level only these count as needing a card: the strong "you must do something" phrases (the weak words still/already/only/empty
    and plain "Saved"/"Opened" are minor) */
 NEEDI:/\\bfirst\\b|^nothing\\b|^no |^select |^pick |^arm |^add |^type |^choose |^stop |^close |try again|still (?:being|loading|running)|\\bneeds?\\b|only (?:in|on|works|plays)|is busy|^wait|^turn on|^connect |\\bno \\w+ (?:to|yet|here)\\b|\\bha(?:s|ve) no\\b|shows no|\\bdo(?:es)? not\\b|\\bdo(?:es)?n[’']t/i,
 MINOR:/^(?:saved|opened)\\b/i,
 kind(o){const t=String(o.text||'');const L=NTQ.lvl();
  if(L==='off')return o.loud?'show':'quiet';
  if(L==='all')return'show';
  if(!NTQ.on())return'show';
  if(o.loud||o.keep||o.node||o.action||o.mute||o.kind==='warn'||o.kind==='error')return'show';
  if(NTQ.ERR.test(t)||NTQ.NEEDI.test(t)||(NTQ.STATE.test(t)&&!NTQ.MINOR.test(t)))return'show';
  return'quiet'},
 kindOld(o){const t=String(o.text||'');if(!NTQ.on())return'show';
"""
s=s.replace(old_start,new_start,1)
# settings row + right-click menu, appended right before the end marker of NTQ
end="/* ===== end of task NTQ ===== */"
assert end in s
add=r"""/* ===== task NTL (Ilja, 16 Dec 2026: "turn it off completely, only important notifications, or all of them; standard only important").
   UI.ntfLvl = 'off' (no cards, everything goes to the bell's list), 'imp' (default: errors, failed saves/exports/builds, engine and device problems,
   updates, things you must act on; small "you just did X" confirmations stay quiet), 'all' (every card). One place: NTQ.kind. The level is set in
   Settings > General (Notifications) and by right-clicking a card or the bell. Quiet notices still go into the bell's list. A card with {loud:true} shows even at Off. */
{const NTL={lv:[['off','Off','no cards at all'],['imp','Important only','errors, failed saves and exports, device and engine problems, updates, things to do'],['all','All','every notice, also small confirmations']],
 set(v){UI.ntfLvl=v;try{delete UI.ntfQ}catch(e){}try{saveUI()}catch(e){}const s=document.getElementById('ntfLvlSel');if(s)s.value=v;if(v==='off'){try{for(const c of OVN.list.slice())ovnDrop(c)}catch(e){}}},
 menu(x,y){const c=NTQ.lvl();openMenu(x,y,[{head:'Notifications'}].concat(NTL.lv.map(l=>({label:l[1],sub:l[2],check:c===l[0],act:()=>NTL.set(l[0])}))))},
 row:{id:'ntfLvl',l:'Notifications',pg:'general',b:'Help while you work',sc:'app',k:'UI.ntfLvl',c:'#ntfLvlSel',t:'select',d:'imp',h:'Off: no notification cards (they still collect in the bell). Important only: errors, failed saves and exports, device and engine problems, updates and things you must do. All: every notice, also small confirmations like Loop removed.',w:'notifications toasts messages cards important off all quiet bell loop removed snap'},
 build(){try{if(typeof STX==='object'&&!STX.has(NTL.row.id)){STT.push(NTL.row);STX.set(NTL.row.id,NTL.row)}}catch(e){}
  if(document.getElementById('ntfLvlSel'))return;const sp=document.getElementById('setSplash'),lb=sp&&sp.closest('label');if(!lb)return;const n=document.createElement('label');n.className='chk';n.title='Which notification cards show';
  n.innerHTML='Notifications <select id="ntfLvlSel">'+NTL.lv.map(l=>'<option value="'+l[0]+'">'+l[1]+'</option>').join('')+'</select>';lb.after(n);const s=n.querySelector('select');s.value=NTQ.lvl();s.onchange=()=>NTL.set(s.value)}};
 window.NTL=NTL;
 try{const _os=openSettings;openSettings=function(){const r=_os.apply(this,arguments);try{NTL.build();const s=document.getElementById('ntfLvlSel');if(s)s.value=NTQ.lvl()}catch(e){}return r};}catch(e){}
 const hook=e=>{const t=e.target&&e.target.closest&&e.target.closest('#ovNt .ovn,#ovNtBell');if(!t)return;e.preventDefault();e.stopPropagation();NTL.menu(e.clientX,e.clientY)};
 document.addEventListener('contextmenu',hook,true);
 try{NTL.build()}catch(e){}}
"""
s=s.replace(end,add+end,1)
s=re.sub(r"const VERSION='1\.(\d+)'",lambda m:"const VERSION='1.%d'"%(int(m.group(1))+1),s,1)
open(p,'w',encoding='utf-8').write(s)
print('ok')
