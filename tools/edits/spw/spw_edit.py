"""task SPW 2 (Ilja, 15 Dec 2026): the page's own start splash shows the same axolotl card as the splash window of the app
(browser preview, Settings > Show now, restart), and in the app the card takes over in the main window exactly where the
splash window was, then fades. Idempotent: python3 tools/edits/spw/spw_edit.py [index.html] [image.b64]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
B64 = open(sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), 'splash960.b64')).read().strip()
s = open(P).read()
def once(a, b, tag):
    global s
    if tag in s: return
    assert s.count(a) == 1, ('anchor', a[:70]); s = s.replace(a, b)
CARD = ('<div class="spwc"><div class="t"><h1>Fortuan<sup>4<i>:</i>2<i>:</i>1</sup></h1><div class="v">VERSION <span class="spv"></span></div>'
        '<div class="r"><b>AXOLOTL</b><span>·</span><span>ALPHA</span></div></div><div class="s">Starting Fortuan…</div></div>')
CSS = ('<style id="spwCss">/* task SPW 2: the axolotl card of the start splash (same as desktop/spl/splash.html) */'
 '#splash.spw{background:#030507}#splash.spw>:not(.spwc){display:none!important}'
 '.spwc{grid-area:1/1;place-self:center;position:relative;width:min(960px,92vw,147vh);aspect-ratio:16/10;border-radius:12px;overflow:hidden;container-type:inline-size;'
 'background:#05090c url(data:image/jpeg;base64,' + B64 + ') center/cover no-repeat;box-shadow:0 24px 80px rgba(0,0,0,.6);color:#f5f8f8;'
 "font-family:Inter,-apple-system,BlinkMacSystemFont,'Segoe UI',system-ui,sans-serif;text-align:left;cursor:default}"
 '.spwc .t{position:absolute;left:6.67cqw;bottom:10cqw}.spwc h1{margin:0;font-weight:600;font-size:7.92cqw;letter-spacing:-.05cqw;line-height:1;text-shadow:0 0 2.3cqw rgba(150,215,220,.25)}'
 '.spwc h1 sup{font-size:3.12cqw;font-weight:500;color:#aadee2;margin-left:1.46cqw;vertical-align:3.96cqw;letter-spacing:.1cqw}.spwc h1 sup i{font-style:normal;color:#5c78eb}'
 '.spwc .v{margin-top:2.7cqw;font-size:1.46cqw;letter-spacing:.35cqw;color:rgba(170,222,226,.88);font-weight:500}'
 '.spwc .r{margin-top:1.25cqw;font-size:1.46cqw;letter-spacing:.35cqw;color:rgba(170,222,226,.75);display:flex;align-items:baseline;gap:1.46cqw}'
 '.spwc .r b{font-weight:600;font-size:2.5cqw;letter-spacing:.47cqw;color:rgba(236,200,124,.96);text-shadow:0 0 1.7cqw rgba(232,196,120,.25)}'
 '.spwc .s{position:absolute;left:6.67cqw;bottom:4.4cqw;font-size:1.56cqw;letter-spacing:.04cqw;color:rgba(190,215,218,.7)}'
 '#spwHand{position:fixed;z-index:10000;place-self:auto;width:auto;aspect-ratio:auto;border-radius:10px;box-shadow:none;pointer-events:none}''#spwHand.fx1{transition:opacity .7s ease}#spwHand.fx1.out{opacity:0}''#spwHand.fx2{transition:opacity .75s ease .05s,transform .8s cubic-bezier(.3,.6,.3,1)}#spwHand.fx2.out{opacity:0;transform:scale(1.22)}''#spwHand.fx3{transition:opacity .8s ease,transform .9s cubic-bezier(.5,0,.7,.4),filter .9s ease}#spwHand.fx3.out{opacity:0;transform:translateY(14%) scale(.94);filter:blur(6px) brightness(.5)}''#spwHand.fx4{transition:opacity .8s ease .1s,filter .8s ease}#spwHand.fx4.out{opacity:0;filter:blur(22px) saturate(1.4)}''#spwHand.fx5{clip-path:circle(80% at 66% 42%);transition:clip-path .85s cubic-bezier(.6,0,.4,1),opacity .2s ease .7s}#spwHand.fx5.out{clip-path:circle(0% at 66% 42%);opacity:0}''#spwHand.fx6{clip-path:inset(0 0 0 0);transition:clip-path .9s cubic-bezier(.5,0,.5,1),opacity .25s ease .7s}#spwHand.fx6.out{clip-path:inset(100% 0 0 0);opacity:0}''#spwHand.fx7{transition:transform .75s cubic-bezier(.6,0,.3,1),opacity .45s ease .45s,border-radius .75s}#spwHand.fx7.out{transform:translate(var(--tx),var(--ty)) scale(var(--sc));opacity:0;border-radius:0}'
 '</style>')
# 1. the card's look, before the splash in the body (painted at once, like the splash itself)
once('<div id="splash" class="ld sp1" data-st="1">', CSS + '<div id="splash" class="ld sp1" data-st="1">', 'id="spwCss"')
# 2. the splash painted before the code gets the card
once("var ms=+localStorage.getItem('audiolab-boot')||1400;document.body.classList.add('booting');",
     "s.classList.add('spw');s.insertAdjacentHTML('beforeend'," + repr(CARD) + ");/* task SPW 2 */var ms=+localStorage.getItem('audiolab-boot')||1400;document.body.classList.add('booting');", "task SPW 2 */var ms=")
# 3. the start steps also go to the card's line
once("function spwSay(t){try{", "function spwSay(t){try{const c=document.querySelector('#splash.spw .spwc .s');if(c)c.textContent=t+(t==='Ready'?'':'…')}catch(e){}try{", "#splash.spw .spwc .s')")
# 4. every start splash (not About) gets the card; the hand-off in the app
BLOCK = r'''
/* ===== task SPW 2 (Ilja, 15 Dec 2026): the start splash shows the axolotl card, the same as the splash window of the app. In the app,
   spwHand puts the card where the splash window was, the main window shows, the card stays a moment and leaves with the fade picked
   in UI.spwFade (1 soft fade, 2 dive in, 3 sink, 4 dissolve, 5 iris to the eye, 6 water drains, 7 open up). spwPreview(n) plays one.
   Short CSS transitions on one element, nothing runs afterwards. Edit script: tools/edits/spw/spw_edit.py ===== */
const SPW_CARD=__CARD__,SPW_FADES={1:'Soft fade',2:'Dive in',3:'Sink',4:'Dissolve',5:'Iris to the eye',6:'Water drains',7:'Open up'};
{const _ss=showSplash;showSplash=function(about){const r=_ss.apply(this,arguments);try{const el=SPL&&SPL.el;if(el&&!about&&el.classList.contains('ld')&&!el.querySelector('.spwc')){el.classList.add('spw');el.insertAdjacentHTML('beforeend',SPW_CARD);const v=el.querySelector('.spwc .spv');if(v)v.textContent=VERSION;if(el.classList.contains('pv')){const c=el.querySelector('.spwc .s');if(c)c.textContent='Ready'}}}catch(e){}return r}}
function spwHand(dx,dy,w,h,zf,fx){try{const k=(+zf||1)*(+ZOOM||1),old=document.getElementById('spwHand');if(old)old.remove();
  const W=innerWidth,H=innerHeight;let x=dx/k,y=dy/k,ww=w/k,hh=h/k;if(!(ww>0&&hh>0))return false;if(x<-ww*.25||y<-hh*.25||x+ww>W+ww*.25||y+hh>H+hh*.25){x=(W-ww)/2;y=(H-hh)/2}
  const n=+(fx||(typeof UI==='object'&&UI.spwFade))||1;const t=document.createElement('div');t.innerHTML=SPW_CARD;const c=t.firstChild;c.id='spwHand';c.classList.add('fx'+(SPW_FADES[n]?n:1));
  c.style.cssText='left:'+x+'px;top:'+y+'px;width:'+ww+'px;height:'+hh+'px;--sc:'+(Math.max(W/ww,H/hh)*1.02)+';--tx:'+(W/2-(x+ww/2))+'px;--ty:'+(H/2-(y+hh/2))+'px';
  const v=c.querySelector('.spv');if(v)v.textContent=VERSION;const s=c.querySelector('.s');if(s)s.textContent='Ready';document.body.appendChild(c);
  setTimeout(()=>{c.classList.add('out');setTimeout(()=>c.remove(),1300)},750);return true}catch(e){return false}}
function spwPreview(n){const w=Math.min(960,innerWidth*.92,innerHeight*.92*1.6)*(+ZOOM||1);return spwHand((innerWidth*(+ZOOM||1)-w)/2,(innerHeight*(+ZOOM||1)-w/1.6)/2,w,w/1.6,1,n)}
'''.replace('__CARD__', repr(CARD))
if 'task SPW 2 (Ilja' not in s:
    a = "try{pxExWatch()}catch(e){console.error('task PX 2a',e)}\n</script>"
    assert s.count(a) == 1
    s = s.replace(a, a[:-len('</script>')] + BLOCK.lstrip('\n') + '</script>')
# 5. task SPW 3 (Ilja, 15 Dec 2026): fade 2 (dive in) is the default, and the page's own start splash ends with it too
if 'fx||(typeof UI===\'object\'&&UI.spwFade))||2' not in s:
    a = "fx||(typeof UI==='object'&&UI.spwFade))||1"; assert s.count(a) == 1; s = s.replace(a, a[:-1] + '2')
once('<div id="splash" class="ld sp1" data-st="1">', '<style id="spw3Css">/* task SPW 3: the start splash card dives in as it fades */#splash.spw .spwc{transition:transform .8s cubic-bezier(.3,.6,.3,1)}#splash.spw.out .spwc{transform:scale(1.22)}</style><div id="splash" class="ld sp1" data-st="1">', 'id="spw3Css"')
open(P, 'w').write(s)
print('spw edit ok')
