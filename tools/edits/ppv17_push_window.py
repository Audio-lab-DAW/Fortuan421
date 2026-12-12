# task PPV 17 (Ilja, 12 Dec 2026, 01:30-01:54): the Push window.
#  1. Resizing from a side or the bottom no longer jitters: the window hands the resize a size of its own shape (el._rzFit), and it stops
#     at its largest size, now 10% bigger than the panel's own size.
#  2. The amber screen is the Push's screen, cell for cell: 4 lines of 68 characters in 4 blocks of 17, each character in its own faint
#     LCD cell, bars and dashes drawn as the Push draws them; the arpeggiator page too (Strum, the arrow, the line and the plus on the right).
#  3. The top row is three small screens: Push 1 connected (green; red dot and grey when not), the mode (pads and knobs, each its own
#     colour), Plays: the track name in the track's colour.
#  4. The arpeggiator style buttons show their name under the shape.
#  5. Scales, Repeat, Accent and the octave keys are smaller lights in the light engine: the lit label is the lamp (not the whole key),
#     at 60% strength, with a softer glow.
#  6. On the Push pads, waves, octave numbers, scales/repeat cues and played (green) pads always use the full shade, whatever the pad
#     brightness setting.
# Edits tools/edits/ppv_block.js (then run ppv_push_panel_v2.py on index.html) and adds a light-engine hook in index.html.
# python3 tools/edits/ppv17_push_window.py index.html
import sys, os
here = os.path.dirname(os.path.abspath(__file__))
bp = os.path.join(here, 'ppv_block.js')
b = open(bp, encoding='utf-8').read()

def rep(old, new, cnt=1):
    global b
    if new in b: return
    assert b.count(old) == cnt, ('anchor', old[:80], b.count(old))
    b = b.replace(old, new)

# --- 3. header screens: markup + style
rep('''<div class="p1pTop"><i class="p1pDot"></i><b data-k="dev">Push 1</b><span data-k="mode"></span><span data-k="trk"></span>''',
    '''<div class="p1pTop"><span class="p1pHs" data-h="dev" title="Your Push 1"><i class="p1pDot"></i><b data-k="dev">Push 1</b></span><span class="p1pHs" data-h="mode" title="The mode of the Push: pads, then knobs"><b data-k="mode"></b><b data-k="km"></b></span><span class="p1pHs" data-h="trk" title="The track the pads play"><em>Plays</em><b data-k="trk"></b></span>''')
rep('''.p1pTop>button{min-height:22px;height:22px;padding:0 8px;white-space:nowrap}''',
    '''.p1pTop>button{min-height:22px;height:22px;padding:0 8px;white-space:nowrap}
/* task PPV 17: the top row as three small screens, like the Push's own: dark glass, a faint dot grid, glowing coloured text */
.p1pTop{gap:7px}.p1pTop>.p1pHs{position:relative;display:inline-flex;align-items:center;gap:7px;flex:none;max-width:250px;height:22px;box-sizing:border-box;padding:0 9px;border-radius:4px;background:#0a0b0d;box-shadow:inset 0 1px 4px rgba(0,0,0,.95),0 0 0 1px #24262c,0 1px 0 1px rgba(255,255,255,.04);font:700 11px/1 "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;letter-spacing:.02em;overflow:hidden}
.p1pTop>.p1pHs::after{content:'';position:absolute;inset:0;border-radius:inherit;pointer-events:none;background:radial-gradient(circle,transparent .55px,rgba(10,11,13,.5) .95px) 0 0/2px 2px}
.p1pTop>.p1pHs b{--c:#9aa0ab;color:var(--c);text-shadow:0 0 4px color-mix(in srgb,var(--c) 55%,transparent);font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
.p1pTop>.p1pHs em{font-style:normal;color:#6f7581;flex:none}.p1pTop>.p1pHs b:empty{display:none}
.p1pTop>.p1pHs[data-h="dev"] b{--c:#5ef08a}.p1pTop>.p1pHs[data-h="dev"].off b{--c:#7d828c;text-shadow:none}
.p1pTop .p1pDot.off{background:#ff4a3d!important;box-shadow:none!important}''')

