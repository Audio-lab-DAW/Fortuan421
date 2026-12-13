#!/usr/bin/env python3
"""Task SMH (Ilja, 13 Dec 2026): submenus open on hover (flyout) + one Warp / Warp off row in the clip menu.
Run from the repo root: python3 tools/edits/smh/smh_edit.py"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); P = os.path.join(HERE, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
if 'task SMH' in s: print('already applied'); sys.exit(0)
def rep(old, new, n=1):
    global s
    c = s.count(old); assert c == n, (c, old[:90]); s = s.replace(old, new)
CSS = ("#ctxm .ovfly{position:absolute;z-index:3;min-width:200px;max-width:290px;background:rgb(var(--gtr2));border:1px solid rgba(255,255,255,.16);"
       "border-radius:11px;padding:5px;display:flex;flex-direction:column;animation:ovIn calc(var(--ov-mo)*var(--ov-in)) var(--ov-ease)}"
       "#ctxm button.ovsubon{background:var(--blf);color:#fff}#ctxm button.ovsubon .ovchev,#ctxm button.ovsubon .msub{color:#fff}"
       "#ctxm button.ovtint{background:color-mix(in srgb,var(--blf) 22%,transparent);border-left:3px solid var(--blf);padding-left:7px;color:#fff;font-weight:600}"
       "#ctxm button.ovtint .mic{color:var(--blf)}#ctxm button.ovtint:hover:not(:disabled) .mic,#ctxm button.ovtint:focus-visible .mic{color:#fff}/* task SMH */\n")
a = "#ctxm .ovchev{margin-left:auto;padding-left:10px;color:rgba(255,255,255,.45);font-size:14px;line-height:1;flex:none}"
i = s.index(a); j = s.index('\n', i) + 1; s = s[:j] + CSS + s[j:]
# the menu engine
rep("function openMenu(cx,cy,items){\n  OVM.trig=ovMTrig();", "function openMenu(cx,cy,items){\n  ovSClear();OVM.trig=ovMTrig();")
rep("function ovMClosed(){OVM.stack=[];", "function ovMClosed(){OVM.stack=[];ovSClear();")
rep("function ovMSub(i){const it=MENU[i];", "function ovMSub(i){ovSClear();const it=MENU[i];")
rep("function ovMBack(){const p=OVM.stack.pop();", "function ovMBack(){ovSClear();const p=OVM.stack.pop();")
rep("function ovRenameOpen(r){const w=ctxm.offsetWidth;", "function ovRenameOpen(r){ovSClear();const w=ctxm.offsetWidth;")
rep("function ovMBtns(){return[...ctxm.querySelectorAll('button')].filter(b=>!b.disabled&&b.getClientRects().length)}",
    "function ovMBtns(){return[...ctxm.querySelectorAll('button')].filter(b=>!b.disabled&&!b.closest('.ovfly')&&b.getClientRects().length)}")
rep("function ovMKey(e){if(ctxm.hidden)return;", "function ovMKey(e){if(ctxm.hidden)return;if(ovSKey(e))return;")
rep("if(it&&it.kids)ovMSub(+cur.dataset.i);return}", "if(it&&it.kids&&!ovSOpen(cur,it.kids,true))ovMSub(+cur.dataset.i);return}")
rep("  if(k==='Escape'){stop();if(OVM.stack.length){ovMBack();return}", "  if(k==='Escape'){stop();if(OVS.lv.length){const P=OVS.lv[0];ovSClose(0);ovMFocus(P.row);return}if(OVM.stack.length){ovMBack();return}")
rep("ctxm.addEventListener('click',e=>{const bk=e.target.closest('[data-back]');",
    "ctxm.addEventListener('click',e=>{const fl=e.target.closest('.ovfly');if(fl){e.stopImmediatePropagation();ovSClick(e,fl);return}const bk=e.target.closest('[data-back]');")
rep("if(it&&it.kids){e.stopImmediatePropagation();if(!b.disabled)ovMSub(+b.dataset.i)}},true);",
    "if(it&&it.kids){e.stopImmediatePropagation();if(!b.disabled&&!ovSOpen(b,it.kids,e.detail===0))ovMSub(+b.dataset.i)}},true);")
rep("${it.danger?' class=\"dng\"':''}${it.dis?' disabled':''}${tip}>", "${it.danger?' class=\"dng\"':it.tint?' class=\"ovtint\"':''}${it.dis?' disabled':''}${tip}>")
# the clip menu: one Warp / Warp off row
rep("{label:c.warp&&c.warp.on?'Turn warp off':'Turn warp on',act:()=>warpToggle(c)}", "smhWarpItem(c)")
B = open(os.path.join(HERE, 'smh_block.js'), encoding='utf-8').read()
B += """/* task SMH: the clip menu's Warp row. Off: 'Warp' turns warp on and opens the warp view right on the clip (the Warp tool's wzEnter).
   On: the same row reads 'Warp off', tinted, and turns it off (leaving the warp view if it is on this clip). */
const SMH_WIC='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M2 3v10M14 3v10M5 8h6M5 8l2-2M5 8l2 2M11 8l-2-2M11 8l-2 2"/></svg>';
function smhWarpItem(c){const on=!!(c.warp&&c.warp.on);return on?{label:'Warp off',tint:true,ic:SMH_WIC,sub:'Warp is on: click to turn it off for this clip',act:()=>smhWarp(c)}:{label:'Warp',ic:SMH_WIC,sub:'Turn warp on and edit right on the clip: drag the hits',act:()=>smhWarp(c)}}
function smhWarp(c){if(c.warp&&c.warp.on){try{if(WZ.on&&WZ.c===c)wzLeave()}catch(e){}warpToggle(c);return}
  try{if(!c.notes&&c.buf&&wzOk()&&wzEnter(c))return}catch(e){}warpToggle(c)}
"""
a = "function ovWarpSub(L){"
i = s.index(a); j = s.index('\n', i) + 1; s = s[:j] + B + s[j:]
open(P, 'w', encoding='utf-8').write(s); print('ok')
