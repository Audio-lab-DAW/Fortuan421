/* ===== task AS4 C2: Proxima Centauri's plain panel, complete, in the app's normal device style (the cockpit, C3, comes on top of it
   and this stays as its 'Plain' view for small screens and for accessibility). Sections: Mode (with one plain line on what the
   chosen mode does), Reactor, the three amplifiers (Bend, Lattice, Beam with Config and Selected), Focus, Emitters as a small drag
   field (left and right = pan, up and down = dark to bright, out from the centre = more Field; arrow keys move a focused light),
   Transmission with the text box and Random, Abduction with its hold button, Field, Motion (drag a Wave or Envelope 2 onto any knob
   to aim it there, up to three each; the pickers do the same from the keyboard), Envelope, Global with Morph, Set B, A/B and Render.
   Every control has a tooltip in plain words. A note picker shows only when its Sync is on. Built only when the panel renders:
   nothing runs per frame. Folds: UI.as4Fold (id -> open). ===== */
const AS4P={
  what:{Hover:'Hover: a held, humming sound for deep bass lines and pads. Glide and a slow Drift of Charge.',
    Pulse:'Pulse: a very short, tight psy bass. Every hit is the same length (Length), phase locked, with a Charge sweep and no tail.',
    Tick:'Tick: small ticks and metallic clicks. A note fires only a few emissions (Emissions) and the Lattice rings.',
    Beam:'Beam: zaps, lasers, falls and rises. The Beam sweep is the note and it lasts the Beam time.',
    Warp:'Warp: risers and drops. The patch moves to state B with the Abduction pull over Length, then cuts or holds.',
    Talk:'Talk: the reactor speaks the Transmission text (or alien syllables) on each note.'},
  tip:{mode:'Mode: what kind of sound a note is.',shot:'One-shot: the whole sound plays whatever the key length. Off: letting go of the key ends it.',
    voices:'Voices: how many notes can sound at once. The oldest fades out when you play more.',mono:'Mono: one note at a time, sliding with Glide: for bass lines.',
    glide:'Glide: how long a new note slides from the last pitch (Mono).',tune:'Tune: moves every pitch in semitones.',fine:'Fine: moves every pitch in cents.',
    len:'Length: how long a note lasts in Pulse and Warp.',lsync:'Length sync: Length free in milliseconds or as a note value at the song tempo.',lnote:'Length note: Length as a note value.',
    ticks:'Emissions: how many cycles a note fires in Tick mode. 1 is a single click.',drift:'Drift: in Hover, Charge wanders slowly by itself.',
    iso:'Isotope: the waveform each emission is cut from: a wavetable, or a sample you load.',ipos:'Position: where in the wavetable each emission reads. The tone changes as it moves.',
    sstart:'Sample start: where in the sample the slice starts.',ssize:'Size: how long the sample slice is.',
    charge:'Charge: how fast each burst plays inside its cycle: the colour or vowel of the sound. Sweeping it is the psy squelch, without a filter.',
    ctrack:'Key follow: how much Charge follows the note you play. 100 % keeps the colour the same up and down the keyboard.',
    half:'Half-life: how fast each burst dies inside its cycle. Long is a full tone, short is thin, hollow and ticking.',
    stab:'Stability: 100 % fires every cycle the same, a clean tone. Lower skips and shakes emissions: crackle, then single random ticks.',
    seed:'Seed: picks which emissions Stability skips, so a note repeats the same way.',fiss:'Fission: splits each emission into smaller ones: metallic, with a higher ghost pitch.',
    fus:'Fusion: each emission is bent by the one before it: from clean to growl to noise.',
    e115:'Element 115: the fuel. Drive into a soft saturator; above 100 % the reactor goes critical and the sound grows by itself with level.',
    sub:'Sub: a second reactor an octave or two down, locked to the note: bass weight. Off at -90 dB.',suboct:'Octave: how far down the Sub sits.',
    subiso:'Same isotope: the Sub plays the isotope instead of a clean sine.',plock:'Phase lock: every note starts its cycle at the same point, so every bass hit is identical.',
    cenv:'Charge sweep: how far Charge falls (or rises) at the start of each note, in octaves.',ctime:'Sweep time: how long the Charge sweep takes.',
    config:'Config: Omicron uses one amplifier (the Selected one), Delta all three.',asel:'Selected: the amplifier Omicron uses.',
    a1:'Bend level: how loud the Bend amplifier is. Bend at Mass 0 is the reactor itself.',a1amt:'Mass: how strongly Bend pulls the wave\'s time axis: from soft to hard, vocal and laser-bright.',
    lens:'Lens: where in the cycle the pull of Bend sits.',folds:'Folds: folds the bent wave over itself: brighter, harder, more metallic.',
    a2:'Lattice level: how loud the crystal is. Off at -90 dB.',a2amt:'Strike: how long the reactor feeds the crystal: a short tap to a long bowing.',
    lshape:'Shape: the crystal\'s geometry: Cubic, Hex, Quasi (never repeating) or Harmonic. Bells, glass, metal.',lsize:'Size: tunes the crystal against the note.',
    lfix:'Fixed: the crystal keeps its own pitch whatever note you play: a struck object.',lring:'Ring: how long the crystal rings.',
    a3:'Beam level: how loud the Beam is. Off at -90 dB.',a3amt:'Feedback: how hard the Beam rings: hollow to screaming.',
    bsweep:'Sweep: how far the Beam\'s pitch moves, up or down, in octaves.',btime:'Time: how long the Beam sweep takes: 5 ms zaps to 2 s rises.',bpol:'Polarity: Odd gives a hollow tone, All a full one.',
    focus:'Focus: 100 % puts the three amplifiers on one point, one hard tone. Lower spreads them apart: wider, detuned, fanned.',
    fshape:'Spread: how Focus spreads them: Detune (cents), Interval (octaves and fifths) or Time (a flam, a zap fan).',
    emit:'Emitters: where each amplifier\'s sound goes. Left and right is pan, up is brighter, down darker, further out sends more to the Field. Drag a light, or focus it and use the arrow keys.',
    belly:'Belly first: snaps the three emitters to the centre: a club-safe, centred bass. Below 150 Hz is always mono.',
    text:'Text: the words the reactor speaks, one syllable per note or per step.',rand:'Random: speak invented alien syllables instead of the text.',tseed:'Seed: picks which alien syllables Random speaks.',
    lang:'Language: from understandable words to alien sounds.',tongue:'Tongue: how fast it moves from one sound to the next.',throat:'Throat: a small being (up) to a giant (down).',
    tstep:'Step: how long each syllable lasts when it speaks per step.',tsync:'Step sync: one syllable per note, or one per Step.',talk:'Talk amount: how much it speaks in the other modes (Talk speaks fully).',
    abd:'Abduct: hold to pull pitch, Charge and the emitters toward the target with a growing wobble; let go and it snaps back.',
    abdir:'Direction: the pull goes up or down.',abdep:'Depth: how far the pull goes, in octaves.',abtime:'Time: how long the pull takes to reach its target.',
    absync:'Time sync: the pull time free in milliseconds or as a note value.',abnote:'Time note: the pull time as a note value.',abwob:'Wobble: how much it shakes while it is pulled.',
    abrate:'Rate: how fast the wobble shakes.',absnap:'Snap: how fast it springs back when you let go.',abhold:'Hold: the pull stays where it got to; press Abduct again to let go.',
    abmw:'Mod wheel: the mod wheel pulls too.',space:'Space: a short, glassy room.',shim:'Shimmer: the room rings an octave up.',echo:'Echo: a synced echo, left and right.',
    enote:'Echo time: the echo as a note value.',efb:'Echo feedback: how many times the echo repeats.',
    w1rate:'Wave 1 rate: how fast Wave 1 moves.',w1sync:'Wave 1 sync: free in Hz, or locked to the song.',w1shape:'Wave 1 shape. Flight is a smooth random path.',w1amt:'Wave 1 amount: how far Wave 1 moves its aims (minus turns it round).',
    w2rate:'Wave 2 rate: how fast Wave 2 moves.',w2sync:'Wave 2 sync: free in Hz, or locked to the song.',w2shape:'Wave 2 shape. Flight is a smooth random path.',w2amt:'Wave 2 amount: how far Wave 2 moves its aims.',
    w1to:'Wave 1 aims at: drag Wave 1 onto up to three knobs, or pick them here.',w2to:'Wave 2 aims at: drag Wave 2 onto up to three knobs, or pick them here.',mto:'Env 2 aims at: drag Envelope 2 onto up to three knobs, or pick them here.',
    aa:'Attack: how fast a note rises.',ah:'Hold: how long it stays at full level.',ad:'Decay: how fast it falls to Sustain.',as:'Sustain: the level while the key is held.',ar:'Release: how long it fades after the key.',
    ma:'Env 2 attack.',mh:'Env 2 hold.',md:'Env 2 decay.',ms:'Env 2 sustain.',mr:'Env 2 release.',mamt:'Env 2 amount: how far Envelope 2 moves its aims.',
    level:'Level: the instrument\'s output level.',morph:'Morph: moves every knob from its value toward state B. Automate it or put it on a macro.',
    setb:'Set B: store the knobs as they are now as state B. Morph moves toward it.',ab:'A/B: jump between the knobs as they are (A) and state B.',
    render:'Render: write a one-shot into the song as a sample, as the Kick designer does.'},
  /* a Sync and the knob it replaces and the note picker it shows */
  syn:{lsync:['len','lnote','Free'],absync:['abtime','abnote','Free'],tsync:[null,'tstep','Note']},
  /* short names on the panel where the full one is wider than a knob (automation keeps the full names) */
  short:{w1rate:'Rate 1',w1amt:'Amount 1',w2rate:'Rate 2',w2amt:'Amount 2',ma:'Attack 2',mh:'Hold 2',md:'Decay 2',ms:'Sustain 2',mr:'Release 2',mamt:'Env amount',efb:'Feedback'},
  em:[['Bend','#b68cff'],['Lattice','#5ff0d0'],['Beam','#ffb45e']],src:[['w1to','Wave 1'],['w2to','Wave 2'],['mto','Env 2']]};