# --- 4. style buttons with their names
rep('''PRP.STY.map(([v,t])=>'<button type="button" data-v="'+v+'" title="'+esc(t)+'" aria-label="'+esc(t)+'">'+p1pStyIcon(v)+'</button>')''',
    '''PRP.STY.map(([v,t])=>'<button type="button" data-v="'+v+'" title="'+esc(t)+'" aria-label="'+esc(t)+'">'+p1pStyIcon(v)+'<small>'+esc(t)+'</small></button>')''')
rep('''.p1pSty svg{width:30px;height:18px}''',
    '''.p1pSty svg{width:30px;height:18px}
/* task PPV 17: every style's name in small under its shape, so all can be read at once */
.p1pSty button{height:38px;grid-template-rows:20px 11px;align-content:center;row-gap:1px}.p1pSty small{display:block;max-width:100%;padding:0 2px;box-sizing:border-box;font:var(--fw5) 8.5px/11px var(--ffu);letter-spacing:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;opacity:.8}.p1pSty button.on small{opacity:1}.p1pR output{white-space:nowrap}''')

# --- 2. the screen: 4 x 68 LCD cells
rep('''.p1pMir>div{display:grid;grid-template-columns:repeat(4,1fr);gap:0 6px}.p1pMir b{white-space:pre;overflow:hidden;font-weight:inherit}''',
    '''.p1pMir>div{display:grid;grid-template-columns:repeat(4,1fr);gap:0 6px}.p1pMir b{white-space:pre;overflow:hidden;font-weight:inherit}
/* task PPV 17 (Ilja, 12 Dec 01:30): the Push's own screen, cell for cell. 4 lines; each line 4 blocks of 17 characters; every character
   sits in its own faint LCD cell (the tall rectangles you see on the real panel), bars and dashes as the Push draws them */
#p1pWin .p1pMir{grid-template-rows:repeat(4,21px);row-gap:3px;padding:9px 11px 8px;font:700 15px/21px "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;text-shadow:0 0 4px rgba(255,140,40,.7);cursor:ns-resize}
#p1pWin .p1pMir>div{grid-template-columns:repeat(4,minmax(0,1fr));gap:0 9px}
.p1pMir u{display:grid;grid-template-columns:repeat(17,minmax(0,1fr));gap:0 1.5px;text-decoration:none}
.p1pMir s{position:relative;display:block;min-width:0;height:21px;text-align:center;text-decoration:none;white-space:pre;overflow:hidden;border-radius:1px;background:rgba(255,150,64,.085)}
.p1pMir s.f::before,.p1pMir s.h::before{content:'';position:absolute;left:1px;right:1px;top:3px;bottom:3px;background:currentColor}.p1pMir s.h::before{right:50%}
.p1pMir s.e::before{content:'';position:absolute;left:1px;right:1px;top:calc(50% - 1px);height:2px;background:currentColor}
.p1pMir u.k{background:rgba(255,157,58,.06);border-radius:2px}''')
rep('''[0,1,2,3].map(()=>'<div>'+'<b></b>'.repeat(4)+'</div>').join('')''',
    '''[0,1,2,3].map(r=>'<div>'+[0,1,2,3].map(k=>'<u data-k="'+k+'">'+[...Array(17).keys()].map(j=>'<s data-c="'+(k*17+j)+'"></s>').join('')+'</u>').join('')+'</div>').join('')''')
# the screen shows the Push's lines whenever a Push is there (the arpeggiator page too); the old drawn page only without one
rep('''{const arpPg=!d||!d.p1||prpShown(d),M=B.querySelector('.p1pMir'),L=B.querySelector('.p1pLcd');
   if(L&&L.hidden!==!arpPg)L.hidden=!arpPg;if(M&&M.hidden!==arpPg)M.hidden=arpPg;
   if(arpPg){p1pLcdPaint(B,d,a);if(P1P.scv){P1P.scv=0;P1P.sig.cv=''}p1pArpDraw(B)}else{p1pMirPaint(B,d);p1pScDraw(B)}''',
    '''{const arpPg=!d||!d.p1||prpShown(d),mir=!!(d&&d.p1),M=B.querySelector('.p1pMir'),L=B.querySelector('.p1pLcd');/* PPV 17 */
   if(L&&L.hidden!==mir)L.hidden=mir;if(M&&M.hidden!==!mir)M.hidden=!mir;if(mir)p1pMirPaint(B,d);else p1pLcdPaint(B,d,a);
   if(arpPg){if(P1P.scv){P1P.scv=0;P1P.sig.cv=''}p1pArpDraw(B)}else p1pScDraw(B)''')
