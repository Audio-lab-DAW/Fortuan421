/* ===== task CMB (Ilja, 11 Dec 17:43 and 18:45): Chord memory. A window (Chord memory) where you build chord strips: named progressions of
   up to 8 chords (root, type, inversion or Auto voice leading, octave). The strip you pick plays on the Push's top row of pads; the 7 rows
   under it play a melody whose notes fit the chord you hold (or last held): only the chord's notes, or the whole scale with the chord's notes
   lit. Chords and melody can go to two different tracks (Chords track, Melody track), so both play at once. On the Push: Shift + Note turns
   the strip on or off; hold a chord pad and turn knobs 1-4 for its root, type, inversion and octave (an empty pad makes a chord); Shift +
   a chord pad stores the chord you played last (Scales chords, a MIDI keyboard, the computer keys); Delete + a chord pad clears it. The
   Push's display shows the 8 chord names on its bottom line, over their pads, and the strip's name on the line above.
   CPU (docs/perf/cpu-rules.md): event driven only (no timer, no frame loop, no canvas, no light layer); the pads and display are painted
   through the Push's own painters and caches, the window only when something changes. UI.cmbX=false switches the whole feature off.
   State: UI.cmb {on, p, ps:[{name, ch:[8 x {r,q,o,inv}|null]}], ct, mt, fit}. Live notes: keys cmb:c#<i> (chord), cmb:m:<pad> (melody). ===== */
const CMB={hold:new Map(),cur:-1,sel:0,last:null,snd:null,w:null},
  CMB_Q=[['maj','','Major',[0,4,7]],['min','m','Minor',[0,3,7]],['7','7','7th',[0,4,7,10]],['maj7','maj7','Major 7th',[0,4,7,11]],['m7','m7','Minor 7th',[0,3,7,10]],
    ['dim','dim','Diminished',[0,3,6]],['m7b5','m7b5','Half-diminished',[0,3,6,10]],['dim7','dim7','Diminished 7th',[0,3,6,9]],['aug','aug','Augmented',[0,4,8]],
    ['sus2','sus2','Sus 2',[0,2,7]],['sus4','sus4','Sus 4',[0,5,7]],['7sus4','7sus4','7th sus 4',[0,5,7,10]],['6','6','6th',[0,4,7,9]],['m6','m6','Minor 6th',[0,3,7,9]],
    ['add9','add9','Add 9',[0,4,7,14]],['madd9','madd9','Minor add 9',[0,3,7,14]],['9','9','9th',[0,4,7,10,14]],['maj9','maj9','Major 9th',[0,4,7,11,14]],
    ['m9','m9','Minor 9th',[0,3,7,10,14]],['5','5','Power',[0,7]]],
  CMB_NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
const cmbEn=()=>UI.cmbX!==false;
const cmbQ=q=>CMB_Q.find(x=>x[0]===q)||CMB_Q[0];
const cmbName=c=>c?CMB_NN[((c.r|0)%12+12)%12]+cmbQ(c.q)[1]:'';
const cmbMk=(r,q)=>({r:((r|0)%12+12)%12,q:q||'maj',o:4,inv:'a'});
function cmbDef(){return{name:'Strip 1',ch:[cmbMk(0,'maj'),cmbMk(7,'maj'),cmbMk(9,'min'),cmbMk(5,'maj'),null,null,null,null]}}
function cmbCfg(){const c=UI.cmb=Object.assign({on:false,p:0,ps:null,ct:'',mt:'',fit:'chord'},UI.cmb&&typeof UI.cmb==='object'?UI.cmb:{});
  if(!Array.isArray(c.ps)||!c.ps.length)c.ps=[cmbDef()];for(const s of c.ps){if(!Array.isArray(s.ch))s.ch=[];while(s.ch.length<8)s.ch.push(null);s.ch.length=8;if(typeof s.name!=='string')s.name='Strip'}
  c.p=Math.max(0,Math.min(c.ps.length-1,c.p|0));return c}
