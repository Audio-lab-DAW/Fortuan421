# task PBR (Ilja, 10 Dec 2026): a device browser on the Push 1 display, picked with Select, confirmed by a flash of all 64 pads.
# python3 tools/edits/pbr_push_browser.py index.html   (re-runnable after a rebase: it stops if the block is already there)
import sys,re
p=sys.argv[1];s=open(p,encoding='utf-8').read()
old=re.search(r"\n/\* task PBR \(Ilja, 10 Dec 2026\).*?pads flash\.'\}\}catch\(e\)\{\}return r\}\}",s,re.S)
at=None
if old: at=old.start();s=s[:at]+s[old.end():];print('replaced the older PBR block in place')
def rep(a,b):
    global s
    assert s.count(a)==1,a[:70]
    s=s.replace(a,b)
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
blk=r"""
/* task PBR (Ilja, 10 Dec 2026): a device browser on the Push 1 display. Device pressed again while in Device mode, or Browse, lists the instruments
   and effects (the groups and order of the app's own Instrument and Effects Browsers); Add Effect lists only the effects; Add Track an audio track
   and the instruments. Up and Down (or the first knob, fast) move through the list, Left and Right (or the second knob) jump a group, < and >
   presets. Select (next to Shift) adds the highlighted one: an instrument as a new track, an effect at the end of the selected track's devices,
   and all 64 pads flash (on at once, then a soft fade) to confirm.
   v2 (Ilja, 10 Dec 01:00): each box of the display sits over two knobs and the knobs pick what the box shows: knobs 1-2 the group, 3-4 the
   instrument or effect, 5-6 its preset (the app's own preset lists; Default keeps the device as it comes). In each pair the left knob moves
   one step at a time, the right one moves fast. Line 1 of each box is its title; the fourth box says where it goes and what it is.
   Holding (touching) a knob makes its list the active one: Up and Down then move that list (no knob held: the instruments). The active
   box's title is in capitals.
   Mirror (Ilja, 10 Dec 01:02): the app's own Instrument or Effects Browser opens with the Push list and follows it (category, row,
   preset; at most every 30 ms), and the other way round: a click or arrow key in the app's browser moves the Push list. Select adds
   through the app's Add (so its live preview and preset come along); Add in the app also flashes the pads and closes the Push list.
   v3 (Ilja, 10 Dec 01:20): Browse goes straight to the presets of the device the knobs are on (box 1 preset groups, box 2 the track's
   devices, box 3 the presets, Up/Down on the presets); Select puts the preset on that device. The button that opened a list (Device, Browse,
   Add Effect, Add Track) pulses only while its list is open, and stops as soon as you leave it (another button, another track, closing);
   otherwise Device and Browse are steady. While a list is open every other button light is off (only the pulsing opener, the arrows,
   < >, and Select stay lit), so browsing can be seen at a glance; leaving it repaints every light.
   The pads (Ilja, 01:24) become a small picture of the lists, as tactile feedback while scrolling: columns 1-2 the groups, 4-5 the devices,
   7-8 the presets (columns 3 and 6 dark). Each pair shows 8 rows of its list, top row first, each row in its group's colour (darkest
   shade; the active list one shade brighter); the highlighted row is a bright bar (white in the active list) that moves as you scroll,
   and the list slides under it at the ends. Only changed pads are sent. Pads don't play while browsing (note-offs still pass);
   pressing a lit pad (Ilja, 01:35) moves that list's highlight to the row the pad shows.
   v4 (Ilja, 01:37): Browse is lit steady when its list is closed and pulses while open. In Browse the pads stay normal playing pads and
   the highlighted preset is put on the device at once (live), so it can be played; Select keeps it (one undo step from the state before
   Browse), leaving any other way puts every device back as it was. A Presets window on the computer screen lists the same presets,
   highlighted in step with the Push both ways (a click picks; Use = Select, Cancel or x = leave). The same button again closes; any other mode button closes and does its job.
   A learned mapping, or another action given to the button in the Push 1 editor mapping, wins. PBR.flash(d) is the confirm flash for other code. */
const PBR={CC:{sel:48,addfx:52,addtrk:53,dev:110,browse:111},ID:{48:'select',52:'addfx',53:'addtrk',110:'device',111:'browse'},fl:new Map(),iv:0,last:{},
  T:{dev:'Add a device',fx:'Add an effect',trk:'Add a track'},K:{110:'dev',111:'pre',52:'fx',53:'trk'},BTN:{dev:110,pre:111,fx:52,trk:53}};
window.PBR=PBR;
function pbrList(kind){const it=[],gs=[],add=(G,mode)=>{for(const[g,col,keys] of G){const ks=keys.filter(k=>mode==='fx'?FXDEF[k]:PRESETS[k]);if(!ks.length)continue;
    gs.push({name:g,col,mode,first:it.length,n:ks.length});for(const k of ks)it.push({k,mode,gi:gs.length-1})}};
  if(kind==='trk'){gs.push({name:'Audio',col:'#3ecf8e',mode:'audio',first:0,n:1});it.push({k:'@audio',mode:'audio',gi:0})}
  if(kind!=='fx')add(IBG,'inst');if(kind!=='trk')add(FBG,'fx');return{it,gs}}
/* Browse: the devices of the selected track and their presets (groups as the app's preset menus show them) */
function pbrPDevs(t){t=t||curT();const out=[];if(!t||!S.tracks.includes(t))return out;if(t.inst&&t.inst.preset)out.push({mode:'inst',k:t.inst.preset,name:(PRESETS[t.inst.preset]||{}).name||'Instrument',cur:t.inst.ipk||''});
  for(const f of t.fx||[])if(FXDEF[f.type])out.push({mode:'fx',k:f.type,f,name:FXDEF[f.type].name,cur:(f.p&&f.p.pre)||''});return out}
function pbrPPres(x){const L=[];if(!x)return{it:L,gs:[]};
  if(x.mode==='inst'){const P=IPRE[x.k];if(P)for(const[k,v] of Object.entries(P[0])){const n=String((v&&v.n)||k),i=n.indexOf(' \u00b7 ');L.push({k,g:(v&&v.g)||(i>0?n.slice(0,i):'Presets'),n:i>0?n.slice(i+3):n})}}
  else{const O=x.k==='eq'?EQPRE:FXPRE[x.k],M=FXMETA[x.k]||{};if(O)for(const[k,v] of Object.entries(O)){if(M[k]&&M[k].h&&k!==x.cur)continue;const t=String(v[0]),i=t.indexOf('|');L.push({k,g:i<0?'Basics':t.slice(0,i),n:i<0?t:t.slice(i+1)})}}
  const go=[];for(const q of L)if(!go.includes(q.g))go.push(q.g);L.sort((a,b)=>go.indexOf(a.g)-go.indexOf(b.g));
  const gs=go.map(g=>({name:g,first:L.findIndex(q=>q.g===g),n:L.filter(q=>q.g===g).length}));L.forEach(q=>q.gi=go.indexOf(q.g));return{it:L,gs}}
const pbrBtnOf=k=>PBR.BTN[k];
/* while a list is open, light messages for the other buttons are held back at the Push's output (every light code: P1M, accent, metronome...) */
PBR.KEEP=[44,45,46,47,48,62,63];
const pbrKeep=(d,n)=>PBR.KEEP.includes(n)||n===pbrBtnOf(d.p1.br.kind);
function pbrBlock(d,a){if(PBR.raw||!d.p1||!d.p1.br||!a||!a.length)return false;const s=a[0];
  if((s&0xF0)===0xB0)return!!(P1M.by.cc[a[1]]&&P1M.by.cc[a[1]].k==='b')&&!pbrKeep(d,a[1]);
  if((s&0xF0)===0x90)return d.p1.br.kind!=='pre'&&a[1]>=36&&a[1]<=99;/* the pads show the device browser; in Browse they play */
  return s===0xF0&&a[4]===4&&a[7]>=64&&a[7]<72}/* the lower row's exact-colour messages */
function pbrHook(d){const o=d&&d.out;if(!o||o.__pbr)return;const f=o.send;o.send=function(a){if(pbrBlock(d,a))return;return f.apply(this,arguments)};o.__pbr=1}
/* the pad picture: three lists of 8 rows; each entry {col:hex, on:bool}; act = which list is active (0 1 2) */
const pbrShade=(hex,lv)=>{const c=p1Col(hex);if(c<4||c>63)return lv>=2?3:lv?2:1;const g=c-((c-4)%4);return lv>=3?3:lv===2?g+1:lv===1?g+2:g+3};
function pbrPadsOf(lists,act,wv,wo8){const P=new Array(64).fill(0);lists.forEach((L,li)=>{if(!L)return;const x0=li*3,n=L.n,wo=L.wo,o=wv&&wv.li===li?wo8:null;
    for(let r=0;r<8;r++){const k=wo+r,y=7-r,w=o&&o[r];let c;if(k>=n){if(!w)continue;c=w<0?0:pbrShade(L.col(n-1),Math.min(w,2))}/* the end cue may run past the last row */
      else{const on=k===L.cur;c=on?pbrShade(L.col(k),li===act?3:2):pbrShade(L.col(k),li===act?1:0);if(w)c=w<0?0:w>=3?3:pbrShade(L.col(k),w)}
      P[y*8+x0]=c;P[y*8+x0+1]=c}});return P}
/* endless pad lists (a general system for any 8-row pad column; Ilja, 10 Dec 21:21): pressing the bottom pad while more rows are below picks
   that row AND scrolls the column one row down (the highlight lands one row up, so pressing the bottom pad again keeps going); the top pad
   does the same upwards. At the very end a press cannot scroll: an end-stop cue runs to the end and knocks there twice.
   pbrPadHit(L,r): L = {n, cur, wo} (rows, chosen row, first row shown), r = pad row from the top (0..7); returns {k, wo, dir, end, row} or null. */
function pbrPadHit(L,r){if(!L)return null;const k=L.wo+r;if(r<0||r>7||k>=L.n)return null;
  if(r===7&&L.wo+8<L.n)return{k,wo:L.wo+1,dir:1};
  if(r===0&&L.wo>0)return{k,wo:L.wo-1,dir:-1};
  if(k===L.n-1&&L.n>1)return{k,wo:L.wo,dir:1,end:true,row:r};/* the last row: nothing further down */
  if(k===0&&L.n>1)return{k,wo:L.wo,dir:-1,end:true,row:0};/* the first row: nothing further up */
  return{k,wo:L.wo,dir:0}}
/* the wave over one column: rows lit {row: 3 white, 2 full, 1 dim, -1 off}, or null when it is over. Down = top to bottom, up = bottom to top;
   an end cue runs to its end row, then knocks there (white, off, white, off, white). */
PBR.WR=22;PBR.WK=60;
function pbrWaveAt(wv,now){const R=PBR.WR,t=now-wv.t0,dn=wv.dir>0,e=wv.end?wv.row:dn?7:0,len=dn?e:7-e,p=t/R;
  if(wv.end&&p>=len){const b=Math.floor((t-len*R)/PBR.WK);return b>=5?null:{[e]:b%2?-1:3}}
  if(p>len+3)return null;const o={};for(let j=0;j<=len;j++){const dd=p-j;if(dd>=0&&dd<3)o[dn?j:7-j]=dd<1?3:dd<2?2:1}return o}
function pbrWave(d,li,dir,row){const B=d.p1.br;if(!B||!dir||(UI.p1&&UI.p1.nowave))return;B.wv={li,dir,end:row>=0,row:row>=0?row:0,t0:performance.now()};
  (PBR.wd||(PBR.wd=new Set())).add(d);if(!PBR.wiv)PBR.wiv=setInterval(pbrWvTick,16);pbrPads(d)}
function pbrWvTick(){for(const d of PBR.wd){const B=d.p1&&d.p1.br;if(!B||!B.wv||ctlOff(d)){PBR.wd.delete(d);if(B)B.wv=null;continue}try{pbrPads(d)}catch(e){PBR.wd.delete(d)}}
  if(!PBR.wd.size){clearInterval(PBR.wiv);PBR.wiv=0}}
function pbrPads(d){const st=d.p1,B=st.br;if(!B||ctlOff(d))return;let lists;const A=['grp','item','pre'].indexOf(pbrAct(B));
  const mkL=(n,cur,key,col)=>{B.pw=B.pw||{};const wo=pbrWin(cur,B.pw[key]|0,n,8);B.pw[key]=wo;return{n,cur,wo,col}};
  if(B.kind==='pre'){const D=pbrPDevs(),dv=clamp(B.dv,0,Math.max(0,D.length-1)),P=pbrPPres(D[dv]),q=P.it[clamp(B.pi,0,P.it.length-1)],gi=q?q.gi:0,g=P.gs[gi],t=curT(),tc=(t&&t.color)||'#4c8dff';
    lists=[mkL(P.gs.length,gi,'g',()=>'#b583ff'),mkL(D.length,dv,'i',()=>tc),g?mkL(g.n,B.pi-g.first,'p',()=>'#f5c84c'):null]}
  else{const L=pbrList(B.kind);if(!L.it.length)return;const x=L.it[clamp(B.i,0,L.it.length-1)],g=L.gs[x.gi],PR=pbrPres(x);
    lists=[mkL(L.gs.length,x.gi,'g',k=>L.gs[k].col||'#8b8b97'),mkL(g.n,B.i-g.first,'i',()=>g.col||'#8b8b97'),mkL(PR.length,clamp(B.pr[x.k]|0,0,PR.length-1),'p',()=>'#f5c84c')]}
  B.pl=lists;let o=null;if(B.wv){o=pbrWaveAt(B.wv,performance.now());if(!o)B.wv=null}
  const P=pbrPadsOf(lists,A,B.wv,o),c=st.brP||(st.brP=new Map());for(let i=0;i<64;i++){if(c.get(i)!==P[i]){c.set(i,P[i]);pbrRaw(d,[0x90,36+i,P[i]])}}}
function pbrRaw(d,a){PBR.raw=true;try{p1Raw(d,a)}finally{PBR.raw=false}}
function pbrDark(d){const c=d.p1.brL||(d.p1.brL={});for(const k in P1M.by.cc){const n=+k;if(P1M.by.cc[k].k!=='b'||pbrKeep(d,n))continue;if(c[n]!==0){c[n]=0;pbrRaw(d,[0xB0,n,0])}}}
const pbrName=x=>x.mode==='audio'?'Audio track':x.mode==='fx'?FXDEF[x.k].name:PRESETS[x.k].name;
const pbrDesc=x=>x.mode==='audio'?'An empty audio track to record on.':x.mode==='fx'?(FXDESC[x.k]||''):(PRESETS[x.k].desc||'');
function pbrWrap(t,w,n){const out=[];let ln='';for(const wd of String(t).split(/\s+/)){if(!wd)continue;if(!ln)ln=wd.slice(0,w);else if(ln.length+1+wd.length<=w)ln+=' '+wd;else{out.push(ln);if(out.length>=n)return out;ln=wd.slice(0,w)}}
  if(ln&&out.length<n)out.push(ln);return out}
const pbrMine=(d,ch,n)=>{if(p1fMapped(d,'cc',ch,n,true))return false;if(P1M.use()){const id=PBR.ID[n],e=P1M.get(id),b=P1M.get(id,P1M.D);if(e&&b&&e.a!==b.a)return false}return true};
const pbrWin=(cur,off,n,R)=>clamp(cur<off?cur:cur>off+R-1?cur-R+1:off,0,Math.max(0,n-R));
/* the presets of a device, as the app lists them (first: Default, the device as it comes) */
function pbrPres(x){const out=[{k:null,n:'Default'}];if(x.mode==='inst'){const P=IPRE[x.k];if(P)for(const[k,v] of Object.entries(P[0]))out.push({k,n:(v&&v.n)||k})}
  else if(x.mode==='fx'){const O=x.k==='eq'?EQPRE:FXPRE[x.k],M=FXMETA[x.k]||{};if(O)for(const[k,v] of Object.entries(O)){if(M[k]&&M[k].h)continue;const t=String(v[0]),i=t.indexOf('|');out.push({k,n:i<0?t:t.slice(i+1)})}}return out}
function pbrOpen(d,kind){const st=d.p1;
  if(kind==='pre'){const D=pbrPDevs();if(st.br)pbrClose(d);if(!D.length){toast('Select a track with a device, then press Browse on the Push for its presets.');return}
    let dv=0;try{const P=p1bParams(d),nm=P.i>=0&&P.devs[P.i]&&!P.devs[P.i].tr?P.devs[P.i].name:'';const j=nm?D.findIndex(x=>x.name===nm):-1;if(j>=0)dv=j;else if(P.i>0)dv=clamp(P.i-(P.devs[0]&&P.devs[0].tr?1:0),0,D.length-1)}catch(e){}
    if(st.br&&st.br.opened&&!$('#ib').hidden){PBR.inM=true;try{$('#ibCancel').click()}catch(e){}finally{PBR.inM=false}}
    st.br={kind,dv,pi:-1,go:0,io:0,gk:-1,acc:{},hold:new Map(),sel:selT,t:curT(),snap:new Map()};pbrPSync(st.br);st.brL=null;pbrHook(d);P1M.sent={};p1Paint(d);pbrPulse();return}
  const L=pbrList(kind);if(!L.it.length)return;let i=L.it.findIndex(x=>x.k===PBR.last[kind]);if(i<0)i=0;
  st.br={kind,i,go:0,io:0,gk:-1,po:0,pk:'',pr:{},acc:{},hold:new Map(),sel:selT,opened:st.br&&st.br.opened};st.brL=null;pbrHook(d);P1M.sent={};p1Paint(d);pbrMirror(d);pbrPulse()}
/* the preset under the cursor starts on the device's own preset */
function pbrPSync(B){const D=pbrPDevs(B.t),x=D[clamp(B.dv,0,D.length-1)],P=pbrPPres(x);B.pi=Math.max(0,P.it.findIndex(q=>q.k===(x&&x.cur)))}
/* the opener's pulse: only while its list is open */
function pbrPulse(){if(!PBR.pv)PBR.pv=setInterval(pbrPulseTick,30);pbrPulseTick()}
function pbrPulseTick(){const ds=pbrDevsOpen();if(!ds.length){clearInterval(PBR.pv);PBR.pv=0;return}
  const ph=(1-Math.cos(2*Math.PI*(performance.now()/1000)/P1M.WSEC[4]))/2,v=[0,1,127][Math.min(2,Math.floor(ph*3))];
  for(const d of ds){const n=pbrBtnOf(d.p1.br.kind),c=d.p1.brL||(d.p1.brL={});if(c[n]!==v){c[n]=v;pbrRaw(d,[0xB0,n,v])}}}
function pbrClose(d){const st=d.p1;if(!st||!st.br)return;const op=st.br.opened,Bo=st.br;st.br=null;if(Bo.kind==='pre'){pbrPanClose();if(!Bo.done&&Bo.snap&&Bo.snap.size){clearTimeout(PBR.pt);PBR.pt=0;try{for(const y of pbrPDevs(Bo.t))pbrPRestore(Bo,y)}catch(e){console.error('Fortuan 4:2:1 Push 1 preset browser',e)}}}if(op&&!$('#ib').hidden){PBR.inM=true;try{$('#ibCancel').click()}catch(e){}finally{PBR.inM=false}}st.brL=null;st.brP=null;st.btn.clear();st.led.clear();P1M.sent={};p1Paint(d)}
/* the display: each box is titled on line 1 (the active one, whose list Up and Down move, in capitals), its list (3 rows) below;
   the fourth box: Select, where it goes, what it is */
/* titles stay in normal case (Ilja, 10 Dec 21:24); the list of a held knob gets an arrow (code 31) at the right end of its box */
const pbrHeld=B=>B.hold&&B.hold.size?pbrAct(B):null,pbrTiH=n=>n.slice(0,14).padEnd(15)+'\x1F';
const pbrAct=B=>{let h=B.kind==='pre'?'pre':'item',t=-1;for(const[e,w] of B.hold)if(w>t){t=w;h=['grp','item','pre'][e>>1]||h}return h};
function pbrDisp(d){const st=d.p1,B=st.br;if(B.sel!==selT){pbrClose(d);return true}if(B.kind==='pre')return pbrPDisp(d);const L=pbrList(B.kind);if(!L.it.length){st.br=null;return false}B.i=clamp(B.i,0,L.it.length-1);
  const x=L.it[B.i],gi=x.gi,g=L.gs[gi],ii=B.i-g.first,PR=pbrPres(x),pi=clamp(B.pr[x.k]|0,0,PR.length-1);B.go=pbrWin(gi,B.go,L.gs.length,3);B.io=pbrWin(ii,B.gk===gi?B.io:0,g.n,3);B.gk=gi;
  B.po=pbrWin(pi,B.pk===x.k?B.po:0,PR.length,3);B.pk=x.k;
  const t=curT(),desc=pbrWrap(p1bA(pbrDesc(x)),16,2),tgt=x.mode==='fx'?(t?'On '+p1bA(t.name):'Pick a track'):'As a new track',
    r3=['Select: add',tgt,desc[0]||'',desc[1]||''],mk=(on,n)=>(on?P1GL.sel:' ')+p1bA(n),A=pbrAct(B),ti=(w,n)=>pbrHeld(B)===w?pbrTiH(n):n;
  p1Line(d,0,p1Cell([ti('grp','Group'),ti('item',x.mode==='fx'?'Effect':x.mode==='audio'?'Track':'Instrument'),ti('pre',PR.length>1?'Preset '+(pi+1)+'/'+PR.length:'Preset'),r3[0]]));
  for(let r=0;r<3;r++){const G=L.gs[B.go+r],k=B.io+r,X=k<g.n?L.it[g.first+k]:null,P=PR[B.po+r];
    p1Line(d,r+1,p1Cell([G?mk(B.go+r===gi,G.name):'',X?mk(g.first+k===B.i,pbrName(X)):'',P?mk(B.po+r===pi,P.n):'',r3[r+1]]))}
  return true}
/* Browse: groups | the track's devices | presets | where */
function pbrPDisp(d){const B=d.p1.br,D=pbrPDevs(B.t);if(!D.length){pbrClose(d);return true}B.dv=clamp(B.dv,0,D.length-1);const x=D[B.dv],P=pbrPPres(x),N=P.it.length;
  B.pi=clamp(B.pi,0,Math.max(0,N-1));const q=P.it[B.pi],gi=q?q.gi:0,g=P.gs[gi]||{first:0,n:0},ii=B.pi-g.first,A=pbrAct(B),ti=(w,n)=>pbrHeld(B)===w?pbrTiH(n):n,mk=(on,n)=>(on?P1GL.sel:' ')+p1bA(n);
  B.go=pbrWin(gi,B.go,P.gs.length,3);B.io=pbrWin(ii,B.gk===gi?B.io:0,g.n,3);B.gk=gi;B.do=pbrWin(B.dv,B.do|0,D.length,3);const t=B.t,cn=(P.it.find(z=>z.k===x.cur)||{}).n;
  const r3=[N?'Select: use':'No presets',t?'On '+p1bA(t.name):'',cn?'Now: '+p1bA(cn):'',''];
  p1Line(d,0,p1Cell([ti('grp','Group'),ti('item','Device'),ti('pre',N?'Preset '+(B.pi+1)+'/'+N:'Preset'),r3[0]]));
  for(let r=0;r<3;r++){const G=P.gs[B.go+r],X=D[B.do+r],k=B.io+r,Q=k<g.n?P.it[g.first+k]:null;
    p1Line(d,r+1,p1Cell([G?mk(B.go+r===gi,G.name):'',X?mk(B.do+r===B.dv,X.name):'',Q?mk(g.first+k===B.pi,Q.n):'',r3[r+1]]))}
  pbrPanSync(d);return true}
function pbrPMove(d,how,dl){const B=d.p1.br,D=pbrPDevs(B.t);if(!D.length)return;B.dv=clamp(B.dv,0,D.length-1);const P=pbrPPres(D[B.dv]);
  if(how==='item'){const v=clamp(B.dv+dl,0,D.length-1);if(v!==B.dv){pbrPRestore(B,D[B.dv]);B.dv=v;pbrPSync(B)}}
  else if(how==='pre')B.pi=clamp(B.pi+dl,0,Math.max(0,P.it.length-1));
  else if(P.it.length){const gi=clamp(P.it[clamp(B.pi,0,P.it.length-1)].gi+dl,0,P.gs.length-1);B.pi=P.gs[gi].first}
  AQO.g=performance.now();p1Disp(d);pbrLights(d);pbrPLive(d)}
/* Select in Browse: the preset goes on the device (one undo step), the pads flash, the list closes */
function pbrPPick(d){const B=d.p1.br,D=pbrPDevs(B.t),x=D[clamp(B.dv,0,D.length-1)],P=pbrPPres(x),q=P.it[clamp(B.pi,0,P.it.length-1)];if(!x||!q)return;const t=B.t;
  clearTimeout(PBR.pt);PBR.pt=0;for(const y of D)pbrPRestore(B,y,true);
  try{if(x.mode==='inst'){if(t&&t.inst&&IPRE[t.inst.preset])instApply(t.inst,q.k)}
    else{const f=x.f;if(!f)return;pushUndo();if(x.k==='eq')eqApplyPreset(f,q.k);else{Object.assign(f.p,JSON.parse(JSON.stringify(FXPRE[x.k][q.k][1])));f.p.pre=q.k}changed(true)}}
  catch(e){console.error('Fortuan 4:2:1 Push 1 preset browser',e);return}
  B.done=true;PBR.flash(d);pbrClose(d)}
/* live preset: the highlighted preset is on the device (no undo step); the state before Browse is kept per device to put back */
const pbrPKey=x=>x.mode==='inst'?'inst':x.f.id;
function pbrPSnap(B,x){const k=pbrPKey(x);if(B.snap.has(k))return;B.snap.set(k,JSON.parse(JSON.stringify(x.mode==='inst'?B.t.inst:x.f.p)))}
function pbrPRestore(B,x,quiet){if(!x)return;const k=pbrPKey(x),v=B.snap.get(k);if(!v)return;B.snap.delete(k);clearTimeout(PBR.pt);PBR.pt=0;
  const o=x.mode==='inst'?B.t.inst:x.f.p;for(const q of Object.keys(o))delete o[q];Object.assign(o,JSON.parse(JSON.stringify(v)));
  if(!quiet){if(x.mode==='inst'){changed(false);renderFx()}else changed(true)}}
function pbrPLive(d){if(PBR.pt)return;PBR.pt=setTimeout(()=>{PBR.pt=0;const B=d.p1&&d.p1.br;if(!B||B.kind!=='pre')return;const D=pbrPDevs(B.t),x=D[clamp(B.dv,0,D.length-1)],P=pbrPPres(x),q=P.it[clamp(B.pi,0,P.it.length-1)];if(!x||!q)return;
    try{pbrPSnap(B,x);if(x.mode==='inst'){if(!IPRE[x.k]||B.t.inst.ipk===q.k)return;Object.assign(B.t.inst,JSON.parse(JSON.stringify(IPRE[x.k][1](q.k))),{ipk:q.k});changed(false);renderFx()}
      else{const f=x.f;if(f.p.pre===q.k)return;if(x.k==='eq')eqApplyPreset(f,q.k);else{Object.assign(f.p,JSON.parse(JSON.stringify(FXPRE[x.k][q.k][1])));f.p.pre=q.k}changed(true)}}catch(e){console.error('Fortuan 4:2:1 Push 1 preset browser',e)}},60)}
/* the Presets window on the computer screen: the same list, in step with the Push */
const PBRCSS=`#pbrPan{position:fixed;right:18px;top:70px;width:280px;max-height:70vh;display:flex;flex-direction:column;z-index:9000;background:var(--panel,#1c1e25);color:var(--fg,#e8eaf0);border:1px solid rgba(255,255,255,.14);border-radius:10px;box-shadow:0 12px 40px rgba(0,0,0,.45);font:13px/1.3 var(--ffu,system-ui)}
#pbrPan header{display:flex;align-items:center;gap:6px;padding:8px 10px;border-bottom:1px solid rgba(255,255,255,.1)}#pbrPan header b{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#pbrPan .pbrl{overflow:auto;padding:4px 6px}#pbrPan h5{margin:8px 4px 2px;font-size:11px;opacity:.6;text-transform:uppercase;letter-spacing:.04em}
#pbrPan .pbrl button{display:block;width:100%;text-align:left;padding:4px 8px;border:0;border-radius:6px;background:none;color:inherit;font:inherit;cursor:pointer}#pbrPan .pbrl button:hover{background:rgba(255,255,255,.07)}
#pbrPan .pbrl button.on{background:var(--acc,#4c8dff);color:#fff}#pbrPan footer{display:flex;gap:6px;justify-content:flex-end;padding:8px 10px;border-top:1px solid rgba(255,255,255,.1)}
#pbrPan footer button,#pbrPan header button{padding:4px 10px;border-radius:6px;border:1px solid rgba(255,255,255,.18);background:rgba(255,255,255,.06);color:inherit;font:inherit;cursor:pointer}`;
function pbrPanSync(d){const B=d.p1.br;if(!B||B.kind!=='pre')return;if(!document.getElementById('pbrCss')){const s=document.createElement('style');s.id='pbrCss';s.textContent=PBRCSS;document.head.appendChild(s)}
  let w=document.getElementById('pbrPan');if(!w){w=document.createElement('div');w.id='pbrPan';w.setAttribute('role','dialog');w.setAttribute('aria-label','Presets');document.body.appendChild(w);
    w.addEventListener('click',e=>{const dd=PBR.panD,b=e.target.closest('button');if(!b||!dd||!dd.p1||!dd.p1.br||dd.p1.br.kind!=='pre')return;const B2=dd.p1.br;
      if(b.dataset.pbrp!=null){B2.pi=+b.dataset.pbrp;p1Disp(dd);pbrLights(dd);pbrPLive(dd)}else if(b.dataset.pbra==='use')pbrPick(dd);else pbrClose(dd)})}
  PBR.panD=d;const D=pbrPDevs(B.t),x=D[clamp(B.dv,0,D.length-1)],P=pbrPPres(x),key=(x?pbrPKey(x):'')+'|'+P.it.length;
  if(w.dataset.k!==key){w.dataset.k=key;let h='',g0=null;P.it.forEach((q,i)=>{if(q.g!==g0){g0=q.g;h+=`<h5>${esc(q.g)}</h5>`}h+=`<button data-pbrp="${i}">${esc(q.n)}</button>`});
    w.innerHTML=`<header><b>Presets · ${esc(x?x.name:'')} on ${esc(B.t?B.t.name:'')}</b><button data-pbra="x" title="Close (puts the device back)" aria-label="Close">✕</button></header><div class="pbrl">${h||'<p style="opacity:.7;padding:6px">No presets for this device.</p>'}</div><footer><button data-pbra="x">Cancel</button><button data-pbra="use">Use</button></footer>`}
  let on=null;for(const b of w.querySelectorAll('[data-pbrp]')){const v=+b.dataset.pbrp===B.pi;b.classList.toggle('on',v);if(v)on=b}if(on)try{on.scrollIntoView({block:'nearest'})}catch(e){}}
function pbrPanClose(){const w=document.getElementById('pbrPan');if(w)w.remove();PBR.panD=null}
/* the app's browser follows the Push list */
function pbrMirror(d){const B=d.p1&&d.p1.br;if(!B||B.kind==='pre')return;const L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x||x.mode==='audio')return;
  PBR.inM=true;try{const fx=x.mode==='fx',t=curT(),sh=$('#ib');
    if(sh.hidden||!ib||(ib.mode==='fx')!==fx||(fx&&ib.track!==t)||(!fx&&ib.track)){if(!sh.hidden)$('#ibCancel').click();if(fx){if(!t||!S.tracks.includes(t))return;openFxBrowser(t)}else openBrowser(null);B.opened=true}
    if(dsB1Cat()){const gi=IBGR().findIndex(g=>g[2].includes(x.k));if(DSB.q){DSB.q='';const q=$('#dsbQ');if(q)q.value=''}if(gi>=0&&DSB.cat!==gi){DSB.cat=gi;dsB1List()}else if(!$('#dsbRows .dsbr[data-k="'+x.k+'"]'))dsB1List()}
    const r=document.querySelector('#ibList .ibc[data-k="'+x.k+'"]');if(r){if(ib.sel!==x.k)r.click();try{r.scrollIntoView({block:'nearest'})}catch(e){}}
    if(dsB1Cat()&&ib.sel===x.k){const pk=(pbrPres(x)[B.pr[x.k]|0]||{}).k;if(pk&&dsB1PreCur()!==pk)dsB1PreSet(pk)}}
  catch(e){console.error('Fortuan 4:2:1 Push 1 browser mirror',e)}finally{PBR.inM=false}}
function pbrMirrorSoon(d){if(PBR.mt)return;PBR.mt=setTimeout(()=>{PBR.mt=0;pbrMirror(d)},30)}
/* the Push list follows the app's browser */
const pbrDevsOpen=()=>[...CTL.devs.values()].filter(d=>d.prof&&d.prof.id==='push1'&&d.p1&&d.p1.br&&!ctlOff(d));
function pbrFromApp(){if(PBR.inM||!ib||!ib.sel||$('#ib').hidden)return;const mode=ib.mode==='fx'?'fx':'inst';
  for(const d of pbrDevsOpen()){const B=d.p1.br;if(B.kind==='pre')continue;const L=pbrList(B.kind),i=L.it.findIndex(x=>x.k===ib.sel&&x.mode===mode);if(i<0)continue;B.i=i;
    try{if(dsB1Cat()){const cur=dsB1PreCur(),pi=pbrPres(L.it[i]).findIndex(p=>p.k===cur);if(cur&&pi>=0)B.pr[ib.sel]=pi}}catch(e){}p1Disp(d);pbrLights(d)}}
document.addEventListener('click',e=>{if(PBR.inM||!e.target.closest||!e.target.closest('#ib'))return;if(e.target.closest('.ibc,[data-dsp],[data-dsc]'))setTimeout(pbrFromApp,0)});
{const _p=dsB1PreSet;dsB1PreSet=function(){const r=_p.apply(this,arguments);if(!PBR.inM)setTimeout(pbrFromApp,0);return r}}
/* Add in the app while the Push lists: the pads flash and the Push list closes; closing the app's browser closes it too */
{const _c=chooseIB;chooseIB=function(){const ds=PBR.pick?[]:pbrDevsOpen(),r=_c.apply(this,arguments);if(ds.length&&$('#ib').hidden)for(const d of ds){PBR.flash(d);p1b(d).em='dev';pbrClose(d)}return r}}
new MutationObserver(()=>{if(!$('#ib').hidden||PBR.inM||PBR.pick)return;for(const d of pbrDevsOpen())if(d.p1.br.opened)pbrClose(d)}).observe($('#ib'),{attributes:true,attributeFilter:['hidden']});
/* lights while browsing: Select and the arrows that can move are lit, the button that opened the list too */
function pbrLights(d){const st=d.p1,B=st&&st.br;if(!B||ctlOff(d))return;const C=P1B.CC;
  if(B.kind==='pre'){const c=st.brL||(st.brL={}),set=(n,v)=>{const w=[0,1,1,1,127][v]||0;if(c[n]!==w){c[n]=w;pbrRaw(d,[0xB0,n,w])}}/* one-colour buttons: 127 lit, 1 dim (Select is 'unused' to the brightness code) */,D=pbrPDevs(B.t),P=pbrPPres(D[clamp(B.dv,0,D.length-1)]),N=P.it.length,q=P.it[clamp(B.pi,0,N-1)],gi=q?q.gi:0,A=pbrAct(B),
      can=A==='grp'?[gi>0,gi<P.gs.length-1]:A==='item'?[B.dv>0,B.dv<D.length-1]:[B.pi>0,B.pi<N-1];
    set(PBR.CC.sel,N?4:1);set(C.up,can[0]?4:1);set(C.down,can[1]?4:1);set(C.left,gi>0?4:1);set(C.right,gi<P.gs.length-1?4:1);set(C.pgL,B.pi>0?4:1);set(C.pgR,B.pi<N-1?4:1);
    pbrDark(d);return}
  const L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x)return;
  const c=st.brL||(st.brL={}),set=(n,v)=>{const w=[0,1,1,1,127][v]||0;if(c[n]!==w){c[n]=w;pbrRaw(d,[0xB0,n,w])}},end=L.it.length-1;
  set(PBR.CC.sel,4);const pn=pbrPres(x).length,pi=B.pr[x.k]|0,A=pbrAct(B),can=A==='grp'?[x.gi>0,x.gi<L.gs.length-1]:A==='pre'?[pi>0,pi<pn-1]:[B.i>0,B.i<end];set(C.up,can[0]?4:1);set(C.down,can[1]?4:1);set(C.left,x.gi>0?4:1);set(C.right,x.gi<L.gs.length-1?4:1);set(C.pgL,pi>0?4:1);set(C.pgR,pi<pn-1?4:1);
  pbrDark(d)}/* the opener itself pulses (pbrPulseTick); every other button is dark */
function pbrMove(d,how,dl){const B=d.p1.br;if(B.kind==='pre')return pbrPMove(d,how,dl);const L=pbrList(B.kind);if(!L.it.length)return;B.i=clamp(B.i,0,L.it.length-1);
  if(how==='item')B.i=clamp(B.i+dl,0,L.it.length-1);else if(how==='pre'){const x=L.it[B.i],n=pbrPres(x).length;B.pr[x.k]=clamp((B.pr[x.k]|0)+dl,0,n-1)}else{const gi=clamp(L.it[B.i].gi+dl,0,L.gs.length-1);B.i=L.gs[gi].first}
  AQO.g=performance.now();p1Disp(d);pbrLights(d);pbrMirrorSoon(d)}
/* Select: add it the way the app's browser does (its Add button), close the list, flash the pads */
function pbrPick(d){if(d.p1.br.kind==='pre')return pbrPPick(d);const st=d.p1,B=st.br,L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x)return;const b=p1b(d),t=curT();
  if(x.mode==='fx'&&(!t||!S.tracks.includes(t)||!Array.isArray(t.fx))){toast('Select a track first, then add the effect from the Push.');return}
  PBR.last[B.kind]=x.k;
  clearTimeout(PBR.mt);PBR.mt=0;if(x.mode!=='audio')pbrMirror(d);B.opened=false;
  const viaApp=x.mode!=='audio'&&!$('#ib').hidden&&ib&&ib.sel===x.k&&(ib.mode==='fx')===(x.mode==='fx');
  if(viaApp){PBR.pick=true;try{chooseIB()}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e)}finally{PBR.pick=false}}
  else try{if(!$('#ib').hidden){PBR.inM=true;try{$('#ibCancel').click()}finally{PBR.inM=false}}}catch(e){}
  if(!viaApp)try{if(x.mode==='audio')addAudioTrack();else{ib={mode:x.mode,track:x.mode==='fx'?t:null,idx:S.tracks.length,sel:x.k,t:null};PBR.pick=true;try{$('#ib').hidden=false;chooseIB();$('#ib').hidden=true}finally{PBR.pick=false}}}
  catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e);$('#ib').hidden=true;return}
  const pk=(pbrPres(x)[clamp(B.pr[x.k]|0,0,999)]||{}).k;
  if(pk)try{const nt=curT();if(x.mode==='inst'&&nt&&nt.inst&&IPRE[x.k]&&nt.inst.ipk!==pk){Object.assign(nt.inst,JSON.parse(JSON.stringify(IPRE[x.k][1](pk))),{ipk:pk});changed(true)}
    else if(x.mode==='fx'&&nt&&nt.fx.length){const f=nt.fx[nt.fx.length-1];if(f.type===x.k&&f.p.pre!==pk){if(x.k==='eq')eqApplyPreset(f,pk);else{Object.assign(f.p,JSON.parse(JSON.stringify(FXPRE[x.k][pk][1])));f.p.pre=pk}changed(true)}}}
    catch(e){console.error('Fortuan 4:2:1 Push 1 browser preset',e)}
  b.em='dev';P1M.st.km='device';PBR.flash(d);pbrClose(d);
  if(x.mode==='fx'){const id=selT;setTimeout(()=>{try{const D=p1bDevs();let k=-1;D.forEach((v,j)=>{if(!v.tr)k=j});if(k>=0)b.dev[id]=k;p1All()}catch(e){}},150)}}
/* the confirm flash: every pad white at once, then a soft fade (exact colour SysEx 0x04, LED = note - 36; palette steps without SysEx) */
PBR.flash=function(d){if(!d||!d.p1||ctlOff(d)||(UI.p1&&UI.p1.nowave))return;if(P1W.d===d)p1wEnd(true);/* P1W's light-cue switch turns it off too; a running P1W cue gives way */PBR.fl.set(d,{t0:0,q:-1});if(!PBR.iv)PBR.iv=setInterval(pbrFlTick,25);pbrFlTick();PBR.fl.get(d).t0=0};/* the fade's clock starts at the first tick after the add (adding can hold the page a moment) */
function pbrFlTick(){const now=performance.now();
  for(const[d,F] of PBR.fl){if(!F.t0)F.t0=now;const t=(now-F.t0)/1000,f=t<.06?1:Math.exp(-(t-.06)/.2);
    if(f<.02||!d.p1||ctlOff(d)||CTL.devs.get(d.id)!==d){PBR.fl.delete(d);if(d.p1&&!ctlOff(d)){d.p1.led.clear();p1Pads(d)}continue}
    if(CTL.sysex){const q=Math.round(f*48);if(q===F.q)continue;F.q=q;const y=Math.round(255*q/48),h=y>>4,l=y&15;for(let i=0;i<64;i++)p1Raw(d,P1.SX.concat([4,0,8,i,0,h,l,h,l,h,l,0xF7]))}
    else{const q=f>.55?3:f>.22?2:f>.06?1:0;if(q===F.q)continue;F.q=q;for(let n=36;n<100;n++)p1Raw(d,[0x90,n,q])}}
  if(!PBR.fl.size){clearInterval(PBR.iv);PBR.iv=0}}
{const _p=p1Pads;p1Pads=function(d){if(d&&PBR.fl.has(d))return;if(d&&d.p1&&d.p1.br&&d.p1.br.kind!=='pre'&&!ctlOff(d)){try{pbrPads(d)}catch(e){console.error('Fortuan 4:2:1 Push 1 browser pads',e)}return}return _p.apply(this,arguments)}}
{const _d=p1Disp;p1Disp=function(d){if(d&&d.p1&&d.p1.br&&!ctlOff(d)){try{if(pbrDisp(d)){if(d.p1.br&&d.p1.br.kind!=='pre')pbrPads(d);return}}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e);d.p1.br=null}}return _d.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(d&&d.p1&&!ctlOff(d)&&P1M.use()&&P1M.wv.some(w=>w.num===110||w.num===111)){P1M.wv=P1M.wv.filter(w=>w.num!==110&&w.num!==111)}
    if(d&&d.p1&&!d.p1.br&&!ctlOff(d)){if(P1M.use())p1Raw(d,[0xB0,110,p1gLed(d,110,p1b(d).em==='dev'?4:1)]);if(!p1fMapped(d,'cc',0,111,true))p1Raw(d,[0xB0,111,127])}/* Browse: lit steady while closed */
    if(d&&d.p1&&d.p1.br){d.p1.brL=null;pbrLights(d);pbrPulse()}}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e)}return r}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye;
  pf.bye=function(d){try{PBR.fl.delete(d);if(d.p1)d.p1.br=null}catch(e){}return _y.apply(this,arguments)};
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);const ch=s&15,B=st.br,n=a[1],on=a[2]>0;
    if(c===0xB0&&!on&&st.brEat===n){st.brEat=null;return}
    if(!B){if(c===0xB0&&on&&!st.scales&&PBR.K[n]){const b=p1b(d);if((n!==PBR.CC.dev||(b.em==='dev'&&!b.shift))&&pbrMine(d,ch,n)){st.brEat=n;pbrOpen(d,PBR.K[n]);return}}
      return _m.apply(this,arguments)}
    if(c===0x90||c===0x80){if(n<=10){if(n<6){if(c===0x90&&on)B.hold.set(n,performance.now());else B.hold.delete(n);p1Disp(d);pbrLights(d)}return}/* knob touches: the held knob's list is the active one; no touch read-out over the list */
      if(c===0x90&&on&&n>=36&&n<=99&&B.kind!=='pre'){const x=(n-36)%8,y=(n-36)>>3,li=x<2?0:x===3||x===4?1:x>=6?2:-1,L=li>=0&&B.pl&&B.pl[li],h=L&&pbrPadHit(L,7-y);
        if(h){if(h.wo!==L.wo){B.pw[['g','i','p'][li]]=h.wo}if(h.k!==L.cur)pbrMove(d,['grp','item','pre'][li],h.k-L.cur);else if(h.wo!==L.wo)pbrPads(d);
          if(h.dir&&(h.end||h.wo!==L.wo))pbrWave(d,li,h.dir,h.end?h.row:-1)}return}/* pads show the browser: a press picks the row it shows; the edge pads scroll (pbrPadHit); note-offs still pass */
      return _m.apply(this,arguments)}
    if(c!==0xB0)return _m.apply(this,arguments);
    const C=P1B.CC,e=P1.ENC.indexOf(n),dl=a[2]<64?a[2]:a[2]-128;
    if(e>=0){const how=['grp','item','pre'][e>>1];if(!how||!dl)return;
      if(e&1){if(how==='grp'){B.acc[e]=(B.acc[e]||0)+dl;if(Math.abs(B.acc[e])>=2){const sg=Math.sign(B.acc[e]);B.acc[e]=0;pbrMove(d,how,sg)}}else pbrMove(d,how,dl)}/* right knob of the pair: fast */
      else{B.acc[e]=(B.acc[e]||0)+dl;if(Math.abs(B.acc[e])>=4){const sg=Math.sign(B.acc[e]);B.acc[e]=0;pbrMove(d,how,sg)}}/* left knob: one step at a time */
      return}
    const mine=[C.up,C.down,C.left,C.right,C.pgL,C.pgR,PBR.CC.sel,PBR.CC.dev,PBR.CC.browse,PBR.CC.addfx,PBR.CC.addtrk];
    if(!mine.includes(n)||!pbrMine(d,ch,n)){if(on&&n!==C.shift&&n!==P1B.TEMPO&&n!==P1B.MASTER&&n!==15)pbrClose(d);return _m.apply(this,arguments)}
    if(!on)return;
    if(n===C.up||n===C.down)pbrMove(d,pbrAct(B),n===C.down?1:-1);
    else if(n===C.left||n===C.right)pbrMove(d,'grp',n===C.right?1:-1);
    else if(n===C.pgL||n===C.pgR)pbrMove(d,'pre',n===C.pgR?1:-1);
    else if(n===PBR.CC.sel)pbrPick(d);
    else{const k=PBR.K[n];if(k===B.kind)pbrClose(d);else pbrOpen(d,k)}}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{const w=CTL.host&&CTL.host.querySelector('.p1set'),h=w&&w.querySelector('.p1help');
  if(h&&!h.dataset.pbr){h.dataset.pbr=1;h.textContent+=' Device again (in Device mode), Browse, Add Effect or Add Track: a list of instruments and effects on the display; knobs 1-2 pick the group, 3-4 the device, 5-6 its preset (hold a knob and Up/Down move its list), Select adds it. Browse: the presets of the device the knobs are on; Select puts one on and the pads flash.'}}catch(e){}return r}}"""
if at is not None: s=s[:at]+blk+s[at:]
else: rep(anchor,blk+anchor)
v=re.search(r"const VERSION='(\d+)\.(\d+)'",s);nv='%s.%03d'%(v.group(1),int(v.group(2))+1);s=s.replace(v.group(0),"const VERSION='"+nv+"'",1);print('version',nv)
open(p,'w',encoding='utf-8').write(s);print('ok')
