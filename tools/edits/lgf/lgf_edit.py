#!/usr/bin/env python3
"""task LGF (Ilja, 12 Dec 2026): Logic features he picked. Round A: drag mode, finer snap + snap automation, Mod+U loop selection,
skip part, empty space under the tracks. Idempotent: run on a fresh index.html (needs task LGL, PR 373)."""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
H=os.path.dirname(os.path.abspath(__file__))
s=open(p,encoding='utf-8').read()
def rep(old,new,count=1):
    global s
    n=s.count(old);assert n==count,(n,old[:100]);s=s.replace(old,new)
if '/*LGF-A*/' not in s:
    rep("['sixth','1/16 triplet','1/16T'],['off',","['sixth','1/16 triplet','1/16T'],['tick','Ticks (1/960 beat)','Ticks'],['smp','Samples (finest)','Smp'],['off',")
    rep("q:{beat:1,half:.5,quarter:.25,eighth:.125,t4:2/3,third:1/3,sixth:1/6},","q:{beat:1,half:.5,quarter:.25,eighth:.125,t4:2/3,third:1/3,sixth:1/6,tick:1/960,get smp(){return (S.bpm||120)/60/((typeof ctx!=='undefined'&&ctx&&ctx.sampleRate)||48000)}/* task LGF: one sample at the song tempo */},")
    rep("it('t4'),it('third'),it('sixth'),","it('t4'),it('third'),it('sixth'),{head:'Fine'},it('tick'),it('smp'),")
    rep("{label:'Relative: moved clips keep their offset from the grid',","{label:'Snap automation dots',check:UI.arSnapAut!==false,keep:true,act:()=>{UI.arSnapAut=UI.arSnapAut===false?undefined:false;try{saveUI()}catch(e){}}},{label:'Relative: moved clips keep their offset from the grid',")
    rep("function uvSnapB(b,e){if(uvAk('free',e))return b;","function uvSnapB(b,e){if(uvAk('free',e)||UI.arSnapAut===false)return b;/* task LGF: Snap automation off */")
    rep("const P=loopX();if(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8)return;/* task QA 1","{const K=typeof lgfSkipX==='function'&&lgfSkipX();if(K&&x>=K.x1-6&&x<=K.x2+6)return}/* task LGF: the skip band has its own menu */const P=loopX();if(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8)return;/* task QA 1")
    anchor="SCM.set('snap.toggle',SCA[SCA.length-1])}catch(e){}"
    i=s.index(anchor);j=s.index('\n',i)
    s=s[:j+1]+open(os.path.join(H,'lgf_a.js'),encoding='utf-8').read()+s[j+1:]