const cmbStrip=()=>{const c=cmbCfg();return c.ps[c.p]};
function cmbSave(){saveUIq()}
/* is the strip on the pads of this Push now (Note view; Scales, Session, the browser, the Mixer and the arpeggiator page keep their pads) */
function cmbAct(d){if(!cmbEn()||!d||!d.p1||!cmbCfg().on)return false;const st=d.p1;try{if(ctlOff(d)||ML.on||st.scales||st.ses||st.br||st.pmxA)return false;if(typeof prpShown==='function'&&prpShown(d))return false}catch(e){return false}return true}
/* the tracks: the chosen one, else the armed or selected instrument tracks (like the pads) */
function cmbTr(k){const c=cmbCfg(),id=k==='c'?c.ct:c.mt,t=id&&S.tracks.find(x=>x.id===id&&x.kind==='inst');return t?[t]:p1Track()}
function cmbVoice(key,m,v,ts){if(LIVE.has(key)||!ts.length||m<0||m>127)return;const hs=ts.map(t=>({t,h:voiceOn(t,m-24,v)})),b=play.on&&!play.counting?curDisp():null;LIVE.set(key,{p:m-24,v,hs,b});try{flashArm()}catch(e){}}
/* a chord's notes (pad numbers, as the Push uses: MIDI): root in its octave, the inversion moves the lowest notes up an octave; Auto
   (voice leading) takes the inversion and octave whose notes sit closest to the chord played before */
function cmbNotes(c){if(!c)return[];const I=cmbQ(c.q)[3],base=12*((c.o|0)+1)+(c.r|0),at=k=>{const a=I.map(i=>base+i);for(let j=0;j<k;j++)a[j]+=12;return a.sort((x,y)=>x-y)};
  if(c.inv!=='a'||!CMB.lastV)return at(c.inv==='a'?0:Math.min(c.inv|0,I.length-1));
  const L=CMB.lastV;let best=null,bc=1e9;for(let k=0;k<I.length;k++)for(const sh of[-12,0]){const a=at(k).map(x=>x+sh),cost=a.reduce((t,x)=>t+Math.min(...L.map(y=>Math.abs(x-y))),0)+Math.abs(a[0]-base)*.05;if(cost<bc){bc=cost;best=a}}return best}
function cmbStop(){const s=CMB.snd;if(!s)return;CMB.snd=null;for(const k of s.keys)noteOff(k)}
function cmbPlay(i,v){cmbStop();const c=cmbStrip().ch[i];if(!c)return;const ns=cmbNotes(c).filter(m=>m>=0&&m<=127),ts=cmbTr('c'),keys=[];
  ns.forEach((m,j)=>{const k='cmb:c#'+j;cmbVoice(k,m,v,ts);keys.push(k)});CMB.lastV=ns;CMB.snd={i,v,keys}}
/* the chord the melody pads follow: the one held, else the one held last, else the strip's first */
function cmbHarm(){const s=cmbStrip();if(CMB.cur>=0&&s.ch[CMB.cur])return s.ch[CMB.cur];return s.ch.find(Boolean)||null}
/* the melody pad (x, y below the top row): its note or null (dark, silent). Chord notes: each row climbs by half the chord's notes, so the
   rows overlap like fourths; Whole scale: the Push's own layout, out-of-key pads silent. */
function cmbMel(x,y){const c=cmbHarm(),o=p1S();if(!c)return null;const pc=new Set(cmbQ(c.q)[3].map(i=>((c.r|0)+i)%12));
  if(cmbCfg().fit==='scale'){const p=p1Pad(x,y,o);if(p.m<0||p.m>127||!p.in)return null;return{m:p.m,root:p.m%12===(c.r|0),ct:pc.has(p.m%12)}}
  const T=[...pc].map(q=>((q-(c.r|0))%12+12)%12).sort((a,b)=>a-b),n=T.length,k=y*Math.max(1,Math.ceil(n/2))+x,m=12*(o.oct+2)+(c.r|0)+12*Math.floor(k/n)+T[k%n];
  return m>127?null:{m,root:k%n===0,ct:true}}
