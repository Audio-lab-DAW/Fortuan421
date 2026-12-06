# for: task KBR (keyboard piano redesign, Ilja 6 Dec 2026). Re-runnable on a fresh index.html: python3 tools/edits/kbr_keyboard_redesign.py index.html
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  c=s.count(a)
  assert c==n,(c,a[:90])
  s=s.replace(a,b)

ICP='<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="2.5" width="13" height="11" rx="1.6" fill="none" stroke="currentColor" stroke-width="1.3"/><path d="M5.8 3v10M10.2 3v10" stroke="currentColor" stroke-width="1.1"/><g fill="currentColor"><rect x="4.5" y="3" width="2.6" height="5.6" rx=".5"/><rect x="8.9" y="3" width="2.6" height="5.6" rx=".5"/></g></svg>'
ICQ='<svg viewBox="0 0 16 16" aria-hidden="true"><rect x=".9" y="3.2" width="14.2" height="9.6" rx="1.7" fill="none" stroke="currentColor" stroke-width="1.3"/><g fill="currentColor"><rect x="3" y="5.3" width="1.7" height="1.6" rx=".35"/><rect x="5.6" y="5.3" width="1.7" height="1.6" rx=".35"/><rect x="8.2" y="5.3" width="1.7" height="1.6" rx=".35"/><rect x="10.8" y="5.3" width="1.7" height="1.6" rx=".35"/><rect x="4.2" y="7.6" width="1.7" height="1.6" rx=".35"/><rect x="6.9" y="7.6" width="1.7" height="1.6" rx=".35"/><rect x="9.6" y="7.6" width="1.7" height="1.6" rx=".35"/><rect x="4.8" y="9.9" width="6.4" height="1.4" rx=".5"/></g></svg>'
ICD='<svg viewBox="0 0 16 16" aria-hidden="true" fill="currentColor"><rect x="1.5" y="1.5" width="5.8" height="5.8" rx="1.4"/><rect x="8.7" y="1.5" width="5.8" height="5.8" rx="1.4" opacity=".6"/><rect x="1.5" y="8.7" width="5.8" height="5.8" rx="1.4" opacity=".6"/><rect x="8.7" y="8.7" width="5.8" height="5.8" rx="1.4"/></svg>'
ICPIN='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M6 2h4l-.5 4 2.5 2.5H4L6.5 6zM8 8.5V14"/></svg>'
ICHIDE='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" aria-hidden="true"><path d="M3.5 8h9"/></svg>'

# ---- HTML of the window head: power switch far left, drag grip, icons on the modes, octave keys, compact, pin, hide
old_init=s[s.index('function kbInit(ov){ov._init=1;'):s.index('\n  const w=UI.kbw;if(w)')]
new_init=('function kbInit(ov){ov._init=1;ov.innerHTML=`<div class="kbh"><button class="kbpow" role="switch" aria-checked="true" aria-label="Keyboard piano input"><i></i></button><span class="kbgrip" title="Drag to move"></span><b class="kbg">Keyboard piano</b><span class="kbinfo"></span><span class="ibsp"></span>'
 '<div class="seg kbm"><button data-km="piano" title="Piano">'+ICP+'<span>Piano</span></button><button data-km="qwerty" data-ql="1" title="QWERTY: which computer key plays which note">'+ICQ+'<span>QWERTY</span></button><button data-km="pads" title="Pads: drum pads">'+ICD+'<span>Pads</span></button></div>'
 '<span class="kboct" title="Octave: press the ↓ and ↑ arrow keys (or click)"><button data-ko="-1" aria-label="Octave down (↓ key)">↓</button><b class="kbol"></b><button data-ko="1" aria-label="Octave up (↑ key)">↑</button></span>'
 '<button class="kbc" data-kc="1"></button><button class="kbpin" aria-pressed="false" title="Pin: see-through glass, no frame">'+ICPIN+'</button><button class="kbhide" title="Hide (keeps the keyboard piano on)">'+ICHIDE+'</button></div><div class="kbbody"></div>`;ov._rz=0;try{rzScan()}catch(e){}kbGlass();'
 'ov._rzFit=(w,h,k)=>kbFit(ov,w,h,k);ov._rzEnd=()=>{ov._rzS=null;kbSave()};')