function as4Tip(k){return AS4P.tip[k]||''}
function as4SynOff(I,k){const e=Object.entries(AS4P.syn).find(([s,[kn]])=>kn===k);return!!(e&&String(I[e[0]]||e[1][2])!==e[1][2])}
function as4NoteHid(I,k){const e=Object.entries(AS4P.syn).find(([s,[,nt]])=>nt===k);return!!(e&&String(I[e[0]]||e[1][2])===e[1][2])}
function as4Kn(I,k,cls){const d=AS4.p[k];if(!d)return'';let h=ctl('kn','fx:acen:'+k,AS4P.short[k]||AS4.lab[k]||k,as4Spec(k),()=>I[k]??d[2],v=>{I[k]=v;changed(false)});const tp=as4Tip(k);
  if(tp)h=h.replace(/title="[^"]*"/,'title="'+esc(tp+' Drag up or down, shift for fine, double-click to reset.')+'"');if(as4SynOff(I,k))cls=(cls||'')+' as4off';
  const aimed=AS4.AIM.some(a=>as4Aims(I,a).includes(k));if(aimed)cls=(cls||'')+' as4mod';return cls?h.replace('class="kn"','class="kn '+cls.trim()+'"'):h}
function as4Sw(I,k){const L=AS4.lab[k]||k,tp=as4Tip(k);if(as4NoteHid(I,k))return'';
  if(k in AS4.sw)return`<button class="smtg as4sw${+I[k]?' on':''}" data-as4b="${k}" aria-pressed="${+I[k]?'true':'false'}" title="${esc(tp)}">${esc(L)}</button>`;
  let O=k==='suboct'?[['0','0 (same octave)'],['-1','-1 octave'],['-2','-2 octaves']]:(as4Choices(k)||[]);
  if(k==='iso')O=O.concat([['sample',I.buf&&typeof BUFS!=='undefined'&&BUFS.has(I.buf)?'Sample: '+(I.sname||'loaded'):'Sample (load one)'],['@load','Load a sample…']]);
  return`<label class="as4sel" title="${esc(tp)}"><span>${esc(L)}</span><select data-as4s="${k}" aria-label="${esc(L)}">${O.map(([v,l])=>`<option value="${esc(v)}"${String(I[k])===String(v)?' selected':''}>${esc(l)}</option>`).join('')}</select></label>`}
