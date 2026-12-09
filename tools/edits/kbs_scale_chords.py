# for: task KBS (Ilja, 9 Dec 2026 18:10): scale lock and chords on the keyboard piano (QWERTY and Piano), Push-style settings,
# two buttons at the left of the head in place of the "Keyboard piano" title; hidden in Pads, Compact and pinned.
import sys
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBS' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
# the title gives way to the Scale and Chord buttons
rep('<b class="kbg">Keyboard piano</b>','<span class="kbsc"></span>')
# computer keys: the scale picks the note, the chord adds notes
rep("const o=KBC.get(e.code);if(o==null)return;e.preventDefault();e.stopImmediatePropagation();if(e.repeat)return;noteOn(clamp(kbOct*12+o,0,127),.85,'c'+e.code);if(kbOn())kbDraw()},true);",
    "const o=kbsO(e.code);if(o==null)return;e.preventDefault();e.stopImmediatePropagation();if(e.repeat)return;kbsOn(kbOct*12+o,.85,'c'+e.code);if(kbOn())kbDraw()},true);")
rep("if(LIVE.has('c'+e.code)){noteOff('c'+e.code);if(kbOn())kbDraw()}},true);","if(LIVE.has('c'+e.code)){kbsOff('c'+e.code);if(kbOn())kbDraw()}},true);")
# mouse on the keys
rep("held='m:'+k.dataset.o;noteOn(kbOct*12+(+k.dataset.o),.85,held);kbDraw()});","held='m:'+k.dataset.o;kbsOn(kbOct*12+kbsSnap(+k.dataset.o),.85,held);kbDraw()});")
rep("const rel=()=>{if(held){noteOff(held);held=null;kbDraw()}};","const rel=()=>{if(held){kbsOff(held);held=null;kbDraw()}};")
# the views follow the mapping and mark the root and out-of-key notes
rep("function kbLab(filter){const m=new Map();for(const[c,o] of KBL){if(filter&&!filter(c))continue;m.set(o,(m.has(o)?m.get(o)+' ':'')+kbCh(c))}return m}","function kbLab(filter){const m=new Map(),J=kbsAct()&&kbsCfg().inkey?'<br>':' ';for(const[c,o] of kbsL()){if(filter&&!filter(c))continue;m.set(o,(m.has(o)?m.get(o)+J:'')+kbCh(c))}return m}")
rep("k+=`<i class=\"${bl?'b':'w'}${lit.has(base+o)?' on':''}\"","k+=`<i class=\"${bl?'b':'w'}${lit.has(base+o)?' on':''}${kbsCls(base+o)}\"")
rep("codes.map(c=>{const o=KBC.get(c),m=o!=null,p=base+(o??0),bl=m&&[1,3,6,8,10].includes(o%12);return`<span class=\"qk${m?(bl?' qb':' qw'):' qn'}${m&&lit.has(p)?' on':''}\"",
    "codes.map(c=>{const o=kbsO(c),m=o!=null,p=base+(o??0),bl=m&&[1,3,6,8,10].includes(((o%12)+12)%12);return`<span class=\"qk${m?(bl?' qb':' qw'):' qn'}${m&&lit.has(p)?' on':''}${m?kbsCls(p):''}\"")
rep("else body.innerHTML=`<div class=\"kbk2\">${kbPianoHTML(0,31,base,lit,kbLab())}</div>`;","else body.innerHTML=`<div class=\"kbk2\">${kbPianoHTML(kbsBot(),kbsTop(),base,lit,kbLab())}</div>`;")
rep("${kbPianoHTML(12,31,base,lit,kbLab(c=>UPPER.has(c)))}</div><div class=\"kbk2 lo\">${kbPianoHTML(0,16,base,lit,kbLab(c=>!UPPER.has(c)))}","${kbPianoHTML(...kbsRng(true,12,31),base,lit,kbLab(c=>UPPER.has(c)))}</div><div class=\"kbk2 lo\">${kbPianoHTML(...kbsRng(false,0,16),base,lit,kbLab(c=>!UPPER.has(c)))}")
rep("${CAPS?' · Caps Lock':''}`;kbHead(ov,base);","${CAPS?' · Caps Lock':''}`;kbsHead(ov);kbHead(ov,base);")
rep("const hk=W+'|'+m+cmp+pin+off,h=qs('.kbh');","const hk=W+'|'+m+cmp+pin+off+(ov._kbsk||''),h=qs('.kbh');")