rep(old_init,new_init.replace('`','`',))

# drag: snap (dock) to the screen edges
rep("ov.addEventListener('pointermove',e=>{if(!d)return;const z=ZOOM;ov.style.left=clamp(d.l+(e.clientX-d.x0)/z,0,innerWidth/z-80)+'px';ov.style.top=clamp(d.t+(e.clientY-d.y0)/z,0,innerHeight/z-30)+'px'});",
 "ov.addEventListener('pointermove',e=>{if(!d)return;const z=ZOOM,vw=innerWidth/z,vh=innerHeight/z,W=ov.offsetWidth,H=ov.offsetHeight,G=14;let L=clamp(d.l+(e.clientX-d.x0)/z,0,Math.max(0,vw-W)),T=clamp(d.t+(e.clientY-d.y0)/z,0,Math.max(0,vh-H));if(L<G)L=0;else if(Math.abs(L+W-vw)<G)L=vw-W;if(T<G)T=0;else if(Math.abs(T+H-vh)<G)T=vh-H;ov.style.left=L+'px';ov.style.top=T+'px'});")

# clicks: modes keep their own size; compact; octave keys; power; pin
rep("ov.addEventListener('click',e=>{const m=e.target.closest('[data-km]');if(m){UI.kbMode=m.dataset.km;UI.kbCompact=false;saveUI();kbDraw();return}if(e.target.closest('[data-kc]')){UI.kbCompact=!UI.kbCompact;saveUI();if(UI.kbCompact){ov._h=ov.offsetHeight;ov.style.height='auto'}else if(ov._h)ov.style.height=ov._h+'px';kbDraw();return}if(e.target.closest('.kbhide'))kbHide()});",
 "ov.addEventListener('click',e=>{const m=e.target.closest('[data-km]');if(m){UI.kbMode=m.dataset.km;UI.kbCompact=false;saveUI();kbDraw();kbApply(ov);return}if(e.target.closest('[data-kc]')){UI.kbCompact=!UI.kbCompact;saveUI();if(UI.kbCompact){ov._h=ov.offsetHeight;ov.style.height='auto';if(ov.offsetWidth<460)ov.style.width='460px'}kbDraw();if(!UI.kbCompact)kbApply(ov);return}"
 "const ko=e.target.closest('[data-ko]');if(ko){kbOct=clamp(kbOct+(+ko.dataset.ko),0,7);kbDraw();return}if(e.target.closest('.kbpow')){kbPower(!!UI.kbOff);return}if(e.target.closest('.kbpin')){UI.kbPin=!UI.kbPin;saveUI();kbGlass();kbDraw();kbApply(ov);return}if(e.target.closest('.kbhide'))kbHide()});")

# old private resize handles go: the shared window handles (rzScan) now resize it through kbFit
a=s.index("  {let R=null;ov.addEventListener('pointerdown',e=>{const h=e.target.closest('[data-rz]');")
b=s.index("\n",s.index("const end=()=>{if(R){R=null;kbSave()}};",a))
s=s[:a]+s[b+1:]
# on-screen keys do nothing while the power switch is off
rep("let held=null;ov.addEventListener('pointerdown',e=>{const pd=","let held=null;ov.addEventListener('pointerdown',e=>{if(UI.kbOff&&e.target.closest('.kbbody'))return;const pd=")

