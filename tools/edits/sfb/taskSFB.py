#!/usr/bin/env python3
"""task SFB: python3 tools/edits/sfb/taskSFB.py index.html [VERSION]  (re-runnable: replaces its own block)"""
import sys,re,os,datetime
here=os.path.dirname(os.path.abspath(__file__))
p=sys.argv[1];s=open(p,encoding='utf-8').read()
js=open(os.path.join(here,'sfb_block.js'),encoding='utf-8').read().rstrip('\n')
css=open(os.path.join(here,'sfb.css'),encoding='utf-8').read().strip('\n')
assert '`' not in css and '${' not in css
blk=js.replace('/* ===== end task SFB ===== */',"{const st=document.createElement('style');st.id='sfbCss';st.textContent=`\n"+css+"\n`;document.head.appendChild(st)}\n/* ===== end task SFB ===== */")
a='/* ===== task SFB (Ilja';b='/* ===== end task SFB ===== */\n'
if a in s:
    i=s.index(a);j=s.index(b,i)+len(b);s=s[:i]+s[j:]
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"  # the end of the app's big code block: the block goes in last
assert s.count(anchor)==1
s=s.replace(anchor,'\n'+blk+anchor)
# splash / About window: the orbits of the logo continue over the whole window (no Earth picture); the About / Design / Sound engine tab row is hidden for now
SPO="""  /* task SFB (Ilja, 12 Dec 2026): the About window's picture is the logo's own orbits carried on across the window, with a small body on each;
     no globe. UI.spoX=false brings the old pictures back. Drawn by the same 30-a-second frame as before, about a dozen ellipses. */
  function spoScene(c,w,h,t,M){const cx=M&&M.a?M.a[0]:w/2,cy=M&&M.a?M.a[1]:h*.22,r0=(M&&M.a?M.a[2]:60)*1.3,q=.37,far=Math.hypot(w,h)*1.15,C=['255,206,84','120,170,255','255,150,120','150,230,200','214,170,255'];
    const g=c.createRadialGradient(cx,cy,0,cx,cy,Math.hypot(w,h)*.9);g.addColorStop(0,'#0f192e');g.addColorStop(.38,'#080d18');g.addColorStop(1,'#04060a');c.fillStyle=g;c.fillRect(0,0,w,h);
    c.save();c.translate(cx,cy);c.rotate(-.3);c.lineCap='round';let i=0;
    for(let r=r0;r<far;r*=1.3,i++){const a=Math.max(.1,.36-.03*i),ph=i*2.4+t*.22/Math.pow(r/r0,1.5),col=C[i%C.length];
      c.beginPath();c.ellipse(0,0,r,r*q,0,0,TAU);c.strokeStyle='rgba(150,186,255,'+a+')';c.lineWidth=i%3?.6:1.1;c.stroke();
      c.beginPath();c.ellipse(0,0,r,r*q,0,ph-.2,ph);c.strokeStyle='rgba('+col+',.5)';c.lineWidth=1.5;c.stroke();
      c.beginPath();c.arc(Math.cos(ph)*r,Math.sin(ph)*r*q,2+(i*7%4)*.8,0,TAU);c.fillStyle='rgba('+col+',.95)';c.fill()}
    c.restore();if(M&&M.veil){c.imageSmoothingEnabled=true;c.drawImage(M.veil,0,0,w,h)}}
"""
sa="  function scene(c,w,h,t,kind,M){if(!KIND[kind])"
if 'function spoScene(' not in s:
    assert s.count(sa)==1
    s=s.replace(sa,SPO+"  function scene(c,w,h,t,kind,M){if(UI.spoX!==false){spoScene(c,w,h,t,M);return}if(!KIND[kind])")
if len(sys.argv)>2:
    v=sys.argv[2];m=re.search(r"const VERSION='([0-9.]+)',BUILD='[^']*'",s);assert m
    d=datetime.date.today();s=s.replace(m.group(0),"const VERSION='%s',BUILD='%d %s %d'"%(v,d.day,d.strftime('%B'),d.year))
open(p,'w',encoding='utf-8').write(s);print('SFB block written',len(blk))
