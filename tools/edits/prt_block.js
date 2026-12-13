/* ===== task PRT (Ilja, 13 Dec 2026): piano roll tool behaviour + a right-click menu per tool. Settings in UI.prtm[tool].
   No loop, no timer, no canvas: the menus are the shared openMenu, the cut marks draw inside drawPR only while a slice is dragged.
   The tool bar's look is another thread's: this only listens for right-clicks on '#prTools [data-tool]'. ===== */
const PRT_DEF={slice:{m:'p',g:0,v:false,sel:''},draw:{len:'last',vel:'last',vf:.8,hum:false,hear:true},paint:{st:0,fol:false,rep:false},
  delete:{m:'any'},mute:{m:'tog',ch:false},select:{m:'touch',all:false},move:{ax:'free'},zoom:{f:1.6,box:'both'},scrub:{m:'all',vel:false}};
function prtO(k){const U=UI.prtm||(UI.prtm={});return U[k]=Object.assign({},PRT_DEF[k],U[k]||{})}
function prtSet(k,key,v){prtO(k)[key]=v;saveUI();dirty=true}
const PRT_G=[['1/4',1],['1/8',.5],['1/16',.25],['1/32',.125],['1/8T',1/3],['1/16T',1/6]];
const prtGName=g=>{const f=PRT_G.find(q=>Math.abs(q[1]-g)<1e-6);return f?f[0]:g+' beat'};
/* Slice: for each note, the part of the line inside the note's row (clipped to the row's top and bottom) is the crossing; the cut is
   the middle of that crossing (within the note's own span), so a steep, slanted or flat line all cut where it visibly passes. A click
   without a drag cuts the note under the pointer right there. Tiny notes get a few px of slack around them and always get cut inside. */
function prtCuts(c,x0,y0,x1,y1,flip){const o=prtO('slice'),grid=(o.m==='g')!==!!flip,G=grid?(o.g||PR.snap||.25):0,rh=PR.rh,pp=PR.ppb,out=[];
  const dx=x1-x0,dy=y1-y0,click=Math.abs(dx)<3&&Math.abs(dy)<3,padY=Math.min(3,rh*.2),padX=4,P0=pAt(y0);
  for(const n of c.notes){const top=py(n.p),bot=top+rh,nx0=KEYW+(n.s-PR.x)*pp,nx1=nx0+Math.max(3,n.l*pp);let xa,xb;
    if(click){if(n.p!==P0)continue;xa=xb=x0}
    else if(Math.abs(dy)<.5){if(n.p!==P0)continue;xa=Math.min(x0,x1);xb=Math.max(x0,x1)}
    else{let ta=(top-padY-y0)/dy,tb=(bot+padY-y0)/dy;if(ta>tb){const q=ta;ta=tb;tb=q}ta=Math.max(0,ta);tb=Math.min(1,tb);if(ta>tb)continue;
      /* the line ends inside the padded row: use the real row for the middle when the line reaches it */
      let ra=(top-y0)/dy,rb=(bot-y0)/dy;if(ra>rb){const q=ra;ra=rb;rb=q}ra=Math.max(0,ra);rb=Math.min(1,rb);if(ra<=rb){ta=ra;tb=rb}
      xa=x0+dx*ta;xb=x0+dx*tb;if(xa>xb){const q=xa;xa=xb;xb=q}}
    if(xb<nx0-padX||xa>nx1+padX)continue;
    const ia=Math.max(xa,nx0),ib=Math.min(xb,nx1),xm=ia<=ib?(ia+ib)/2:(xb<nx0?nx0:nx1);let b=PR.x+(xm-KEYW)/pp;
    if(G){const lo=n.s+1e-4,hi=n.s+n.l-1e-4;let best=null;for(const k of[Math.round(b/G),Math.floor(b/G),Math.ceil(b/G)]){const v=k*G;if(v>lo&&v<hi&&(best==null||Math.abs(v-b)<Math.abs(best-b)))best=v}if(best==null)continue;b=best}
    else{const mn=Math.min(n.l*.25,Math.max(1/192,1/pp));b=clamp(b,n.s+mn,n.s+n.l-mn);if(!(b>n.s&&b<n.s+n.l))continue}
    out.push({n,b})}
  return out}
