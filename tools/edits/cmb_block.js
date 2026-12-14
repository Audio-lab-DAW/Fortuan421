/* ===== task CMB (Ilja, 11 Dec 17:43 and 18:45; task CPM 14 Dec 05:10): Chord memory, played on the Push's pads. The pads are split in two
   halves that are tied together: the TOP rows hold chords (1 to 4 rows of 8, Ilja picks the split), the BOTTOM rows play loose notes that
   always fit the chord you hold (or held last), so a wrong note cannot happen: only the chord's notes, the whole scale with the chord's notes
   lit, or Strum (each pad strums the held chord from its note). Each half has its own settings (top: voicing, inversion, strum; bottom:
   what the pads play, octave, strum speed and direction). A chord set (a "strip") keeps its chords AND its settings, has its own name and can
   be pinned; hold Note on the Push for the chord sets page (pinned sets on the display and the top 3 pad rows, the rest on the pads below;
   tap a pad = load it, Shift + pad = pin or unpin). The builder lives in the Push panel's Chords tab (task CPM: moved there from its own
   button, the big window stays for the palette and when no Push is connected). On the Push: Shift + Note turns the chords on or off; hold a
   chord pad and turn knobs 1-4 for its root, type, inversion and octave (an empty pad makes a chord); Shift + chord pad stores the chord you
   played last (Scales chords, a MIDI keyboard, the computer keys); Delete + chord pad clears it.
   CPU (docs/perf/cpu-rules.md): event driven only (no loop, no canvas, no light layer of its own); pads and display go through the Push's own
   painters and caches, the panel tab and window repaint only when their signature changes; strums are one-shot timeouts per note (as task
   PST). UI.cmbX=false switches the whole feature off.
   State: UI.cmb {on, p, ps:[{name, pin, ch:[32 x {r,q,o,inv}|null], cfg:{rows,vo,cs,fit,mo,ms,sd}}], ct, mt}.
   Live notes: keys cmb:c#<i> (chord), cmb:m:<pad>[#j] (bottom pads). ===== */
const CMB={hold:new Map(),cur:-1,sel:0,last:null,snd:null,w:null,gen:0,br:new Map()},
  CMB_Q=[['maj','','Major',[0,4,7]],['min','m','Minor',[0,3,7]],['7','7','7th',[0,4,7,10]],['maj7','maj7','Major 7th',[0,4,7,11]],['m7','m7','Minor 7th',[0,3,7,10]],
    ['dim','dim','Diminished',[0,3,6]],['m7b5','m7b5','Half-diminished',[0,3,6,10]],['dim7','dim7','Diminished 7th',[0,3,6,9]],['aug','aug','Augmented',[0,4,8]],
    ['sus2','sus2','Sus 2',[0,2,7]],['sus4','sus4','Sus 4',[0,5,7]],['7sus4','7sus4','7th sus 4',[0,5,7,10]],['6','6','6th',[0,4,7,9]],['m6','m6','Minor 6th',[0,3,7,9]],
    ['add9','add9','Add 9',[0,4,7,14]],['madd9','madd9','Minor add 9',[0,3,7,14]],['9','9','9th',[0,4,7,10,14]],['maj9','maj9','Major 9th',[0,4,7,11,14]],
    ['m9','m9','Minor 9th',[0,3,7,10,14]],['5','5','Power',[0,7]]],
  CMB_NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'],CMB_N=32,
  CMB_D={rows:2,vo:'close',cs:0,fit:'chord',mo:0,ms:40,sd:'up'},
  CMB_VO=[['close','Close'],['drop2','Drop 2'],['open','Open'],['bass','+ Bass']],
  CMB_FIT=[['chord','Chord notes'],['scale','Scale'],['strum','Strum']];
const cmbEn=()=>UI.cmbX!==false;
const cmbQ=q=>CMB_Q.find(x=>x[0]===q)||CMB_Q[0];
const cmbName=c=>c?CMB_NN[((c.r|0)%12+12)%12]+cmbQ(c.q)[1]:'';
const cmbMk=(r,q,o)=>({r:((r|0)%12+12)%12,q:q||'maj',o:o==null?4:o,inv:'a'});
function cmbDef(){const ch=Array(CMB_N).fill(null);[[0,'maj'],[7,'maj'],[9,'min'],[5,'maj'],[2,'min'],[4,'min'],[7,'sus4'],[11,'dim']].forEach(([r,q],i)=>ch[i]=cmbMk(r,q));
  [[0,'maj7'],[7,'7'],[9,'m7'],[5,'maj7'],[2,'m7'],[4,'m7'],[7,'7sus4'],[11,'m7b5']].forEach(([r,q],i)=>ch[8+i]=cmbMk(r,q));return{name:'Pop in C',pin:true,ch,cfg:Object.assign({},CMB_D)}}
function cmbCfg(){const c=UI.cmb=Object.assign({on:false,p:0,ps:null,ct:'',mt:''},UI.cmb&&typeof UI.cmb==='object'?UI.cmb:{});
  if(!Array.isArray(c.ps)||!c.ps.length)c.ps=[cmbDef()];
  for(const s of c.ps){if(!Array.isArray(s.ch))s.ch=[];while(s.ch.length<CMB_N)s.ch.push(null);s.ch.length=CMB_N;if(typeof s.name!=='string')s.name='Chord set';
    /* settings live in each set (task CPM); a set from v1.206 takes the old global ones */
    if(!s.cfg||typeof s.cfg!=='object')s.cfg=Object.assign({},CMB_D,c.fit?{fit:c.fit,rows:1}:{rows:1});for(const k in CMB_D)if(s.cfg[k]==null)s.cfg[k]=CMB_D[k]}
  delete c.fit;c.p=Math.max(0,Math.min(c.ps.length-1,c.p|0));return c}
const cmbStrip=()=>{const c=cmbCfg();return c.ps[c.p]};
const cmbSt=()=>cmbStrip().cfg;
const cmbRows=()=>Math.max(1,Math.min(4,cmbSt().rows|0));
function cmbSave(){saveUIq()}
/* the sets in the order the Push shows them: pinned first (in their own order), then the rest */
function cmbOrder(){const c=cmbCfg(),a=c.ps.map((s,i)=>i);return a.filter(i=>c.ps[i].pin).concat(a.filter(i=>!c.ps[i].pin))}
/* is the chord grid on the pads of this Push now (Note view; Scales, Session, the browser, the Mixer and the arpeggiator page keep their pads) */
function cmbAct(d){if(!cmbEn()||!d||!d.p1||!cmbCfg().on)return false;const st=d.p1;try{if(ctlOff(d)||ML.on||st.scales||st.ses||st.br||st.pmxA)return false;if(typeof prpShown==='function'&&prpShown(d))return false}catch(e){return false}return true}
/* the chord sets page (hold Note) */
const cmbBrOn=d=>!!(d&&CMB.br.get(d)&&CMB.br.get(d).open);
/* the tracks: the chosen one, else the armed or selected instrument tracks (like the pads) */
function cmbTr(k){const c=cmbCfg(),id=k==='c'?c.ct:c.mt,t=id&&S.tracks.find(x=>x.id===id&&x.kind==='inst');return t?[t]:p1Track()}
function cmbVoice(key,m,v,ts){if(LIVE.has(key)||!ts.length||m<0||m>127)return;const hs=ts.map(t=>({t,h:voiceOn(t,m-24,v)})),b=play.on&&!play.counting?curDisp():null;LIVE.set(key,{p:m-24,v,hs,b});try{flashArm()}catch(e){}}
/* plays notes now or spread in time (strum): one timeout per note, a token stops the ones not played yet */
function cmbSpread(keys,ns,v,ts,ms,tok){ns.forEach((m,j)=>{if(!ms||!j)cmbVoice(keys[j],m,v,ts);else setTimeout(()=>{if(!tok.dead)cmbVoice(keys[j],m,v,ts)},j*ms)})}
/* a chord's notes (pad numbers, as the Push uses: MIDI): root in its octave, the inversion moves the lowest notes up an octave; Auto
   (voice leading) takes the inversion and octave whose notes sit closest to the chord played before; then the set's voicing */
