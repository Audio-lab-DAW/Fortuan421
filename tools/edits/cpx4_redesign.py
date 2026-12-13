"""task CPX 4 (Ilja, 13 Dec 2026): Capture window redesign, compact, icons, colours, light engine room. Run from the repo root."""
import re
H='index.html';s=open(H,encoding='utf-8').read()
if 'task CPX 4 (Ilja' in s: raise SystemExit('already applied')
def sub(a,b,cnt=1):
    global s
    assert s.count(a)==cnt,(s.count(a),a[:60]);s=s.replace(a,b)
I=lambda p,extra='':f'<svg class="c3i" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"{extra}>{p}</svg>'
keys=I('<rect x="2.5" y="4" width="15" height="12" rx="2"/><path d="M7.5 4v12M12.5 4v12"/><path d="M6 4v6M11 4v6M14 4v6" stroke-width="2.6"/>')
wave=I('<path d="M2 10h2M6 6v8M9 3v14M12 7v6M15 5v10M18 10h0"/>')
clock=I('<circle cx="10" cy="10" r="7.2"/><path d="M10 5.8V10l3 1.8"/>')
off=I('<path d="M10 3v6.5"/><path d="M5.6 5.6a6.2 6.2 0 1 0 8.8 0"/>')
spk=I('<path d="M3.5 8v4h3l4.5 3.5v-11L6.5 8z"/><path d="M14 7.2a4 4 0 0 1 0 5.6M16.2 5a7 7 0 0 1 0 10"/>')
mic=I('<rect x="7.5" y="2.5" width="5" height="9" rx="2.5"/><path d="M4.5 9.5a5.5 5.5 0 0 0 11 0M10 15v3"/>')
keep=I('<path d="M4 3.5h9.5L16.5 6.5V16a.8.8 0 0 1-.8.8H4.3a.8.8 0 0 1-.8-.8z"/><path d="M6.5 3.5v4.2h6V3.5M6.5 16.8v-5h7v5"/>')
tpl='''CAPP.innerHTML=`<h4><svg class="c3ic" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M4.2 7.2A6.8 6.8 0 1 1 3.3 11"/><path d="M2.6 4.4l1.6 2.9 3-1.2"/><circle cx="10.2" cy="10.6" r="2.9" fill="currentColor" stroke="none"/></svg>Capture<span class="cpq" tabindex="0">?<span>Fortuan keeps what you play on the selected track and, when the sound buffer is on, what you hear, even when nothing was recording. Both lanes scroll past, the newest moment on the right.<br><br><b>Drag across a lane</b> to choose a part, then press its <b>Keep</b> button. With nothing chosen, MIDI keeps your latest phrase and Sound keeps everything in the buffer. Double-click a lane to clear its choice.<br><br>The newest minute of sound is kept exactly as played; older sound is stored smaller, so 5 minutes use about half the memory.</span></span><button class="c3x" data-c3="x" title="Close" aria-label="Close">×</button></h4>
<div class="c3bar"><label class="c3rem" title="How long the sound buffer remembers">@CLOCK<select id="c3Len">${C3.lens.map(([v,l])=>`<option value="${v}">${l}</option>`).join('')}</select></label><span class="c3src" role="group" aria-label="Sound from"><button data-cps="off" title="Sound buffer off">@OFF</button><button data-cps="master" title="Remember what you hear (master output)">@SPK<b>Mix</b></button><button data-cps="in" title="Remember your audio input">@MIC<b>Input</b></button></span></div>
<div class="c3lane" data-k="midi"><div class="c3ln" title="MIDI: the notes you play">@KEYS<i class="c3lamp"></i></div><div class="c3well"><canvas class="c3cv" data-k="midi"></canvas><small class="c3chip" id="c3Mi"></small><span class="c3a0 c3am"></span><span class="c3a1">now</span></div><button class="c3k" data-c3="midi">@KEEP<b class="c3kt"></b></button></div>
<div class="c3lane" data-k="snd"><div class="c3ln" title="Sound: what you hear">@WAVE<i class="c3lamp"></i></div><div class="c3well"><canvas class="c3cv" data-k="snd"></canvas><small class="c3chip" id="c3Si"></small><span class="c3a0" id="c3A0"></span><span class="c3a1">now</span></div><button class="c3k" data-c3="snd">@KEEP<b class="c3kt"></b></button></div>`;'''
for k,v in dict(CLOCK=clock,OFF=off,SPK=spk,MIC=mic,KEYS=keys,WAVE=wave,KEEP=keep).items(): tpl=tpl.replace('@'+k,v)
i=s.index('CAPP.innerHTML=`<h4><svg class="c3ic"');j=s.index('</div>`;',s.index('<div class="c3ax">',i))+len('</div>`;')
s=s[:i]+tpl+s[j:]
# paint: text goes into .c3kt, shorter
i=s.index("  $('#c3Mi').textContent=");j=s.index("  $('#c3A0').textContent='-'+c3Fmt(RBUF.sec)};",i)+len("  $('#c3A0').textContent='-'+c3Fmt(RBUF.sec)};")
new='''  $('#c3Mi').textContent=(t?t.name+' · ':'')+(ns?ns+' note'+(ns>1?'s':''):'play something');
  $('#c3Si').textContent=src?(src==='in'?'input':'master')+(fill?' · '+c3Fmt(fill):''):'off: pick Mix or Input';
  const bm=CAPP.querySelector('[data-c3="midi"]'),bs=CAPP.querySelector('[data-c3="snd"]'),s=C3.sel.snd,kt=(b,x,tip)=>{b.querySelector('.c3kt').textContent=x;b.title=tip};
  kt(bm,C3.sel.midi?(G.length?'Keep '+G.length:'Empty'):ph?'Keep last '+ph:'Nothing',C3.sel.midi?(G.length?'Keep the '+G.length+' chosen note'+(G.length>1?'s':'')+' as a clip':'No notes in this part'):ph?'Keep your latest phrase ('+ph+' notes) as a clip':'Nothing to keep yet');bm.disabled=C3.sel.midi?!G.length:!ph;bm.classList.toggle('lit',!!(C3.sel.midi&&G.length));
  kt(bs,s?'Keep '+c3Fmt(Math.abs(s.b-s.a)/1000):src&&fill?'Keep all '+c3Fmt(fill):'Keep',s?'Keep the chosen part as a clip on a new track':src&&fill?'Keep the whole buffer as a clip on a new track':'Turn on Mix or Input first');bs.disabled=!src||!fill;bs.classList.toggle('lit',!!(s&&src));
  for(const e of CAPP.querySelectorAll('.c3am'))e.textContent='-'+c3Fmt(RBUF.sec);$('#c3A0').textContent='-'+c3Fmt(RBUF.sec)};'''
