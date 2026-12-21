/* ===== task SXA (Ilja, 16 Dec 2026): the Settings window's card (bottom left of the menu) shows the axolotl instead of the moving planets.
   "Put the axolotl in the bottom left on the settings where now the planets are moving ... you can have it zoomed in or cut off, show me different versions."
   The picture is the splash card's own picture (read once from #spwCss, not stored twice; JPEG or WebP), brightened with the same fixed filter as the splash card and the About
   window. Static: CSS only, no canvas, no loop, no timer (cpu-rules); the orbit painter of this card (fbmCard) is taken off the moving-marks loop.
   Four looks, UI.sxaAx = 1..4 (SXA.set(n) saves it):
     1 Whole:  the whole axolotl, fully inside the card with a margin above the name, at every card size (sized by container units).
     2 Head:   zoomed in on the head and gills, fully inside with a margin.
     3 Rising: big, head at the top, the body cut off by the card's bottom edge (on purpose).
     4 Scene:  the splash picture filling the card, the axolotl on the right (cut by the card's edge on purpose).
   UI.sxaX = false brings the planets back. Test: tools/ui-tests/taskSXA.py (1 and 2 must never touch the card's edge; 3 and 4 are marked as intended crops).
   Edit script: tools/edits/sxa/sxa_insert.py ===== */
const SXA={n:0,V:{1:'Whole',2:'Head',3:'Rising',4:'Scene'},DEF:1,
  /* where the axolotl is in the picture (fractions of the splash picture, task SPX wireframe axolotl): x, y, width, height, centre x */
  BOX:{whole:[.104,.102,.402,.76,.305],head:[.21,.102,.29,.43,.355]},
  set(n){n=Math.round(+n);if(!SXA.V[n])return sxaV();UI.sxaAx=n;try{saveUI()}catch(e){}sxaCard();return n}};
function sxaV(){const v=Math.round(+(UI.sxaAx==null?SXA.DEF:UI.sxaAx));return SXA.V[v]?v:SXA.DEF}
function sxaImg(){if(document.getElementById('sxaImgCss'))return true;try{/* task SPX 3: the black-background axolotl of the About window (#abaImgData, WebP), decoded once into a blob URL */
  const d=document.getElementById('abaImgData'),b=d&&d.textContent.trim();if(!b)return false;const s=atob(b),a=new Uint8Array(s.length);for(let i=0;i<s.length;i++)a[i]=s.charCodeAt(i);
  const u=URL.createObjectURL(new Blob([a],{type:'image/webp'})),st=document.createElement('style');st.id='sxaImgCss';st.textContent='#setNav .navAtom .sxaA{background-image:url('+u+')}';document.head.appendChild(st);return true}catch(e){return false}}