function cmbNotes(c){if(!c)return[];const I=cmbQ(c.q)[3],base=12*((c.o|0)+1)+(c.r|0),at=k=>{const a=I.map(i=>base+i);for(let j=0;j<k;j++)a[j]+=12;return a.sort((x,y)=>x-y)};
  let a;if(c.inv!=='a'||!CMB.lastV)a=at(c.inv==='a'?0:Math.min(c.inv|0,I.length-1));
  else{const L=CMB.lastV;let bc=1e9;for(let k=0;k<I.length;k++)for(const sh of[-12,0]){const b=at(k).map(x=>x+sh),cost=b.reduce((t,x)=>t+Math.min(...L.map(y=>Math.abs(x-y))),0)+Math.abs(b[0]-base)*.05;if(cost<bc){bc=cost;a=b}}}
  return cmbVo(a)}
function cmbVo(a){const vo=cmbSt().vo;a=a.slice();if(vo==='drop2'&&a.length>=3){const x=a.splice(a.length-2,1)[0];a.unshift(x-12)}else if(vo==='open'&&a.length>=3){a[1]+=12;a.sort((x,y)=>x-y)}else if(vo==='bass')a.unshift(a[0]-12);return a}
function cmbStop(){const s=CMB.snd;if(!s)return;CMB.snd=null;s.tok.dead=true;for(const k of s.keys)noteOff(k)}
function cmbPlay(i,v){cmbStop();const c=cmbStrip().ch[i];if(!c)return;const ns=cmbNotes(c).filter(m=>m>=0&&m<=127),ts=cmbTr('c'),keys=ns.map((m,j)=>'cmb:c#'+j),tok={dead:false};
  CMB.lastV=ns;CMB.snd={i,v,keys,tok};cmbSpread(keys,ns,v,ts,Math.max(0,Math.min(250,+cmbSt().cs||0)),tok)}
/* the chord the bottom pads follow: the one held, else the one held last, else the set's first */
function cmbHarm(){const s=cmbStrip(),n=cmbRows()*8;if(CMB.cur>=0&&CMB.cur<n&&s.ch[CMB.cur])return s.ch[CMB.cur];return s.ch.slice(0,n).find(Boolean)||null}
/* a bottom pad (x, y counted from the bottom row): its note or null (dark, silent). Chord notes and Strum: each row climbs by half the
   chord's notes, so the rows overlap like fourths; Scale: the Push's own layout, out-of-key pads silent. */
function cmbMel(x,y){const c=cmbHarm(),o=p1S(),cf=cmbSt();if(!c)return null;const pc=new Set(cmbQ(c.q)[3].map(i=>((c.r|0)+i)%12));
  if(cf.fit==='scale'){const p=p1Pad(x,y,o),m=p.m+12*(cf.mo|0);if(m<0||m>127||!p.in)return null;return{m,root:m%12===(c.r|0),ct:pc.has(m%12)}}
  const T=[...pc].map(q=>((q-(c.r|0))%12+12)%12).sort((a,b)=>a-b),n=T.length,k=y*Math.max(1,Math.ceil(n/2))+x,at=j=>12*(o.oct+2+(cf.mo|0))+(c.r|0)+12*Math.floor(j/n)+T[j%n],m=at(k);
  if(m<0||m>127)return null;const r={m,root:k%n===0,ct:true};if(cf.fit==='strum'){r.ns=[];for(let j=0;j<n;j++){const q=at(k+j);if(q<=127)r.ns.push(q)}if(cf.sd==='down')r.ns.reverse()}return r}
function cmbMelOff(e){if(!e)return;if(e.tok)e.tok.dead=true;for(const k of e.ks)noteOff(k)}
function cmbMelAll(st){if(st&&st.cmbM&&st.cmbM.size){for(const e of st.cmbM.values())cmbMelOff(e);st.cmbM.clear()}}
/* ---- pad looks (Ilja, 14 Dec 05:15): right-click a pad = its own colour, an effect (rainbow, breathing in 3 speeds, flashing in 3 speeds)
   and a brightness, kept in the chord set (s.pc, by pad note 36-99). Breathing and flashing are the Push's own LED animations (Push 1 manual,
   0-based MIDI channel: pulse 6-10 = 1/24 to 1/2 note, blink 11-15; same as task PSS's clip pulse), so they cost nothing here; only Rainbow steps the LED colour, ~10 a second, with
   one timeout that stops when no rainbow pad is showing. On screen the effects are a static mark (no animation, no layer). ---- */
const CMB_FX=[['none','None'],['rainbow','Rainbow'],['br1','Breathe slow'],['br2','Breathe medium'],['br3','Breathe fast'],['fl1','Flash slow'],['fl2','Flash medium'],['fl3','Flash fast']],
  CMB_FXCH={br1:10,br2:8,br3:6,fl1:15,fl2:13,fl3:11},CMB_BRI=[[1,'Full'],[.6,'Medium'],[.3,'Low']],
  CMB_COLS=[['#ff4d4d','Red'],['#ff9a3c','Orange'],['#ffd23c','Yellow'],['#9be84a','Lime'],['#3ecf8e','Green'],['#2fd6d0','Cyan'],['#4c8dff','Blue'],['#7d5cff','Indigo'],['#b583ff','Violet'],['#ff5cc8','Pink'],['#ffffff','White']];