function as4Open(id){const F=UI.as4Fold||{};if(id in F)return F[id]!==false;return['mode','reactor','amps','focus','global'].includes(id)}
function as4Sec(id,name,inner){const o=as4Open(id);return`<section class="as4sec${o?'':' as4f'}" data-as4sec="${id}"><button class="as4h" data-as4b="fold:${id}" aria-expanded="${o}" title="${o?'Fold ':'Open '}${esc(name)}">${esc(name)}</button>${o?`<div class="as4k">${inner}</div>`:''}</section>`}
/* the emitter field: three lights on a round glass, in an SVG drawn once per render (a drag moves only the dragged light) */
function as4EmXY(I,i){const n=i+1;let x=clamp(+I['e'+n+'x']||0,-100,100),y=clamp(+I['e'+n+'y']||0,-100,100);return[x,y]}
function as4EmField(I){const bel=!!+I.belly;let s=`<div class="as4em${bel?' bel':''}" title="${esc(as4Tip('emit'))}"><span class="as4lab">Emitters</span><svg viewBox="-60 -60 120 120" class="as4emf" data-as4emf="1" role="group" aria-label="Emitters">
<circle r="56" class="as4g0"/><circle r="38" class="as4g1"/><circle r="17" class="as4g1"/><line x1="-56" y1="0" x2="56" y2="0" class="as4g1"/><line x1="0" y1="-56" x2="0" y2="56" class="as4g1"/>
<text x="0" y="-47" text-anchor="middle" class="as4gt">bright</text><text x="0" y="53" text-anchor="middle" class="as4gt">dark</text><text x="-52" y="3" class="as4gt">L</text><text x="52" y="3" text-anchor="end" class="as4gt">R</text>`;
  AS4P.em.forEach(([nm,c],i)=>{const[x,y]=bel?[0,0]:as4EmXY(I,i);s+=`<circle class="as4dot" data-as4e="${i+1}" cx="${(x*.5).toFixed(1)}" cy="${(-y*.5).toFixed(1)}" r="${[8.5,6.2,4][i]}" fill="${c}" tabindex="0" role="slider" aria-label="Emitter ${i+1}, ${nm}" aria-valuetext="${esc(fmt(x,'acen:pan')+', '+fmt(y,'acen:tilt'))}"><title>Emitter ${i+1} (${nm}): ${esc(fmt(x,'acen:pan')+', '+fmt(y,'acen:tilt'))}</title></circle>`});
  return s+`</svg>${bel?'<span class="as4note">Belly first: all three in the centre (drag a light to turn it off)</span>':''}</div>`}