if '/*LGF-B*/' not in s:
    rep("const LGL={x1:null,x2:null,on:false,bh:()=>Math.round(RUL*.55)};","const LGL={x1:null,x2:null,on:false,bh:()=>Math.round(RUL/2)/* task LGF B: loop bar and time bar the same height */};")
    rep("const SECH=19,SECC=[","let SECH=19;/* task LGF B: 0 while the section strip is hidden */const SECC=[")
    rep("g.fillStyle=TH.secBg||TH.sep;g.fillRect(RCL,TY+RUL,Math.max(0,w-RCL),SECH);","g.fillStyle=TH.bg;g.fillRect(RCL,TY+RUL,Math.max(0,w-RCL),SECH);/* task LGF B: transparent strip */")
    rep("{const sy=TY+RUL;SECTXT.length=0;g.fillStyle=TH.secBg||TH.sep;g.fillRect(0,sy,w,SECH);g.fillStyle='rgba(255,255,255,.06)';g.fillRect(0,sy+SECH-1,w,1);","{const sy=TY+RUL;SECTXT.length=0;g.fillStyle=TH.bg;g.fillRect(0,sy,w,SECH);g.fillStyle='rgba(255,255,255,.09)';if(SECH)g.fillRect(0,sy+SECH-1,w,1);")
    rep("FB=px>=X0-6&&px<=X0+arrW-4?{x:Math.min(px+P.w+4,X0+arrW-bw-2),y:TY+3,w:bw,h:13}:null}FBJ=null;","FB=px>=X0-6&&px<=X0+arrW-4?{x:Math.min(px+P.w+4,X0+arrW-bw-2),y:AY+4,w:bw,h:13}:null}FBJ=null;")
    rep("FB=px>=X0-6&&px<=X0+arrW-4?{x:Math.min(px+P.w+4,X0+arrW-bw-2),y:TY+3,w:bw,h:13}:null;FBJ=null;","FB=px>=X0-6&&px<=X0+arrW-4?{x:Math.min(px+P.w+4,X0+arrW-bw-2),y:AY+4,w:bw,h:13}:null;FBJ=null;")
    rep("if(!FB){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:TY+4,w:14,h:15,left};g.fillStyle='rgba(62,207,142,.85)';rr(g,xx,TY+4,14,15,3);g.fill();g.fillStyle='#04140c';g.beginPath();if(left){g.moveTo(xx+3,TY+11.5);g.lineTo(xx+9.5,TY+7);g.lineTo(xx+9.5,TY+16)}else{g.moveTo(xx+11,TY+11.5);g.lineTo(xx+4.5,TY+7);g.lineTo(xx+4.5,TY+16)}",
        "if(!FB){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:AY+4,w:14,h:15,left};g.fillStyle='rgba(62,207,142,.85)';rr(g,xx,AY+4,14,15,3);g.fill();g.fillStyle='#04140c';g.beginPath();if(left){g.moveTo(xx+3,AY+11.5);g.lineTo(xx+9.5,AY+7);g.lineTo(xx+9.5,AY+16)}else{g.moveTo(xx+11,AY+11.5);g.lineTo(xx+4.5,AY+7);g.lineTo(xx+4.5,AY+16)}")
    rep("if(!FB){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:TY+4,w:14,h:15,left}}","if(!FB){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:AY+4,w:14,h:15,left}}")
    rep("UI.follow?1:0,fl?1:0].join('|');","UI.follow?1:0,fl?1:0,AY].join('|');")
    rep("if(FB)fbDraw(x,{x:pad+rel,y:3,w:bw,h:13},P);","if(FB)fbDraw(x,{x:pad+rel,y:AY-TY+4,w:bw,h:13},P);")
    # playhead: the marker fills the time bar, the line starts at the marker
    i=s.index("  if(s==='logic'){");j=s.index("return}",i)+len("return}")
    s=s[:i]+"""  if(s==='logic'){const k=(window.devicePixelRatio||1)*ZOOM,lw=(wd<=1&&!(UI.ph&&UI.ph.w)?(k>=1.5?3:2):1)/k+(wd-1),o=H>60?LGL.bh():Math.max(0,Math.min(4,H-12)),mh=H>60?RUL-o:11,y=top+o,hw=5.5,sh=Math.round(mh*.55),pt=mh-sh;
    /* task LGF B: Logic's marker fills the time bar under the loop bar; the line starts just under the marker's top */g.fillRect(Math.round((cx-lw/2)*k)/k,y+1,lw,H-o-1);
    g.beginPath();g.moveTo(cx-hw+1.5,y);g.lineTo(cx+hw-1.5,y);g.quadraticCurveTo(cx+hw,y,cx+hw,y+1.5);g.lineTo(cx+hw,y+sh);g.lineTo(cx,y+sh+pt);g.lineTo(cx-hw,y+sh);g.lineTo(cx-hw,y+1.5);g.quadraticCurveTo(cx-hw,y,cx-hw+1.5,y);g.closePath();
    g.fillStyle='rgba(225,228,236,.38)';g.fill();g.strokeStyle='rgba(255,255,255,.5)';g.lineWidth=1;g.stroke();g.fillStyle=c;return}"""+s[j:]
    anchor='/*LGF-A-END*/'
    i=s.index(anchor)+len(anchor)
    s=s[:i]+'\n'+open(os.path.join(H,'lgf_b.js'),encoding='utf-8').read()+s[i:]