function prtSliceDraw(g,c){const P=pd;g.save();g.lineWidth=1;g.strokeStyle='rgba(0,0,0,.55)';g.lineCap='round';g.beginPath();g.moveTo(P.x0,P.y0+1);g.lineTo(P.x1,P.y1+1);g.stroke();
  g.strokeStyle='#ff6b6b';g.beginPath();g.moveTo(P.x0,P.y0);g.lineTo(P.x1,P.y1);g.stroke();g.fillStyle='#ff6b6b';g.beginPath();g.arc(P.x0,P.y0,1.6,0,7);g.arc(P.x1,P.y1,1.6,0,7);g.fill();
  const L=prtCuts(c,P.x0,P.y0,P.x1,P.y1,P.alt);g.fillStyle='#fff';for(const q of L){const x=Math.round(KEYW+(q.b-PR.x)*PR.ppb),y=py(q.n.p);g.globalAlpha=.95;g.fillRect(x,y+1,1,PR.rh-2);g.globalAlpha=.5;g.fillStyle='#000';g.fillRect(x+1,y+1,1,PR.rh-2);g.fillStyle='#fff'}
  g.restore()}
/* Draw / Paint: the new note's length and velocity, paint step, follow up/down, replace under the brush */
function prtLen(paint){if(paint){const st=prtO('paint').st;if(st)return st}const L=prtO('draw').len;return L==='last'?PR.len:L==='grid'?(PR.snap||.25):+L}
function prtVel(){const o=prtO('draw');let v=o.vel==='fix'?o.vf:PR.vel;if(o.hum)v=v*(.9+Math.random()*.2);return clamp(v,.05,1)}
const prtStep=sn=>prtO('paint').st||sn;
function prtStamp(c,p,s,paint){const l=prtLen(paint),v=prtVel();if(paint&&prtO('paint').rep)c.notes=c.notes.filter(q=>!(q.s<s+l-1e-6&&q.s+q.l>s+1e-6));
  return CHORDS[PR.chord].map(iv=>{const n={p:clamp(p+iv,0,127),s,l,v,sel:true};c.notes.push(n);return n})}
function prtPaintMove(t,c,b,p,sn){const o=prtO('paint'),st=prtStep(sn),s=st?Math.floor(b/st)*st:b;if(o.fol&&p!==pd.p){pd.p=p;pd.last=-1e9}
  if(s>=0&&Math.abs(s-pd.last)>=(st||prtLen(true))-1e-6&&!c.notes.some(n=>n.p===pd.p&&Math.abs(n.s-s)<1e-6)){pd.last=s;const m=prtStamp(c,pd.p,s,true);if(prtO('draw').hear)prevSet(t,m.map(q=>q.p),m[0].v,true)}}
/* Erase / Mute / Listen */
function prtEraseOk(n,P){const m=prtO('delete').m;if(m==='row'){if(P.p0==null)P.p0=n.p;return n.p===P.p0}return m==='sel'?!!n.sel:m==='mut'?!!n.m:true}
function prtMute(c,n,P){const o=prtO('mute'),L=o.ch?c.notes.filter(q=>Math.abs(q.s-n.s)<1/64):[n];if(P.to==null)P.to=o.m==='on'?true:o.m==='off'?false:!n.m;
  for(const q of L)if(!P.done.has(q)){q.m=P.to;P.done.add(q)}}
function prtScrub(t,c,b,p){const o=prtO('scrub'),L=c.notes.filter(n=>!n.m&&b>=n.s&&b<n.s+n.l&&(o.m==='row'?n.p===p:o.m==='sel'?n.sel:true));
  prevSet(t,L.map(n=>n.p),o.vel&&L.length?L.reduce((a,n)=>Math.max(a,n.v),0):undefined)}
/* Hand / Zoom actions */
function prtFit(onlySel){const o=prClip();if(!o)return;const c=o.c;let ns=onlySel?c.notes.filter(n=>n.sel):c.notes.slice();if(!ns.length)ns=c.notes.slice();
  const W=prc.clientWidth,gh=prc.clientHeight-VELH-PRUL,a=ns.length?Math.min(...ns.map(n=>n.s)):c.off,z=ns.length?Math.max(...ns.map(n=>n.s+n.l)):c.off+c.len;
  PR.ppb=clamp((W-KEYW-24)/Math.max(.25,z-a),8,1200);PR.x=a-12/PR.ppb;if(ns.length){const hi=Math.max(...ns.map(n=>n.p)),lo=Math.min(...ns.map(n=>n.p));PR.rh=clamp(gh/Math.max(8,hi-lo+3),5,40);PR.y=(127-hi-1)*PR.rh-Math.max(0,(gh-(hi-lo+3)*PR.rh)/2)}clampPR();dirty=true}