function cmbPads(d){const st=d.p1,s=cmbStrip(),h=CMB.hold.get(d),M=st.cmbM||(st.cmbM=new Map()),tc=p1Col((cmbTr('c')[0]||{}).color),tm=p1Col((cmbTr('m')[0]||{}).color),hot=c=>c===21?3:21;
  const put=(n,c)=>{if(st.led.get(n)!==c){st.led.set(n,c);p1Send(d,[0x90,n,c])}};
  for(let x=0;x<8;x++){const c=s.ch[x];put(92+x,!c?0:h===x?hot(tc):x===CMB.cur?3:tc)}
  const held=new Set([...M.values()].map(e=>e.m));
  for(let y=0;y<7;y++)for(let x=0;x<8;x++){const p=cmbMel(x,y);put(36+y*8+x,!p?0:held.has(p.m)?hot(tm):p.root?tm:p.ct?3:1)}
  try{p1pSoon()}catch(e){}}
/* the display: the 8 chord names on the bottom line (over their pads), the strip's name on the line above; holding a chord pad: its
   root, type, inversion and octave over knobs 1-4 */
function cmbLine(d,i,txt){const s=cmbStrip(),h=CMB.hold.get(d);
  if(i===3)return p1Cell8(s.ch.map((c,x)=>c?p1Nm(cmbName(c),x===CMB.cur):'  -'));
  if(h!=null){const c=s.ch[h],iv=c&&(c.inv==='a'?'Auto':['Root','1st','2nd','3rd','4th'][c.inv|0]);
    if(i===0)return p1Cell8(['Root','Type','Invert','Octave','','','','Chord '+(h+1)]);
    if(i===1)return c?p1Cell8([CMB_NN[c.r|0],cmbQ(c.q)[1]||'Major',iv,String(c.o),'','','',cmbName(c)]):p1Cell8(['-','-','-','-','','','','Empty']);
    return p1Cell([c?'Turn to change':'Turn knob 1: add','Shift+pad: store','Delete+pad: clear','Strip: '+s.name])}
  if(i===2)return p1Cell(['Strip: '+s.name,'Chords: '+((cmbTr('c')[0]||{}).name||'-'),'Melody: '+((cmbTr('m')[0]||{}).name||'-'),'Shift+Note: off']);
  return txt}
function cmbRefresh(d){try{if(d){p1Disp(d);p1Pads(d)}else p1All()}catch(e){}cmbWinPaint()}
/* the chord played last anywhere (2 notes or more held at once, the strip's own notes left out), for Shift + chord pad and the window */
function cmbSeen(){let ps=null;for(const[k,L]of LIVE){if(typeof k==='string'&&k.startsWith('cmb:'))continue;if(L&&L.p!=null)(ps||(ps=[])).push((L.p|0)+24)}if(ps&&ps.length>=2)CMB.last=[...new Set(ps)].sort((a,b)=>a-b)}
{const _s=LIVE.set;LIVE.set=function(k){const r=_s.apply(this,arguments);try{if(cmbEn()&&!(typeof k==='string'&&k.startsWith('cmb:')))cmbSeen()}catch(e){}return r}}
/* notes -> chord: the root and type whose notes match best (all of them first), the octave of its root as played */
function cmbDetect(ms){if(!ms||ms.length<2)return null;const pc=new Set(ms.map(m=>m%12)),lo=ms[0];let best=null,bs=-1e9;
  for(const r of pc)for(const Q of CMB_Q){const qs=new Set(Q[3].map(i=>(r+i)%12));let hit=0,miss=0;for(const p of pc)qs.has(p)?hit++:miss++;const sc=hit*3-miss*4-(qs.size-hit)*2+(r===lo%12?1:0);if(sc>bs){bs=sc;best={r,q:Q[0]}}}
  if(!best)return null;let rm=ms.find(m=>m%12===best.r);if(rm==null)rm=lo;const inv=ms.findIndex(m=>m%12===best.r);return{r:best.r,q:best.q,o:Math.max(0,Math.min(8,Math.floor(rm/12)-1)),inv:inv>0?Math.min(inv,cmbQ(best.q)[3].length-1):0}}