# piano rows follow the snapped setting, not the height
rep("dbl=mode==='piano'&&!cmp&&H>200,","dbl=mode==='piano'&&!cmp&&UI.kbRows===2,")
rep("ov.querySelector('.kbinfo').textContent=`${t?t.name:'select an instrument track'} · ${nname(base)}–${nname(base+31)} · ↑↓ octave${CAPS?' · Caps Lock':''}`;",
 "ov.querySelector('.kbinfo').textContent=UI.kbOff?'off: keys play nothing':`${t?t.name:'select an instrument track'} · ${nname(base)}–${nname(base+31)}${CAPS?' · Caps Lock':''}`;kbHead(ov,base);")
rep("  else body.innerHTML=`<div class=\"kbk2\">${kbPianoHTML(0,31,base,lit,kbLab())}</div>`}",
 "  else body.innerHTML=`<div class=\"kbk2\">${kbPianoHTML(0,31,base,lit,kbLab())}</div>`;\n  if(!ov._ap&&ov.offsetWidth){ov._ap=1;if(!cmp)kbApply(ov)}}")
# QWERTY: the octave row moves to the head (the arrow keys are shown there for every mode)
rep("${row(KBROW.z,2.3)}<div class=\"qr qoct\"><span class=\"qk qf\"><b>↑</b><small>octave up</small></span><span class=\"qk qf\"><b>↓</b><small>octave down</small></span></div></div>`}","${row(KBROW.z,2.3)}</div>`}")

# computer keys: the power switch turns them off while the window stays open (MIDI keyboards are not touched)
rep("  if(!$('#ib').hidden||e.metaKey||e.ctrlKey||e.altKey||typing(e))return;if(!liveTracks().length)return;\n  if(kbOn()&&(e.key==='ArrowUp'",
    "  if(!$('#ib').hidden||e.metaKey||e.ctrlKey||e.altKey||typing(e))return;if(kbOn()&&UI.kbOff)return;if(!liveTracks().length)return;\n  if(kbOn()&&(e.key==='ArrowUp'")
# closing the window resets the switch, so it opens switched on
rep("function kbSync(){$('#bKbd')","function kbSync(){if(!kbOn()&&UI.kbOff)UI.kbOff=false;$('#bKbd')")