const cmbPS=n=>{const s=cmbStrip(),p=s.pc&&s.pc[n];return p&&(p.c||p.fx&&p.fx!=='none'||p.b!=null&&p.b<1)?p:null};
function cmbDim(hex,b){const m=/^#?([0-9a-f]{6})$/i.exec(String(hex||''));if(!m)return hex;if(b==null||b>=1)return'#'+m[1];const n=parseInt(m[1],16),f=v=>Math.round(v*b).toString(16).padStart(2,'0');return'#'+f(n>>16)+f((n>>8)&255)+f(n&255)}
function cmbHue(n){const h=((performance.now()/4000+(n-36)*.03)%1+1)%1,f=k=>{const t=(k+h*12)%12,v=.5-.5*Math.max(-1,Math.min(t-3,9-t,1));return Math.round(v*255).toString(16).padStart(2,'0')};return'#'+f(0)+f(8)+f(4)}
function cmbPads(d){const st=d.p1,s=cmbStrip(),h=CMB.hold.get(d),R=cmbRows(),M=st.cmbM||(st.cmbM=new Map()),tc=p1Col((cmbTr('c')[0]||{}).color),tm=p1Col((cmbTr('m')[0]||{}).color),hot=c=>c===21?3:21;
  const A=st.cmbAn||(st.cmbAn=new Map());let rb=false;
  const put=(n,c,isHot)=>{let an=0;const ps=c&&!isHot?cmbPS(n):null;
      if(ps){const x=(n-36)%8,y=(n-36)>>3;if(ps.fx==='rainbow'){rb=true;c=p1Col(cmbDim(cmbHue(n),ps.b))}else c=p1Col(cmbDim(ps.c||cmbPC(d,x,y,1),ps.b));an=CMB_FXCH[ps.fx]||0}
      if(st.led.get(n)!==c||(A.get(n)|0)!==an){st.led.set(n,c);A.set(n,an);p1Send(d,[0x90,n,c]);if(an&&c)p1Send(d,[0x90|an,n,c])}};
  if(cmbBrOn(d)){A.clear();return cmbBrPads(d,(n,c)=>{if(st.led.get(n)!==c){st.led.set(n,c);p1Send(d,[0x90,n,c])}})}
  for(let r=0;r<R;r++)for(let x=0;x<8;x++){const i=r*8+x,c=s.ch[i],ht=h===i;put(36+(7-r)*8+x,!c?0:ht?hot(tc):i===CMB.cur?3:tc,ht)}
  const held=new Set([...M.values()].map(e=>e.m));
  for(let y=0;y<8-R;y++)for(let x=0;x<8;x++){const p=cmbMel(x,y),ht=!!p&&held.has(p.m);put(36+y*8+x,!p?0:ht?hot(tm):p.root?tm:p.ct?3:1,ht)}
  if(rb)cmbRbKick();try{p1pSoon()}catch(e){}}
/* the rainbow's one timeout: repaints the chord grid's pads (only changed LEDs are sent) while a rainbow pad shows on some Push */
function cmbRbKick(){if(CMB.rbT)return;CMB.rbT=setTimeout(()=>{CMB.rbT=0;let any=false;for(const d of CTL.devs.values())if(d.p1&&cmbAct(d)&&!cmbBrOn(d)){any=true;try{cmbPads(d)}catch(e){}}if(!any)return},100)}
/* the right-click menu of a pad (panel pads, the big window's chord slots) */
function cmbPadMenu(x,y,n){const s=cmbStrip(),pc=s.pc||(s.pc={}),p=pc[n]||{},set=(k,v)=>{const q=pc[n]||(pc[n]={});q[k]=v;if(!q.c&&(!q.fx||q.fx==='none')&&(q.b==null||q.b>=1))delete pc[n];cmbSave();for(const d of CTL.devs.values())if(d.p1)d.p1.led.clear();cmbRefresh()};
  const px=(n-36)%8,py=(n-36)>>3,R=cmbRows(),i=(7-py)*8+px,what=py>=8-R?(s.ch[i]?'Chord '+(i+1)+' · '+cmbName(s.ch[i]):'Chord '+(i+1)+' (empty)'):'Note pad · row '+(py+1)+', column '+(px+1);
  openMenu(x,y,[{head:what},
    {label:'Colour',kids:[{label:'Automatic',check:!p.c,act:()=>set('c','')},...CMB_COLS.map(([c,l])=>({label:l,dot:c,check:p.c===c,act:()=>set('c',c)})),
      {label:'Any colour…',act:()=>{const inp=document.createElement('input');inp.type='color';inp.value=p.c||'#4c8dff';inp.style.cssText='position:fixed;left:-99px;top:0;opacity:0';document.body.appendChild(inp);inp.addEventListener('input',()=>set('c',inp.value));inp.addEventListener('change',()=>inp.remove());inp.click()}}]},
    {label:'Effect',kids:CMB_FX.map(([v,l])=>({label:l,check:(p.fx||'none')===v,act:()=>set('fx',v)}))},
    {label:'Brightness',kids:CMB_BRI.map(([v,l])=>({label:l,check:(p.b==null?1:p.b)===v,act:()=>set('b',v)}))},'-',
    {label:'Reset this pad',dis:!pc[n],act:()=>{delete pc[n];set('x',0)}},{label:'Reset every pad of this set',dis:!Object.keys(pc).length,act:()=>{s.pc={};cmbSave();for(const d of CTL.devs.values())if(d.p1)d.p1.led.clear();cmbRefresh()}}])}
document.addEventListener('contextmenu',e=>{const el=e.target.closest&&e.target.closest('#p1pWin .p1pPads>i,#cmbWin .cmbS');if(!el||!cmbEn())return;let n;
  if(el.classList.contains('cmbS')){const i=+el.dataset.i;n=36+(7-(i>>3))*8+(i&7)}else{const d=p1pDev();if(!d||!cmbAct(d))return;const j=[...el.parentNode.children].indexOf(el);n=36+(7-(j>>3))*8+(j&7)}
  e.preventDefault();e.stopPropagation();const z=ZOOM||1;cmbPadMenu(e.clientX/z,e.clientY/z,n)},true);
/* the panel's pads (task CPM): the same picture in screen colours; called from the Push panel's pad painter */
function cmbPC(d,x,y,raw){const s=cmbStrip(),R=cmbRows(),hex=t=>{const c=String((t||{}).color||'').trim();return/^#?[0-9a-f]{6}$/i.test(c)?c.replace(/^#?/,'#'):'#4c8dff'};
  if(cmbBrOn(d)){const O=cmbOrder(),j=(7-y)*8+x,i=O[j],c=cmbCfg();if(i==null)return'#0d0e12';return i===c.p?'#5cff8a':c.ps[i].pin?'#f5c84c':'#6b7080'}
  const n=36+y*8+x,ps=raw?null:cmbPS(n),look=c=>!ps?c:ps.fx==='rainbow'?'linear-gradient(135deg,#ff4d4d,#ffd23c,#3ecf8e,#4c8dff,#b583ff)':cmbDim(ps.c||c,ps.b);
  if(y>=8-R){const i=(7-y)*8+x,c=s.ch[i];return!c?'#14151a':CMB.hold.get(d)===i?'#5cff8a':look(i===CMB.cur?'#e8ebf2':hex(cmbTr('c')[0]))}
  const p=cmbMel(x,y);if(!p)return'#0d0e12';const M=d.p1&&d.p1.cmbM;if(M)for(const e of M.values())if(e.m===p.m)return'#5cff8a';return look(p.root?hex(cmbTr('m')[0]):p.ct?'#a4a9b3':'#34373f')}
/* chord names (or set names on the chord sets page) written on the panel's pads; only changed ones are touched */
function cmbPadTxt(pads,on,d){const s=cmbStrip(),R=cmbRows(),br=on&&cmbBrOn(d),O=br?cmbOrder():null,c=cmbCfg();
  for(let j=0;j<64;j++){const el=pads[j];if(!el)continue;const y=7-(j>>3);let t='';
    if(br){const i=O[j];if(i!=null)t=p1Short(c.ps[i].name,9)}else if(on&&y>=8-R)t=cmbName(s.ch[j]);
    if((el.dataset.cn||'')!==t){if(t)el.dataset.cn=t;else delete el.dataset.cn}
    const ps=on&&!br?cmbPS(36+y*8+(j&7)):null,fx=ps&&ps.fx&&ps.fx!=='none'&&ps.fx!=='rainbow'?ps.fx:'';if((el.dataset.fx||'')!==fx){if(fx)el.dataset.fx=fx;else delete el.dataset.fx}}}
/* the display: chord names of the row in use on the bottom line (over their pads), the set's name and tracks on the line above; holding a
   chord pad: its root, type, inversion and octave over knobs 1-4 */
function cmbLine(d,i,txt){if(cmbBrOn(d))return cmbBrLine(d,i);const s=cmbStrip(),h=CMB.hold.get(d),R=cmbRows(),rw=Math.min(R-1,Math.max(0,Math.floor(((h!=null?h:CMB.cur)|0)/8)));
  if(i===3)return p1Cell8(s.ch.slice(rw*8,rw*8+8).map((c,x)=>c?p1Nm(cmbName(c),rw*8+x===CMB.cur):'  -'));
  if(h!=null){const c=s.ch[h],iv=c&&(c.inv==='a'?'Auto':['Root','1st','2nd','3rd','4th'][c.inv|0]);
    if(i===0)return p1Cell8(['Root','Type','Invert','Octave','','','','Chord '+(h+1)]);
    if(i===1)return c?p1Cell8([CMB_NN[c.r|0],cmbQ(c.q)[1]||'Major',iv,String(c.o),'','','',cmbName(c)]):p1Cell8(['-','-','-','-','','','','Empty']);
    return p1Cell([c?'Turn to change':'Turn knob 1: add','Shift+pad: store','Delete+pad: clear','Set: '+s.name])}
  if(i===2)return p1Cell(['Set: '+s.name,'Chords: '+((cmbTr('c')[0]||{}).name||'-'),'Notes: '+((cmbTr('m')[0]||{}).name||'-'),R>1?'Row '+(rw+1)+' of '+R:'Hold Note: sets']);
  return txt}
function cmbRefresh(d){try{if(d){p1Disp(d);p1Pads(d)}else p1All()}catch(e){}cmbWinPaint()}
/* ---- the chord sets page: hold Note (task CPM). Pinned sets on the display (3 lines of 8, over the top 3 pad rows), the rest on the
   lower pads. Tap a pad = load that set (chords on); Shift + pad = pin or unpin; let go of Note = back. ---- */
const CMB_HOLD_MS=()=>Math.max(250,+UI.p1hold||0);/* longer than Repeat/Scales (180): a quick Note tap must stay a tap */
function cmbBrLine(d,i){const c=cmbCfg(),O=cmbOrder();
  if(i<3)return p1Cell8(O.slice(i*8,i*8+8).map(k=>p1Nm(c.ps[k].name,k===c.p)).concat(Array(8).fill('')).slice(0,8));
  const np=c.ps.filter(s=>s.pin).length;return p1Cell(['CHORD SETS','Now: '+cmbStrip().name,np+' pinned of '+c.ps.length,'Shift+pad: pin'])}
function cmbBrPads(d,put){const c=cmbCfg(),O=cmbOrder();for(let j=0;j<64;j++){const i=O[j],n=36+(7-(j>>3))*8+(j&7);put(n,i==null?0:i===c.p?21:c.ps[i].pin?13:1)}try{p1pSoon()}catch(e){}}
function cmbBrOpen(d,on){const b=CMB.br.get(d);if(!b)return;if(b.open===on)return;b.open=on;if(on){cmbMelAll(d.p1);CMB.hold.delete(d);cmbStop()}try{d.p1.led.clear()}catch(e){}cmbRefresh(d)}
function cmbLoad(i,d){const c=cmbCfg();if(!c.ps[i])return;cmbStop();if(d)cmbMelAll(d.p1);c.p=i;CMB.cur=-1;CMB.sel=0;CMB.lastV=null;if(!c.on)c.on=true;cmbSave();try{toast('Chord set: '+c.ps[i].name)}catch(e){}cmbRefresh()}
function cmbPin(i){const c=cmbCfg(),s=c.ps[i];if(!s)return;s.pin=!s.pin;cmbSave();cmbRefresh()}
/* the chord played last anywhere (2 notes or more held at once, the strip's own notes left out), for Shift + chord pad and the window */
function cmbSeen(){let ps=null;for(const[k,L]of LIVE){if(typeof k==='string'&&k.startsWith('cmb:'))continue;if(L&&L.p!=null)(ps||(ps=[])).push((L.p|0)+24)}if(ps&&ps.length>=2)CMB.last=[...new Set(ps)].sort((a,b)=>a-b)}
{const _s=LIVE.set;LIVE.set=function(k){const r=_s.apply(this,arguments);try{if(cmbEn()&&!(typeof k==='string'&&k.startsWith('cmb:')))cmbSeen()}catch(e){}return r}}
/* notes -> chord: the root and type whose notes match best (all of them first), the octave of its root as played */
function cmbDetect(ms){if(!ms||ms.length<2)return null;const pc=new Set(ms.map(m=>m%12)),lo=ms[0];let best=null,bs=-1e9;
  for(const r of pc)for(const Q of CMB_Q){const qs=new Set(Q[3].map(i=>(r+i)%12));let hit=0,miss=0;for(const p of pc)qs.has(p)?hit++:miss++;const sc=hit*3-miss*4-(qs.size-hit)*2+(r===lo%12?1:0);if(sc>bs){bs=sc;best={r,q:Q[0]}}}
  if(!best)return null;let rm=ms.find(m=>m%12===best.r);if(rm==null)rm=lo;const inv=ms.findIndex(m=>m%12===best.r);return{r:best.r,q:best.q,o:Math.max(0,Math.min(8,Math.floor(rm/12)-1)),inv:inv>0?Math.min(inv,cmbQ(best.q)[3].length-1):0}}
function cmbStore(i){const c=cmbDetect(CMB.last);if(!c){toast('Play a chord first (two notes or more), then store it.');return false}cmbStrip().ch[i]=c;cmbSave();toast('Chord '+(i+1)+': '+cmbName(c));return true}
function cmbOnOff(on){const c=cmbCfg();on=on==null?!c.on:!!on;if(c.on===on)return;c.on=on;cmbSave();if(!on){cmbStop();CMB.hold.clear();for(const d of CTL.devs.values())if(d.p1)cmbMelAll(d.p1)}
  for(const d of CTL.devs.values())if(d.prof&&d.prof.id==='push1'&&d.p1){d.p1.led.clear()}cmbRefresh();toast('Chords '+(on?'on: '+cmbStrip().name:'off'))}
/* the Push panel's Chords tab = the Push's chord page: Scales and the arpeggiator's page step aside (the arpeggiator keeps running) */
function cmbTabOn(d){if(d&&d.p1&&!ctlOff(d)){d.p1.scales=false;d.p1.ses=false;if(typeof PRP!=='undefined'&&PRP.d===d)PRP.pg=false;try{P1M.sent={}}catch(e){}}if(!cmbCfg().on)cmbOnOff(true);else{for(const x of CTL.devs.values())if(x.p1)x.p1.led.clear();cmbRefresh()}}
function cmbEnc(d,i,raw){const st=d.p1,A=st.cmbA||(st.cmbA=[]),dl=raw<64?raw:raw-128;A[i]=(A[i]||0)+dl;if(Math.abs(A[i])<3)return;const dir=Math.sign(A[i]);A[i]=0;
  const h=CMB.hold.get(d),s=cmbStrip();if(h==null||i>3)return;let c=s.ch[h];if(!c){c=s.ch[h]=cmbMk(PR.root|0,'maj');CMB.cur=h}
  else if(i===0)c.r=(c.r+dir+12)%12;else if(i===1){const j=CMB_Q.findIndex(x=>x[0]===c.q);c.q=CMB_Q[(j+dir+CMB_Q.length)%CMB_Q.length][0];if(c.inv!=='a')c.inv=Math.min(c.inv|0,cmbQ(c.q)[3].length-1)}
  else if(i===2){const L=['a',...cmbQ(c.q)[3].map((x,k)=>k)],j=L.indexOf(c.inv);c.inv=L[Math.max(0,Math.min(L.length-1,(j<0?0:j)+dir))]}else c.o=Math.max(0,Math.min(8,(c.o|0)+dir));
  cmbSave();if(CMB.snd&&CMB.snd.i===h){CMB.lastV=null;cmbPlay(h,CMB.snd.v)}cmbRefresh(d)}
function cmbMsg(d,a,_m,self){const st=d.p1,s=a[0],c=s&0xf0;if(!cmbEn()||!st||s>=0xF0||ML.on)return _m.apply(self,[d,a]);
  /* Note: Shift + Note = chords on/off; a held Note (no Shift) = the chord sets page while held. The press itself still goes to the Push. */
  if(c===0xB0&&a[1]===P1.CC.note){let sh=false;try{sh=!!p1b(d).shift}catch(e){}
    if(a[2]>0){if(sh){if(!cmbCfg().on){st.ses=false;st.scales=false}cmbOnOff();return}
      const b={open:false,t:0};CMB.br.set(d,b);b.t=setTimeout(()=>{if(CMB.br.get(d)===b)cmbBrOpen(d,true)},CMB_HOLD_MS());return _m.apply(self,[d,a])}
    const b=CMB.br.get(d);if(b){clearTimeout(b.t);CMB.br.delete(d);if(b.open){b.open=true;cmbBrOpen(d,false);try{d.p1.led.clear();p1Paint(d)}catch(e){}return}}return _m.apply(self,[d,a])}
  if(cmbBrOn(d)){if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){if(c===0x90&&a[2]>0){const n=a[1]-36,j=(7-(n>>3))*8+(n&7),i=cmbOrder()[j];if(i!=null){let sh=false;try{sh=!!p1b(d).shift}catch(e){}if(sh)cmbPin(i);else cmbLoad(i,d)}}return}
    if(c===0xA0)return;return _m.apply(self,[d,a])}
  if(!cmbAct(d)){cmbMelAll(st);return _m.apply(self,[d,a])}
  if((c===0x90||c===0x80)&&a[1]>=36&&a[1]<=99){const n=a[1],x=(n-36)%8,y=(n-36)>>3,on=c===0x90&&a[2]>0,o=p1S(),M=st.cmbM||(st.cmbM=new Map()),R=cmbRows();
    if(y>=8-R){const i=(7-y)*8+x,b=p1b(d);if(on){if(b.del){b.delUsed=true;cmbStrip().ch[i]=null;if(CMB.cur===i)CMB.cur=-1;cmbSave();toast('Chord '+(i+1)+' cleared');cmbRefresh(d);return}
        CMB.sel=i;if(b.shift){if(cmbStore(i)){CMB.cur=i}cmbRefresh(d);return}
        CMB.hold.set(d,i);if(cmbStrip().ch[i]){CMB.cur=i;cmbPlay(i,p1Vel(a[2],o))}cmbRefresh(d)}
      else if(CMB.hold.get(d)===i){CMB.hold.delete(d);if(CMB.snd&&CMB.snd.i===i)cmbStop();cmbRefresh(d)}return}
    if(on){const p=cmbMel(x,y);if(!p)return;if(M.has(n))cmbMelOff(M.get(n));const v=p1Vel(a[2],o),ts=cmbTr('m');
      if(p.ns){const ks=p.ns.map((m,j)=>'cmb:m:'+n+'#'+j),tok={dead:false};cmbSpread(ks,p.ns,v,ts,Math.max(5,Math.min(250,+cmbSt().ms||40)),tok);M.set(n,{ks,m:p.m,tok})}
      else{const k='cmb:m:'+n;cmbVoice(k,p.m,v,ts);M.set(n,{ks:[k],m:p.m})}}
    else{const e=M.get(n);if(e){M.delete(n);cmbMelOff(e)}}cmbPads(d);return}
  if(c===0xA0)return;/* pad pressure follows the Push's own grid, not the strip's notes */
  if(c===0xB0&&P1.ENC.includes(a[1])&&CMB.hold.get(d)!=null){cmbEnc(d,P1.ENC.indexOf(a[1]),a[2]);return}
  return _m.apply(self,[d,a])}
/* put on last (after every Push block), so the chords see the pads first and paint over the note grid */
setTimeout(()=>{try{const pf=CTL.profs.find(p=>p.id==='push1');if(!pf)return;const _m=pf.msg,_y=pf.bye,_dt=pf.detach;
  pf.msg=function(d,a){try{return cmbMsg(d,a,_m,this)}catch(e){console.error('Fortuan chord memory',e);return _m.apply(this,arguments)}};
  const gone=function(d){try{CMB.hold.delete(d);CMB.br.delete(d);if(d&&d.p1)cmbMelAll(d.p1);cmbStop()}catch(e){}};
  if(typeof _y==='function')pf.bye=function(d){gone(d);return _y.apply(this,arguments)};if(typeof _dt==='function')pf.detach=function(d){gone(d);return _dt.apply(this,arguments)};
  const _p=p1Pads;p1Pads=function(d){if((cmbAct(d)||cmbBrOn(d))&&!(typeof PBR!=='undefined'&&PBR.fl&&PBR.fl.has(d)))return cmbPads(d);if(d&&d.p1&&d.p1.cmbAn&&d.p1.cmbAn.size)d.p1.cmbAn.clear();return _p.apply(this,arguments)};
  const _l=p1Line;p1Line=function(d,i,txt){if(cmbAct(d)||cmbBrOn(d))try{txt=cmbLine(d,i,txt)}catch(e){}return _l.call(this,d,i,txt)};
  /* the Note button's release must reach us: drop the guard's echo entry for it (the trap task PHM 3 found) */
  try{const _g=ctlGuard;ctlGuard=function(d,a){try{if(d&&d.p1&&a&&a.length===3&&(a[0]&0xf0)===0xB0&&a[1]===P1.CC.note&&CTL.echo)CTL.echo.delete(ctlEK(a))}catch(e){}return _g.apply(this,arguments)}}catch(e){}
 }catch(e){console.error('Fortuan chord memory',e)}},0);
/* ---- the builder: in the Push panel's Chords tab (compact) and the big window (palette, or no Push) ---- */
const CMB_CSS=`.cmbx{display:flex;flex-direction:column;gap:10px;padding:10px 12px;height:100%;box-sizing:border-box;overflow:auto;font-size:12px}
.cmbx button,.cmbx select,.cmbx input{height:26px;padding:0 9px;border-radius:7px;border:1px solid var(--tm-line,rgba(255,255,255,.18));background:rgba(255,255,255,.04);color:inherit;font:inherit;cursor:pointer}
.cmbx input{cursor:text;min-width:0}.cmbx button:hover{background:rgba(255,255,255,.09)}.cmbx label{display:flex;align-items:center;gap:6px;color:var(--tm-mut,#8d93a0)}
.cmbx .cmbr{display:flex;flex-wrap:wrap;gap:6px;align-items:center}.cmbx .cmbr .cmbNm{flex:1 1 140px}
.cmbx .cmbPow[aria-checked=true],.cmbx .cmbPin[aria-checked=true]{color:var(--tm-accent,#7aa2ff);border-color:color-mix(in srgb,var(--tm-accent,#7aa2ff) 55%,transparent);background:color-mix(in srgb,var(--tm-accent,#7aa2ff) 14%,transparent)}
.cmbx .cmbS8{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:6px}
.cmbx .cmbS{height:50px;padding:4px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:2px;touch-action:none}
.cmbx .cmbS b{font-size:15px;font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:100%}.cmbx .cmbS small{color:var(--tm-mut,#8d93a0);font-size:10px}
.cmbx .cmbS.e b{color:var(--tm-mut,#8d93a0);font-weight:400}.cmbx .cmbS.sel{border-color:var(--tm-accent,#7aa2ff);outline:1px solid var(--tm-accent,#7aa2ff);outline-offset:-2px}
.cmbx .cmbS.cur small{color:var(--tm-accent,#7aa2ff)}.cmbx .cmbS.on{background:color-mix(in srgb,#3ecf8e 30%,transparent);border-color:#3ecf8e}
.cmbx .cmbEd{display:flex;flex-wrap:wrap;gap:6px 12px;align-items:center;padding:8px;border-radius:9px;background:rgba(255,255,255,.03);border:1px solid var(--tm-line,rgba(255,255,255,.1))}
.cmbx .cmbH{color:var(--tm-mut,#8d93a0);line-height:1.5}.cmbx .cmbH b{color:inherit;font-weight:600}
:root[data-theme="light"] .cmbx button,:root[data-theme="light"] .cmbx select,:root[data-theme="light"] .cmbx input{background:rgba(0,0,0,.03)}
#p1pWin .p1pPads>i[data-cn]{display:flex;align-items:center;justify-content:center;overflow:hidden}
#p1pWin .p1pPads>i[data-cn]::after{content:attr(data-cn);font:600 10px/1 var(--ffu);color:rgba(0,0,0,.78);white-space:nowrap;pointer-events:none}
#p1pWin .cmbIn{display:flex;flex-direction:column;gap:3px;min-width:0}
#p1pWin .cmbIn .p1pR{grid-template-columns:46px minmax(0,1fr);gap:4px;font-size:9.5px;line-height:1;white-space:nowrap;min-height:19px}
#p1pWin .cmbIn .seg button,#p1pWin .cmbIn .cmbRw>button,#p1pWin .cmbIn select,#p1pWin .cmbIn input[type=text]{height:19px;min-height:19px;font-size:9.5px;padding:0 3px;min-width:0}
#p1pWin .cmbIn .cmbRw{display:flex;gap:3px;min-width:0;align-items:center}#p1pWin .cmbIn .cmbRw>select{flex:1 1 0}#p1pWin .cmbIn .cmbRw>b{flex:none;min-width:18px;text-align:center;color:#e8ebf2}
#p1pWin .cmbIn .cmbRw>button{flex:none;min-width:21px}#p1pWin .cmbIn .cmbG{display:flex;flex-direction:column;gap:3px;padding-left:5px;border-left:2px solid var(--cmbc,#4c8dff)}
#p1pWin .cmbIn .cmbG>i{font:var(--fw6) 9px/1 var(--ffu);font-style:normal;color:var(--cmbc,#4c8dff);letter-spacing:.04em;text-transform:uppercase}
#p1pWin .cmbIn .p1pRg{grid-template-columns:minmax(0,1fr) 34px}#p1pWin .cmbIn button[disabled]{opacity:.35}
body.fxmin #p1pWin .p1pPads>i[data-cn]::after{font-weight:500}
#p1pWin .p1pPads>i[data-fx]{position:relative}#p1pWin .p1pPads>i[data-fx]::before{position:absolute;right:3px;top:2px;font:600 9px/1 var(--ffu);color:rgba(0,0,0,.7);pointer-events:none}
#p1pWin .p1pPads>i[data-fx^=br]::before{content:'≈'}#p1pWin .p1pPads>i[data-fx^=fl]::before{content:'✦'}
#p1pWin .p1pPads>i[data-fx$="1"]::before{opacity:.55}#p1pWin .p1pPads>i[data-fx$="3"]::before{font-size:11px}`;
function cmbCss(){if(document.getElementById('cmbCss'))return;const st=document.createElement('style');st.id='cmbCss';st.textContent=CMB_CSS;document.head.appendChild(st)}
function cmbTrOpts(sel,lab){return'<option value="">'+(lab||'Selected track')+'</option>'+S.tracks.filter(t=>t.kind==='inst').map(t=>'<option value="'+esc(t.id)+'"'+(t.id===sel?' selected':'')+'>'+esc(t.name)+'</option>').join('')}
/* the palette command and the big window: with a Push the panel's Chords tab opens instead (the builder moved there, task CPM) */
function cmbOpen(big){if(!big)try{const d=p1pDev();if(d){p1pOpen();p1pSet(d,'tab','cm');p1pSoon();return document.getElementById('p1pWin')}}catch(e){}
  cmbCss();const vw=innerWidth/ZOOM,vh=innerHeight/ZOOM,w=fwin('cmbWin','Chord memory',{x:Math.round(Math.max(20,vw/2-330)),y:Math.round(Math.max(60,vh*.16)),w:660,h:480},()=>{cmbStopMouse()});
  if(CMB.w!==w){CMB.w=w;const B=w.querySelector('.fwb');B.innerHTML='<div class="cmbx"></div>';const X=B.firstChild;cmbWire(X);
    X.addEventListener('pointerdown',e=>{const s=e.target.closest('.cmbS');if(!s||e.button)return;const i=+s.dataset.i;CMB.sel=i;if(cmbStrip().ch[i]){CMB.cur=i;cmbPlay(i,.8);CMB.mouse=i;try{s.setPointerCapture(e.pointerId)}catch(x){}}cmbRefresh()});
    const up=()=>cmbStopMouse();X.addEventListener('pointerup',up);X.addEventListener('pointercancel',up);addEventListener('pointerup',()=>{if(CMB.mouse!=null)cmbStopMouse()},true)}
  w.hidden=false;CMB.wsig='';cmbWinPaint();return w}
/* one set of handlers for both places: data-a = action, data-o = set-wide value, data-k = selected chord's value, data-cg / data-cr = the set's settings */
function cmbWire(X){
  X.addEventListener('click',e=>{const b=e.target.closest('[data-a],[data-cg]>button');if(!b||!X.contains(b))return;e.stopPropagation();const c=cmbCfg(),s=cmbStrip(),i=CMB.sel;
    const g=b.parentNode.dataset&&b.parentNode.dataset.cg;
    if(g){const v=b.dataset.v;if(g==='inv'){const ch=s.ch[i];if(!ch)return;ch.inv=v==='a'?'a':+v;CMB.lastV=null}else if(g==='oc'){const ch=s.ch[i];if(!ch)return;ch.o=Math.max(0,Math.min(8,(ch.o|0)+(+v)))}
      else{s.cfg[g]=g==='rows'||g==='mo'?+v:v;if(g==='rows'){CMB.cur=-1;for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}}}cmbSave();cmbRefresh();return}
    const a=b.dataset.a;
    if(a==='pow')cmbOnOff();else if(a==='new'){c.ps.push({name:'Chord set '+(c.ps.length+1),pin:false,ch:Array(CMB_N).fill(null),cfg:Object.assign({},s.cfg)});c.p=c.ps.length-1;CMB.cur=-1;CMB.sel=0}
    else if(a==='dup'){c.ps.push({name:s.name+' copy',pin:false,ch:s.ch.map(x=>x&&Object.assign({},x)),cfg:Object.assign({},s.cfg)});c.p=c.ps.length-1}
    else if(a==='del'){if(c.ps.length<2){toast('This is the only chord set. Clear its chords instead.');return}if(!confirm('Delete the chord set “'+s.name+'”?'))return;c.ps.splice(c.p,1);c.p=Math.max(0,c.p-1);CMB.cur=-1}
    else if(a==='pin')s.pin=!s.pin;else if(a==='big'){cmbOpen(true);return}
    else if(a==='cap'){cmbStore(i);CMB.cur=i}else if(a==='clr'){s.ch[i]=null;if(CMB.cur===i)CMB.cur=-1}
    else if(a==='add'){s.ch[i]=cmbMk(PR.root|0,'maj');CMB.cur=i}
    else if(a==='mvL'||a==='mvR'){const j=i+(a==='mvL'?-1:1);if(j<0||j>=CMB_N)return;[s.ch[i],s.ch[j]]=[s.ch[j],s.ch[i]];CMB.sel=j;if(CMB.cur===i)CMB.cur=j;else if(CMB.cur===j)CMB.cur=i}
    else if(a==='fill')cmbFill();else return;cmbSave();cmbRefresh()});
  X.addEventListener('change',e=>{const x=e.target,c=cmbCfg(),s=cmbStrip();e.stopPropagation();
    if(x.dataset.o==='p'){c.p=+x.value;CMB.cur=-1;CMB.sel=0;CMB.lastV=null;for(const d of CTL.devs.values())if(d.p1){cmbMelAll(d.p1);d.p1.led.clear()}}else if(x.dataset.o){c[x.dataset.o]=x.value}
    else if(x.dataset.k){const ch=s.ch[CMB.sel];if(!ch)return;const k=x.dataset.k;ch[k]=k==='q'?x.value:k==='inv'&&x.value==='a'?'a':+x.value;if(ch.inv!=='a')ch.inv=Math.min(ch.inv|0,cmbQ(ch.q)[3].length-1);CMB.lastV=null}
    else if(x.dataset.cr){s.cfg[x.dataset.cr]=+x.value}else if(x.dataset.cg){s.cfg[x.dataset.cg]=x.dataset.cg==='rows'||x.dataset.cg==='mo'?+x.value:x.value}else return;cmbSave();cmbRefresh()});
  X.addEventListener('input',e=>{e.stopPropagation();const t=e.target;if(t.dataset.cr){cmbStrip().cfg[t.dataset.cr]=+t.value;const o=t.parentNode.querySelector('output');if(o)o.textContent=cmbMsTxt(+t.value);cmbSave();return}
    if(t.classList.contains('cmbNm')){cmbStrip().name=t.value.slice(0,24)||'Chord set';cmbSave();try{p1All()}catch(x){}for(const o of document.querySelectorAll('select[data-o=p] option:checked'))o.textContent=(cmbStrip().pin?'★ ':'')+cmbStrip().name}});
  X.addEventListener('keydown',e=>e.stopPropagation())}
