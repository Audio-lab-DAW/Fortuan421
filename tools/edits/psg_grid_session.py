# task PSG (Ilja, 10 Dec 2026, 01:29: "that session view should work with other MIDI controllers that also have a session function ...
# all the other major devices"): Launchpad and APC get the clip launcher's clips in their Session grid (as the Push in task PSS), and the
# keyboard piano's mini Push becomes the mini view of whichever pad controller is connected (Push first, else a Launchpad or APC).
# python3 tools/edits/psg_grid_session.py index.html   (needs PSS; re-runnable after a rebase: stops if the block is already there)
import sys
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task PSG (Ilja' in s: print('already there');sys.exit(0)
assert 'task PSS (Ilja' in s,'needs task PSS'
def rep(a,b):
    global s
    assert s.count(a)==1,'anchor: '+a[:60]
    s=s.replace(a,b)
# own code (tasks KBP and PSS): the mini view also serves a Launchpad or APC
rep("const kbpHas=()=>!!p1pDev();","const kbpHas=()=>!!(p1pDev()||psgDev());")
rep("const st=d.p1,row=p1bRow(d),sc=pssSc(),so=st.so|0,R=sc.slice(so,so+8);",
    "const G=!d.p1&&d.g,row=G?lpRow():p1bRow(d),sc=pssSc(),so=(G?d.g.so:d.p1.so)|0,R=sc.slice(so,so+(G?G.M.rows:8));")
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor)==1,'anchor'
blk=r"""
/* task PSG (Ilja, 10 Dec 2026): the session view on every pad controller, not only the Push. A Launchpad (Mini MK3, X, Pro MK3) or an APC
   (40 MK2, mini, mini mk2) in Session shows the clip launcher's clips when the song has launcher scenes (task FT-F8), as the Push does
   (task PSS): 8 tracks across (the shared track bank), the scenes down; a clip lit in its colour, green pulsing while it plays, white
   flashing while queued; a pad launches its clip, a pad without one stops that track; the buttons right of the grid launch the scenes;
   up and down scroll the scenes. Without launcher scenes they launch the sections, as before (task FT-C3c). The keyboard piano's Push mode
   is the mini view of whichever pad controller is connected: the Push first, else the Launchpad or APC, named on its button; it mirrors
   the grid's lights (Keys, Drums) or shows the session view (Session), and a mini pad plays or launches like the real one. */
const PSG={tm:0};
window.PSG=PSG;
const psgDev=()=>{try{return lpDevs()[0]||null}catch(e){return null}};
const psgClip=d=>!!(d&&d.g&&d.g.mode==='ses'&&pssOn());
/* one pad: playing = pulse (Launchpad channel 3), queued = flash (channel 2) */
function psgLed(d,n,c,an){const M=d.g.M;if(M.lp){lpOut(d,'n'+n,[0x90|(c&&an===1?2:c&&an===2?1:0),n,c]);return}lpPadLed(d,n,c,an>0)}
function psgPads(d){const g=d.g,M=g.M,row=lpRow(),sc=pssSc(),so=g.so|0;
  for(let r=0;r<M.rows;r++){const s=sc[so+r];for(let x=0;x<8;x++){const t=row[x];let c=0,an=0;
      if(s&&t){const cl=ftF8Slot(t.id,s.id);if(cl){const k=ftF8bState(t.id,s.id);c=k==='play'||k==='stopping'?21:k==='queued'?3:p1Col(cl.color||t.color);an=k==='play'?1:k==='queued'?2:0}}
      psgLed(d,lpNote(M,x,r),c,an)}
    const k=s?pssScState(s):'';if(M.lp)lpPadLed(d,lpSceneCC(M,r),!s||k==='empty'?0:k==='queued'?3:k==='play'?21:1,k==='queued',true);else lpBtn(d,M.scene+r,!s||k==='empty'?0:k==='queued'?2:k==='play'?1:0)}}
function psgAll(){for(const d of lpDevs())if(psgClip(d))lpPaint(d)}
{const _p=lpSesPads;lpSesPads=function(d){if(psgClip(d))return psgPads(d);return _p.apply(this,arguments)}}
{const _s=lpSide;lpSide=function(d){const r=_s.apply(this,arguments);try{const g=d.g,M=g.M,T=M.top;if(M.lp&&psgClip(d)){const n=pssSc().length;
    if(T.up!=null)lpPadLed(d,T.up,(g.so|0)>0?3:1,false,true);if(T.down!=null)lpPadLed(d,T.down,(g.so|0)+M.rows<n?3:1,false,true)}}catch(e){console.error('Fortuan 4:2:1 grid session',e)}return r}}
{const _l=lpLaunchRow;lpLaunchRow=function(d,r){if(!psgClip(d))return _l.apply(this,arguments);const sc=pssSc()[(d.g.so|0)+r];if(sc)ftF8bScene(sc.id);psgAll();pssPushAll();kbpSoon()}}
{const _m=lpMove;lpMove=function(d,k,big){if(!psgClip(d)||(k!=='up'&&k!=='down'))return _m.apply(this,arguments);const g=d.g,st=big?g.M.rows:1;
  g.so=clamp((g.so|0)+(k==='down'?st:-st),0,Math.max(0,pssSc().length-g.M.rows));lpAll();kbpSoon()}}
/* a pad press in Session: launch that clip, or stop the track */
{const pf=CTL.profs.find(p=>p.id==='grid'),_m=pf.msg;
  pf.msg=function(d,a){const g=d.g,s=a[0],c=s&0xf0;if(!g||s>=0xF0||!psgClip(d)||(c!==0x90&&c!==0x80))return _m.apply(this,arguments);
    if(ML.on||CTL.relearn||lpMine(d,'note',s&15,a[1]))return _m.apply(this,arguments);const M=g.M,n=a[1];let xy=null;
    if(M.lp)xy=lpXY(M,n);else if(n<M.rows*8&&!(g.mk==='apc40'&&(s&15)))xy=lpXY(M,n);
    if(!xy)return _m.apply(this,arguments);if(c===0x90&&a[2]>0){const[x,r]=xy,t=lpRow()[x],sc=pssSc()[(g.so|0)+r];
      if(t&&sc){if(ftF8Slot(t.id,sc.id))ftF8bLaunch(t.id,sc.id);else ftF8bStopT(t.id)}psgAll();pssPushAll();kbpSoon()}}
  const _a=pf.attach,_dt=pf.detach,_y=pf.bye;
  pf.attach=function(d){const r=_a.apply(this,arguments);setTimeout(kbpAuto,0);return r};
  pf.detach=function(d){const r=_dt.apply(this,arguments);setTimeout(kbpAuto,0);return r};
  pf.bye=function(d){const r=_y.apply(this,arguments);setTimeout(kbpAuto,0);return r}}
{const _s=lpModeSet;lpModeSet=function(){const r=_s.apply(this,arguments);kbpSoon();return r}}
/* follow the launcher (its listeners; FTL8 is made further down the page) and, while launched clips play, 8 times a second */
setTimeout(()=>{try{FTL8.subs.push(()=>{if(!lpDevs().length)return;psgAll();psgPoll()})}catch(e){console.error('Fortuan 4:2:1 grid session',e)}},0);
function psgPoll(){if(PSG.tm)return;const need=()=>play.on&&FTL8B.st.size>0&&lpDevs().some(psgClip);if(!need())return;
  PSG.tm=setTimeout(function f(){PSG.tm=0;psgAll();if(need())PSG.tm=setTimeout(f,125)},125)}
/* the mini view: a Launchpad or APC when no Push is connected */
const psgName=d=>d.g.M.lp?'Launchpad':'APC';
function psgCol(M,b){if(!b)return'';const c=b[2]|0;if(!c)return'';if(M.lp||M.rgb)return kbpCol(c);return c<=2?'#3ecf8e':c<=4?'#ff4d4d':'#ffc83a'}
function psgMini(w,d){const g=d.g,M=g.M,S0=w._s,cells=w.firstChild.children,ses=psgClip(d)||(g.mode==='ses'&&pssOn());
  for(let r=0;r<8;r++)for(let x=0;x<8;x++){const i=r*8+x,c=r<M.rows?psgCol(M,(g.out.get('n'+lpNote(M,x,r))||'').split(',').map(Number)):'';if(S0['g'+i]!==c){S0['g'+i]=c;cells[i].style.background=c||'';cells[i].classList.toggle('lit',!!c)}}
  const sb=w.children[1].children;for(let r=0;r<8;r++){let c='';if(r<M.rows){if(M.lp)c=psgCol(M,(g.out.get('c'+lpSceneCC(M,r))||'').split(',').map(Number));else{const v=(g.out.get('b0:'+(M.scene+r))||'').split(',').map(Number);c=v[2]?'#3ecf8e':''}}
    if(S0['h'+r]!==c){S0['h'+r]=c;sb[r].style.background=c||''}}
  const held=new Set();for(const[k,L] of LIVE)if(typeof k==='string'&&/^p1:/.test(k))held.add(L.p+24);
  const ns=[...held].sort((a,b)=>a-b).slice(0,8).map(m=>P1.NN[((m%12)+12)%12]+(Math.floor(m/12)-2));
  const mt=M.name+' · '+(g.mode==='ses'?'Session':g.mode==='keys'?'Keys · '+P1.NN[PR.root|0]+' '+PR.scale:'Drums');
  const a=w.querySelector('.kbpm'),b=w.querySelector('.kbpn');if(a.textContent!==mt)a.textContent=mt;const nt=ns.length?ns.join(' '):'';if(b.textContent!==nt)b.textContent=nt;
  const pb=w.querySelector('[data-kbp="panel"]');if(pb&&!pb.hidden)pb.hidden=true;
  if(w.classList.contains('ses')!==(g.mode==='ses'))w.classList.toggle('ses',g.mode==='ses');if(g.mode==='ses')pssView(w,d);
  const f=w.querySelector('.kbpf');if(f&&!f.querySelector('[data-pss]'))f.insertAdjacentHTML('beforeend','<button type="button" class="kbpa" data-pss="stop" title="Stop every launched clip">Stop all</button><button type="button" class="kbpa" data-pss="arr" title="The launched tracks play their arrangement clips again">Back to arrangement</button>');
  if(f)for(const e of f.querySelectorAll('[data-pss]'))e.hidden=!(g.mode==='ses'&&pssOn())}
{const _k=kbpPaint;kbpPaint=function(){const ov=$('#kbov'),w=ov&&ov.querySelector('.kbpu'),P=p1pDev(),d=P?null:psgDev(),dv=P?P.name:d?d.name:'';
  if(w&&w._dv!==dv){w._dv=dv;w._s={};const pb=w.querySelector('[data-kbp="panel"]');if(pb)pb.hidden=!P}
  if(!d||!w||ov.hidden||kbMd()!=='push')return _k.apply(this,arguments);try{psgMini(w,d)}catch(e){console.error('Fortuan 4:2:1 grid mini view',e)}}}
{const _b=kbpBtn;kbpBtn=function(ov){const r=_b.apply(this,arguments);try{ov=ov||$('#kbov');const b=ov&&ov.querySelector('.seg.kbm [data-km="push"]'),d=p1pDev()?null:psgDev(),n=d?psgName(d):'Push',sp=b&&b.querySelector('span');
  if(sp&&sp.textContent!==n){sp.textContent=n;b.title=d?n+': a mini '+n+', showing what you play, light and launch on it':'Push: a mini Ableton Push, showing what you play and light on it'}}catch(e){}return r}}
{const _p=kbpPad;kbpPad=function(el,on){const d=p1pDev()?null:psgDev();if(!d)return _p.apply(this,arguments);const ov=$('#kbov'),w=ov&&ov.querySelector('.kbpu');if(!w)return;
  const i=[...w.firstChild.children].indexOf(el),M=d.g.M;if(i<0||(i>>3)>=M.rows)return;try{d.prof.msg(d,[on?0x90:0x80,lpNote(M,i&7,i>>3),on?100:0])}catch(e){console.error('Fortuan 4:2:1 grid mini view',e)}}}
{const _s=ctlSend;ctlSend=function(d,bytes){const r=_s.apply(this,arguments);if(UI.kbMode==='push'&&d&&d.g&&!d.p1&&bytes&&((bytes[0]&0xE0)===0x80||(bytes[0]&0xF0)===0xB0))kbpSoon();return r}}
"""
s=s.replace(anchor,blk+anchor)
open(p,'w',encoding='utf-8').write(s);print('ok')