if '/*LGF-C*/' not in s:
    # caliper: simpler, no delta sign, short numbers, higher for the loop
    rep("const P=[['Δ ',LFU,0],[nb.toFixed(3),LFN,0],[' bars',LFU,1],['   ',LFN,0],[sec.toFixed(3),LFN,0],[' s',LFU,1]];if(pos)P.push(['   @ ',LFU,0],[pos,LFN,0]);",
        "/*LGF-C*/const nbs=String(+nb.toFixed(2)),P=[[nbs,LFN,0],[nbs==='1'?' bar':' bars',LFU,1],['  ',LFN,0],[String(+sec.toFixed(1)),LFN,0],[' s',LFU,1]];if(pos&&!C.top)P.push(['  at ',LFU,1],[pos,LFN,0]);/* task LGF C (Ilja): simple, short numbers */")
    rep("let lx=Math.max(X0+4,Math.min(Math.max(xa,X0)+4,w-tw-10)),ly=yl-11;if(ly<AY+6)ly=yl+11;","let lx=Math.max(X0+4,Math.min(Math.max(xa,X0)+4,w-tw-10)),ly=yl-11;if(ly<AY+6)ly=yl+11;if(C.top)ly=yl+(SECH?11:9);")
    rep("const yl=C.top?AY+9:Math.max(AY+9,C.y0-8),","const yl=C.top?AY+(SECH?9:4):Math.max(AY+9,C.y0-8),")
    # hatch: stripes as wide as the gaps, one per ruler tick
    i=s.index("function lglHatch(g,xa,xb,bh,on){");j=s.index("\n",i)
    j=s.index("\n",j+1)
    s=s[:i]+"""function lglHatch(g,xa,xb,bh,on){if(xb<=xa)return;let st=1;const pp=V.ppb;while(st*pp>18&&st>1/16)st/=2;while(st*pp<7)st*=2;const p=st*pp,hw=p/4;/* task LGF C: one stripe per ruler tick, stripe as wide as the gap */
  g.save();g.beginPath();g.rect(xa,TY+.001,xb-xa,bh);g.clip();g.fillStyle=on?'rgba(255,255,255,.07)':'rgba(255,255,255,.045)';g.beginPath();
  const b0=Math.floor((V.x+(xa-X0)/pp)/st)*st,b1=V.x+(xb+bh-X0)/pp;for(let b=b0,n=0;b<=b1&&n<4000;b+=st,n++){const x=X0+(b-V.x)*pp;g.moveTo(x-hw,TY);g.lineTo(x+hw,TY);g.lineTo(x+hw-bh,TY+bh);g.lineTo(x-hw-bh,TY+bh);g.closePath()}g.fill();g.restore()}"""+s[j:]