rep('''function p1pMirPaint(B,d){const M=B.querySelector('.p1pMir');if(!M||!d||!d.p1)return;const L=d.p1.disp||[];
  [...M.children].forEach((row,i)=>{const t=String(L[i]||'').padEnd(68);[...row.children].forEach((c,k)=>p1pTxt(c,p1pGl(t.slice(k*17,k*17+17))))})}''',
    '''/* PPV 17: one cell per character; a cell is written only when its character changes */
const P1P_CK={'\\x05':'f','\\x03':'h','\\x06':'e'};
function p1pMirPaint(B,d){const M=B.querySelector('.p1pMir');if(!M||!d||!d.p1)return;const L=d.p1.disp||[],cs=M._cs||(M._cs=[...M.querySelectorAll('s')]);if(cs.length!==272)return;
  for(let i=0;i<4;i++){const t=String(L[i]||'').padEnd(68);for(let c=0;c<68;c++){const ch=t[c],el=cs[i*68+c];if(el._ch===ch)continue;el._ch=ch;const k=P1P_CK[ch]||'';
    if(el.className!==k)el.className=k;el.textContent=k?'':ch<' '||ch==='\\x7f'?(P1P_GL[ch]||' '):ch}}}''')
rep('''function p1pMirWire(M){if(!M)return;let g=null;const knob=(e)=>{const r=M.getBoundingClientRect();return clamp(Math.floor((e.clientX-r.left)/Math.max(1,r.width)*8),0,7)};''',
    '''function p1pMirWire(M){if(!M)return;let g=null;const knob=(e)=>{const s=e.target.closest&&e.target.closest('s[data-c]');if(s&&M.contains(s)){const c=+s.dataset.c;return Math.floor(c/17)*2+(c%17>=9?1:0)}
    const r=M.getBoundingClientRect();return clamp(Math.floor((e.clientX-r.left)/Math.max(1,r.width)*8),0,7)};
  /* PPV 17: the block under the mouse is lit a little (the two knobs under it); a click without a drag on the arpeggiator page steps the value */
  M.addEventListener('pointerover',e=>{const u=e.target.closest&&e.target.closest('u[data-k]');const k=u?u.dataset.k:'';if(M._hk===k)return;M._hk=k;for(const r of M.children)for(const x of r.children)x.classList.toggle('k',x.dataset.k===k)});
  M.addEventListener('pointerleave',()=>{M._hk='';for(const x of M.querySelectorAll('u.k'))x.classList.remove('k')});
  M.addEventListener('click',e=>{const d=p1pDev();if(!d||!d.p1||d.p1.scales||!prpShown(d)||M._mv)return;try{p1pLcdStep(knob(e))}catch(er){}});''')
rep('''  M.addEventListener('pointerdown',e=>{if(e.button)return;g={i:knob(e),y:e.clientY};try{M.setPointerCapture(e.pointerId)}catch(er){}});
  M.addEventListener('pointermove',e=>{if(!g)return;const dy=g.y-e.clientY;if(Math.abs(dy)>=4){turn(g.i,dy/4);g.y=e.clientY}});''',
    '''  M.addEventListener('pointerdown',e=>{if(e.button)return;g={i:knob(e),y:e.clientY};M._mv=0;try{M.setPointerCapture(e.pointerId)}catch(er){}});
  M.addEventListener('pointermove',e=>{if(!g)return;const dy=g.y-e.clientY;if(Math.abs(dy)>=4){turn(g.i,dy/4);g.y=e.clientY;M._mv=1}});''')

# --- 1. resize: one shape, at most 10% bigger than the panel's own size
rep('''let s=F.w?(dw>=dh?cw/P1P_DW:ch/DH):Math.min(cw/P1P_DW,ch/DH);s=clamp(s,.45,1);''',
    '''let s=F.w?(dw>=dh?cw/P1P_DW:ch/DH):Math.min(cw/P1P_DW,ch/DH);s=clamp(s,.45,P1P_MAX);''')