const cmbMsTxt=v=>v>0?v+' ms':'Off';
function cmbStopMouse(){if(CMB.mouse!=null){CMB.mouse=null;cmbStop();cmbRefresh()}}
/* the chords of the project key: row 1 = I to vii and V7, row 2 = the key's seventh chords and V sus4 */
function cmbFill(){const sc=SCALES[PR.scale],r0=PR.root|0;if(!sc||sc.length!==7){toast('Fill from key needs a 7-note key (major, minor, dorian ...). Pick one in the piano roll or Scales.');return}
  const s=cmbStrip(),st=(k,n)=>{const a=[0,2,4,6].slice(0,n).map(j=>sc[(k+j)%7]+(k+j>=7?12:0)-sc[k]).join();return a};
  const T={'0,4,7':'maj','0,3,7':'min','0,3,6':'dim','0,4,8':'aug'},F={'0,4,7,11':'maj7','0,3,7,10':'m7','0,4,7,10':'7','0,3,6,10':'m7b5','0,3,6,9':'dim7','0,3,7,11':'m7','0,4,8,11':'maj7'};
  for(let k=0;k<7;k++){s.ch[k]=cmbMk(r0+sc[k],T[st(k,3)]||'maj');s.ch[8+k]=cmbMk(r0+sc[k],F[st(k,4)]||'maj7')}const v=(r0+sc[4])%12;s.ch[7]=cmbMk(v,'7');s.ch[15]=cmbMk(v,'7sus4');CMB.cur=-1;
  toast('Filled with the chords of '+CMB_NN[r0]+' '+PR.scale)}