if '/*LGF-D*/' not in s:
    rep("{const bw=FBW();FB=px>=X0-6&&px<=X0+arrW-4?{x:Math.min(px+P.w+4,X0+arrW-bw-2),y:AY+4,w:bw,h:13}:null}FBJ=null;","{FB=null}/* task LGF D: no Follow button, the mode shows in the playhead marker */FBJ=null;")
    rep("FB=px>=X0-6&&px<=X0+arrW-4?{x:Math.min(px+P.w+4,X0+arrW-bw-2),y:AY+4,w:bw,h:13}:null;FBJ=null;","FB=null;FBJ=null;")
    for a,b in [("FBJ={x:xx,y:AY+4,w:14,h:15,left};g.fillStyle='rgba(62,207,142,.85)';rr(g,xx,AY+4,14,15,3);","FBJ={x:xx,y:TY+10,w:14,h:15,left};g.fillStyle='rgba(62,207,142,.85)';rr(g,xx,TY+10,14,15,3);"),
                ("g.moveTo(xx+3,AY+11.5);g.lineTo(xx+9.5,AY+7);g.lineTo(xx+9.5,AY+16)","g.moveTo(xx+3,TY+17.5);g.lineTo(xx+9.5,TY+13);g.lineTo(xx+9.5,TY+22)"),
                ("g.moveTo(xx+11,AY+11.5);g.lineTo(xx+4.5,AY+7);g.lineTo(xx+4.5,AY+16)","g.moveTo(xx+11,TY+17.5);g.lineTo(xx+4.5,TY+13);g.lineTo(xx+4.5,TY+22)"),
                ("if(!FB){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:AY+4,w:14,h:15,left}}","if(!FB&&!(px>=X0-1&&px<=X0+arrW+2)){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:TY+10,w:14,h:15,left}}")]:
        rep(a,b)
    rep("if(!FB){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:TY+10,w:14,h:15,left};","if(!FB&&!(px>=X0-1&&px<=X0+arrW+2)){const left=px<X0,xx=left?X0+3:X0+arrW-17;FBJ={x:xx,y:TY+10,w:14,h:15,left};")
    rep("UI.follow?1:0,fl?1:0,AY].join('|');","UI.follow?(UI.followMode||1):0,fl?1:0,AY].join('|');")
    rep("g.fillStyle='rgba(225,228,236,.38)';g.fill();g.strokeStyle='rgba(255,255,255,.5)';g.lineWidth=1;g.stroke();g.fillStyle=c;return}","g.fillStyle='rgba(225,228,236,.38)';g.fill();g.strokeStyle='rgba(255,255,255,.5)';g.lineWidth=1;g.stroke();if(H>60)try{lgfPhGlyph(g,cx,y)}catch(e){}g.fillStyle=c;return}")
    anchor='/*LGF-B-END*/'
    i=s.index(anchor)+len(anchor)
    s=s[:i]+'\n'+open(os.path.join(H,'lgf_d.js'),encoding='utf-8').read()+s[i:]

if '/*LGF-E*/' not in s:
    rep("if(!RS.moved){RS.moved=true;RS.alt=uvAk('withClips',e)}","if(!RS.moved){RS.moved=true;RS.alt=RS.tool?true:uvAk('withClips',e)}")
    rep("g.setLineDash([5,3]);g.strokeRect(Math.round(x1)+.5,Math.round(y1)+.5,Math.round(x2-x1),Math.round(y2-y1));g.setLineDash([]);g.fillStyle=lkT().sel;g.font='600 10px Inter,sans-serif';g.fillText(`${+(SELR.b1-SELR.b0).toFixed(2)} beats`,x1+6,Math.max(y1,AY)+12);if(!RS){g.fillStyle=lkSel(.95);for(const[hx,hy]of[[x1,y1],[x2,y1],[x1,y2],[x2,y2]])g.fillRect(Math.round(hx)-3,Math.round(hy)-3,6,6)}",
        "g.strokeStyle=lkSel(.7);g.strokeRect(Math.round(x1)+.5,Math.round(y1)+.5,Math.round(x2-x1),Math.round(y2-y1));/* task LGF E: plainer range, no dashes, no beat label */if(!RS){g.fillStyle=lkSel(.9);for(const[hx,hy]of[[x1,y1],[x2,y1],[x1,y2],[x2,y2]])g.fillRect(Math.round(hx)-2,Math.round(hy)-2,4,4)}")
    anchor='/*LGF-D-END*/'
    i=s.index(anchor)+len(anchor)
    s=s[:i]+'\n'+open(os.path.join(H,'lgf_e.js'),encoding='utf-8').read()+s[i:]

if '/*LGF-F*/' not in s:
    anchor='/*LGF-E-END*/'
    i=s.index(anchor)+len(anchor)
    s=s[:i]+'\n'+open(os.path.join(H,'lgf_f.js'),encoding='utf-8').read()+s[i:]

if '/*LGF-G*/' not in s:
    anchor='/*LGF-F-END*/'
    i=s.index(anchor)+len(anchor)
    s=s[:i]+'\n'+open(os.path.join(H,'lgf_g.js'),encoding='utf-8').read()+s[i:]

