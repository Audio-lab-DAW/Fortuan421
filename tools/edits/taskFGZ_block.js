/* task FGZ (8 Dec, Ilja: "I don't really like the diffraction effect ... something gloss-like or blur-like that's very efficient, that costs almost
   no CPU"): the see-through fader caps (6 Glass, 10 Neon, 12 In the groove) no longer read what is behind them. Any backdrop-filter (blur or the
   old SVG bend) is a render pass per cap, redone every frame because the level bars behind the caps move. These caps are painted once into the
   cap's own tile: a frosted (milky, grainy) body hides the sharp line behind it, and a soft glow of the track colour at the bottom stands in for
   the blurred level line, which always enters the cap from below. Gradients, a 48 px grain tile made once here and box-shadows only: nothing runs
   per frame, no filter, no blend mode, no mask. Styles (UI.fgzSty): 'frost' (default), 'gloss' (clear candy glass with a top highlight),
   'prism' (frost with a cyan/pink edge and a faint rainbow sheen). FGZ_HOOKS.set(style). Replaces task FGR's refraction (PRs 35, 38). */
const FGZ={grain:''};
function fgzGrain(){if(FGZ.grain)return FGZ.grain;try{const N=48,c=document.createElement('canvas');c.width=c.height=N;const g=c.getContext('2d'),im=g.createImageData(N,N),d=im.data;
  for(let i=0;i<d.length;i+=4){const v=Math.random()<.5?255:0;d[i]=d[i+1]=d[i+2]=v;d[i+3]=Math.round(Math.random()*Math.random()*46)}
  g.putImageData(im,0,0);FGZ.grain=c.toDataURL()}catch(e){FGZ.grain=''}return FGZ.grain}
function fgzCss(){let st=document.getElementById('fgzCss');if(!st){st=document.createElement('style');st.id='fgzCss';document.head.appendChild(st)}
  const S=(UI&&UI.fgzSty)||'frost',C='var(--c,#8ab4ff)',G=fgzGrain(),gr=G?`url(${G}) 0 0/24px 24px repeat`:'none';
  const T=n=>`html body .fd${n}.fd${n}.fd${n}.fd${n} .mxf .fv i::after`;
  /* the colour glow from below (the level line seen through frosted glass) */
  const glow=(a,h)=>`radial-gradient(${h||'55% 85%'} at 50% 100%,color-mix(in srgb,${C} ${a}%,transparent),transparent 72%)`;
  const L={
    frost:{bg:`linear-gradient(rgba(255,255,255,.30),rgba(255,255,255,.07) 46%,rgba(255,255,255,0) 54%),${glow(60)},${gr},linear-gradient(rgba(206,218,234,.24),rgba(206,218,234,.16)),rgba(30,33,40,.86)`,
      sh:'inset 0 0 0 1px rgba(255,255,255,.26),inset 0 1px 0 rgba(255,255,255,.55),inset 0 0 5px rgba(255,255,255,.16),0 3px 8px rgba(0,0,0,.55)'},
    gloss:{bg:`radial-gradient(130% 75% at 50% 0%,rgba(255,255,255,.58),rgba(255,255,255,.14) 62%,rgba(255,255,255,0) 63%),${glow(70,'65% 70%')},linear-gradient(rgba(14,16,21,.20),rgba(14,16,21,.55))`,
      sh:'inset 0 0 0 1px rgba(255,255,255,.34),inset 0 -1px 0 rgba(255,255,255,.22),0 3px 8px rgba(0,0,0,.5)'},
    prism:{bg:`linear-gradient(115deg,rgba(0,0,0,0) 28%,rgba(120,225,255,.20) 42%,rgba(255,150,225,.18) 54%,rgba(0,0,0,0) 66%),linear-gradient(rgba(255,255,255,.26),rgba(255,255,255,.05) 50%,rgba(255,255,255,0) 56%),${glow(55)},${gr},linear-gradient(rgba(200,228,245,.22),rgba(200,228,245,.14)),rgba(26,32,40,.86)`,
      sh:'inset 1px 0 0 rgba(110,225,255,.6),inset -1px 0 0 rgba(255,110,210,.55),inset 0 1px 0 rgba(255,255,255,.6),inset 0 -1px 0 rgba(255,255,255,.18),inset 0 0 5px rgba(170,230,255,.16),0 3px 8px rgba(0,0,0,.55)'}}[S]||null;
  if(!L){st.textContent='';return}
  /* 6 Glass keeps its white centre line; 10 Neon keeps its neon rim; 12 In the groove keeps its hairline */
  const ln='linear-gradient(transparent 10px,rgba(255,255,255,.9) 10px,rgba(255,255,255,.9) 12px,transparent 12px),';
  const r=(n,pre,sh)=>`${T(n)}{-webkit-backdrop-filter:none!important;backdrop-filter:none!important;background:${pre}${L.bg}!important;box-shadow:${sh}!important}`;
  st.textContent=r(6,ln,L.sh)+
    r(10,'',`0 0 0 1.5px ${C},0 0 10px ${C},`+L.sh)+
    r(12,'','inset 0 0 0 .5px #eef1f6,0 0 0 .5px rgba(0,0,0,.45),'+L.sh)}
const FGZ_HOOKS={set(s){UI.fgzSty=s;try{saveUI()}catch(e){}fgzCss()}};
setTimeout(()=>{try{const sv=document.getElementById('fgrSvg');if(sv)sv.remove();fgzCss()}catch(e){console.error('AudioLab fader frost',e)}},60);
