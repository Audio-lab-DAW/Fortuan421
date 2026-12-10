# task KBP (Ilja, 10 Dec 2026, 01:29): a Push mode in the keyboard piano, left of Piano, chosen by itself while a Push 1 is connected:
# a mini Push that mirrors the pads (every light the Push shows, in every mode), the buttons right of the pads and the notes being played.
# python3 tools/edits/kbp_push_kb.py index.html   (needs tasks PRP and P1P; re-runnable after a rebase: stops if the block is there)
import sys
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task KBP (Ilja' in s: print('already there');sys.exit(0)
assert 'task P1P (Ilja' in s,'needs task P1P'
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor)==1,'anchor'
blk=r"""
/* task KBP (Ilja, 10 Dec 2026): the keyboard piano gets a Push mode (button left of Piano), shown only while a Push 1 is connected and
   picked by itself when the Push arrives (the mode before comes back when it goes). The mini Push mirrors what the Push shows: the 64 pads
   in the colours sent to them (Note, Drum, Session, Scales: whatever the Push shows), the 8 buttons right of the pads, and below them the
   notes being played (pads, arpeggiator), the mode, the key and the arpeggiator. Playing a mini pad with the mouse plays it like the Push.
   It redraws only on a change (pad light sent, note on or off), at most once a frame, and only the cells that changed. The Push panel (task
   P1P) opens from its Panel button; the transport's Push button stays for when the keyboard piano is closed. */
const KBP={q:0,prev:null,was:false,
  ICON:'<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="1.5" width="13" height="13" rx="1.8" fill="none" stroke="currentColor" stroke-width="1.3"/><path d="M4 4h8" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"/><g fill="currentColor">'+
    [0,1,2].map(j=>[0,1,2,3].map(i=>'<rect x="'+(3.6+i*2.3)+'" y="'+(6.2+j*2.3)+'" width="1.6" height="1.5" rx=".3"/>').join('')).join('')+'</g></svg>'};
window.KBP=KBP;
/* Live's pad palette, close enough to see: 0 off, 1-3 white shades, 4-63 colour groups of four (the 2nd of each group the full colour) */
function kbpCol(i){i=i|0;if(i<=0)return'';if(i<4)return['','#4a4d55','#9a9ea8','#eef0f4'][i];if(i<64){const g=Math.min(P1.HUE.length-1,(i-4)>>2),sh=(i-4)&3,h=P1.HUE[g][0];
  return'hsl('+h+','+(sh===0?'70%,78%':sh===1?'90%,55%':sh===2?'85%,38%':'75%,22%')+')'}return'#8a8d96'}
function kbpBi(v){v=v|0;if(v<=0)return'';const g=Math.floor((v-1)/6),b=(v-1)%6;const H=[0,35,55,120][Math.min(3,g)];return'hsl('+H+',85%,'+(b>=3?52:26)+'%)'}
const kbpHas=()=>!!p1pDev();
/* the mode button, left of Piano; hidden without a Push */
function kbpBtn(ov){ov=ov||$('#kbov');if(!ov||!ov._init)return;const sg=ov.querySelector('.seg.kbm');if(!sg)return;let b=sg.querySelector('[data-km="push"]');
  if(!b){b=document.createElement('button');b.dataset.km='push';b.title='Push: a mini Ableton Push, showing what you play and light on it';b.innerHTML=KBP.ICON+'<span>Push</span>';sg.insertBefore(b,sg.querySelector('[data-km="piano"]')||sg.firstChild)}
  const on=kbpHas();if(b.hidden===on)b.hidden=!on;if(b.classList.contains('on')!==(kbMd()==='push'))b.classList.toggle('on',kbMd()==='push')}
/* the Push arrives: Push mode; it goes: the mode before */
function kbpAuto(){const has=kbpHas();if(has&&!KBP.was){if(kbMd()!=='push'){KBP.prev=kbMd();UI.kbModePrev=KBP.prev;UI.kbMode='push';saveUI()}}
  else if(!has&&KBP.was&&kbMd()==='push'){UI.kbMode=KBP.prev||UI.kbModePrev||'piano';saveUI()}
  KBP.was=has;const ov=$('#kbov');if(ov&&ov._init){kbpBtn(ov);if(!ov.hidden){kbDraw();kbApply(ov)}}}
function kbpBody(ov){const body=ov.querySelector('.kbbody');if(!body)return null;let w=body.querySelector('.kbpu');
  if(!w){body.innerHTML='<div class="kbpu"><div class="kbpg">'+'<i></i>'.repeat(64)+'</div><div class="kbps">'+'<i></i>'.repeat(8)+'</div>'+
    '<div class="kbpf"><span class="kbpm"></span><span class="kbpn"></span><button type="button" class="kbpa" data-kbp="panel" title="Open the Push panel: arpeggiator, scales, accent">Panel</button></div></div>';w=body.querySelector('.kbpu');w._s={}}
  return w}
function kbpPaint(){const ov=$('#kbov');if(!ov||ov.hidden||!ov._init||kbMd()!=='push')return;const w=kbpBody(ov);if(!w)return;const d=p1pDev(),st=d&&d.p1,S0=w._s;
  const cells=w.firstChild.children,held=new Set();for(const[k,L] of LIVE)if(typeof k==='string'&&/^(p1d?|prp):/.test(k))held.add(L.p+(k[2]==='d'?0:24));
  for(let n=36;n<100;n++){const x=(n-36)%8,y=(n-36)>>3,el=cells[(7-y)*8+x],c=st?kbpCol(st.led.get(n)):'',k=c;if(S0[n]!==k){S0[n]=k;el.style.background=c||'';el.classList.toggle('lit',!!c)}}
  const sc=w.children[1].children;for(let k=0;k<8;k++){const v=st?kbpBi(st.btn.get(43-k)):'';if(S0['s'+k]!==v){S0['s'+k]=v;sc[k].style.background=v||''}}
  const mode=!st?'Push not connected':st.ses?'Session':st.br?'Browsing':st.scales?'Scales':(typeof p1bDT==='function'&&p1bDT())?'Drum pads':'Note';
  const ns=[...held].sort((a,b)=>a-b).slice(0,8).map(m=>P1.NN[((m%12)+12)%12]+(Math.floor(m/12)-2));
  const mt=mode+(st&&!st.ses?' · '+P1.NN[PR.root|0]+' '+PR.scale:'')+(PRP.on?' · Arp '+PRP.RATES[prpS().rate|0][0]:'')+(st&&st.accent?' · Accent':'');
  const a=w.querySelector('.kbpm'),b=w.querySelector('.kbpn');if(a.textContent!==mt)a.textContent=mt;const nt=ns.length?ns.join(' '):'';if(b.textContent!==nt)b.textContent=nt}
function kbpSoon(){if(KBP.q||UI.kbMode!=='push')return;KBP.q=requestAnimationFrame(()=>{KBP.q=0;try{kbpPaint()}catch(e){console.error('Fortuan 4:2:1 keyboard piano Push',e)}})}
/* mouse on a mini pad = the Push pad (the same code path, so layout, accent, arpeggiator and drum pads all apply) */
function kbpPad(el,on){const ov=$('#kbov'),w=ov&&ov.querySelector('.kbpu');if(!w)return;const d=p1pDev();if(!d)return;const i=[...w.firstChild.children].indexOf(el);if(i<0)return;
  const n=36+(7-(i>>3))*8+(i&7);try{d.prof.msg(d,[on?0x90:0x80,n,on?100:0])}catch(e){console.error('Fortuan 4:2:1 keyboard piano Push',e)}}
const KBPCSS=`.kbpu{flex:1;min-height:0;display:grid;grid-template-columns:minmax(0,1fr) 7%;grid-template-rows:minmax(0,1fr) auto;gap:6px 6px}
.kbpg{display:grid;grid-template-columns:repeat(8,1fr);grid-template-rows:repeat(8,1fr);gap:3px;min-height:0;padding:5px;border-radius:7px;background:#07080b;box-shadow:inset 0 1px 2px rgba(0,0,0,.75),inset 0 0 0 1px rgba(255,255,255,.04)}
.kbpg i{border-radius:3px;background:#1b1d22;box-shadow:inset 0 1px 0 rgba(255,255,255,.05);cursor:pointer;min-height:0}.kbpg i.lit{box-shadow:inset 0 1px 0 rgba(255,255,255,.4),inset 0 -1px 0 rgba(0,0,0,.25)}
.kbps{display:grid;grid-template-rows:repeat(8,1fr);gap:3px;padding:5px 0;min-height:0}.kbps i{border-radius:50%;aspect-ratio:1;max-width:100%;align-self:center;justify-self:center;width:62%;background:#1b1d22;box-shadow:inset 0 1px 0 rgba(255,255,255,.06)}
.kbpf{grid-column:1/-1;display:flex;gap:8px;align-items:center;min-width:0;font:var(--fw5) var(--fs1)/18px var(--ffu);color:var(--mut,#8d93a3)}.kbpm{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
.kbpn{flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;color:#ffe9a8;font-weight:var(--fw6)}.kbpa{height:20px;min-height:20px;padding:0 8px;flex:none}
#kbov.kbmini .kbpg{gap:2px;padding:3px}#kbov.kbmini .kbpf{display:none}`;
{const st=document.createElement('style');st.id='kbpCss';st.textContent=KBPCSS;document.head.appendChild(st)}
KBF.push={min:300,max:760,def:380};KBF.pushC={min:220,max:520,def:250};
{const _b=kbBody;kbBody=function(m,u,rows){if(m==='push')return[u,u*.62+26];if(m==='pushC')return[u,u*.6];return _b.apply(this,arguments)}}
{const _d=kbDraw;kbDraw=function(){const ov=$('#kbov');if(ov&&!ov._init)kbInit(ov);if(kbMd()==='push'&&!kbpHas()){UI.kbMode=KBP.prev||UI.kbModePrev||'piano'}
  if(kbMd()!=='push'){const r=_d.apply(this,arguments);try{kbpBtn(ov)}catch(e){}return r}
  try{const t=liveTracks()[0],cmp=!!UI.kbCompact;ov.classList.toggle('kbstrip',false);ov.classList.toggle('kbcmpw',cmp);ov.classList.toggle('kbmini',cmp);ov.classList.toggle('qw',false);
    for(const b of ov.querySelectorAll('[data-km]'))b.classList.toggle('on',b.dataset.km==='push');
    ov.querySelector('.kbinfo').textContent=(t?t.name:'select an instrument track')+' · Push';try{kbsHead(ov);kbHead(ov,kbOct*12)}catch(e){}
    kbpBtn(ov);kbpBody(ov);kbpPaint();if(!ov._ap&&ov.offsetWidth){ov._ap=1;kbApply(ov)}}catch(e){console.error('Fortuan 4:2:1 keyboard piano Push',e)}}}
/* redraw triggers: a pad or scene light sent to the Push, a note on or off, the arpeggiator */
{const _s=ctlSend;ctlSend=function(d,bytes){const r=_s.apply(this,arguments);if(UI.kbMode==='push'&&d&&d.p1&&bytes&&(bytes[0]===0x90||bytes[0]===0xB0))kbpSoon();return r}}
{const _n=noteOff;noteOff=function(){const r=_n.apply(this,arguments);if(UI.kbMode==='push')kbpSoon();return r}}
{const _o=p1On;p1On=function(){const r=_o.apply(this,arguments);if(UI.kbMode==='push')kbpSoon();return r}}
{const _o=p1bDOn;p1bDOn=function(){const r=_o.apply(this,arguments);if(UI.kbMode==='push')kbpSoon();return r}}
PRP.lis.add(()=>{if(UI.kbMode==='push')kbpSoon()});
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);if(UI.kbMode==='push')kbpSoon();return r}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_a=pf.attach,_dt=pf.detach,_y=pf.bye;
  pf.attach=function(d){const r=_a.apply(this,arguments);setTimeout(kbpAuto,0);return r};
  pf.detach=function(d){const r=_dt.apply(this,arguments);setTimeout(kbpAuto,0);return r};
  pf.bye=function(d){const r=_y.apply(this,arguments);setTimeout(kbpAuto,0);return r}}
/* mouse on the mini pads; Panel opens the Push panel */
document.addEventListener('pointerdown',e=>{const el=e.target.closest&&e.target.closest('#kbov .kbpg>i');if(el){e.preventDefault();e.stopPropagation();kbpPad(el,true);
  const up=()=>{removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);kbpPad(el,false)};addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true);return}
  if(e.target.closest&&e.target.closest('#kbov [data-kbp="panel"]')){e.stopPropagation();setTimeout(()=>{try{p1pOpen()}catch(er){}},0)}},true);
setTimeout(()=>{try{KBP.prev=UI.kbModePrev||null;if(UI.kbMode==='push'&&!kbpHas()){UI.kbMode=KBP.prev||'piano'}}catch(e){}},0);
"""
s=s.replace(anchor,blk+anchor)
open(p,'w',encoding='utf-8').write(s);print('ok')