function cmbStore(i){const c=cmbDetect(CMB.last);if(!c){toast('Play a chord first (two notes or more), then store it.');return false}cmbStrip().ch[i]=c;cmbSave();toast('Chord '+(i+1)+': '+cmbName(c));return true}
function cmbOnOff(on){const c=cmbCfg();on=on==null?!c.on:!!on;if(c.on===on)return;c.on=on;cmbSave();if(!on){cmbStop();CMB.hold.clear();for(const d of CTL.devs.values())if(d.p1&&d.p1.cmbM){for(const e of d.p1.cmbM.values())noteOff(e.k);d.p1.cmbM.clear()}}
  for(const d of CTL.devs.values())if(d.prof&&d.prof.id==='push1'&&d.p1){d.p1.led.clear()}cmbRefresh();toast('Chord strip '+(on?'on: '+cmbStrip().name:'off'))}
function cmbEnc(d,i,raw){const st=d.p1,A=st.cmbA||(st.cmbA=[]),dl=raw<64?raw:raw-128;A[i]=(A[i]||0)+dl;if(Math.abs(A[i])<3)return;const dir=Math.sign(A[i]);A[i]=0;
  const h=CMB.hold.get(d),s=cmbStrip();if(h==null||i>3)return;let c=s.ch[h];if(!c){c=s.ch[h]=cmbMk(PR.root|0,'maj');CMB.cur=h}
  else if(i===0)c.r=(c.r+dir+12)%12;else if(i===1){const j=CMB_Q.findIndex(x=>x[0]===c.q);c.q=CMB_Q[(j+dir+CMB_Q.length)%CMB_Q.length][0];if(c.inv!=='a')c.inv=Math.min(c.inv|0,cmbQ(c.q)[3].length-1)}
  else if(i===2){const L=['a',...cmbQ(c.q)[3].map((x,k)=>k)],j=L.indexOf(c.inv);c.inv=L[Math.max(0,Math.min(L.length-1,(j<0?0:j)+dir))]}else c.o=Math.max(0,Math.min(8,(c.o|0)+dir));
  cmbSave();if(CMB.snd&&CMB.snd.i===h){CMB.lastV=null;cmbPlay(h,CMB.snd.v)}cmbRefresh(d)}
function cmbMsg(d,a,_m,self){const st=d.p1,s=a[0],c=s&0xf0;if(!cmbEn()||!st||s>=0xF0||ML.on)return _m.apply(self,[d,a]);
  if(c===0xB0&&a[1]===P1.CC.note&&a[2]>0){let sh=false;try{sh=!!p1b(d).shift}catch(e){}if(sh){if(!cmbCfg().on){st.ses=false;st.scales=false}cmbOnOff();return}}
  if(!cmbAct(d)){if(st.cmbM&&st.cmbM.size){for(const e of st.cmbM.values())noteOff(e.k);st.cmbM.clear()}return _m.apply(self,[d,a])}
  if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){const n=a[1],x=(n-36)%8,y=(n-36)>>3,on=c===0x90&&a[2]>0,o=p1S(),M=st.cmbM||(st.cmbM=new Map());
    if(y===7){const b=p1b(d);if(on){if(b.del){b.delUsed=true;cmbStrip().ch[x]=null;if(CMB.cur===x)CMB.cur=-1;cmbSave();toast('Chord '+(x+1)+' cleared');cmbRefresh(d);return}
        if(b.shift){if(cmbStore(x)){CMB.cur=x}cmbRefresh(d);return}
        CMB.hold.set(d,x);if(cmbStrip().ch[x]){CMB.cur=x;cmbPlay(x,p1Vel(a[2],o))}cmbRefresh(d)}
      else if(CMB.hold.get(d)===x){CMB.hold.delete(d);if(CMB.snd&&CMB.snd.i===x)cmbStop();cmbRefresh(d)}return}
    if(on){const p=cmbMel(x,y);if(!p)return;const k='cmb:m:'+n;if(M.has(n))noteOff(M.get(n).k);cmbVoice(k,p.m,p1Vel(a[2],o),cmbTr('m'));M.set(n,{k,m:p.m})}
    else{const e=M.get(n);if(e){M.delete(n);noteOff(e.k)}}cmbPads(d);return}
  if(c===0xA0)return;/* pad pressure follows the Push's own grid, not the strip's notes */
  if(c===0xB0&&P1.ENC.includes(a[1])&&CMB.hold.get(d)!=null){cmbEnc(d,P1.ENC.indexOf(a[1]),a[2]);return}
  return _m.apply(self,[d,a])}
