# for: task KBR 3 (Ilja, 6 Dec 2026 21:21): hiding the keyboard piano is sucked into its button (not straight down), and the button glows as it arrives
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 3' in s: print('already applied');sys.exit(0)
a=s.index('function genieFrames(ov){');e=s.index('\n',s.index('function kbUnhide(){',a))
NEW=r'''/* task KBR 3: the genie flows into the button: the window narrows toward the button's side, bends over and travels the whole way to the
   button's centre (sideways too), shrinking into it; the button lights up as the window reaches it and settles back (kbGlow) */
function genieFrames(ov){const b=$('#bKbd').getBoundingClientRect(),r=ov.getBoundingClientRect(),z=ZOOM||1,bcx=b.left+b.width/2,bcy=b.top+b.height/2,down=bcy>r.top+r.height/2,
  px=clamp(bcx-r.left,0,r.width),py=down?r.height:0,bx=px/r.width*100,dx=(bcx-(r.left+px))/z,dy=(bcy-(r.top+py))/z,ox=`${bx}% ${down?'100%':'0%'}`,
  P=(a,b2,c,d)=>`polygon(${a} 0%,${b2} 0%,${c} 100%,${d} 100%)`,nw=p=>`${clamp(bx-p,0,100)}%`,wd=p=>`${clamp(bx+p,0,100)}%`;
  const near=(p,q)=>down?P('0%','100%',wd(p),nw(p)):P(nw(p),wd(p),'100%','0%'),thin=(p,q)=>down?P(nw(q),wd(q),wd(p),nw(p)):P(nw(p),wd(p),wd(q),nw(q));
  return[{clipPath:P('0%','100%','100%','0%'),transform:'none',transformOrigin:ox,opacity:1,offset:0,easing:'cubic-bezier(.5,0,.8,.6)'},
    {clipPath:near(8),transform:`translate(${dx*.1}px,${dy*.16}px)`,transformOrigin:ox,opacity:1,offset:.38},
    {clipPath:thin(3,18),transform:`translate(${dx*.55}px,${dy*.6}px) scale(.62,.5)`,transformOrigin:ox,opacity:.95,offset:.7},
    {clipPath:thin(1,4),transform:`translate(${dx*.9}px,${dy*.92}px) scale(.2,.12)`,transformOrigin:ox,opacity:.7,offset:.9},
    {clipPath:thin(.5,1),transform:`translate(${dx}px,${dy}px) scale(.03)`,transformOrigin:ox,opacity:0,offset:1}]}
function kbGlow(inward){const b=$('#bKbd');if(!b||!b.animate)return;const G='0 0 0 1px rgba(143,227,255,.9),0 0 22px 7px rgba(76,201,240,.85)',N='0 0 0 0 rgba(76,201,240,0),0 0 0 0 rgba(76,201,240,0)';
  b.animate(inward?[{boxShadow:N,filter:'brightness(1)',transform:'scale(1)',offset:0},{boxShadow:N,filter:'brightness(1)',transform:'scale(1)',offset:.4},{boxShadow:G,filter:'brightness(1.9)',transform:'scale(1.12)',offset:.72},{boxShadow:G,filter:'brightness(1.45)',transform:'scale(.96)',offset:.82},{boxShadow:N,filter:'brightness(1)',transform:'scale(1)',offset:1}]
   :[{boxShadow:G,filter:'brightness(1.5)',transform:'scale(.95)',offset:0},{boxShadow:G,filter:'brightness(1.3)',transform:'scale(1.06)',offset:.3},{boxShadow:N,filter:'brightness(1)',transform:'scale(1)',offset:1}],
   {duration:inward?820:520,easing:'ease-out'})}
function kbHide(){const ov=$('#kbov');UI.kbHidden=true;saveUI();
  const a=ov.animate(genieFrames(ov),{duration:560});a.onfinish=()=>{ov.hidden=true};kbGlow(true)}
function kbUnhide(){const ov=$('#kbov');UI.kbHidden=false;saveUI();ov.hidden=false;kbDraw();kbGlow(false);ov.animate(genieFrames(ov).reverse().map(k=>({...k,offset:1-k.offset,easing:'cubic-bezier(.2,.4,.5,1)'})),{duration:500})}'''
s=s[:a]+NEW+s[e:]
open(P,'w',encoding='utf-8').write(s);print('ok')