rep('''w.style.maxWidth=(P1P_DW+bw)+'px';w.style.maxHeight=(DH+bh)+'px';''',
    '''w.style.maxWidth=Math.round(P1P_DW*P1P_MAX+bw)+'px';w.style.maxHeight=Math.round(DH*P1P_MAX+bh)+'px';''')
rep('''B.style.transform=s<.999?'scale('+s.toFixed(4)+')':'';''', '''B.style.transform=Math.abs(s-1)>.001?'scale('+s.toFixed(4)+')':'';''')
rep('''function p1pFitWire(w){let q=0;''',
    '''/* task PPV 17 (Ilja, 12 Dec 01:30): a resize from a side or the bottom jittered: the shared resize kept the other side at its start size
   on every move and the fit set it back a frame later. Now the resize asks the window first (el._rzFit) and gets a size of the panel's
   own shape, so both agree; past the largest size (10% over the panel's own size, for working far from the screen) it simply stops. */
const P1P_MAX=1.1;
function p1pRzFit(w,W,H,k){const B=w.querySelector('.p1p'),DH=B&&B.offsetHeight;if(!DH)return[W,H];const bw=w.offsetWidth-w.clientWidth,bh=w.offsetHeight-w.clientHeight,
    sw=(W-bw)/P1P_DW,sh=(H-bh)/DH,s0=P1P.fit&&P1P.fit.s||1,hz=/[ew]/.test(k),vt=/[ns]/.test(k);
  let s=hz&&!vt?sw:vt&&!hz?sh:(Math.abs(sw-s0)>=Math.abs(sh-s0)?sw:sh);s=clamp(s,.45,P1P_MAX);return[P1P_DW*s+bw,DH*s+bh]}
function p1pFitWire(w){w._rzFit=(W,H,k)=>p1pRzFit(w,W,H,k);let q=0;''')

# --- 5. the small keys: the label is the lamp, softer
rep('''LSP_HOOKS.room({sel:'#p1pWin .p1p',lit:'button.on,button[aria-pressed="true"],#p1pWin .p1pk.hot'})''',
    '''LSP_HOOKS.room({sel:'#p1pWin .p1p',lit:'button.on,button[aria-pressed="true"],#p1pWin .p1pRates .p1pk.hot,#p1pWin .p1pBlk .p1pk.hot>i'})/* PPV 17: on Scales, Repeat, Accent and the octave keys only the lit label is the lamp (a small light) */''')
rep('''.p1pk.hot{--lspLamp:rgb(var(--led))}''',
    '''.p1pk.hot{--lspLamp:rgb(var(--led))}
/* task PPV 17 (Ilja, 12 Dec 01:54): Scales, Repeat, Accent and the octave keys are small lights: a softer glow on the label, and in the light
   engine the label alone is the lamp, at 60% (data-lsp-pow), so less light falls on the key drop-down next to them */
.p1pBlk .p1pk>i{text-shadow:0 0 2.5px rgb(var(--led)/.75),0 0 6px rgb(var(--led)/.3)}''')
rep('''+'<span>'+t+'</span><i aria-hidden="true">'+t+'</i></div>'}''',
    '''+'<span>'+t+'</span><i aria-hidden="true"'+(/^data-a="(scales|arp|accent|octdn|octup)"/.test(attr)?' data-lsp-pow=".6"':'')+'>'+t+'</i></div>'}''')

# --- header painting
rep('''  {const dt=B.querySelector('.p1pDot');if(dt.classList.contains('off')!==!d)dt.classList.toggle('off',!d)}
  p1pTxt(B.querySelector('[data-k="dev"]'),d?'Push 1 connected':'Push 1 not connected');
  p1pTxt(B.querySelector('[data-k="mode"]'),!st?'':st.ses?'Session':st.br?'Browsing':st.scales?'Scales':(typeof p1bDT==='function'&&p1bDT())?'Drum pads':'Note mode');
  p1pTxt(B.querySelector('[data-k="trk"]'),t?'Plays: '+t.name:'Select an instrument track');''',
    '''  p1pHead(B,d,st,t);''')