/* put on last (after every Push block), so the strip sees the pads first and paints over the note grid */
setTimeout(()=>{try{const pf=CTL.profs.find(p=>p.id==='push1');if(!pf)return;const _m=pf.msg,_y=pf.bye,_dt=pf.detach;
  pf.msg=function(d,a){try{return cmbMsg(d,a,_m,this)}catch(e){console.error('Fortuan 4:2:1 chord memory',e);return _m.apply(this,arguments)}};
  const gone=function(d){try{CMB.hold.delete(d);if(d&&d.p1&&d.p1.cmbM){for(const e of d.p1.cmbM.values())noteOff(e.k);d.p1.cmbM.clear()}cmbStop()}catch(e){}};
  if(typeof _y==='function')pf.bye=function(d){gone(d);return _y.apply(this,arguments)};if(typeof _dt==='function')pf.detach=function(d){gone(d);return _dt.apply(this,arguments)};
  const _p=p1Pads;p1Pads=function(d){if(cmbAct(d)&&!(typeof PBR!=='undefined'&&PBR.fl&&PBR.fl.has(d)))return cmbPads(d);return _p.apply(this,arguments)};
  const _l=p1Line;p1Line=function(d,i,txt){if(cmbAct(d))try{txt=cmbLine(d,i,txt)}catch(e){}return _l.call(this,d,i,txt)};
  const _b=p1pBtn;p1pBtn=function(){const r=_b.apply(this,arguments);try{cmbBtn()}catch(e){}return r};try{cmbBtn()}catch(e){}
 }catch(e){console.error('Fortuan 4:2:1 chord memory',e)}},0);