/* the set picker: pinned sets first, marked with a star */
function cmbSetOpts(){const c=cmbCfg();return cmbOrder().map(k=>'<option value="'+k+'"'+(k===c.p?' selected':'')+'>'+(c.ps[k].pin?'★ ':'')+esc(c.ps[k].name)+'</option>').join('')}
function cmbWinPaint(){cmbTabPaint();const w=CMB.w;if(!w||w.hidden||!w.isConnected)return;const X=w.querySelector('.cmbx');if(!X)return;const c=cmbCfg(),s=cmbStrip(),cf=s.cfg,i=CMB.sel,ch=s.ch[i],held=CMB.snd&&CMB.snd.i,R=cmbRows();
  const sig=JSON.stringify([c,i,CMB.cur,held,S.tracks.map(t=>t.kind==='inst'?t.id+t.name:'').join()]);if(sig===CMB.wsig)return;CMB.wsig=sig;
  const ae=document.activeElement,keepNm=ae&&ae.classList&&ae.classList.contains('cmbNm')&&X.contains(ae);
  const slots=s.ch.slice(0,R*8).map((x,j)=>'<button type="button" class="cmbS'+(x?'':' e')+(j===i?' sel':'')+(j===CMB.cur?' cur':'')+(held===j?' on':'')+'" data-i="'+j+'" title="'+(x?'Hold to hear it; click to edit':'Empty: click, then Add chord')+'"><b>'+(x?esc(cmbName(x)):'+')+'</b><small>'+(j+1)+'</small></button>').join('');
  const opt=(L,v)=>L.map(([a,b])=>'<option value="'+a+'"'+(String(a)===String(v)?' selected':'')+'>'+esc(b)+'</option>').join('');
  const ed=ch?'<label>Root <select data-k="r">'+opt(CMB_NN.map((n,k)=>[k,n]),ch.r)+'</select></label><label>Type <select data-k="q">'+opt(CMB_Q.map(q=>[q[0],q[2]]),ch.q)+'</select></label>'+
    '<label title="Auto: voice leading, the inversion closest to the chord before">Inversion <select data-k="inv">'+opt([['a','Auto'],...cmbQ(ch.q)[3].map((x,k)=>[k,['Root','1st','2nd','3rd','4th'][k]])],ch.inv)+'</select></label>'+
    '<label>Octave <select data-k="o">'+opt([0,1,2,3,4,5,6,7,8].map(k=>[k,String(k)]),ch.o)+'</select></label>'+
    '<button data-a="mvL" title="Move left">←</button><button data-a="mvR" title="Move right">→</button><button data-a="cap" title="Replace with the chord you played last (2 notes or more)">Use last played</button><button data-a="clr">Clear</button>'
    :'<span class="cmbH">Chord '+(i+1)+' is empty.</span><button data-a="add">Add chord</button><button data-a="cap" title="The chord you played last (2 notes or more, any keyboard or the Push)">Use last played</button>';
  X.innerHTML='<div class="cmbr"><button class="cmbPow" data-a="pow" role="switch" aria-checked="'+!!c.on+'" title="Chords on the Push’s pads (also Shift + Note on the Push)">Chords on Push</button>'+
    '<select data-o="p" aria-label="Chord set">'+cmbSetOpts()+'</select>'+
    '<input class="cmbNm" type="text" maxlength="24" aria-label="Chord set name" value="'+esc(s.name)+'"><button class="cmbPin" data-a="pin" role="switch" aria-checked="'+!!s.pin+'" title="Pinned sets come first on the Push (hold Note)">★ Pin</button><button data-a="new">New</button><button data-a="dup">Copy</button><button data-a="del">Delete</button></div>'+
    '<div class="cmbr"><label title="How many pad rows on top hold chords; the rows under them play notes that fit the chord">Chord rows <select data-cg="rows">'+opt([1,2,3,4].map(k=>[k,k+' on top, '+(8-k)+' note rows']),R)+'</select></label>'+
    '<label>Voicing <select data-cg="vo">'+opt(CMB_VO,cf.vo)+'</select></label><label>Strum <select data-cr="cs">'+opt([0,10,20,30,50,80,120,180,250].map(v=>[v,cmbMsTxt(v)]),cf.cs)+'</select></label></div>'+
    '<div class="cmbS8">'+slots+'</div><div class="cmbEd">'+ed+'</div>'+
    '<div class="cmbr"><label title="What the pads under the chords play">Note pads <select data-cg="fit">'+opt([['chord','Chord notes only'],['scale','Whole scale, chord notes lit'],['strum','Strum the chord from the pad']],cf.fit)+'</select></label>'+
    '<label>Octave <select data-cg="mo">'+opt([-2,-1,0,1,2].map(v=>[v,(v>0?'+':'')+v]),cf.mo|0)+'</select></label>'+
    (cf.fit==='strum'?'<label>Strum <select data-cr="ms">'+opt([5,10,20,30,40,60,90,130,180,250].map(v=>[v,v+' ms']),cf.ms)+'</select></label><label>Direction <select data-cg="sd">'+opt([['up','Up'],['down','Down']],cf.sd)+'</select></label>':'')+
    '<button data-a="fill" title="Put the chords of the project key on the first two rows">Fill from key</button></div>'+
    '<div class="cmbr"><label>Chords track <select data-o="ct">'+cmbTrOpts(c.ct)+'</select></label><label>Notes track <select data-o="mt">'+cmbTrOpts(c.mt)+'</select></label></div>'+
    '<div class="cmbH"><b>On the Push:</b> the top rows are these chords, the rows under them play notes that fit the chord you hold (or held last), so no note can be wrong. Shift + Note: chords on or off. Hold Note: your chord sets (pinned ones first); tap a pad to load one, Shift + pad pins it. Hold a chord pad and turn knobs 1 to 4 for root, type, inversion and octave. Shift + chord pad stores the chord you played last; Delete + chord pad clears it.</div>';
  if(keepNm){const n=X.querySelector('.cmbNm');n.focus();n.setSelectionRange(n.value.length,n.value.length)}}