block=r'''
/* ===== task KBS (Ilja, 9 Dec 2026): scale lock and chords for the keyboard piano, like Push's scale page. UI.kbSc holds
   on, root (0-11), scale, inkey (In key / Chromatic), fixed, lay (QWERTY rows: 4ths, 3rds, octaves), ch (chord type or ''),
   vo (voicing), inv. In key: every letter and number key plays a note of the scale (A, F, K and 8 too), rows a 4th apart like
   Push; the Piano shows which keys play what and dims the notes outside the key. Chords follow the scale when Scale is on. ===== */
const KBS_SC=[['major','Major',[0,2,4,5,7,9,11]],['minor','Minor',[0,2,3,5,7,8,10]],['dorian','Dorian',[0,2,3,5,7,9,10]],['mixolydian','Mixolydian',[0,2,4,5,7,9,10]],
 ['lydian','Lydian',[0,2,4,6,7,9,11]],['phrygian','Phrygian',[0,1,3,5,7,8,10]],['locrian','Locrian',[0,1,3,5,6,8,10]],['dim','Diminished',[0,1,3,4,6,7,9,10]],
 ['wholehalf','Whole-half',[0,2,3,5,6,8,9,11]],['whole','Whole tone',[0,2,4,6,8,10]],['blues','Minor blues',[0,3,5,6,7,10]],['minpent','Minor pentatonic',[0,3,5,7,10]],
 ['majpent','Major pentatonic',[0,2,4,7,9]],['harmmin','Harmonic minor',[0,2,3,5,7,8,11]],['melmin','Melodic minor',[0,2,3,5,7,9,11]],['superloc','Super Locrian',[0,1,3,4,6,8,10]],
 ['bhairav','Bhairav',[0,1,4,5,7,8,11]],['hungmin','Hungarian minor',[0,2,3,6,7,8,11]],['mingypsy','Minor gypsy',[0,1,4,5,7,8,10]],['hirajoshi','Hirajoshi',[0,2,3,7,8]],
 ['insen','In-Sen',[0,1,5,7,10]],['iwato','Iwato',[0,1,5,6,10]],['kumoi','Kumoi',[0,2,3,7,9]],['pelog','Pelog',[0,1,3,4,7,8]],['spanish','Spanish',[0,1,3,4,5,6,8,10]]];
const KBS_CH=[['triad','Triad',[0,2,4],[0,4,7]],['seventh','7th',[0,2,4,6],[0,4,7,10]],['ninth','9th',[0,2,4,6,8],[0,4,7,10,14]],['sixth','6th',[0,2,4,5],[0,4,7,9]],
 ['add9','Add 9',[0,2,4,8],[0,4,7,14]],['sus2','Sus 2',[0,1,4],[0,2,7]],['sus4','Sus 4',[0,3,4],[0,5,7]],['major','Major',null,[0,4,7]],['minor','Minor',null,[0,3,7]],
 ['dim','Dim',null,[0,3,6]],['aug','Aug',null,[0,4,8]],['power','Power',null,[0,7]],['octave','Octave',null,[0,12]]];
const KBS_VO=[['close','Close'],['drop2','Drop 2'],['open','Open'],['bass','+ Bass']],KBS_LAY=[['zig','Piano style',0],['4ths','4ths',3],['3rds','3rds',2],['oct','Octaves',0]];
const KBS_NN=['C','D♭','D','E♭','E','F','G♭','G','A♭','A','B♭','B'],KBS_FIFTHS=[0,7,2,9,4,11,5,10,3,8,1,6];
function kbsCfg(){const c=UI.kbSc=Object.assign({on:false,root:0,scale:'major',inkey:true,fixed:false,lay:'4ths',ch:'',vo:'close',inv:0},UI.kbSc||{});return c}
const kbsScale=()=>(KBS_SC.find(x=>x[0]===kbsCfg().scale)||KBS_SC[0]);
const kbsLive=()=>kbOn()&&kbMd()!=='pads';
const kbsAct=()=>kbsLive()&&kbsCfg().on;
const kbsIn=p=>{const c=kbsCfg();return kbsScale()[2].includes(((p-c.root)%12+12)%12)};
/* every in-key pitch (absolute) and, for the base octave, the in-key offsets the computer keys walk through */
function kbsNotes(lo,hi){const c=kbsCfg(),I=kbsScale()[2],a=[];for(let p=lo;p<=hi;p++)if(I.includes(((p-c.root)%12+12)%12))a.push(p);return a}
let KBS_MAP=null,KBS_K='';
/* Piano style: the two lower rows zig-zag up the scale (A, Z, S, X, D, C ... like the piano layout with every key used), the two upper
   rows the same an octave higher (Backquote, 1, Q, 2, W, 3 ...); 4ths / 3rds / Octaves: each row starts that far above the row under it, like Push */
const KBS_ZLO=['KeyA','KeyZ','KeyS','KeyX','KeyD','KeyC','KeyF','KeyV','KeyG','KeyB','KeyH','KeyN','KeyJ','KeyM','KeyK','Comma','KeyL','Period','Semicolon','Slash','Quote'],
  KBS_ZUP=['Backquote','Digit1','KeyQ','Digit2','KeyW','Digit3','KeyE','Digit4','KeyR','Digit5','KeyT','Digit6','KeyY','Digit7','KeyU','Digit8','KeyI','Digit9','KeyO','Digit0','KeyP','Minus','BracketLeft','Equal','BracketRight'];
const kbsLay=()=>{const c=kbsCfg();return kbMd()==='piano'?(c.layP||'zig'):(c.lay||'4ths')};
function kbsMap(){const c=kbsCfg(),lay=kbsLay(),k=[c.root,c.scale,c.fixed,lay].join('|');if(KBS_K===k&&KBS_MAP)return KBS_MAP;KBS_K=k;
  const A=kbsNotes(-24,120),st=A.findIndex(o=>o>=(c.fixed?0:c.root)),n=kbsScale()[2].length,m=new Map(),put=(code,d)=>{const o=A[st+d];if(o!=null)m.set(code,o)};
  if(lay==='zig'){KBS_ZLO.forEach((code,i)=>put(code,i-1));KBS_ZUP.forEach((code,i)=>put(code,n+i-2))}
  else{const L=KBS_LAY.find(x=>x[0]===lay)||KBS_LAY[1],step=L[2]||n;[KBROW.z,KBROW.a,KBROW.q,KBROW.top].forEach((row,ri)=>row.forEach((code,ci)=>put(code,ri*step+ci)))}return KBS_MAP=m}
/* the offset (from the octave's C) a physical key plays, or null */
function kbsO(code){if(kbsAct()&&kbsCfg().inkey)return kbsMap().has(code)?kbsMap().get(code):null;return KBC.has(code)?KBC.get(code):null}
function kbsL(){if(kbsAct()&&kbsCfg().inkey)return[...kbsMap()];return KBL}
function kbsTop(){if(!(kbsAct()&&kbsCfg().inkey))return 31;let t=31;for(const o of kbsMap().values())t=Math.max(t,o);return Math.min(t,kbsBot()+47)}
function kbsBot(){if(!(kbsAct()&&kbsCfg().inkey))return 0;let b=0;for(const o of kbsMap().values())b=Math.min(b,o);return b}
/* the range a piano row shows: its own keys' notes (two-row piano) */
function kbsRng(up,a,b){if(!(kbsAct()&&kbsCfg().inkey))return[a,b];const os=[...kbsMap()].filter(([c])=>UPPER.has(c)===up).map(x=>x[1]);if(!os.length)return[a,b];const lo=Math.min(...os);return[lo,Math.min(Math.max(...os),lo+36)]}
function kbsCls(p){if(!kbsAct())return'';const c=kbsCfg();return(((p-c.root)%12+12)%12===0?' kbsr':'')+(kbsIn(p)?'':' kbsx')}
/* a click on a dimmed piano key in In key plays the nearest in-key note below it */
function kbsSnap(o){if(!(kbsAct()&&kbsCfg().inkey))return o;const b=kbOct*12;for(let q=o;q>o-12;q--)if(kbsIn(b+q))return q;return o}
function kbsChord(p){const c=kbsCfg();if(!kbsLive()||!c.ch)return[p];const C=KBS_CH.find(x=>x[0]===c.ch);if(!C)return[p];let a;
  if(C[2]&&c.on&&kbsIn(p)){const A=kbsNotes(Math.max(0,p-24),Math.min(160,p+48)),i=A.indexOf(p);a=C[2].map(d=>A[i+d]).filter(x=>x!=null)}else a=C[3].map(d=>p+d);
  a.sort((x,y)=>x-y);for(let k=0;k<Math.min(c.inv|0,a.length-1);k++)a.push(a.shift()+12);a.sort((x,y)=>x-y);
  if(c.vo==='drop2'&&a.length>=3){const x=a.splice(a.length-2,1)[0];a.unshift(x-12)}else if(c.vo==='open'&&a.length>=3){a[1]+=12;a.sort((x,y)=>x-y)}else if(c.vo==='bass')a.unshift(a[0]-12);
  return[...new Set(a.filter(x=>x>=0&&x<=127))]}
function kbsOn(p,v,key){const ns=kbsChord(clamp(p,0,127));ns.forEach((n,i)=>noteOn(n,v,i?key+'#'+i:key))}
function kbsOff(key){noteOff(key);for(const k of[...LIVE.keys()])if(typeof k==='string'&&k.startsWith(key+'#'))noteOff(k)}
const KBS_ICS='<svg viewBox="0 0 16 16" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M2 13h3v-3h3V7h3V4h3"/></svg>',
  KBS_ICC='<svg viewBox="0 0 16 16" aria-hidden="true" fill="currentColor"><circle cx="5" cy="11.5" r="2"/><circle cx="8" cy="7.5" r="2"/><circle cx="11" cy="3.8" r="2"/><path d="M6.8 11.5V2.6M9.8 7.5V2.6M12.8 3.8V2" stroke="currentColor" stroke-width="1.2" fill="none"/></svg>',
  KBS_DD='<i class="kbsdd"><svg viewBox="0 0 10 10" aria-hidden="true"><path d="M2 3.6 5 6.6 8 3.6" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg></i>';
function kbsLabel(){const c=kbsCfg(),ch=KBS_CH.find(x=>x[0]===c.ch);return[c.on?KBS_NN[c.root]+' '+kbsScale()[1]+(c.inkey?'':' · chromatic'):'Scale',ch?ch[1]:'Chord']}
function kbsHead(ov){const box=ov.querySelector('.kbsc');if(!box)return;const c=kbsCfg(),[a,b]=kbsLabel(),k=[a,b,c.on,!!c.ch].join('|');if(ov._kbsk===k&&box.firstChild)return;ov._kbsk=k;
  box.innerHTML=`<button class="kbsb${c.on?' on':''}" data-kbs="scale" aria-pressed="${c.on}" title="Scale lock: ${c.on?'on, click to turn off':'off, click to turn on'}. The arrow opens the scale settings">${KBS_ICS}<span>${a}</span>${KBS_DD}</button>`+
   `<button class="kbsb${c.ch?' on':''}" data-kbs="chord" aria-pressed="${!!c.ch}" title="Chords: ${c.ch?'on, click to turn off':'off, click to turn on'}. The arrow opens the chord settings">${KBS_ICC}<span>${b}</span>${KBS_DD}</button>`}
function kbsRefresh(){for(const k of[...LIVE.keys()])if(typeof k==='string'&&(k[0]==='c'||k.startsWith('m:')))noteOff(k);KBS_K='';saveUI();const ov=$('#kbov');if(ov&&!ov.hidden){kbDraw();kbApply(ov)}const m=document.querySelector('.kbsm');if(m)kbsMenuFill(m)}
function kbsMenuFill(m){const c=kbsCfg(),seg=(name,list,cur)=>`<div class="kbsseg">${list.map(x=>`<button data-k="${name}" data-v="${x[0]}"${String(cur)===String(x[0])?' class="on"':''}>${x[1]}</button>`).join('')}</div>`,
  sw=(name,on,lab)=>`<button class="kbssw${on?' on':''}" data-k="${name}" role="switch" aria-checked="${on}"><i></i><span>${lab}</span></button>`;
  if(m.dataset.w==='scale')m.innerHTML=`<div class="kbsrow">${sw('on',c.on,'Scale lock')}${seg('inkey',[['1','In key'],['0','Chromatic']],c.inkey?1:0)}${sw('fixed',c.fixed,'Fixed')}</div>`+
   `<small>Root</small><div class="kbsroot">${KBS_FIFTHS.map(r=>`<button data-k="root" data-v="${r}"${c.root===r?' class="on"':''}>${KBS_NN[r]}</button>`).join('')}</div>`+
   `<small>Scale</small><div class="kbsgrid">${KBS_SC.map(x=>`<button data-k="scale" data-v="${x[0]}"${c.scale===x[0]?' class="on"':''}>${x[1]}</button>`).join('')}</div>`+
   `<small>Key rows in ${kbMd()==='piano'?'Piano':'QWERTY'} (In key)</small>${seg(kbMd()==='piano'?'layP':'lay',KBS_LAY,kbsLay())}<p>In key: every letter and number key plays a note of the scale. Chromatic: keys stay as they are, notes outside the key are dimmed. Fixed: the lowest key stays on C when you change the root.</p>`;
  else m.innerHTML=`<div class="kbsrow">${sw('chon',!!c.ch,'Chords')}</div><small>Chord</small><div class="kbsgrid kbsgc">${KBS_CH.map(x=>`<button data-k="ch" data-v="${x[0]}"${c.ch===x[0]?' class="on"':''}>${x[1]}</button>`).join('')}</div>`+
   `<small>Voicing</small>${seg('vo',KBS_VO,c.vo)}<small>Inversion</small>${seg('inv',[[0,'Root'],[1,'1st'],[2,'2nd'],[3,'3rd']],c.inv|0)}<p>With Scale lock on, Triad to Sus 4 stay in the key (a C triad in A minor is C E G, on D it is D F A). Major to Octave are always the same shape.</p>`}
function kbsMenu(b,w){const old=document.querySelector('.kbsm');if(old){old.remove();if(old.dataset.w===w)return}const z=ZOOM||1,m=document.createElement('div');m.className='kbsm';m.dataset.w=w;kbsMenuFill(m);document.body.appendChild(m);
  const r=b.getBoundingClientRect();Object.assign(m.style,{left:clamp(r.left/z,4,innerWidth/z-m.offsetWidth-4)+'px',top:clamp(r.bottom/z+6,4,innerHeight/z-m.offsetHeight-4)+'px'});
  const off=e=>{if(!m.isConnected){document.removeEventListener('pointerdown',off,true);return}if(!m.contains(e.target)&&!(e.target.closest&&e.target.closest('#kbov .kbsb .kbsdd'))){m.remove();document.removeEventListener('pointerdown',off,true)}};setTimeout(()=>document.addEventListener('pointerdown',off,true),0);
  m.addEventListener('click',e=>{const x=e.target.closest('[data-k]');if(!x)return;const c=kbsCfg(),k=x.dataset.k,v=x.dataset.v;
    if(k==='on')c.on=!c.on;else if(k==='fixed')c.fixed=!c.fixed;else if(k==='inkey'){c.inkey=v==='1';c.on=true}else if(k==='root'){c.root=+v;c.on=true}else if(k==='scale'){c.scale=v;c.on=true}else if(k==='lay'||k==='layP'){c[k]=v;c.on=true}
    else if(k==='chon')c.ch=c.ch?'':(c.chLast||'triad');else if(k==='ch'){c.ch=c.ch===v?'':v;if(c.ch)c.chLast=c.ch}else if(k==='vo'){c.vo=v;if(!c.ch)c.ch=c.chLast||'triad'}else if(k==='inv'){c.inv=+v;if(!c.ch)c.ch=c.chLast||'triad'}
    kbsRefresh()})}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#kbov .kbsb');if(!b)return;e.stopPropagation();const w=b.dataset.kbs,c=kbsCfg();
  if(e.target.closest('.kbsdd')){kbsMenu(b,w);return}if(w==='scale')c.on=!c.on;else c.ch=c.ch?'':(c.chLast||'triad');if(c.ch)c.chLast=c.ch;kbsRefresh()},true);
{const st=document.createElement('style');st.textContent=['/* task KBS */',
 '#kbov .kbsc{display:inline-flex;align-items:center;gap:5px;flex:none}#kbov[data-kbm=pads] .kbsc{display:none}',
 '#kbov .kbh .kbsb{display:inline-flex;align-items:center;gap:5px;padding:0 3px 0 7px!important;white-space:nowrap}#kbov .kbsb span{font:var(--fw6) var(--fs1) var(--ffu);max-width:150px;overflow:hidden;text-overflow:ellipsis}',
 '#kbov .kbsb.on{color:#8fe3ff;border-color:rgba(76,201,240,.55);background:rgba(76,201,240,.12)}#kbov .kbsb[data-kbs=chord].on{color:#ffd28a;border-color:rgba(255,190,90,.55);background:rgba(255,190,90,.12)}',
 '#kbov .kbsdd{display:inline-grid;place-items:center;width:14px;height:18px;border-left:1px solid rgba(255,255,255,.16);padding-left:3px;opacity:.85}#kbov .kbsdd svg{width:10px!important;height:10px!important}#kbov .kbsdd:hover{opacity:1}',
 '#kbov.kbn3 .kbsb span{display:none}',
 '#kbov .kbk2 i.kbsx{filter:brightness(.42)}#kbov .kbk2 i.w.kbsr{background:linear-gradient(#cdeffd,#9fdcf5)}#kbov .kbk2 i.b.kbsr{background:linear-gradient(#2a7da0,#1b5873)}',
 '#kbov .kbk2 i em{line-height:1.05;text-align:center}#kbov .qk.kbsx{opacity:.45}#kbov .qk.kbsr{box-shadow:inset 0 0 0 2px rgba(76,201,240,.75)}',
 '.kbsm{position:fixed;z-index:10050;width:360px;display:flex;flex-direction:column;gap:5px;padding:9px 10px 10px;border-radius:10px;background:#1b1d24;border:1px solid rgba(255,255,255,.14);box-shadow:0 12px 32px rgba(0,0,0,.6);font:var(--fw5) var(--fs1) var(--ffu);color:#cfd3db}',
 '.kbsm small{font:var(--fw6) 9px var(--ffu);letter-spacing:.06em;text-transform:uppercase;color:#8a8e99;margin:4px 2px 0}.kbsm p{margin:4px 2px 0;color:#8a8e99;line-height:1.35}',
 '.kbsm button{min-height:22px;padding:0 6px;font:var(--fw6) var(--fs1) var(--ffu);border-radius:5px}.kbsm button.on{color:#fff;background:var(--blue);border-color:var(--blue)}',
 '.kbsm .kbsrow{display:flex;align-items:center;gap:8px;flex-wrap:wrap}.kbsm .kbsseg{display:flex;gap:3px}.kbsm .kbsseg button{flex:1}',
 '.kbsm .kbsroot{display:grid;grid-template-columns:repeat(6,1fr);gap:3px}.kbsm .kbsgrid{display:grid;grid-template-columns:repeat(3,1fr);gap:3px}.kbsm .kbsgc{grid-template-columns:repeat(4,1fr)}',
 '.kbsm .kbssw{all:unset;display:inline-flex;align-items:center;gap:6px;cursor:pointer;font:var(--fw6) var(--fs1) var(--ffu);color:#cfd3db}.kbsm .kbssw i{position:relative;width:28px;height:14px;border-radius:7px;background:#3a3d46;box-shadow:inset 0 0 0 1px rgba(255,255,255,.14)}',
 '.kbsm .kbssw i::after{content:"";position:absolute;top:2px;left:2px;width:10px;height:10px;border-radius:50%;background:#fff;transition:left .15s}.kbsm .kbssw.on i{background:#2a8fc4}.kbsm .kbssw.on i::after{left:16px}'
].join('');document.head.appendChild(st)}
'''
anchor="function kbPower(on){"
rep(anchor,block.strip('\n')+'\n'+anchor)
open(P,'w',encoding='utf-8').write(s);print('ok')