/* ---- the window ---- */
const CMB_CSS=`#cmbB{height:28px;display:flex;gap:5px;align-items:center}#cmbB svg{flex:none;width:15px;height:15px}
.cmbx{display:flex;flex-direction:column;gap:10px;padding:10px 12px;height:100%;box-sizing:border-box;overflow:auto;font-size:12px}
.cmbx button,.cmbx select,.cmbx input{height:26px;padding:0 9px;border-radius:7px;border:1px solid var(--tm-line,rgba(255,255,255,.18));background:rgba(255,255,255,.04);color:inherit;font:inherit;cursor:pointer}
.cmbx input{cursor:text;min-width:0}.cmbx button:hover{background:rgba(255,255,255,.09)}.cmbx label{display:flex;align-items:center;gap:6px;color:var(--tm-mut,#8d93a0)}
.cmbx .cmbr{display:flex;flex-wrap:wrap;gap:6px;align-items:center}.cmbx .cmbr .cmbNm{flex:1 1 140px}
.cmbx .cmbPow[aria-checked=true]{color:var(--tm-accent,#7aa2ff);border-color:color-mix(in srgb,var(--tm-accent,#7aa2ff) 55%,transparent);background:color-mix(in srgb,var(--tm-accent,#7aa2ff) 14%,transparent)}
.cmbx .cmbS8{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:6px}
.cmbx .cmbS{height:58px;padding:4px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:2px;touch-action:none}
.cmbx .cmbS b{font-size:16px;font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:100%}.cmbx .cmbS small{color:var(--tm-mut,#8d93a0);font-size:10px}
.cmbx .cmbS.e b{color:var(--tm-mut,#8d93a0);font-weight:400}.cmbx .cmbS.sel{border-color:var(--tm-accent,#7aa2ff);outline:1px solid var(--tm-accent,#7aa2ff);outline-offset:-2px}
.cmbx .cmbS.cur small{color:var(--tm-accent,#7aa2ff)}.cmbx .cmbS.on{background:color-mix(in srgb,#3ecf8e 30%,transparent);border-color:#3ecf8e}
.cmbx .cmbEd{display:flex;flex-wrap:wrap;gap:6px 12px;align-items:center;padding:8px;border-radius:9px;background:rgba(255,255,255,.03);border:1px solid var(--tm-line,rgba(255,255,255,.1))}
.cmbx .cmbH{color:var(--tm-mut,#8d93a0);line-height:1.5}.cmbx .cmbH b{color:inherit;font-weight:600}
:root[data-theme="light"] .cmbx button,:root[data-theme="light"] .cmbx select,:root[data-theme="light"] .cmbx input{background:rgba(0,0,0,.03)}`;
const CMB_ICON='<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"><rect x="2.5" y="3" width="15" height="4" rx="1.2"/><path d="M4 11h2M9 11h2M14 11h2M4 15h2M9 15h2M14 15h2"/></svg>';
function cmbCss(){if(document.getElementById('cmbCss'))return;const st=document.createElement('style');st.id='cmbCss';st.textContent=CMB_CSS;document.head.appendChild(st)}
/* the button next to the Push button (shown while a Push 1 is connected); the window also opens from the command palette */
function cmbBtn(){if(!cmbEn())return;const g=document.getElementById('p1pG');if(!g)return;cmbCss();let b=document.getElementById('cmbB');
  if(!b){b=document.createElement('button');b.type='button';b.id='cmbB';b.title='Chord memory: build chord strips for the Push’s top row; the pads under them play a melody that fits the chord you hold';b.setAttribute('aria-label','Chord memory');b.innerHTML=CMB_ICON+'<span>Chords</span>';
    g.appendChild(b);b.addEventListener('click',()=>{const w=document.getElementById('cmbWin');if(w&&!w.hidden){w.hidden=true;cmbBtn()}else cmbOpen()})}
  const w=document.getElementById('cmbWin'),o=!!(w&&!w.hidden);if(b.classList.contains('on')!==o)b.classList.toggle('on',o)}