if '/*LGF-H*/' not in s:
    import re as _re
    rep("TRY=S.tracks.map(t=>{const hh=V.th+((t.lanes","TRY=S.tracks.map(t=>{const hh=lgzTh(t)+((t.lanes")
    rep("function tgRowH(t){return V.th+","function tgRowH(t){return lgzTh(t)+")
    s,n=_re.subn(r"TRY\[([\w.]+)\]\+V\.th",lambda m:"TRY["+m.group(1)+"]+lgzTh("+m.group(1)+")",s);print('TRY+V.th',n)
    rep("const ly=yy-TRY[i]-V.th;","const ly=yy-TRY[i]-lgzTh(i);")
    rep("if(y-AY+V.y-TRY[i]>=V.th)return{t,b,i,lane:1};","if(y-AY+V.y-TRY[i]>=lgzTh(i))return{t,b,i,lane:1};")
    rep("function clipGeom(i,c){const y=AY+(TRY[i]??i*V.th)-V.y,top=lfClipTop(V.th),","function clipGeom(i,c){const _h=lgzTh(i),y=AY+(TRY[i]??i*V.th)-V.y,top=lfClipTop(_h),")
    rep("return{x,y:y+2,w:c.len*V.ppb,h:V.th-5,top,by:y+2+top,bh:V.th-5-top}}","return{x,y:y+2,w:c.len*V.ppb,h:_h-5,top,by:y+2+top,bh:_h-5-top}}")
    def seg(a,b,var,expr):
        global s
        assert s.count(a)==1,('seg',a[:60],s.count(a));i=s.index(a);j=s.index(b,i)+len(b);t=s[i:j]
        k=t.index('{',t.index('=>'))+1;t=t[:k]+'const '+var+'='+expr+';'+t[k:].replace('V.th',var);s=s[:i]+t+s[j:]
    seg("S.tracks.forEach((t,i)=>{const y=AY+TRY[i]-V.y;if(y>h||y+V.th<AY||HIDT.has(t))return;g.fillStyle=t.id===selT","dsH17Lane(g,y,w,V.th,DPX,LKG.hp)});","_h","lgzTh(t)")
    seg("drawLanes(g,w,h);drawGroupLanes(g,w,h);S.tracks.forEach((t,i)=>{","if(t.kind==='audio')ltRecDraw(g,t,y)}});","_h","lgzTh(t)")
    seg("function drawGroupLanes(g,w,h){S.tracks.forEach((t,i)=>{","\nfunction ","_h","lgzTh(t)")
    seg("function drawXfades(g,w,h){S.tracks.forEach((t,i)=>{","\nfunction ","_h","lgzTh(t)")
    rep("const cy=AY+(TRY[i]??i*V.th),y=cy-vy;if(y>h||y+V.th<AY)continue;","const _h=lgzTh(i),cy=AY+(TRY[i]??i*V.th),y=cy-vy;if(y>h||y+_h<AY)continue;")
    rep("m.set(c.id,[cx,cy+2,cw,V.th-5,clipSig(t,c)","m.set(c.id,[cx,cy+2,cw,_h-5,clipSig(t,c)")
    rep("uvR(R,x0-2,AY+TRY[gi]-V.y,a[2]+(x0-x)+4,V.th,","uvR(R,x0-2,AY+TRY[gi]-V.y,a[2]+(x0-x)+4,lgzTh(gi),")
    rep("S.tracks.forEach((t,i)=>{if(t.clips.length||HIDT.has(t))return;const y=AY+TRY[i]-V.y;if(y>h||y+V.th<AY)return;uvR(R,X0,y,Math.min(w-X0,520),V.th,D,W,H)})","S.tracks.forEach((t,i)=>{if(t.clips.length||HIDT.has(t))return;const y=AY+TRY[i]-V.y,_h=lgzTh(t);if(y>h||y+_h<AY)return;uvR(R,X0,y,Math.min(w-X0,520),_h,D,W,H)})")
    rep("function uvXClip(t,c,y,x0,ov,pk){const th=V.th,","function uvXClip(t,c,y,x0,ov,pk){const th=lgzTh(t),")
    rep("const top=y+th+j*LH;lanes.push({y:top,h:LH,color:[0,0,0,.28]});","const top=y+lgzTh(t)+j*LH;lanes.push({y:top,h:LH,color:[0,0,0,.28]});")
    rep("const y=TRY[i],tm=t.mute&&!t.solo,pm=PREVMAP&&(!PREVT||PREVT.has(t.id));","const y=TRY[i],th=lgzTh(t),tm=t.mute&&!t.solo,pm=PREVMAP&&(!PREVT||PREVT.has(t.id));")
    rep("mix(V.th*16);mix(TOTH);","mix(V.th*16);mix(TOTH);h=gleStr(h,lgzKey());")
    rep("AY+(TRY[z]??z*V.th)-V.y+V.th]}","AY+(TRY[z]??z*V.th)-V.y+lgzTh(z)]}")
    rep("y=AY+TRY[i]-V.y;hh=V.th}","y=AY+TRY[i]-V.y;hh=lgzTh(i)}")
    rep("y1:y0+V.th+((t.lanes&&t.lanes.length)||0)*LH","y1:y0+lgzTh(t)+((t.lanes&&t.lanes.length)||0)*LH")
    s,n=_re.subn(r"(g\.rect\(X0\+\(a-V\.x\)\*V\.ppb,y\+2,Math\.max\(0,\(b-a\)\*V\.ppb\),)V\.th-5\)",r"\1lgzTh(t)-5)",s);print('rec tiles',n)
    s,n=_re.subn(r"g\.drawImage\(T,x,y\+5,w,V\.th-11\)","g.drawImage(T,x,y+5,w,lgzTh(t)-11)",s);print('rec tiles2',n)
    rep("paSet(hdrin,'--th',V.th+'px');","paSet(hdrin,'--th',V.th+'px');lgzHdr();")
    anchor='/*LGF-G-END*/'
    i=s.index(anchor)+len(anchor)
    s=s[:i]+'\n'+open(os.path.join(H,'lgf_h.js'),encoding='utf-8').read()+s[i:]

