# task PBR (Ilja, 10 Dec 2026): a device browser on the Push 1 display, picked with Select, confirmed by a flash of all 64 pads.
# python3 tools/edits/pbr_push_browser.py index.html   (re-runnable after a rebase: it stops if the block is already there)
import sys,re
p=sys.argv[1];s=open(p,encoding='utf-8').read()
old=re.search(r"\n/\* task PBR \(Ilja, 10 Dec 2026\).*?pads flash\.'\}\}catch\(e\)\{\}return r\}\}",s,re.S)
if old: s=s[:old.start()]+s[old.end():];print('replaced the older PBR block')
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
   through the app's Add (so its live preview and preset come along); Add in the app also flashes the pads and closes the Push list. The same button again closes; any other mode button closes and does its job.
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
const pbrWin=(cur,off,n,R)=>clamp(cur<off?cur:cur>off+R-1?cur-R+1:off,0,Math.max(0,n-R));
/* the presets of a device, as the app lists them (first: Default, the device as it comes) */
function pbrPres(x){const out=[{k:null,n:'Default'}];if(x.mode==='inst'){const P=IPRE[x.k];if(P)for(const[k,v] of Object.entries(P[0]))out.push({k,n:(v&&v.n)||k})}
  else if(x.mode==='fx'){const O=x.k==='eq'?EQPRE:FXPRE[x.k],M=FXMETA[x.k]||{};if(O)for(const[k,v] of Object.entries(O)){if(M[k]&&M[k].h)continue;const t=String(v[0]),i=t.indexOf('|');out.push({k,n:i<0?t:t.slice(i+1)})}}return out}
function pbrOpen(d,kind){const st=d.p1,L=pbrList(kind);if(!L.it.length)return;let i=L.it.findIndex(x=>x.k===PBR.last[kind]);if(i<0)i=0;
  st.br={kind,i,go:0,io:0,gk:-1,po:0,pk:'',pr:{},acc:{},hold:new Map()};st.brL=null;P1M.sent={};p1Paint(d);pbrMirror(d)}
function pbrClose(d){const st=d.p1;if(!st||!st.br)return;const op=st.br.opened;st.br=null;if(op&&!$('#ib').hidden){PBR.inM=true;try{$('#ibCancel').click()}catch(e){}finally{PBR.inM=false}}st.brL=null;for(const n of[48,44,45,46,47,62,63,110,111,52,53])st.btn.delete(n);P1M.sent={};p1Paint(d)}
/* the display: each box is titled on line 1 (the active one, whose list Up and Down move, in capitals), its list (3 rows) below;
   the fourth box: Select, where it goes, what it is */
const pbrAct=B=>{let h='item',t=-1;for(const[e,w] of B.hold)if(w>t){t=w;h=['grp','item','pre'][e>>1]||h}return h};
function pbrDisp(d){const st=d.p1,B=st.br,L=pbrList(B.kind);if(!L.it.length){st.br=null;return false}B.i=clamp(B.i,0,L.it.length-1);
  const x=L.it[B.i],gi=x.gi,g=L.gs[gi],ii=B.i-g.first,PR=pbrPres(x),pi=clamp(B.pr[x.k]|0,0,PR.length-1);B.go=pbrWin(gi,B.go,L.gs.length,3);B.io=pbrWin(ii,B.gk===gi?B.io:0,g.n,3);B.gk=gi;
  B.po=pbrWin(pi,B.pk===x.k?B.po:0,PR.length,3);B.pk=x.k;
  const t=curT(),desc=pbrWrap(p1bA(pbrDesc(x)),16,2),tgt=x.mode==='fx'?(t?'On '+p1bA(t.name):'Pick a track'):'As a new track',
    r3=['Select: add',tgt,desc[0]||'',desc[1]||''],mk=(on,n)=>(on?P1GL.sel:' ')+p1bA(n),A=pbrAct(B),ti=(w,n)=>w===A?n.toUpperCase():n;
  p1Line(d,0,p1Cell([ti('grp','Group'),ti('item',x.mode==='fx'?'Effect':x.mode==='audio'?'Track':'Instrument'),ti('pre',PR.length>1?'Preset '+(pi+1)+'/'+PR.length:'Preset'),r3[0]]));
  for(let r=0;r<3;r++){const G=L.gs[B.go+r],k=B.io+r,X=k<g.n?L.it[g.first+k]:null,P=PR[B.po+r];
    p1Line(d,r+1,p1Cell([G?mk(B.go+r===gi,G.name):'',X?mk(g.first+k===B.i,pbrName(X)):'',P?mk(B.po+r===pi,P.n):'',r3[r+1]]))}
  return true}
/* the app's browser follows the Push list */
function pbrMirror(d){const B=d.p1&&d.p1.br;if(!B)return;const L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x||x.mode==='audio')return;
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
  for(const d of pbrDevsOpen()){const B=d.p1.br,L=pbrList(B.kind),i=L.it.findIndex(x=>x.k===ib.sel&&x.mode===mode);if(i<0)continue;B.i=i;
    try{if(dsB1Cat()){const cur=dsB1PreCur(),pi=pbrPres(L.it[i]).findIndex(p=>p.k===cur);if(cur&&pi>=0)B.pr[ib.sel]=pi}}catch(e){}p1Disp(d);pbrLights(d)}}
