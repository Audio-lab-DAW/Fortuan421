# task PBR (Ilja, 10 Dec 2026): a device browser on the Push 1 display, picked with Select, confirmed by a flash of all 64 pads.
# python3 tools/edits/pbr_push_browser.py index.html   (re-runnable after a rebase: it stops if the block is already there)
import sys,re
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task PBR (Ilja' in s: print('already there');sys.exit(0)
def rep(a,b):
    global s
    assert s.count(a)==1,a[:70]
    s=s.replace(a,b)
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
blk=r"""
/* task PBR (Ilja, 10 Dec 2026): a device browser on the Push 1 display. Device pressed again while in Device mode, or Browse, lists the instruments
   and effects (the groups and order of the app's own Instrument and Effects Browsers); Add Effect lists only the effects; Add Track an audio track
   and the instruments. Up and Down (or the first knob, fast) move through the list, Left and Right (or the second knob) jump a group, < and >
   four rows. Select (next to Shift) adds the highlighted one: an instrument as a new track, an effect at the end of the selected track's devices,
   and all 64 pads flash (on at once, then a soft fade) to confirm. The same button again closes; any other mode button closes and does its job.
   A learned mapping, or another action given to the button in the Push 1 editor mapping, wins. PBR.flash(d) is the confirm flash for other code. */
const PBR={CC:{sel:48,addfx:52,addtrk:53,dev:110,browse:111},ID:{48:'select',52:'addfx',53:'addtrk',110:'device',111:'browse'},fl:new Map(),iv:0,last:{},
  T:{dev:'Add a device',fx:'Add an effect',trk:'Add a track'},K:{110:'dev',111:'dev',52:'fx',53:'trk'}};
window.PBR=PBR;
function pbrList(kind){const it=[],gs=[],add=(G,mode)=>{for(const[g,,keys] of G){const ks=keys.filter(k=>mode==='fx'?FXDEF[k]:PRESETS[k]);if(!ks.length)continue;
    gs.push({name:g,mode,first:it.length,n:ks.length});for(const k of ks)it.push({k,mode,gi:gs.length-1})}};
  if(kind==='trk'){gs.push({name:'Audio',mode:'audio',first:0,n:1});it.push({k:'@audio',mode:'audio',gi:0})}
  if(kind!=='fx')add(IBG,'inst');if(kind!=='trk')add(FBG,'fx');return{it,gs}}
const pbrName=x=>x.mode==='audio'?'Audio track':x.mode==='fx'?FXDEF[x.k].name:PRESETS[x.k].name;
const pbrDesc=x=>x.mode==='audio'?'An empty audio track to record on.':x.mode==='fx'?(FXDESC[x.k]||''):(PRESETS[x.k].desc||'');
function pbrWrap(t,w,n){const out=[];let ln='';for(const wd of String(t).split(/\s+/)){if(!wd)continue;if(!ln)ln=wd.slice(0,w);else if(ln.length+1+wd.length<=w)ln+=' '+wd;else{out.push(ln);if(out.length>=n)return out;ln=wd.slice(0,w)}}
  if(ln&&out.length<n)out.push(ln);return out}
const pbrMine=(d,ch,n)=>{if(p1fMapped(d,'cc',ch,n,true))return false;if(P1M.use()){const id=PBR.ID[n],e=P1M.get(id),b=P1M.get(id,P1M.D);if(e&&b&&e.a!==b.a)return false}return true};
const pbrWin=(cur,off,n)=>clamp(cur<off?cur:cur>off+3?cur-3:off,0,Math.max(0,n-4));
function pbrOpen(d,kind){const st=d.p1,L=pbrList(kind);if(!L.it.length)return;let i=L.it.findIndex(x=>x.k===PBR.last[kind]);if(i<0)i=0;
  st.br={kind,i,go:0,io:0,gk:-1,acc:0};st.brL=null;P1M.sent={};p1Paint(d)}
function pbrClose(d){const st=d.p1;if(!st||!st.br)return;st.br=null;st.brL=null;for(const n of[48,44,45,46,47,62,63,110,111,52,53])st.btn.delete(n);P1M.sent={};p1Paint(d)}
/* the display: groups | items of the group | what the highlighted one is | where it goes */
function pbrDisp(d){const st=d.p1,B=st.br,L=pbrList(B.kind);if(!L.it.length){st.br=null;return false}B.i=clamp(B.i,0,L.it.length-1);
  const x=L.it[B.i],gi=x.gi,g=L.gs[gi],ii=B.i-g.first;B.go=pbrWin(gi,B.go,L.gs.length);B.io=pbrWin(ii,B.gk===gi?B.io:0,g.n);B.gk=gi;
  const t=curT(),desc=pbrWrap(p1bA(pbrDesc(x)),16,4),tgt=x.mode==='fx'?(t?'On '+p1bA(t.name):'Pick a track'):'As a new track',
    r3=[PBR.T[B.kind],tgt,(B.i+1)+' of '+L.it.length,'Select: add'];
  for(let r=0;r<4;r++){const G=L.gs[B.go+r],k=B.io+r,X=k<g.n?L.it[g.first+k]:null;
    p1Line(d,r,p1Cell([G?(B.go+r===gi?P1GL.sel:' ')+p1bA(G.name):'',X?(g.first+k===B.i?P1GL.sel:' ')+p1bA(pbrName(X)):'',desc[r]||'',r3[r]]))}
  return true}
/* lights while browsing: Select and the arrows that can move are lit, the button that opened the list too */
function pbrLights(d){const st=d.p1,B=st&&st.br;if(!B||ctlOff(d))return;const L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x)return;
  const c=st.brL||(st.brL={}),C=P1B.CC,set=(n,v)=>{const w=p1gLed(d,n,v);if(c[n]!==w){c[n]=w;p1Raw(d,[0xB0,n,w])}},end=L.it.length-1;
  set(PBR.CC.sel,4);set(C.up,B.i>0?4:1);set(C.down,B.i<end?4:1);set(C.left,x.gi>0?4:1);set(C.right,x.gi<L.gs.length-1?4:1);set(C.pgL,B.i>0?4:1);set(C.pgR,B.i<end?4:1);
  set(PBR.CC.dev,B.kind==='dev'?4:1);set(PBR.CC.browse,B.kind==='dev'?4:1);set(PBR.CC.addfx,B.kind==='fx'?4:1);set(PBR.CC.addtrk,B.kind==='trk'?4:1)}
function pbrMove(d,how,dl){const B=d.p1.br,L=pbrList(B.kind);if(!L.it.length)return;B.i=clamp(B.i,0,L.it.length-1);
  if(how==='item')B.i=clamp(B.i+dl,0,L.it.length-1);else{const gi=clamp(L.it[B.i].gi+dl,0,L.gs.length-1);B.i=L.gs[gi].first}
  AQO.g=performance.now();p1Disp(d);pbrLights(d)}
/* Select: add it the way the app's browser does (its Add button), close the list, flash the pads */
function pbrPick(d){const st=d.p1,B=st.br,L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x)return;const b=p1b(d),t=curT();
  if(x.mode==='fx'&&(!t||!S.tracks.includes(t)||!Array.isArray(t.fx))){toast('Select a track first, then add the effect from the Push.');return}
  PBR.last[B.kind]=x.k;
  try{if(!$('#ib').hidden)$('#ibCancel').click()}catch(e){}
  try{if(x.mode==='audio')addAudioTrack();else{ib={mode:x.mode,track:x.mode==='fx'?t:null,idx:S.tracks.length,sel:x.k,t:null};$('#ib').hidden=false;chooseIB();$('#ib').hidden=true}}
  catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e);$('#ib').hidden=true;return}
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
{const _p=p1Pads;p1Pads=function(d){if(d&&PBR.fl.has(d))return;return _p.apply(this,arguments)}}
{const _d=p1Disp;p1Disp=function(d){if(d&&d.p1&&d.p1.br&&!ctlOff(d)){try{if(pbrDisp(d))return}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e);d.p1.br=null}}return _d.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(d&&d.p1&&d.p1.br){d.p1.brL=null;pbrLights(d)}}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e)}return r}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye;
  pf.bye=function(d){try{PBR.fl.delete(d);if(d.p1)d.p1.br=null}catch(e){}return _y.apply(this,arguments)};
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);const ch=s&15,B=st.br,n=a[1],on=a[2]>0;
    if(c===0xB0&&!on&&st.brEat===n){st.brEat=null;return}
    if(!B){if(c===0xB0&&on&&!st.scales&&PBR.K[n]){const b=p1b(d);if((n!==PBR.CC.dev||(b.em==='dev'&&!b.shift))&&pbrMine(d,ch,n)){st.brEat=n;pbrOpen(d,PBR.K[n]);return}}
      return _m.apply(this,arguments)}
    if(c===0x90||c===0x80){if(n<=10)return;/* knob touches: the list stays on the display */return _m.apply(this,arguments)}
    if(c!==0xB0)return _m.apply(this,arguments);
    const C=P1B.CC,e=P1.ENC.indexOf(n),dl=a[2]<64?a[2]:a[2]-128;
    if(e===0){if(dl)pbrMove(d,'item',dl);return}
    if(e===1){B.acc+=dl;if(Math.abs(B.acc)>=4){const sg=Math.sign(B.acc);B.acc=0;pbrMove(d,'grp',sg)}return}
    if(e>1)return;
    const mine=[C.up,C.down,C.left,C.right,C.pgL,C.pgR,PBR.CC.sel,PBR.CC.dev,PBR.CC.browse,PBR.CC.addfx,PBR.CC.addtrk];
    if(!mine.includes(n)||!pbrMine(d,ch,n)){if(on&&n!==C.shift&&n!==P1B.TEMPO&&n!==P1B.MASTER&&n!==15)pbrClose(d);return _m.apply(this,arguments)}
    if(!on)return;
    if(n===C.up||n===C.down)pbrMove(d,'item',n===C.down?1:-1);
    else if(n===C.left||n===C.right)pbrMove(d,'grp',n===C.right?1:-1);
    else if(n===C.pgL||n===C.pgR)pbrMove(d,'item',n===C.pgR?4:-4);
    else if(n===PBR.CC.sel)pbrPick(d);
    else{const k=PBR.K[n];if(k===B.kind)pbrClose(d);else pbrOpen(d,k)}}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{const w=CTL.host&&CTL.host.querySelector('.p1set'),h=w&&w.querySelector('.p1help');
  if(h&&!h.dataset.pbr){h.dataset.pbr=1;h.textContent+=' Device again (in Device mode), Browse, Add Effect or Add Track: a list of instruments and effects on the display; arrows or the first knob scroll, Select adds it and the pads flash.'}}catch(e){}return r}}"""
rep(anchor,blk+anchor)
v=re.search(r"const VERSION='0\.(\d+)'",s);nv='0.%03d'%(int(v.group(1))+1);s=s.replace(v.group(0),"const VERSION='"+nv+"'",1);print('version',nv)
open(p,'w',encoding='utf-8').write(s);print('ok')