if '/*LGF-I*/' not in s:
    rep("bh:()=>Math.round(RUL/2)/* task LGF B: loop bar and time bar the same height */","bh:()=>Math.round(RUL/2)-1/*LGF-I*//* task LGF B/I: the time bar 1 px taller, it reads the same height as the loop bar */")
    rep("function lglHatch(g,xa,xb,bh,on){if(xb<=xa)return;let st=1;const pp=V.ppb;while(st*pp>18&&st>1/16)st/=2;while(st*pp<7)st*=2;const p=st*pp,hw=p/4;",
        "function lglHatch(g,xa,xb,bh,on){xa=Math.max(xa,X0+(0-V.x)*V.ppb)/* task LGF I: no stripes before the song starts */;if(xb<=xa)return;let st=1;const pp=V.ppb;while(st*pp>20&&st>1/16)st/=2;while(st*pp<10)st*=2;const p=st*pp,hw=p*.19;/* task LGF I: Logic-like, thin soft stripes on the ticks */")
    rep("g.fillStyle=on?'rgba(255,255,255,.07)':'rgba(255,255,255,.045)';g.beginPath();\n  const b0=","g.fillStyle=on?'rgba(255,255,255,.05)':'rgba(255,255,255,.034)';g.beginPath();\n  const b0=")
    rep("function drawLoopRuler(g,w){LGL.x1=null;const P=loopX();if(!P)return;","function drawLoopRuler(g,w){LGL.x1=null;{const y=Math.round((TY+LGL.bh())*DPX)/DPX;g.fillStyle='rgba(0,0,0,.38)';g.fillRect(0,y,w,1/DPX);g.fillStyle='rgba(255,255,255,.035)';g.fillRect(0,y+1/DPX,w,1/DPX)}/* task LGF I: a subtle dark line between the loop bar and the time bar, as in Logic */const P=loopX();if(!P)return;")

open(p,'w',encoding='utf-8').write(s);print('ok')