/* the menus */
function prtMenu(k,el){const r=el.getBoundingClientRect(),o=prtO(k),R=(key,val,label,sub)=>({label,sub,check:o[key]===val,act:()=>prtSet(k,key,val)}),
  T=(key,label,sub)=>({label,sub,check:!!o[key],keep:1,act:()=>prtSet(k,key,!prtO(k)[key])}),ch=(key,list,tipf)=>({chips:list.map(([l,v])=>({label:l,on:o[key]===v,tip:tipf?tipf(l):l,act:()=>prtSet(k,key,v)}))});
  let it;
  if(k==='slice')it=[{head:'Slice'},R('m','p','Precise','Cut exactly in the middle of where the line crosses each note'),R('m','g','Cut to grid','Each cut moves to the nearest grid line inside the note'),
    {head:'Grid for cuts'+(o.m==='g'?'':' (when Cut to grid)')},ch('g',[['Follow',0],...PRT_G],l=>l==='Follow'?'Use the piano roll\'s snap value':'Cut on '+l+' lines'),'-',
    T('v','Straight up and down','The line stays vertical: one cut through every note at the same time'),
    {head:'After cutting, select'},R('sel','','Nothing new','The selection stays as it was'),R('sel','r','The right-hand pieces','Handy to move or delete what comes after the cut'),R('sel','b','Both pieces'),
    {label:'Alt while cutting switches Precise / grid for that one cut',dis:1}];
  else if(k==='draw')it=[{head:'Draw · new note length'},R('len','last','Last used','The length of the last note you clicked or resized'),R('len','grid','Grid step','As long as the snap value'),
    ch('len',[['1/16',.25],['1/8',.5],['1/4',1],['1/2',2],['1 bar',4]],l=>'Every new note is '+l+' long'),
    {head:'Velocity'},R('vel','last','Last used','The velocity of the last note you clicked'),R('vel','fix','Fixed','Always the value below'),ch('vf',[['64',.5],['96',.75],['100',100/127],['127',1]],l=>'Fixed velocity '+l),
    T('hum','Humanize velocity','Each new note ±10% around the value'),'-',T('hear','Hear notes while drawing','Also for Paint')];
  else if(k==='paint')it=[{head:'Paint · step'},R('st',0,'Follow the grid','One note per snap step'),ch('st',[['1/32',.125],['1/16',.25],['1/8',.5],['1/4',1],['1/8T',1/3]],l=>'One '+l+' note per step'),'-',
    T('fol','Follow the mouse up and down','Paint a melody instead of one row'),T('rep','Replace what is under the brush','Notes in the painted step are removed first: one note at a time')];
  else if(k==='delete')it=[{head:'Erase'},R('m','any','Any note','Everything you click or drag over'),R('m','row','Only one row','Only the pitch you started on'),R('m','sel','Only selected notes','Unselected notes are safe'),R('m','mut','Only muted notes','Clean up muted notes')];
  else if(k==='mute')it=[{head:'Mute'},R('m','tog','Switch','Muted notes come back, playing notes go quiet'),R('m','on','Mute only','Drag over notes to mute them all'),R('m','off','Unmute only','Drag over notes to bring them back'),'-',
    T('ch','Whole chord','Also every note starting at the same time')];
  else if(k==='select')it=[{head:'Select'},R('m','touch','Notes the box touches'),R('m','in','Only notes fully inside the box'),'-',T('all','Whole height','The box selects every pitch in its time range'),
    {label:'Select all',key:'⌘A',act:()=>{const q=prClip();if(q){q.c.notes.forEach(n=>n.sel=true);dirty=true}}},{label:'Invert selection',act:()=>{const q=prClip();if(q){q.c.notes.forEach(n=>n.sel=!n.sel);dirty=true}}}];
  else if(k==='move')it=[{head:'Hand · drag direction'},R('ax','free','Free'),R('ax','x','Sideways only','Through time, pitch stays'),R('ax','y','Up and down only','Through pitch, time stays'),'-',
    {label:'Show the whole clip',act:()=>prtFit(false)},{label:'Show the selected notes',act:()=>prtFit(true)}];
  else if(k==='zoom')it=[{head:'Zoom · one click'},ch('f',[['1.25×',1.25],['1.6×',1.6],['2×',2]],l=>'Each click zooms '+l),{head:'Box zoom'},R('box','both','Time and pitch'),R('box','time','Time only','Row height stays as it is'),'-',
    {label:'Show the whole clip',act:()=>prtFit(false)},{label:'Show the selected notes',act:()=>prtFit(true)}];
  else if(k==='scrub')it=[{head:'Listen · hear'},R('m','all','Every note under the pointer'),R('m','row','Only the row under the pointer'),R('m','sel','Only selected notes'),'-',T('vel','At the notes\' own velocity','Off: every note at the same level')];
  else return;
  openMenu(r.left,r.bottom+4,it)}
document.addEventListener('contextmenu',e=>{const b=e.target&&e.target.closest&&e.target.closest('#prTools [data-tool]');if(!b)return;e.preventDefault();e.stopPropagation();setPRTool(b.dataset.tool);prtMenu(b.dataset.tool,b)},true);
window.PRT_HOOKS={menu:prtMenu,cuts:prtCuts,opt:prtO};
/* ===== end task PRT ===== */