function cmbTrOpts(sel){return'<option value="">Selected track</option>'+S.tracks.filter(t=>t.kind==='inst').map(t=>'<option value="'+esc(t.id)+'"'+(t.id===sel?' selected':'')+'>'+esc(t.name)+'</option>').join('')}
function cmbOpen(){cmbCss();const vw=innerWidth/ZOOM,vh=innerHeight/ZOOM,w=fwin('cmbWin','Chord memory',{x:Math.round(Math.max(20,vw/2-330)),y:Math.round(Math.max(60,vh*.16)),w:660,h:440},()=>{cmbStopMouse();cmbBtn()});
  if(CMB.w!==w){CMB.w=w;const B=w.querySelector('.fwb');B.innerHTML='<div class="cmbx"></div>';const X=B.firstChild;
    X.addEventListener('pointerdown',e=>{const s=e.target.closest('.cmbS');if(!s||e.button)return;const i=+s.dataset.i;CMB.sel=i;if(cmbStrip().ch[i]){CMB.cur=i;cmbPlay(i,.8);CMB.mouse=i;try{s.setPointerCapture(e.pointerId)}catch(x){}}cmbRefresh()});
    const up=()=>cmbStopMouse();X.addEventListener('pointerup',up);X.addEventListener('pointercancel',up);
    X.addEventListener('click',e=>{const b=e.target.closest('[data-a]');if(!b)return;const a=b.dataset.a,c=cmbCfg(),s=cmbStrip(),i=CMB.sel;
      if(a==='pow')cmbOnOff();else if(a==='new'){c.ps.push({name:'Strip '+(c.ps.length+1),ch:Array(8).fill(null)});c.p=c.ps.length-1;CMB.cur=-1}
      else if(a==='dup'){c.ps.push({name:s.name+' copy',ch:s.ch.map(x=>x&&Object.assign({},x))});c.p=c.ps.length-1}
      else if(a==='del'){if(c.ps.length<2){toast('This is the only strip. Clear its chords instead.');return}if(!confirm('Delete the strip “'+s.name+'”?'))return;c.ps.splice(c.p,1);c.p=Math.max(0,c.p-1);CMB.cur=-1}
      else if(a==='cap'){cmbStore(i);CMB.cur=i}else if(a==='clr'){s.ch[i]=null;if(CMB.cur===i)CMB.cur=-1}
      else if(a==='add'){s.ch[i]=cmbMk(PR.root|0,'maj');CMB.cur=i}
      else if(a==='mvL'||a==='mvR'){const j=i+(a==='mvL'?-1:1);if(j<0||j>7)return;[s.ch[i],s.ch[j]]=[s.ch[j],s.ch[i]];CMB.sel=j;if(CMB.cur===i)CMB.cur=j;else if(CMB.cur===j)CMB.cur=i}
      else if(a==='fill')cmbFill();else return;cmbSave();cmbRefresh()});
    X.addEventListener('change',e=>{const x=e.target,c=cmbCfg(),s=cmbStrip();
      if(x.dataset.o==='p'){c.p=+x.value;CMB.cur=-1}else if(x.dataset.o){c[x.dataset.o]=x.value}
      else if(x.dataset.k){const ch=s.ch[CMB.sel];if(!ch)return;const k=x.dataset.k;ch[k]=k==='q'?x.value:k==='inv'&&x.value==='a'?'a':+x.value;if(ch.inv!=='a')ch.inv=Math.min(ch.inv|0,cmbQ(ch.q)[3].length-1);CMB.lastV=null}else return;cmbSave();cmbRefresh()});
    X.addEventListener('input',e=>{if(e.target.classList.contains('cmbNm')){cmbStrip().name=e.target.value.slice(0,24)||'Strip';cmbSave();try{p1All()}catch(x){}const o=X.querySelector('[data-o=p] option:checked');if(o)o.textContent=cmbStrip().name}});
    X.addEventListener('keydown',e=>e.stopPropagation());addEventListener('pointerup',()=>{if(CMB.mouse!=null)cmbStopMouse()},true)}
  w.hidden=false;CMB.wsig='';cmbWinPaint();cmbBtn();return w}
function cmbStopMouse(){if(CMB.mouse!=null){CMB.mouse=null;cmbStop();cmbRefresh()}}
/* the 8 chords of the project key (I to vii, then V7) with the key's own chord types */
function cmbFill(){const sc=SCALES[PR.scale],r0=PR.root|0;if(!sc||sc.length!==7){toast('Fill from key needs a 7-note key (major, minor, dorian ...). Pick one in the piano roll or Scales.');return}
  const s=cmbStrip(),tri=k=>{const a=[0,2,4].map(j=>sc[(k+j)%7]+(k+j>=7?12:0)-sc[k]),key=a.join();return key==='0,4,7'?'maj':key==='0,3,7'?'min':key==='0,3,6'?'dim':key==='0,4,8'?'aug':'maj'};
  for(let k=0;k<7;k++)s.ch[k]=cmbMk(r0+sc[k],tri(k));const v=(r0+sc[4])%12;s.ch[7]=cmbMk(v,'7');CMB.cur=-1;toast('Filled with the chords of '+CMB_NN[r0]+' '+PR.scale)}