JS=r'''
/* ===== task KBR (Ilja, 6 Dec 2026): the keyboard piano window redesigned. Each mode keeps its own shape (QWERTY wide, Pads square, Piano
   its own) and resizing only scales it; dragging the Piano's top or bottom edge snaps between one and two rows. Power switch at the far
   left (computer keys on/off, the window stays), icons on the modes, the ↑ ↓ octave keys in the head, a clearer compact/full icon, and a
   pin that turns the window into frameless glass with only a drag grip and the pin. Sizes per mode in UI.kbSz, rows in UI.kbRows. ===== */
const KBF={piano:{min:22,max:60,def:34},qwerty:{min:300,max:1100,def:640},pads:{min:326,max:620,def:330}};
const KBCMP='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M8 1.5v5.2M5.4 4.3 8 6.9l2.6-2.6"/><rect x="1.5" y="9.5" width="13" height="4" rx="1" fill="currentColor" stroke="none"/></svg>',
  KBFULL='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="1.5" y="1.5" width="13" height="13" rx="1.6" stroke-dasharray="2.2 1.6" opacity=".7"/><path d="M8 11.5V4.5M5.4 7.1 8 4.5l2.6 2.6"/></svg>';
const kbMd=()=>UI.kbMode||'piano';
function kbBody(m,u,rows){if(m==='piano'){const kh=u*3.1;return rows===2?[12*u,2*kh+6]:[19*u,kh]}if(m==='qwerty')return[u,u/3.3];return[u,u]}
function kbUnit(m){const f=KBF[m],s=UI.kbSz||{};return clamp(+s[m]||f.def,f.min,f.max)}
function kbChrome(ov){const b=ov.querySelector('.kbbody');if(!b||!ov.offsetWidth||!b.offsetWidth)return[22,UI.kbPin?36:52];return[ov.offsetWidth-b.offsetWidth,ov.offsetHeight-b.offsetHeight]}
function kbDims(ov,m,u,rows,ch){const f=m==='piano'&&rows===2?{min:28,max:KBF.piano.max}:KBF[m],[cx,cy]=ch||kbChrome(ov),z=ZOOM||1,vw=innerWidth/z-12,vh=innerHeight/z-12;u=clamp(u,f.min,f.max);let[bw,bh]=kbBody(m,u,rows);
  const k=Math.min(1,(vw-cx)/bw,(vh-cy)/bh);if(k<1){u=Math.max(f.min,u*k);[bw,bh]=kbBody(m,u,rows)}return{u,w:Math.round(bw+cx),h:Math.round(bh+cy)}}
function kbKeep(ov){const z=ZOOM||1,vw=innerWidth/z,vh=innerHeight/z,l=ov.offsetLeft,t=ov.offsetTop,W=ov.offsetWidth,H=ov.offsetHeight;
  if(l+W>vw)ov.style.left=Math.max(0,vw-W)+'px';if(t+H>vh)ov.style.top=Math.max(0,vh-H)+'px'}
function kbApply(ov){ov=ov||$('#kbov');if(!ov||UI.kbCompact)return;const m=kbMd(),rows=m==='piano'&&UI.kbRows===2?2:1,ch=kbChrome(ov),d=kbDims(ov,m,kbUnit(m),rows,ch);
  ov.style.width=d.w+'px';ov.style.height=d.h+'px';const c2=kbChrome(ov);if(Math.abs(c2[1]-ch[1])>1||Math.abs(c2[0]-ch[0])>1){const d2=kbDims(ov,m,d.u,rows,c2);ov.style.width=d2.w+'px';ov.style.height=d2.h+'px'}kbKeep(ov)}
/* the shared resize handles ask this for the size: the unit comes from the dragged side, the shape from the mode */
function kbFit(ov,w,h,k){if(UI.kbCompact)return[Math.max(460,w),ov.offsetHeight];const m=kbMd(),ch=kbChrome(ov),[cx,cy]=ch;
  let S=ov._rzS;if(!S)S=ov._rzS={w:ov.offsetWidth,h:ov.offsetHeight,rows:m==='piano'&&UI.kbRows===2?2:1,u:kbUnit(m)};
  let rows=S.rows,u=S.u;const horz=!/[ns]/.test(k),vert=!/[ew]/.test(k);
  const uW=x=>m==='piano'?(x-cx)/(rows===2?12:19):(x-cx),uH=y=>m==='piano'?(rows===2?(y-cy-6)/6.2:(y-cy)/3.1):m==='qwerty'?(y-cy)*3.3:(y-cy);
  if(m==='piano'&&vert){/* top or bottom edge on the Piano: snap between one and two rows, same key size */const SN=34;if(S.rows===1&&h>S.h+SN)rows=2;else if(S.rows===2&&h<S.h-SN)rows=1;else rows=S.rows}
  else if(horz)u=uW(w);else if(vert)u=uH(h);else{const a=uW(w)/S.u,b=uH(h)/S.u;u=S.u*(Math.abs(a-1)>Math.abs(b-1)?a:b)}
  const d=kbDims(ov,m,u,rows,ch);UI.kbSz=Object.assign({},UI.kbSz,{[m]:+d.u.toFixed(2)});if(m==='piano'&&(UI.kbRows===2?2:1)!==rows){UI.kbRows=rows;kbDraw()}return[d.w,d.h]}
function kbPower(on){UI.kbOff=!on;saveUI();if(!on)for(const k of[...LIVE.keys()])if(typeof k==='string'&&(k[0]==='c'||k.startsWith('m:')))noteOff(k);kbDraw();toast(on?'Keyboard piano on: your keys play notes again.':'Keyboard piano off: your keys work as shortcuts again. The window stays open.')}
function kbGlass(){try{if(!GLFSEL.some(x=>x[0]==='#kbov.kbpinned'))GLFSEL.push(['#kbov.kbpinned','window']);GLF.cand=null}catch(e){}}
/* the head: switch, pin, compact icon, octave name, narrow widths drop the title, then the text of the mode buttons */
function kbHead(ov,base){const W=ov.offsetWidth,cmp=!!UI.kbCompact,pin=!!UI.kbPin,off=!!UI.kbOff,m=kbMd();
  ov.classList.toggle('kbpinned',pin);ov.classList.toggle('kboff',off);
  ov.dataset.kbm=cmp?'cmp':m;const qs=x=>ov.querySelector(x),bw=(qs('.kbbody')||{}).offsetWidth||0;ov.style.setProperty('--ku',(m==='qwerty'?Math.max(18,(bw-48)/13):m==='pads'?bw/4:40)+'px');
  const pw=qs('.kbpow');if(pw){pw.setAttribute('aria-checked',String(!off));pw.title=off?'Turn the keyboard piano on (your keys play notes)':'Turn the keyboard piano off (keys go back to shortcuts, the window stays open)'}
  const pn=qs('.kbpin');if(pn){pn.setAttribute('aria-pressed',String(pin));pn.title=pin?'Unpin: back to a normal window':'Pin: see-through glass, no frame. Drag it by the grip, dock it at a screen edge or leave it anywhere'}
  const c=qs('.kbc');if(c&&c._c!==cmp){c._c=cmp;c.innerHTML=(cmp?KBFULL:KBCMP)+`<span>${cmp?'Full':'Compact'}</span>`;c.title=cmp?'Full size: back to the big keyboard':'Compact: a thin one-row strip';c.setAttribute('aria-label',c.title)}
  const ol=qs('.kbol');if(ol)ol.textContent=nname(base);
  const hk=W+'|'+m+cmp+pin+off,h=qs('.kbh');if(h&&ov._hw!==hk){ov._hw=hk;ov.classList.remove('kbn1','kbn2','kbn3');for(const n of['kbn1','kbn2','kbn3']){if(h.scrollWidth<=h.clientWidth+1)break;ov.classList.add(n)}}}
{const st=document.createElement('style');st.textContent=[
 '#kbov{min-width:0!important;min-height:0!important;max-width:none!important;max-height:none!important;transition:background-color .2s ease,box-shadow .2s ease}',
 '#kbov>.kbrz{display:none}',
 '#kbov .kbh{gap:7px;align-items:center;min-width:0;height:26px}#kbov .kbh .ibsp{flex:1;min-width:4px}',
 '#kbov .kbg{flex:none;white-space:nowrap}#kbov .kbinfo{flex:0 1 auto;min-width:110px;max-width:240px}',
 '#kbov .kbh button svg{width:14px;height:14px;flex:none}',
 '#kbov .kbm{flex:none}#kbov .kbm button{display:inline-flex;align-items:center;gap:5px;padding:0 9px}',
 '#kbov .kbc,#kbov .kbpin,#kbov .kbhide{display:inline-flex;align-items:center;justify-content:center;gap:5px;flex:none;width:auto;min-width:26px;padding:0 6px}',
 '#kbov .kbc span{font:var(--fw6) var(--fs1) var(--ffu)}',
 '#kbov .kbpin[aria-pressed=true]{color:#fff;background:var(--blue);border-color:var(--blue)}',
 /* power switch */
 '#kbov .kbpow{all:unset;box-sizing:border-box;flex:none;position:relative;width:34px;height:18px;border-radius:9px;cursor:pointer;background:#2fbf71;box-shadow:inset 0 0 0 1px rgba(255,255,255,.18),0 0 10px rgba(47,191,113,.35);transition:background .15s,box-shadow .15s}',
 '#kbov .kbpow i{position:absolute;top:2px;left:18px;width:14px;height:14px;border-radius:50%;background:#fff;box-shadow:0 1px 3px rgba(0,0,0,.5);transition:left .15s}',
 '#kbov .kbpow i::after{content:"";position:absolute;left:6.3px;top:3.5px;width:1.4px;height:7px;border-radius:1px;background:#2fbf71}',
 '#kbov.kboff .kbpow{background:#3a3d46;box-shadow:inset 0 0 0 1px rgba(255,255,255,.14)}#kbov.kboff .kbpow i{left:2px}#kbov.kboff .kbpow i::after{background:#777b86}',
 '#kbov .kbpow:focus-visible{outline:1px solid var(--blf,#4c8dff);outline-offset:2px}',
 '#kbov.kboff .kbbody{opacity:.3;filter:grayscale(1);pointer-events:none}#kbov.kboff .kbinfo{color:#c9a15a}',
 /* drag grip */
 '#kbov .kbgrip{flex:none;width:10px;height:16px;border-radius:3px;cursor:grab;background:radial-gradient(circle,rgba(255,255,255,.5) 1.1px,transparent 1.4px) 0 0/5px 5px;opacity:.75}',
 /* octave keys */
 '#kbov .kboct{flex:none;display:inline-flex;align-items:center;gap:3px;padding:0 2px}',
 '#kbov .kboct button{min-width:22px!important;width:22px;height:20px;min-height:20px!important;padding:0!important;border-radius:5px;font:var(--fw6) 12px/1 var(--ffu);color:#8fe3ff;background:linear-gradient(#2a2d36,#1a1c22);border:1px solid rgba(76,201,240,.4);box-shadow:inset 0 -2px 0 rgba(0,0,0,.45)}',
 '#kbov .kboct button:hover{color:#fff;border-color:#4cc9f0}#kbov .kbol{min-width:24px;text-align:center;font:var(--fw6) var(--fs1) var(--ffu);color:#cfe6ff}',
 /* narrow widths */
 '#kbov.kbn1 .kbinfo{display:none}#kbov.kbn2 .kbg,#kbov.kbn2 .kbm span,#kbov.kbn2 .kbc span{display:none}#kbov.kbn2 .kbm button{padding:0 7px}#kbov.kbn3 .kbol{display:none}',
 /* QWERTY: fixed key width, so the shape holds */
 '#kbov .qwerty{font-size:calc(var(--ku,40px)*.33);gap:4px}#kbov .qr{gap:4px}#kbov .qk{flex:0 0 var(--ku,40px);max-width:none;min-width:0}',
 '#kbov .kbpad b{font-size:clamp(12px,calc(var(--ku,80px)*.22),26px)}#kbov .kbpad small{font-size:clamp(9px,calc(var(--ku,80px)*.12),14px)}',
 /* pinned: frameless glass, only the grip and the pin */
 '#kbov.kbpinned{background:rgba(var(--gtr2),.32)!important;border-color:transparent!important;box-shadow:none!important;padding:4px 8px 8px}',
 '#kbov.kbpinned.glfsol{background:rgb(var(--gtr2))!important}#kbov.kbpinned::before,#kbov.kbpinned::after{display:none!important}',
 '#kbov.kbpinned .kbh{height:20px;margin-bottom:4px;justify-content:center;gap:6px}#kbov.kbpinned .kbh>:not(.kbgrip):not(.kbpin){display:none!important}',
 '#kbov.kbpinned .kbgrip{width:28px;height:12px;background-size:5px 4px;opacity:.85}#kbov.kbpinned .kbpin{height:20px;min-height:20px!important;min-width:22px;padding:0}',
 '#kbov.kbpinned .rzh svg{opacity:.35}'
].join('');document.head.appendChild(st)}
'''
anchor="const typing=e=>{const tg=e.target;"
rep(anchor,JS.strip('\n')+'\n'+anchor)
# reset list: the new settings
rep("['Keyboard piano',['kbPiano','kbMode','kbw','kbCompact','kbHidden']]","['Keyboard piano',['kbPiano','kbMode','kbw','kbCompact','kbHidden','kbSz','kbRows','kbPin','kbOff']]")
open(P,'w',encoding='utf-8').write(s);print('ok')