rep('''function p1pPaint(){''',
    '''/* task PPV 17 (Ilja, 12 Dec 01:36): the three small screens on top. Connected: green; not: a red dot and grey text. The mode: what the pads
   do, then what the knobs do, each in its own colour. Plays: the track's name in the track's colour */
const P1P_MC={Note:'#ffb347',Session:'#5fe08a',Scales:'#66c8ff','Drum pads':'#ff7a59',Browse:'#c49bff',Repeat:'#ff6a8a',Device:'#ffd84a',Volume:'#4fd8ff',Pan:'#ff8fd0',Sends:'#a8f07a'};
function p1pHead(B,d,st,t){const hs=B.querySelectorAll('.p1pTop>.p1pHs');if(hs.length<3)return;const set=(el,txt,c)=>{if(!el)return;p1pTxt(el,txt);const v=c||'';if(el._c!==v){el._c=v;if(v)el.style.setProperty('--c',v);else el.style.removeProperty('--c')}};
  if(hs[0].classList.contains('off')!==!d)hs[0].classList.toggle('off',!d);{const dt=hs[0].querySelector('.p1pDot');if(dt&&dt.classList.contains('off')!==!d)dt.classList.toggle('off',!d)}
  set(hs[0].querySelector('[data-k="dev"]'),d?'Push 1 connected':'Push 1 not connected');
  const pm=!st?'':st.br?'Browse':st.ses?'Session':st.scales?'Scales':(d&&prpShown(d))?'Repeat':(typeof p1bDT==='function'&&p1bDT())?'Drum pads':'Note';
  let km='';if(st&&!st.br)try{const e=(typeof p1b==='function'?p1b(d).em:'dev')||'dev';km=e==='vol'?'Volume':e==='pan'?'Pan':e==='snd'?'Sends':'Device'}catch(e){}
  set(hs[1].querySelector('[data-k="mode"]'),pm||'No Push',P1P_MC[pm]||'');set(hs[1].querySelector('[data-k="km"]'),km,P1P_MC[km]||'');
  const tc=t&&/^#?[0-9a-f]{6}$/i.test(String(t.color||'').trim())?String(t.color).trim().replace(/^#?/,'#'):'';
  set(hs[2].querySelector('[data-k="trk"]'),t?t.name:'Select an instrument track',t?tc||'#e8ebf2':'');const em=hs[2].querySelector('em');if(em&&em.hidden!==!t)em.hidden=!t}
function p1pPaint(){''')

# --- 6. Push pads: waves, octave numbers, scales/repeat cues and played chord pads at the full shade
end = "setTimeout(()=>{try{p1pBtn()}catch(e){}},0);\n"
sec = '''/* ===== PPV 17 (Ilja, 12 Dec 01:54): on the Push pads, the waves, octave numbers, Scales/Repeat cues (task P1W, P1O) and the green
   played pads (with the chord pads the arpeggiator lights) always get the full shade, whatever the pad brightness, so they stand out ===== */
{const _h=phbHot;phbHot=function(d,n){if(P1W.own&&P1W.d===d&&P1W.sh.has(n))return true;if(_h.apply(this,arguments))return true;
  try{const st=d&&d.p1;if(st&&!st.ses&&!st.br&&!st.pmxA&&p1pArpM(d)&&PRP.held.size){const i=n-36;return p1pHeldPos().gp.has((i%8)+','+(i>>3))}}catch(e){}return false}}
'''
if 'PPV 17 (Ilja, 12 Dec 01:54): on the Push pads' not in b:
    assert b.endswith(end), 'block end'
    b = b[:-len(end)] + sec + end
open(bp, 'w', encoding='utf-8').write(b)
print('block ok')

# --- light engine hook (lane LSP): a lamp may ask for less strength with data-lsp-pow (0..1)
if len(sys.argv) > 1:
    p = sys.argv[1]; s = open(p, encoding='utf-8').read()
    a = "b.frame=el.matches(FRAME);b.pow=b.frame?.3:el.matches(SOFT)?.5:1;"
    h = a + "if(+el.dataset.lspPow>0)b.pow*=Math.min(1,+el.dataset.lspPow);/* task PPV 17 hook: a smaller, softer lamp */"
    if h not in s:
        assert s.count(a) == 1, 'lsp anchor'
        s = s.replace(a, h)
    open(p, 'w', encoding='utf-8').write(s); print('lsp hook ok')