/* the Push panel's Chords tab: compact, the panel's own pads are the chord slots (tap one to pick it) */
function cmbTabPaint(){const X=document.querySelector('#p1pWin .p1pT[data-t="cm"] .cmbIn');if(!X||X.closest('.p1pT').hidden)return;if(!X.dataset.w){X.dataset.w=1;cmbCss();cmbWire(X)}
  const c=cmbCfg(),s=cmbStrip(),cf=s.cfg,i=CMB.sel,ch=s.ch[i],R=cmbRows(),hex=t=>{const q=String((t||{}).color||'').trim();return/^#?[0-9a-f]{6}$/i.test(q)?q.replace(/^#?/,'#'):'#4c8dff'};
  const sig=JSON.stringify([c,i,S.tracks.map(t=>t.kind==='inst'?t.id+t.name+t.color:'').join(),p1Track().map(t=>t.id).join()]);if(sig===X.dataset.sig)return;X.dataset.sig=sig;
  if(X.contains(document.activeElement)&&document.activeElement.matches('input[type=text],select'))return;/* never pull a select or the name field from under the mouse */
  const seg=(g,L,v,dis)=>'<div class="seg" data-cg="'+g+'" role="group">'+L.map(([a,b,t])=>'<button type="button" data-v="'+a+'"'+(String(a)===String(v)?' class="on"':'')+(t?' title="'+esc(t)+'"':'')+(dis?' disabled':'')+'>'+esc(b)+'</button>').join('')+'</div>';
  const opt=(L,v)=>L.map(([a,b])=>'<option value="'+a+'"'+(String(a)===String(v)?' selected':'')+'>'+esc(b)+'</option>').join('');
  const row=(l,h,t)=>'<div class="p1pR"'+(t?' title="'+esc(t)+'"':'')+'><span>'+l+'</span>'+h+'</div>';
  const chordRow=ch?'<div class="cmbRw"><select data-k="r" aria-label="Root">'+opt(CMB_NN.map((n,k)=>[k,n]),ch.r)+'</select><select data-k="q" aria-label="Type">'+opt(CMB_Q.map(q=>[q[0],q[2]]),ch.q)+'</select>'+
      '<span class="seg" data-cg="oc"><button type="button" data-v="-1" title="Octave down">−</button></span><b title="Octave">'+ch.o+'</b><span class="seg" data-cg="oc"><button type="button" data-v="1" title="Octave up">+</button></span><button type="button" data-a="clr" title="Clear this chord">✕</button></div>'
    :'<div class="cmbRw"><button type="button" data-a="add" style="flex:1">Add chord</button><button type="button" data-a="cap" style="flex:1" title="The chord you played last (2 notes or more)">Use last played</button></div>';
  X.innerHTML=
    row('Set','<div class="cmbRw"><select data-o="p" aria-label="Chord set" style="flex:1.3 1 0">'+cmbSetOpts()+'</select><input type="text" class="cmbNm" maxlength="24" aria-label="Chord set name" value="'+esc(s.name)+'" style="flex:1 1 0">'+
      '<button type="button" data-a="pin" class="'+(s.pin?'on':'')+'" title="Pin: pinned sets come first when you hold Note on the Push">★</button><button type="button" data-a="new" title="New chord set">＋</button><button type="button" data-a="dup" title="Copy this set">⧉</button><button type="button" data-a="del" title="Delete this set">🗑</button><button type="button" data-a="big" title="Big window">⤢</button></div>')+
    row('Split',seg('rows',[1,2,3,4].map(k=>[k,k+' + '+(8-k),k+' chord row'+(k>1?'s':'')+' on top, '+(8-k)+' note rows below']),R),'Pad rows: chords on top + notes below')+
    '<div class="cmbG" style="--cmbc:'+hex(cmbTr('c')[0])+'"><i>Top: chords</i>'+
      row('Chord '+(i+1),chordRow,'Tap a chord pad to pick it')+
      row('Invert',seg('inv',[['a','Auto','Voice leading: the inversion closest to the chord before'],...cmbQ((ch||{}).q)[3].map((x,k)=>[k,['Root','1st','2nd','3rd','4th'][k]])],ch?ch.inv:'',!ch))+
      row('Voicing',seg('vo',CMB_VO,cf.vo))+
      row('Strum','<div class="p1pRg"><input type="range" min="0" max="250" step="5" data-cr="cs" value="'+(cf.cs|0)+'" aria-label="Chord strum"><output>'+cmbMsTxt(cf.cs|0)+'</output></div>','Chord pads: notes spread in time, lowest first (Off = together)')+'</div>'+
    '<div class="cmbG" style="--cmbc:'+hex(cmbTr('m')[0])+'"><i>Bottom: notes</i>'+
      row('Play',seg('fit',CMB_FIT.map(([a,b])=>[a,b,{chord:'Only the held chord’s notes',scale:'The whole scale, the chord’s notes lit',strum:'Each pad strums the held chord from its note'}[a]]),cf.fit))+
      row('Octave',seg('mo',[-2,-1,0,1,2].map(v=>[v,(v>0?'+':'')+v]),cf.mo|0))+
      (cf.fit==='strum'?row('Strum','<div class="cmbRw"><div class="p1pRg" style="flex:1"><input type="range" min="5" max="250" step="5" data-cr="ms" value="'+(cf.ms|0)+'" aria-label="Note pad strum speed"><output>'+(cf.ms|0)+' ms</output></div>'+seg('sd',[['up','↑','Up'],['down','↓','Down']],cf.sd)+'</div>','Each note pad strums the held chord from its note: speed and direction'):'')+'</div>'+
    row('Tracks','<div class="cmbRw"><select data-o="ct" aria-label="Chords track">'+cmbTrOpts(c.ct,'Chords: selected')+'</select><select data-o="mt" aria-label="Notes track">'+cmbTrOpts(c.mt,'Notes: selected')+'</select><button type="button" data-a="fill" title="Put the chords of the project key on the first two rows">Fill</button></div>')}
try{XT_CMD_DYN.set('view.chordMemory',{id:'view.chordMemory',g:'view',l:'Chord memory (chords on the Push pads)',run:()=>{cmbOpen();return true}});XT_CMD.map=null;XT_CMD.n=-1}catch(e){}
/* ===== end of task CMB ===== */