function cmbWinPaint(){const w=CMB.w;if(!w||w.hidden||!w.isConnected)return;const X=w.querySelector('.cmbx');if(!X)return;const c=cmbCfg(),s=cmbStrip(),i=CMB.sel,ch=s.ch[i],held=CMB.snd&&CMB.snd.i;
  const sig=JSON.stringify([c,i,CMB.cur,held,S.tracks.map(t=>t.kind==='inst'?t.id+t.name:'').join()]);if(sig===CMB.wsig)return;CMB.wsig=sig;
  const ae=document.activeElement,keepNm=ae&&ae.classList&&ae.classList.contains('cmbNm')&&X.contains(ae);
  const slots=s.ch.map((x,j)=>'<button type="button" class="cmbS'+(x?'':' e')+(j===i?' sel':'')+(j===CMB.cur?' cur':'')+(held===j?' on':'')+'" data-i="'+j+'" title="'+(x?'Hold to hear it; click to edit':'Empty: click, then Add chord')+'"><b>'+(x?esc(cmbName(x)):'+')+'</b><small>'+(j+1)+'</small></button>').join('');
  const opt=(L,v)=>L.map(([a,b])=>'<option value="'+a+'"'+(String(a)===String(v)?' selected':'')+'>'+esc(b)+'</option>').join('');
  const ed=ch?'<label>Root <select data-k="r">'+opt(CMB_NN.map((n,k)=>[k,n]),ch.r)+'</select></label><label>Type <select data-k="q">'+opt(CMB_Q.map(q=>[q[0],q[2]]),ch.q)+'</select></label>'+
    '<label title="Auto: voice leading, the inversion closest to the chord before">Inversion <select data-k="inv">'+opt([['a','Auto'],...cmbQ(ch.q)[3].map((x,k)=>[k,['Root','1st','2nd','3rd','4th'][k]])],ch.inv)+'</select></label>'+
    '<label>Octave <select data-k="o">'+opt([0,1,2,3,4,5,6,7,8].map(k=>[k,String(k)]),ch.o)+'</select></label>'+
    '<button data-a="mvL" title="Move left">←</button><button data-a="mvR" title="Move right">→</button><button data-a="cap" title="Replace with the chord you played last (2 notes or more)">Use last played</button><button data-a="clr">Clear</button>'
    :'<span class="cmbH">Chord '+(i+1)+' is empty.</span><button data-a="add">Add chord</button><button data-a="cap" title="The chord you played last (2 notes or more, any keyboard or the Push)">Use last played</button>';
  X.innerHTML='<div class="cmbr"><button class="cmbPow" data-a="pow" role="switch" aria-checked="'+!!c.on+'" title="Show this strip on the Push’s top row (also Shift + Note on the Push)">Strip on Push</button>'+
    '<select data-o="p" aria-label="Chord strip">'+c.ps.map((x,k)=>'<option value="'+k+'"'+(k===c.p?' selected':'')+'>'+esc(x.name)+'</option>').join('')+'</select>'+
    '<input class="cmbNm" maxlength="24" aria-label="Strip name" value="'+esc(s.name)+'"><button data-a="new">New</button><button data-a="dup">Copy</button><button data-a="del">Delete</button></div>'+
    '<div class="cmbS8">'+slots+'</div><div class="cmbEd">'+ed+'</div>'+
    '<div class="cmbr"><label>Chords track <select data-o="ct">'+cmbTrOpts(c.ct)+'</select></label><label>Melody track <select data-o="mt">'+cmbTrOpts(c.mt)+'</select></label>'+
    '<label title="What the pads under the chords play">Melody pads <select data-o="fit">'+opt([['chord','Chord notes only'],['scale','Whole scale, chord notes lit']],c.fit)+'</select></label><button data-a="fill" title="Put the chords of the project key on the strip">Fill from key</button></div>'+
    '<div class="cmbH"><b>On the Push:</b> Shift + Note turns the strip on or off. Top row = these chords; the pads under them play a melody in the notes of the chord you hold (or held last), on the Melody track. Hold a chord pad and turn knobs 1 to 4 for root, type, inversion and octave (on an empty pad this makes a chord). Shift + chord pad stores the chord you played last; Delete + chord pad clears it.</div>';
  if(keepNm){const n=X.querySelector('.cmbNm');n.focus();n.setSelectionRange(n.value.length,n.value.length)}}
try{XT_CMD_DYN.set('view.chordMemory',{id:'view.chordMemory',g:'view',l:'Chord memory (chord strips for the Push)',run:()=>{cmbOpen();return true}});XT_CMD.map=null;XT_CMD.n=-1}catch(e){}
/* ===== end of task CMB ===== */