function sxaCard(){const el=document.querySelector('#setNav .navAtom');if(!el)return false;
  if(UI.sxaX===false){el.classList.remove('sxaOn');try{fbmKick()}catch(e){}return false}
  if(!sxaImg()){if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',()=>{try{sxaCard()}catch(e){}},{once:true});return false}
  let w=el.querySelector(':scope>.sxaW');if(!w){w=document.createElement('div');w.className='sxaW';w.setAttribute('aria-hidden','true');w.innerHTML='<div class="sxaA"></div>';el.insertBefore(w,el.firstChild)}
  el.classList.add('sxaOn');el.dataset.sxa=String(sxaV());
  /* the planets of this card stop: their canvas leaves the moving-marks loop (FBMK), so nothing is drawn behind the picture */
  try{const cv=el.querySelector('canvas.fbmC');if(cv&&FBMK&&FBMK.e){for(let i=FBMK.e.length-1;i>=0;i--)if(FBMK.e[i].cv===cv)FBMK.e.splice(i,1)}}catch(e){}
  SXA.n++;return true}
{const st=document.createElement('style');st.id='sxaCss';
 const box=(b,m)=>'--bx:'+b[0]+';--by:'+b[1]+';--bw:'+b[2]+';--bh:'+b[3]+';--cx:'+b[4]+';--m:'+m+'px;';
 st.textContent=
  'html body #setNav .navAtom.sxaOn,html body #setNav .navAtom.sxaOn.ab2c.fbmOn{background:#05090c!important;overflow:hidden!important;border-radius:5px!important;border-color:rgba(170,222,226,.12)!important}'
 +'#setNav .navAtom.sxaOn>canvas{display:none!important}'
 +'#setNav .navAtom.sxaOn>.sxaW{position:absolute;inset:0;container-type:size;overflow:hidden;pointer-events:none;z-index:0;border-radius:inherit}'
 /* the name block sits on a soft dark floor, so it reads on every look */
 +'#setNav .navAtom.sxaOn>.sxaW::after{content:"";position:absolute;z-index:1;left:0;right:0;bottom:0;height:min(104px,62cqh);background:linear-gradient(0deg,rgba(5,9,12,.92) 0%,rgba(5,9,12,.7) 45%,rgba(5,9,12,0) 100%)}'
 +'#setNav .navAtom.sxaOn .sxaA{position:absolute;aspect-ratio:2.3324;background-color:#04080b;background-position:center;background-size:100% 100%;background-repeat:no-repeat;filter:none}'
 /* 1 and 2: fitted. --tb is the room the name takes at the bottom; the box (--bx..--bh of the picture) is as large as the card allows with --m on every side */
 +'#setNav .navAtom.sxaOn[data-sxa="1"] .sxaA,#setNav .navAtom.sxaOn[data-sxa="2"] .sxaA{--tb:95px;--mx:10px;--A:calc(100cqh - var(--tb) - var(--m));'
 +'--ih:min(calc(var(--A) / var(--bh)),calc((100cqw - 2*var(--mx)) / (2.3324*var(--bw))));height:var(--ih);'
 +'left:calc(50cqw - 2.3324*var(--cx)*var(--ih));top:min(0px,calc(var(--m) + (var(--A) - var(--bh)*var(--ih)) / 2 - var(--by)*var(--ih)));'
 +'}'
 /* the picture's own edges never show: it fades into the card's colour at its sides and bottom (#030608 under the 1.6 brightness = the card's #05090c); no mask, a plain gradient on a still picture */
 +'#setNav .navAtom.sxaOn[data-sxa="1"] .sxaA::after,#setNav .navAtom.sxaOn[data-sxa="2"] .sxaA::after{content:"";position:absolute;inset:-1px;background:linear-gradient(90deg,#04080b 0%,rgba(4,8,11,0) 22%,rgba(4,8,11,0) 78%,#04080b 100%),linear-gradient(0deg,#04080b 0%,rgba(4,8,11,0) 34%)}'
 /* task SXA 2 (Ilja, 16 Dec 01:14): look 1 about 15 % bigger: 4 px above the gills, and --tb keeps 14 px of open water between the feet and the name (the name block sits 81 px above the card's bottom) */
 +'#setNav .navAtom.sxaOn[data-sxa="1"] .sxaA{'+box(SXA.BOX.whole,4)+'}'
 /* task SPX 2 (Ilja, 21 Dec 2026): the axolotl sits down, close to the name: its box ends right at --tb (14 px of open water above "Fortuan"), same size as before */
 +'#setNav .navAtom.sxaOn[data-sxa="1"] .sxaA{top:calc(100cqh - var(--tb) - (var(--by) + var(--bh))*var(--ih))}'
 +'#setNav .navAtom.sxaOn[data-sxa="2"] .sxaA{'+box(SXA.BOX.head,10)+'--tb:100px}'
 /* 3: big, the head near the top, the body runs off the bottom edge (intended) */
 +'#setNav .navAtom.sxaOn[data-sxa="3"] .sxaA{--ih:max(calc(100cqh * 1.75),calc(100cqw * .9));height:var(--ih);left:calc(50cqw - 2.3324*.305*var(--ih));top:calc(8px - .102*var(--ih))}'
 /* 4: the splash scene filling the card, the axolotl on the right (intended crop) */
 +'#setNav .navAtom.sxaOn[data-sxa="4"] .sxaA{inset:0;aspect-ratio:auto;height:auto;background-size:cover;background-position:16% 30%}'
 /* the name in the splash's colours: Fortuan white, 4 : 2 : 1 in water teal, the version line soft teal */
 +'#setNav .navAtom.sxaOn b.fbWm{z-index:1}#setNav .navAtom.sxaOn .fbWm .fbWmT{color:#f5f8f8}#setNav .navAtom.sxaOn .fbWm .fbWmN{color:#86c9c8}'
 +'#setNav .navAtom.sxaOn #navVer{position:relative;z-index:1;color:rgba(170,222,226,.82)!important}';
 document.head.appendChild(st)}
/* the sun of the Settings mark throws its light onto the button beside it (Ilja 16 Dec): a longer, stronger lamp than the light engine's small-lamp default */
setTimeout(()=>{try{const b=document.getElementById('bLogo');if(b){b.dataset.lspFar='3';b.dataset.lspBoost='2'}}catch(e){}},0);
setTimeout(()=>{try{sxaCard()}catch(e){console.warn('Settings card axolotl (SXA)',e)}},0)/* after the whole script ran: the card and its orbit painter (fbmCard, further down) exist */
window.SXA_HOOKS={card:sxaCard,set:n=>SXA.set(n),v:sxaV,BOX:SXA.BOX,n:()=>SXA.n};
/* ===== end of task SXA */