function as4EmSet(t,i,x,y){const I=t.inst,n=i;x=Math.round(clamp(x,-100,100));y=Math.round(clamp(y,-100,100));const r=Math.hypot(x,y);if(r>100){x=Math.round(x*100/r);y=Math.round(y*100/r)}
  I['e'+n+'x']=x;I['e'+n+'y']=y;changed(false);try{const d=fxin.querySelector(`.as4d [data-as4e="${n}"]`);if(d){d.setAttribute('cx',(x*.5).toFixed(1));d.setAttribute('cy',(-y*.5).toFixed(1));
    const v=fmt(x,'acen:pan')+', '+fmt(y,'acen:tilt');d.setAttribute('aria-valuetext',v);const tt=d.querySelector('title');if(tt)tt.textContent='Emitter '+n+' ('+AS4P.em[n-1][0]+'): '+v}}catch(e){}}
/* Motion: the sources to drag onto a knob, their aims as small tags (click a tag to remove it) and a picker for the keyboard */
function as4AimOpts(){return Object.keys(AS4.p).filter(x=>!/^(morph|level|voices|seed|tseed|asel|e\d[xy]|w[12](rate|amt)|m[ahdsr]|mamt|a[ahdsr])$/.test(x))}
function as4Src(I,k,nm){const a=as4Aims(I,k);return`<div class="as4srcw" title="${esc(as4Tip(k))}"><button class="smtg as4src" data-as4src="${k}" aria-label="${esc(nm)}: drag onto a knob to aim it there">${esc(nm)} ⇢</button>
<div class="as4tags">${a.map(id=>`<button class="as4tag" data-as4x="${k}:${id}" title="Stop aiming ${esc(nm)} at ${esc(AS4.lab[id]||id)}">${esc(AS4.lab[id]||id)} ×</button>`).join('')||'<span class="as4none">no aims</span>'}</div>
${a.length<3?`<select data-as4a="${k}" aria-label="${esc(nm)}: add an aim"><option value="">Add an aim…</option>${as4AimOpts().filter(x=>!a.includes(x)).map(x=>`<option value="${x}">${esc(AS4.lab[x]||x)}</option>`).join('')}</select>`:''}</div>`}
function as4Panel(t,I){const K=(a,c)=>a.map(k=>as4Kn(I,k,c)).join(''),W=a=>`<div class="as4ws">${a.map(k=>as4Sw(I,k)).join('')}</div>`,m=I.mode||'Pulse',om=I.config==='Omicron',sel=+I.asel||1;
  const mode=as4Sec('mode','Mode',`<div class="as4mcol"><div class="as4modes" role="group" aria-label="Mode">${AS4.modes.map(x=>`<button class="smtg${m===x?' on':''}" data-as4b="mode:${x}" aria-pressed="${m===x}" title="${esc(AS4P.what[x])}">${x}</button>`).join('')}</div><p class="as4what">${esc(AS4P.what[m]||'')}</p></div>`+
    K(['voices','glide','tune','fine','len','ticks','drift'])+W(['shot','mono','lsync','lnote']));
  const reac=as4Sec('reactor','Reactor',K(['charge','half','stab'],'as4big')+K(['fiss','fus','e115','ipos','sstart','ssize','ctrack','seed','cenv','ctime','sub'])+W(['iso','suboct','plock','subiso']));
  const asl=`<div class="as4ws"><span class="as4lab">Config</span><div class="as4seg" role="group" aria-label="Config">${['Omicron','Delta'].map(x=>`<button class="smtg${I.config===x?' on':''}" data-as4b="cfg:${x}" aria-pressed="${I.config===x}" title="${esc(as4Tip('config'))}">${x}</button>`).join('')}</div>
<span class="as4lab">Selected</span><div class="as4seg${om?'':' as4dim'}" role="group" aria-label="Selected amplifier">${AS4P.em.map(([n],i)=>`<button class="smtg${sel===i+1?' on':''}" data-as4b="asel:${i+1}" aria-pressed="${sel===i+1}" title="${esc(as4Tip('asel'))}">${n}</button>`).join('')}</div></div>`;
  const dim=i=>om&&sel!==i?' as4off':'';
  const amps=as4Sec('amps','Amplifiers',asl+`<span class="as4sub">Bend</span>`+K(['a1','a1amt'],'as4big'+dim(1))+K(['lens','folds'],dim(1).trim())+`<span class="as4sub">Lattice</span>`+K(['a2','a2amt'],'as4big'+dim(2))+K(['lshape','lsize','lring'],dim(2).trim())+W(['lfix'])+
    `<span class="as4sub">Beam</span>`+K(['a3','a3amt'],'as4big'+dim(3))+K(['bsweep','btime'],dim(3).trim())+W(['bpol']));
  const foc=as4Sec('focus','Focus and emitters',K(['focus'],'as4big')+W(['fshape','belly'])+as4EmField(I));
  const tx=as4Sec('tx','Transmission',`<label class="as4txt" title="${esc(as4Tip('text'))}"><span>Text${+I.rand?' (Random is on: alien syllables)':''}</span><input type="text" data-as4t="text" maxlength="${AS4.TEXTMAX}" value="${esc(I.text||'')}" placeholder="Type words to speak" aria-label="Transmission text" spellcheck="false" autocomplete="off"><em>${(I.text||'').length} of ${AS4.TEXTMAX} letters</em></label>`+
    K(['talk','lang','tongue','throat','tseed'])+W(['rand','tsync','tstep']));
  const ab=as4Sec('abd','Abduction',`<button class="smtg as4abd${+I.abd?' on':''}" data-as4b="abd" aria-pressed="${+I.abd?'true':'false'}" title="${esc(as4Tip('abd'))}">${+I.abhold?'Abduct<br><small>press, press again</small>':'Abduct<br><small>hold</small>'}</button>`+K(['abdep','abtime','abwob','abrate','absnap'])+W(['abdir','absync','abnote','abhold','abmw']));
  const fld=as4Sec('field','Field',K(['space','shim','echo','efb'])+W(['enote']));
  const mot=as4Sec('motion','Motion',`<div class="as4srcs">${AS4P.src.map(([k,n])=>as4Src(I,k,n)).join('')}</div>`+K(['w1rate','w1amt','w2rate','w2amt'])+W(['w1sync','w1note','w1shape','w2sync','w2note','w2shape'])+K(['ma','mh','md','ms','mr','mamt']));
  const env=as4Sec('env','Envelope',K(['aa','ah','ad','as','ar']));
  const glob=as4Sec('global','Global',K(['level','morph'])+`<div class="as4ws"><button class="smtg" data-as4b="setb" title="${esc(as4Tip('setb'))}">Set B</button><button class="smtg" data-as4b="ab" title="${esc(as4Tip('ab'))}">A/B</button><button class="smtg" data-as4b="render" title="${esc(as4Tip('render')+' '+as4Eng())}">Render</button></div>`);
  return instShell(t,I,esc(ACEN_NAME),`<div class="as4d0">${as4Pic(I)}</div><div class="as4body">${mode}${reac}${amps}${foc}${tx}${ab}${fld}${mot}${env}${glob}</div>`,'as4d')}