s=s[:i]+new+s[j:]
# CSS
i=s.index('const C3CSS=`');j=s.index('`;',i)
css=r'''const C3CSS=`#capPop.c3{width:410px;max-width:calc(100vw - 16px);max-height:calc(100vh - 16px);overflow:auto;padding:10px 12px 10px;gap:8px;border-radius:16px;background:linear-gradient(180deg,#252833,#1b1c24 55%,#17181f);border:1px solid rgba(255,255,255,.11);box-shadow:inset 0 1px 0 rgba(255,255,255,.07),0 24px 60px rgba(0,0,0,.6),0 2px 6px rgba(0,0,0,.4)}
#capPop.c3 h4{gap:7px;font-size:var(--fs3);letter-spacing:.01em}#capPop.c3 .c3ic{width:18px;height:18px;color:#4cc9f0;flex:none}#capPop.c3 .cpq{margin-left:auto}#capPop.c3 .cpq span{width:280px}#capPop.c3 .c3x{width:24px;min-height:24px;height:24px;padding:0;border-radius:7px;font-size:15px;line-height:1}
#capPop.c3 .c3i{width:16px;height:16px;flex:none}
#capPop.c3 .c3bar{display:flex;align-items:center;gap:8px;color:#9aa0b2;font-size:var(--fs1)}
#capPop.c3 .c3rem{display:flex;align-items:center;gap:6px;height:28px;padding:0 4px 0 9px;border-radius:9px;background:rgba(255,255,255,.04);color:#b9c2e0}#capPop.c3 .c3rem select{min-height:24px;border:0;background:transparent;color:inherit;font:inherit}
#capPop.c3 .c3src{display:flex;align-items:center;gap:2px;margin-left:auto;padding:2px;border-radius:10px;background:rgba(0,0,0,.28)}
#capPop.c3 .c3src button{display:flex;align-items:center;gap:5px;min-height:24px;padding:0 9px;font-size:var(--fs1);border-radius:8px;border-color:transparent;background:transparent;color:#9aa0b2}#capPop.c3 .c3src button b{font-weight:var(--fw6)}
#capPop.c3 .c3src button.on{background:linear-gradient(#41507a,#2f3a5c);border-color:#5b7cff;color:#fff;box-shadow:inset 0 1px 0 rgba(255,255,255,.2),0 0 9px rgba(91,124,255,.4)}#capPop.c3 .c3src button[data-cps="off"].on{background:linear-gradient(#3a3d48,#2b2d36);border-color:#6d7283;box-shadow:inset 0 1px 0 rgba(255,255,255,.12)}
#capPop.c3 .c3lane{display:grid;grid-template-columns:24px minmax(0,1fr) 62px;gap:7px;align-items:stretch}
#capPop.c3 .c3ln{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:7px;border-radius:9px;background:rgba(255,255,255,.035);color:#3ecf8e}#capPop.c3 .c3lane[data-k="snd"] .c3ln{color:#ff7a70}
#capPop.c3 .c3lamp{width:6px;height:6px;border-radius:50%;flex:none;background:#3ecf8e;box-shadow:0 0 6px rgba(62,207,142,.85)}#capPop.c3 .c3lane[data-k="snd"] .c3lamp{background:#ff6a60;box-shadow:0 0 6px rgba(255,106,96,.85)}
#capPop.c3 .c3well{position:relative;border-radius:10px;padding:0;background:#0a0b10;box-shadow:inset 0 2px 3px rgba(0,0,0,.8),inset 0 -1px 0 rgba(255,255,255,.07),0 1px 0 rgba(255,255,255,.05);overflow:hidden}
#capPop.c3 .c3cv{display:block;width:100%;height:64px;background:transparent;border-radius:0;cursor:crosshair;touch-action:none}#capPop.c3 .c3lane[data-k="snd"] .c3cv{height:64px}
#capPop.c3 .c3chip{position:absolute;left:7px;top:5px;max-width:calc(100% - 14px);padding:1px 7px;border-radius:7px;background:rgba(10,11,16,.72);color:#aeb4c6;font-size:10.5px;line-height:15px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;pointer-events:none}
#capPop.c3 .c3a0,#capPop.c3 .c3a1{position:absolute;bottom:3px;font-size:10px;line-height:12px;color:#6f7588;pointer-events:none}#capPop.c3 .c3a0{left:7px}#capPop.c3 .c3a1{right:7px}
#capPop.c3 .c3k{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:5px;min-height:0;padding:4px;border-radius:10px;white-space:normal;text-align:center;line-height:1.15;font-size:var(--fs1);background:linear-gradient(#2c2f3a,#23252e);border:1px solid rgba(255,255,255,.12);box-shadow:inset 0 1px 0 rgba(255,255,255,.08),0 1px 2px rgba(0,0,0,.4);color:#c4c9d8}#capPop.c3 .c3k .c3i{width:18px;height:18px}#capPop.c3 .c3k b{font-weight:var(--fw6)}
#capPop.c3 .c3k:disabled{opacity:.45}#capPop.c3 .c3lane[data-k="midi"] .c3k.lit{background:linear-gradient(#41b985,#2c8a60);border-color:#62e0a8;color:#04150d;box-shadow:inset 0 1px 0 rgba(255,255,255,.35),0 0 14px rgba(62,207,142,.45)}
#capPop.c3 .c3lane[data-k="snd"] .c3k.lit{background:linear-gradient(#ff7b70,#d9483f);border-color:#ff9d94;color:#1c0402;box-shadow:inset 0 1px 0 rgba(255,255,255,.35),0 0 14px rgba(255,106,96,.45)}
#capPop.c3 #st15More{padding:0;background:none;border:0;border-top:1px solid rgba(255,255,255,.07);border-radius:0;padding-top:6px}#capPop.c3 #st15More>summary{cursor:pointer;color:#9aa0b2;font-weight:var(--fw5);font-size:var(--fs1);list-style:none}#capPop.c3 #st15More>summary::before{content:'▸ ';}#capPop.c3 #st15More[open]>summary::before{content:'▾ '}
#capPop.c3 #st15More[open]{display:grid;grid-template-columns:1fr 1fr;gap:6px 12px}#capPop.c3 #st15More>summary{grid-column:1/3}#capPop.c3 #st15More .cprow{display:flex;flex-direction:column;gap:3px;font-size:var(--fs1);color:#9aa0b2}#capPop.c3 #st15More .cprow select{min-height:26px;width:100%}'''
s=s[:i]+css+s[j:]
# light engine room (once, on first open)
sub("capOpen=function(){if(CAPP){capClose();return}const b=$('#bCap');if(!b)return;if(typeof cpxHistClose==='function')cpxHistClose();","capOpen=function(){if(CAPP){capClose();return}const b=$('#bCap');if(!b)return;if(typeof cpxHistClose==='function')cpxHistClose();if(!C3.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){C3.lsp=true;try{LSP_HOOKS.material('#capPop','matte');LSP_HOOKS.relief('#capPop .c3k,#capPop .c3src button,#capPop .c3rem',2);LSP_HOOKS.relief('#capPop .c3well',-2);LSP_HOOKS.room({sel:'#capPop',lit:'#capPop .c3k.lit,#capPop .c3src button.on'})}catch(e){}}")
# name
s=s.replace('/* keep the whole window on the screen','/* task CPX 4 (Ilja, 13 Dec 2026): Capture window compact, icons, light-engine room */\n/* keep the whole window on the screen',1)
open(H,'w',encoding='utf-8').write(s);print('ok')