document.addEventListener('click',e=>{if(PBR.inM||!e.target.closest||!e.target.closest('#ib'))return;if(e.target.closest('.ibc,[data-dsp],[data-dsc]'))setTimeout(pbrFromApp,0)});
{const _p=dsB1PreSet;dsB1PreSet=function(){const r=_p.apply(this,arguments);if(!PBR.inM)setTimeout(pbrFromApp,0);return r}}
/* Add in the app while the Push lists: the pads flash and the Push list closes; closing the app's browser closes it too */
{const _c=chooseIB;chooseIB=function(){const ds=PBR.pick?[]:pbrDevsOpen(),r=_c.apply(this,arguments);if(ds.length&&$('#ib').hidden)for(const d of ds){PBR.flash(d);p1b(d).em='dev';pbrClose(d)}return r}}
new MutationObserver(()=>{if(!$('#ib').hidden||PBR.inM||PBR.pick)return;for(const d of pbrDevsOpen())if(d.p1.br.opened)pbrClose(d)}).observe($('#ib'),{attributes:true,attributeFilter:['hidden']});
/* lights while browsing: Select and the arrows that can move are lit, the button that opened the list too */
function pbrLights(d){const st=d.p1,B=st&&st.br;if(!B||ctlOff(d))return;const L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x)return;
  const c=st.brL||(st.brL={}),C=P1B.CC,set=(n,v)=>{const w=p1gLed(d,n,v);if(c[n]!==w){c[n]=w;p1Raw(d,[0xB0,n,w])}},end=L.it.length-1;
  set(PBR.CC.sel,4);const pn=pbrPres(x).length,pi=B.pr[x.k]|0,A=pbrAct(B),can=A==='grp'?[x.gi>0,x.gi<L.gs.length-1]:A==='pre'?[pi>0,pi<pn-1]:[B.i>0,B.i<end];set(C.up,can[0]?4:1);set(C.down,can[1]?4:1);set(C.left,x.gi>0?4:1);set(C.right,x.gi<L.gs.length-1?4:1);set(C.pgL,pi>0?4:1);set(C.pgR,pi<pn-1?4:1);
  set(PBR.CC.dev,B.kind==='dev'?4:1);set(PBR.CC.browse,B.kind==='dev'?4:1);set(PBR.CC.addfx,B.kind==='fx'?4:1);set(PBR.CC.addtrk,B.kind==='trk'?4:1)}
function pbrMove(d,how,dl){const B=d.p1.br,L=pbrList(B.kind);if(!L.it.length)return;B.i=clamp(B.i,0,L.it.length-1);
  if(how==='item')B.i=clamp(B.i+dl,0,L.it.length-1);else if(how==='pre'){const x=L.it[B.i],n=pbrPres(x).length;B.pr[x.k]=clamp((B.pr[x.k]|0)+dl,0,n-1)}else{const gi=clamp(L.it[B.i].gi+dl,0,L.gs.length-1);B.i=L.gs[gi].first}
  AQO.g=performance.now();p1Disp(d);pbrLights(d);pbrMirrorSoon(d)}
/* Select: add it the way the app's browser does (its Add button), close the list, flash the pads */
function pbrPick(d){const st=d.p1,B=st.br,L=pbrList(B.kind),x=L.it[clamp(B.i,0,L.it.length-1)];if(!x)return;const b=p1b(d),t=curT();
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
{const _p=p1Pads;p1Pads=function(d){if(d&&PBR.fl.has(d))return;return _p.apply(this,arguments)}}
{const _d=p1Disp;p1Disp=function(d){if(d&&d.p1&&d.p1.br&&!ctlOff(d)){try{if(pbrDisp(d))return}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e);d.p1.br=null}}return _d.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(d&&d.p1&&d.p1.br){d.p1.brL=null;pbrLights(d)}}catch(e){console.error('Fortuan 4:2:1 Push 1 browser',e)}return r}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_y=pf.bye;
  pf.bye=function(d){try{PBR.fl.delete(d);if(d.p1)d.p1.br=null}catch(e){}return _y.apply(this,arguments)};
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on)return _m.apply(this,arguments);const ch=s&15,B=st.br,n=a[1],on=a[2]>0;
    if(c===0xB0&&!on&&st.brEat===n){st.brEat=null;return}
    if(!B){if(c===0xB0&&on&&!st.scales&&PBR.K[n]){const b=p1b(d);if((n!==PBR.CC.dev||(b.em==='dev'&&!b.shift))&&pbrMine(d,ch,n)){st.brEat=n;pbrOpen(d,PBR.K[n]);return}}
      return _m.apply(this,arguments)}
    if(c===0x90||c===0x80){if(n<=10){if(n<6){if(c===0x90&&on)B.hold.set(n,performance.now());else B.hold.delete(n);p1Disp(d);pbrLights(d)}return}/* knob touches: the held knob's list is the active one; no touch read-out over the list */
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
  if(h&&!h.dataset.pbr){h.dataset.pbr=1;h.textContent+=' Device again (in Device mode), Browse, Add Effect or Add Track: a list of instruments and effects on the display; knobs 1-2 pick the group, 3-4 the device, 5-6 its preset (hold a knob and Up/Down move its list), Select adds it and the pads flash.'}}catch(e){}return r}}"""
rep(anchor,blk+anchor)
v=re.search(r"const VERSION='0\.(\d+)'",s);nv='0.%03d'%(int(v.group(1))+1);s=s.replace(v.group(0),"const VERSION='"+nv+"'",1);print('version',nv)
open(p,'w',encoding='utf-8').write(s);print('ok')