try{if(typeof PRESETS==='object'&&PRESETS.acen){
  fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-as4b^="cfg:"],[data-as4b^="asel:"],[data-as4x]');if(!b)return;const t=curT();if(!t||!as4OK(t.inst))return;const I=t.inst;e.stopImmediatePropagation();pushUndo();
    if(b.dataset.as4x){const[k,id]=b.dataset.as4x.split(':');I[k]=as4Aims(I,k).filter(x=>x!==id).join(',')}
    else{const[k,v]=b.dataset.as4b.split(':');if(k==='cfg')I.config=v;else I.asel=+v}changed(false);renderFx()},true);
  /* the emitter lights: drag (the glass's box read once at the press), arrows when focused */
  fxin.addEventListener('pointerdown',e=>{const d=e.target.closest&&e.target.closest('[data-as4e]');if(!d||e.button!==0)return;const t=curT();if(!t||!as4OK(t.inst))return;
    e.preventDefault();e.stopPropagation();const n=+d.dataset.as4e,sv=d.ownerSVGElement,r=sv.getBoundingClientRect(),sc=120/r.width;pushUndo();if(+t.inst.belly){t.inst.belly=0;changed(false);renderFx();return}
    const mv=ev=>{as4EmSet(t,n,((ev.clientX-r.left)*sc-60)*2,-((ev.clientY-r.top)*sc-60)*2)},up=()=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true)};
    addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true);mv(e)},true);
  fxin.addEventListener('keydown',e=>{const d=e.target.closest&&e.target.closest('[data-as4e]');if(!d)return;const st=e.shiftKey?1:5,D={ArrowLeft:[-st,0],ArrowRight:[st,0],ArrowUp:[0,st],ArrowDown:[0,-st]}[e.key];
    const t=curT();if(!t||!as4OK(t.inst))return;const n=+d.dataset.as4e;if(e.key==='Home'||D){e.preventDefault();e.stopPropagation();pushUndo();const[x,y]=as4EmXY(t.inst,n-1);if(e.key==='Home')as4EmSet(t,n,0,0);else as4EmSet(t,n,x+D[0],y+D[1])}},true);
  /* Motion: drag a source onto a knob */
  fxin.addEventListener('pointerdown',e=>{const s=e.target.closest&&e.target.closest('[data-as4src]');if(!s||e.button!==0)return;const t=curT();if(!t||!as4OK(t.inst))return;e.preventDefault();
    const k=s.dataset.as4src,body=fxin.querySelector('.as4d');if(body)body.classList.add('as4aiming');
    const up=ev=>{removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);if(body)body.classList.remove('as4aiming');if(ev.type!=='pointerup')return;
      const el=document.elementFromPoint(ev.clientX,ev.clientY),kn=el&&el.closest&&el.closest('[data-c^="fx:acen:"]');if(!kn)return;const id=kn.dataset.c.slice(8);if(!as4AimOpts().includes(id)){toast('That knob cannot be aimed at.');return}
      const a=as4Aims(t.inst,k);if(a.includes(id))return;pushUndo();if(a.length>=3)a[2]=id;else a.push(id);t.inst[k]=a.join(',');changed(false);renderFx()};
    addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true)},true);
  fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('select[data-as4a]');if(!s||s.dataset.as4a.includes(':'))return;const t=curT();if(!t||!as4OK(t.inst))return;e.stopImmediatePropagation();
    const k=s.dataset.as4a,a=as4Aims(t.inst,k);if(s.value&&!a.includes(s.value)&&a.length<3){pushUndo();a.push(s.value);t.inst[k]=a.join(',');changed(false)}renderFx()},true);
  /* the letter count follows the text as it is typed */
  fxin.addEventListener('input',e=>{const x=e.target;if(!x.matches||!x.matches('input[data-as4t]'))return;const em=x.parentNode&&x.parentNode.querySelector('em');if(em)em.textContent=x.value.length+' of '+AS4.TEXTMAX+' letters'});
}}catch(e){console.warn('Fortuan 4:2:1 '+ACEN_NAME+' panel',e)}
{const st=document.createElement('style');st.textContent=`.as4d .as4d0{padding:2px 0}.as4d .as4pic{display:block;width:300px;max-width:100%;height:auto}
.as4d .as4body,#fxin .as4d .dfv>div.as4body{display:flex;flex-direction:row;align-items:stretch;gap:0}#fxin .as4d .dfv>div.as4d0{justify-content:center;width:300px;flex:none}
.as4d .as4body>section{flex:none;display:flex;flex-direction:column;padding:0 8px;min-width:0;box-shadow:inset 1px 0 0 color-mix(in srgb,currentColor 14%,transparent)}
.as4d .as4body>section:first-child{box-shadow:none;padding-left:2px}
.as4d .as4h{height:18px;min-height:18px;padding:0 2px;border:0;background:none;text-align:left;font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 76%,transparent);white-space:nowrap;display:block;cursor:pointer}
.as4d .as4h:hover{color:inherit}.as4d .as4h::before{content:'';display:inline-block;width:0;height:0;margin:0 5px 1px 0;border:3.5px solid transparent;border-top:4.5px solid currentColor;border-bottom:0;vertical-align:middle}
.as4d .as4f{padding:0 2px!important}.as4d .as4f>.as4h{writing-mode:vertical-rl;height:auto;min-height:0;flex:1;width:18px;text-align:start;padding:4px 0}
.as4d .as4f>.as4h::before{border:3.5px solid transparent;border-left:4.5px solid currentColor;border-right:0;margin:0 0 5px 0}
.as4d .as4k{display:grid;grid-template-rows:repeat(3,auto);grid-auto-flow:column;grid-auto-columns:max-content;gap:3px 4px;align-content:start}.as4d .as4k>.kn{margin:0!important}
.as4d .as4k>.as4off{opacity:.38}.as4d .as4k>.as4big output{color:#63ccff}.as4d .as4k>.as4mod>span{text-decoration:underline dotted #63ccff;text-underline-offset:3px}
.as4d .as4ws{grid-row:1/-1;display:grid;grid-template-rows:repeat(4,auto);grid-auto-flow:column;grid-auto-columns:minmax(84px,112px);gap:3px 6px;padding-top:2px;align-content:start}
.as4d .as4lab{font-size:10px;color:color-mix(in srgb,currentColor 76%,transparent);white-space:nowrap}
.as4d .as4sub{grid-row:1/-1;writing-mode:vertical-rl;transform:rotate(180deg);font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 76%,transparent);text-align:center;padding:0 1px}
.as4d .as4seg{display:flex;gap:2px}.as4d .as4seg>.smtg{flex:1;height:22px;min-height:22px;font-size:11px;padding:0 4px;margin:0}.as4d .as4dim{opacity:.5}
.as4d .as4sel{display:flex;flex-direction:column;align-items:stretch;gap:1px;font-size:10px;color:color-mix(in srgb,currentColor 76%,transparent);white-space:nowrap;margin:0}
.as4d select{height:22px;font-size:11px;padding:0 4px;width:100%}.as4d .as4ws>.smtg{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}
.as4d .as4mcol{grid-row:1/-1;display:flex;flex-direction:column;gap:4px;width:150px;padding-top:2px}
.as4d .as4modes{display:grid;grid-template-columns:repeat(3,1fr);gap:4px}.as4d .as4modes .smtg{height:26px;font-size:12px;font-weight:600;padding:0 2px;margin:0}
.as4d .as4what{margin:0;font-size:11px;line-height:1.3;white-space:normal;color:color-mix(in srgb,currentColor 88%,transparent)}
.as4d .as4em{grid-row:1/-1;display:flex;flex-direction:column;align-items:center;gap:1px;padding-top:2px;width:132px}
.as4d .as4emf{width:128px;height:128px;touch-action:none;overflow:visible}.as4d .as4g0{fill:color-mix(in srgb,#63ccff 7%,transparent);stroke:color-mix(in srgb,#63ccff 45%,transparent);stroke-width:1}
.as4d .as4g1{fill:none;stroke:color-mix(in srgb,currentColor 16%,transparent);stroke-width:.6}.as4d .as4gt{font-size:7px;fill:color-mix(in srgb,currentColor 62%,transparent)}
.as4d .as4dot{stroke:#06080d;stroke-width:1.2;cursor:grab}.as4d .as4dot:focus{outline:none;stroke:#fff;stroke-width:2}.as4d .as4em.bel .as4dot{opacity:.55}
.as4d .as4note,.as4d .as4none{font-size:10px;color:color-mix(in srgb,currentColor 70%,transparent);text-align:center}
.as4d .as4txt{grid-row:1/-1;display:flex;flex-direction:column;gap:2px;font-size:10px;color:color-mix(in srgb,currentColor 76%,transparent);width:180px;padding-top:2px}
.as4d .as4txt input{height:24px;font-size:12px;padding:0 6px;width:100%;box-sizing:border-box}.as4d .as4txt em{font-style:normal;font-size:10px}
.as4d .as4abd{grid-row:1/-1;align-self:start;width:80px;height:56px;font-size:12px;font-weight:600;margin:2px 0 0;touch-action:none;line-height:1.2}.as4d .as4abd small{font-weight:400;font-size:10px}
.as4d .as4srcs{grid-row:1/-1;display:flex;flex-direction:column;gap:5px;width:150px;padding-top:2px}.as4d .as4srcw{display:flex;flex-direction:column;gap:2px}
.as4d .as4src{height:22px;font-size:11px;margin:0;cursor:grab;touch-action:none}.as4d .as4tags{display:flex;flex-wrap:wrap;gap:2px}
.as4d .as4tag{height:18px;font-size:10px;padding:0 5px;border-radius:9px;border:1px solid #63ccff;background:none;color:inherit;cursor:pointer}
.as4d.as4aiming [data-c^="fx:acen:"]{outline:1px dashed #63ccff;outline-offset:1px;border-radius:4px}
/* the frame's preset bar floats over the top right corner: the last column starts below it */
.as4d [data-as4sec="global"] .as4ws{padding-top:32px}
.as4d .smtg.on{background:#63ccff;color:#04121c;border-color:#63ccff}`;document.head.appendChild(st)}
/* ===== end task AS4 C2 ===== */
