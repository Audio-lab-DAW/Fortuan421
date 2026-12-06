/* ===== task QS3 Q2: Quasar's panel. Fate first (big: what a note does, with one plain line saying what the chosen Fate does),
   Event and One-shot or Gate beside it, then the voice, the five generators (each starts with its level), then the hole: the Black
   Hole effect's sections as BH4 lays them out (BH4P.sec, BH4P.tip, BH4P.syn, folded the first time as BH4P.fold0), each one
   folding on its own, and last the global row: Level, Morph, Set B, A/B, Real scale with Solar masses and its read-out, Render.
   Every knob and switch has a tooltip that says what it is in a real black hole and what you hear. A note picker shows only when
   its Sync is not Free. Built only when the panel renders (nothing per frame). Folds: UI.qsFold (id -> open). ===== */
const QSP={
  fate:{Collapse:'Collapse: the note sounds and falls into the hole in the Horizon time, however long you hold the key.',
    Orbit:'Orbit: the note circles the hole fast while the key is held; when you let go it falls in.',
    Merge:'Merge: two holes spiral in during Spiral time, merge at the note\'s pitch and ring down.',
    Flyby:'Flyby: the note swings past the hole and escapes: pitch and level dip and bend back, a slingshot. One octave is the deepest dip a real flyby can come back from.',
    Drone:'Drone: the note sounds freely until you let go, then lingers (Freeze).',
    Event:'Event: every note plays the chosen Event once, a one-shot gesture from a real process.'},
  ev:{'Merge':'Merge: the Binary chirp, then the Ring, then silence. A riser and an impact.',
    'Tidal disruption':'Tidal disruption: a star is torn apart. A bright burst, then a long glow that fades as time to the power -5/3; the pitch sinks with the glow.',
    'Flare':'Flare: a hot spot lights up and circles a few times before it falls in. A rising, pulsing sweep.',
    'Jet':'Jet: a narrow beam shot out along the axis. A hard, bright burst upward. Tilt 0 points the beam at you; from the side you hear both beams sink.',
    'Evaporation':'Evaporation: a tiny hole radiates faster and faster and ends in a flash. Pitch and brightness run away upward and pop. The hole is gone after the flash: nothing rings.'},
  tip:{voices:'Voices: how many notes can sound at once. The oldest fades out when you play more.',
    glide:'Glide: how long a new note slides from the last pitch.',tune:'Tune: moves every pitch in semitones (ignored with Real scale on).',fine:'Fine: moves every pitch in cents.',
    bin:'Binary: two black holes circling each other and spiralling in. The rising chirp before the merge; off at -90 dB.',
    btime:'Spiral time: how long the last stretch of the inspiral takes. Longer is a slower climb up to the merge.',
    bsync:'Spiral sync: the spiral time free in seconds or locked to the beat.',bnote:'Spiral note: the spiral time as a note length.',
    bratio:'Ratio: the smaller hole\'s mass against the bigger one. Unequal masses add two weaker tones, an octave below and a fifth above.',
    bstart:'Start: how far below the note the chirp starts, in octaves. More is a longer rise from the deep.',
    becc:'Eccentric: an oval orbit instead of a circle. The tone pulses once a turn, with bright bursts at the closest pass.',
    btilt:'Tilt: the angle you see the orbit from. Sets the balance of the two wave polarisations, heard as left and right.',
    bharm:'Harmonics: the higher wave modes of the orbit (20 % is their real strength). Brighter, richer chirp.',
    bwave:'Wave: the chirp\'s tone, from a pure sine to a bright, buzzy wave.',
    bcurve:'Curve: 0 % is the real law, where the pitch hardly moves until the very end; 100 % is an even climb in octaves.',
    rng:'Ring: the new hole rings like a struck bell (the ringdown). A pluck, a bell or a kick; off at -90 dB.',
    rspin:'Hole spin: a faster-spinning hole rings longer and its tones sit closer to a bell; a slow one is a dry knock.',
    rmodes:'Modes: how many of the hole\'s ringing tones sound, at their real ratios.',
    rover:'Overtones: the fast-dying tones right after the merge. A short broad knock just under the note.',
    rstrike:'Strike: how hard the hole is hit. Louder and a harder start.',rlen:'Length: the ring time against the real one (100 %). Shorter is a click, longer a bell.',
    drn:'Drone: pressure waves through the hot gas around the Perseus cluster\'s black hole, a real B flat far below hearing. A deep, eerie moan; off at -90 dB.',
    dripple:'Ripples: how many of the slow pressure waves stack up. More is denser and richer.',
    dscan:'Scan: the speed of the radar-like sweep NASA used to read the waves out. A slow filter and pan rotation.',
    dmoan:'Moan: a wandering, vowel-like resonance in the drone.',dcav:'Cavities: the bubbles the black hole has blown into the gas; the scan crosses four each turn. Dips in level, always at the same places.',
    doct:'Octave: moves the drone up or down by whole octaves.',
    dsk:'Disk: hot gas orbiting the hole, faster closer in. Kepler noise that flickers; off at -90 dB.',
    din:'Inner edge: where the disk starts, in radii of the last stable orbit. The highest pitch is the note.',
    dout:'Outer edge: where the disk ends. Further out is lower and slower.',dheat:'Heat: the inside of the disk is hotter. Louder and brighter toward the top.',
    dflick:'Flicker: the slow pulsing real disks show (quasi-periodic oscillations).',dfrate:'Flicker rate: how fast the disk pulses.',
    dfifth:'Fifth: a pure fifth measured in real black holes (300 and 450 Hz in one of them); why is not yet known. Two low tones under the note.',
    dspots:'Hot spots: bright knots circling in the disk; seen from the side (Tilt) they sweep further and sound brighter. Each one is a pulsing tone.',
    dvisc:'Viscosity: how sticky the gas is. Low is a smooth hiss, high rough turbulence.',
    mat:'Matter: ordinary sound falling into the hole, a wavetable oscillator. Off at -90 dB.',mtab:'Table: the wavetable the oscillator reads.',
    mpos:'Position: where in the wavetable it reads. The tone changes as it moves.',mwarp:'Warp: bends the wave\'s shape. Brighter and harder.',
    msub:'Sub: a sine an octave below the note.',mnoise:'Noise: white noise added to the matter.',
    mcut:'Cutoff: the filter on the matter. Lower is darker.',mres:'Resonance: the filter rings at its cutoff.',
    real:'Real scale: pitches and times come from Solar masses by the real formulas, raised into hearing by whole octaves, as NASA does. Tune is ignored.',
    msun:'Solar masses: the hole\'s real mass. A heavier hole rings lower and slower, so it is raised by more octaves.',
    shot:'One-shot: the whole sound plays whatever the key length. Gate: letting go of the key ends it.',
    level:'Level: Quasar\'s output level.',morph:'Morph: moves every knob from its value toward state B. Automate it or put it on a macro.',
    mix:'Mix: how much of the hole\'s sections you hear against the generators as they are.',
    setb:'Set B: store the knobs as they are now as state B. Morph moves toward it.',ab:'A/B: jump between the knobs as they are (A) and state B.',
    render:'Render: 421Thalamus plays this one-shot once (middle C) and puts it on a new audio track under Quasar, at the play cursor.',
    hear:'Preview: hold to hear middle C through 421Thalamus. With One-shot the whole sound plays.'},
  /* with the Fate Event the Binary's path knobs shape the Event (docs/quasar-dsp.md 8.1): they stay live and say so */
  evk:{btime:'With an Event: the Event\'s length.',bstart:'With an Event: how many octaves the pitch travels (Flare, Jet, Evaporation).',
    bcurve:'With an Event: from the real law to an even climb (Evaporation).',btilt:'With an Event: the angle you see it from (Flare, Jet).'},
  /* the Binary's own sync: which knob it replaces and its note picker */
  syn:{bsync:['btime','bnote']}};
function qsTip(k){return QSP.tip[k]||(typeof BH4P==='object'&&BH4P.tip[k])||''}
/* a section is open unless folded; the hole's sections start folded as the effect's do (BH4P.fold0), the generators open */
function qsOpen(id){const F=UI.qsFold||{};if(id in F)return F[id]!==false;if(id==='hole')return false;return!(id[0]==='h'&&typeof BH4P==='object'&&BH4P.fold0.includes(id.slice(1)))}
function qsSyn(){return Object.assign({},QSP.syn,typeof BH4P==='object'?BH4P.syn:{})}
/* a knob with its plain tooltip, dimmed when a Sync replaces it by a note */
function qsK(I,k,cls){let h=qsKn(I,k);if(!h)return'';const ev=I.fate==='Event'&&QSP.evk[k],tp=qsTip(k)+(ev?' '+QSP.evk[k]:'');if(ev)cls=(cls||'')+' qsevk';if(tp)h=h.replace(/title="[^"]*"/,'title="'+esc(tp+' Drag up or down, shift for fine, double-click to reset.')+'"');
  const sy=Object.entries(qsSyn()).find(([s,[kn]])=>kn===k);if(sy&&String(I[sy[0]]||'Free')!=='Free')cls=(cls||'')+' qsoff';return cls?h.replace('class="kn"','class="kn '+cls.trim()+'"'):h}
function qsS(I,k){const sy=Object.entries(qsSyn()).find(([s,[,nt]])=>nt===k);if(sy&&String(I[sy[0]]||'Free')==='Free')return'';
  let h=qsSw(I,k);const tp=qsTip(k);if(tp)h=h.startsWith('<button')?h.replace(/title="[^"]*"/,'title="'+esc(tp)+'"'):h.replace('<label ','<label title="'+esc(tp)+'" ');return h}
function qsSec(id,name,inner,lvl){const o=qsOpen(id);return`<section class="qssec${o?'':' qsf'}${lvl?' qslv':''}" data-qsec="${id}"><button class="qsh" data-qsb="fold:${id}" aria-expanded="${o}" title="${o?'Fold ':'Open '}${esc(name)}">${esc(name)}</button>${o?`<div class="qsk">${inner}</div>`:''}</section>`}
function qsPanel(t,I){const fl=I.fate||'Merge',ev=I.event||'Merge';
  const fate=`<section class="qsfate" aria-label="Fate: what a note does"><span class="qsh0">Fate: what a note does</span><div class="qsfg" role="group" aria-label="Fate">${QS.fates.map(f=>`<button class="smtg${fl===f?' on':''}" data-qsb="fate:${f}" aria-pressed="${fl===f}" title="${esc(QSP.fate[f])}">${f}</button>`).join('')}</div>
<p class="qswhat">${esc(fl==='Event'?QSP.ev[ev]||QSP.fate.Event:QSP.fate[fl])}</p><div class="qsrow"><label class="qssel qsev${fl==='Event'?' on':''}" title="${esc(QSP.ev[ev]||'')}"><span>Event</span><select data-qss="event" aria-label="Event">${QS.events.map(x=>`<option${x===ev?' selected':''}>${esc(x)}</option>`).join('')}</select></label>
<button class="smtg qsshot${+I.shot?' on':''}" data-qsb="shot" aria-pressed="${!!+I.shot}" title="${esc(QSP.tip.shot)}">${+I.shot?'One-shot':'Gate'}</button></div></section>`;
  const voice=qsSec('voice','Voice',['voices','glide','tune','fine'].map(k=>qsK(I,k)).join(''));
  const gens=QS.gen.map(([n,lv,ks,cs])=>qsSec('g'+lv,n,qsK(I,lv,'qslev')+ks.map(k=>qsK(I,k)).join('')+(cs.length?`<div class="qssw">${cs.map(k=>qsS(I,k)).join('')}</div>`:''),1)).join('');
  const HS=(typeof BH4P==='object'?BH4P.sec:QS.hole.map(([n,k,c])=>[n,k,c])).map(([n,ks,cs])=>[n,ks.filter(k=>!QS.skip.has(k)),cs.filter(k=>!QS.skip.has(k))]);
  const ho=qsOpen('hole'),hole=`<section class="qssec qshole${ho?' on':' qsf'}" data-qsec="hole"><button class="qsh" data-qsb="fold:hole" aria-expanded="${ho}" title="${ho?'Fold':'Open'} the hole: the Black Hole effect's sections, played by the note">The hole</button></section>`+
    (ho?HS.map(([n,ks,cs])=>qsSec('h'+n,n,ks.map(k=>qsK(I,k)).join('')+(cs.length?`<div class="qssw">${cs.map(k=>qsS(I,k)).join('')}</div>`:''))).join(''):'');
  const glob=`<section class="qssec qsglob" data-qsec="glob"><span class="qsh0">Quasar</span><div class="qsk">${['level','morph','mix'].map(k=>qsK(I,k)).join('')}
<div class="qssw"><button class="smtg" data-qsb="setb" title="${esc(QSP.tip.setb)}">Set B</button><button class="smtg" data-qsb="ab" title="${esc(QSP.tip.ab)}">A/B</button><button class="smtg qsrend" data-qsb="render" title="${esc(QSP.tip.render)}">Render</button><button class="smtg qshear" data-qsb="hear" title="${esc(QSP.tip.hear)}" aria-label="Preview: hold to hear middle C">Preview</button></div>
<div class="qsscale">${qsK(I,'msun')}<button class="smtg${+I.real?' on':''}" data-qsb="real" aria-pressed="${!!+I.real}" title="${esc(QSP.tip.real)}">Real scale</button><span class="qsro" title="${esc(QSP.tip.real)}">${+I.real?esc(qsRealTxt(I,qsRepK(t))+(qsSpTxt(I,qsRepK(t,14))?', '+qsSpTxt(I,qsRepK(t,14)):'')):'off: Tune sets the pitch'}</span></div></div></section>`;
  return qsGrp(instShell(t,I,'Quasar',`<div class="qsd0">${typeof qsvHtml==='function'?qsvHtml(t,I):qsPic(I)}</div><div class="qsbody">${fate}${voice}${gens}${hole}${glob}</div>`,'qsd'),I)}
/* the engine's own Real scale octaves for a track, when 421Thalamus reported in the last few seconds (else undefined) */
function qsRepK(t,i){try{const s=typeof QSV==='object'&&QSV.st.get(String(t.id));if(s&&qsNative()&&performance.now()-s.at<5000)return s.v[i??7]}catch(e){}return undefined}
/* ===== Q4: Render and the preview key. Render: 421Thalamus renders a one-track copy of this Quasar (the instrument only, no
   devices, fader at 0 dB) playing middle C at beat 0 (npBxRender, as Bounce does), held for a moment as One-shot or Spiral time
   + 1 s as Gate, with Spiral time + 4 s of tail; the silence below -90 dB at the end is cut and the sample goes on a new audio
   track right under Quasar at the play cursor's beat, as a bounce does (Quasar stays as it is). The preview key plays middle C
   on 421Thalamus while it is held (the same path as a key on the keyboard). */
const QSR={busy:false,n:0,last:null,hear:null};
function qsHoldS(I){const ts=Math.max(.05,+I.btime||.8);return +I.shot?.25:ts+1}
function qsTrim(buf,db){const th=Math.pow(10,(db||-90)/20);let e=0;for(let c=0;c<buf.numberOfChannels;c++){const d=buf.getChannelData(c);for(let i=d.length-1;i>=e;i--)if(Math.abs(d[i])>th){e=i+1;break}}
  const n=Math.max(1,e),o=new AudioBuffer({numberOfChannels:buf.numberOfChannels,length:n,sampleRate:buf.sampleRate});for(let c=0;c<buf.numberOfChannels;c++)o.copyToChannel(buf.getChannelData(c).subarray(0,n),c);return o}
async function qsRender(t){const I=t&&t.inst;if(!qsOK(I))return false;
  if(!qsNative()||typeof npBxRender!=='function'){try{toast('Quasar plays in 421Thalamus only, so Render needs it on (View > Play Through 421Thalamus).')}catch(e){}return false}
  if(QSR.busy||(typeof NBX==='object'&&NBX.busy)){try{toast('Quasar: 421Thalamus is still rendering.')}catch(e){}return false}
  QSR.busy=true;try{const spb=60/S.bpm,hold=qsHoldS(I),Lb=hold/spb,tail=Math.max(.05,+I.btime||.8)+4,sr=typeof ctx==='object'&&ctx?ctx.sampleRate:48000;
    try{toast('Quasar: rendering the one-shot in 421Thalamus…')}catch(e){}
    const x=Object.assign({},t,{clips:[mkClip({start:0,len:Lb,name:'Quasar',notes:[{p:60,s:0,l:Lb,v:.85}]})],fx:[],vol:1,pan:0,mute:false,solo:false});
    const raw=await npBxRender(x,0,Lb,tail,sr),buf=qsTrim(raw,-90);if(buf.length<=1)throw new Error('the render came back silent');
    const id=addBuf(buf);try{pushUndo()}catch(e){}const fl=I.fate==='Event'?(I.event||'Merge'):(I.fate||'Merge'),nm='Quasar '+fl.toLowerCase(),at=Math.max(0,Math.floor(+pos||0));
    const nt=mkTrack('audio',null,nm,t.color);nt.clips.push(mkClip({start:at,len:buf.duration/spb,name:nm,buf:id,dur:buf.duration,gain:0,fi:0,fo:0}));
    S.tracks.splice(S.tracks.indexOf(t)+1,0,nt);changed(true);QSR.n++;QSR.last={id:nt.id,frames:buf.length,raw:raw.length,hold,tail};
    try{toast('Quasar rendered: '+buf.duration.toFixed(2)+' s on the new track '+nm+'.',{track:nt.id})}catch(e){}return nt}
  catch(e){console.warn('Quasar render',e);try{toast('Quasar could not render: '+((e&&e.message)||'no answer from 421Thalamus')+'.')}catch(x){}return false}
  finally{QSR.busy=false}}
function qsHearOn(t){if(!qsOK(t&&t.inst))return;qsHearOff();if(!qsNative()){qsWebNote();return}try{QSR.hear=voiceOn(t,60,.85)}catch(e){QSR.hear=null}}
function qsHearOff(){const h=QSR.hear;QSR.hear=null;try{if(h&&h.off)h.off()}catch(e){}}
{const fx=document.getElementById('fxin');if(fx){fx.addEventListener('pointerdown',e=>{const b=e.target.closest&&e.target.closest('[data-qsb="hear"]');if(!b||e.button)return;const t=curT();if(!t||!qsOK(t.inst))return;e.preventDefault();qsHearOn(t);b.classList.add('on')});
  const up=()=>{if(!QSR.hear)return;qsHearOff();const b=document.querySelector('#fxin [data-qsb="hear"].on');if(b)b.classList.remove('on')};addEventListener('pointerup',up);addEventListener('pointercancel',up);addEventListener('blur',up)}}
{const st=document.createElement('style');st.textContent=`.qsd .qsd0{padding:2px 0}.qsd .qspic{display:block;width:320px;max-width:100%;height:auto}
.qsd .qsbody,#fxin .qsd .dfv>div.qsbody{display:flex;flex-direction:row;align-items:stretch;gap:0}#fxin .qsd .dfv>div.qsd0{justify-content:center;width:320px;flex:none}
.qsd .qsbody>section{flex:none;display:flex;flex-direction:column;padding:0 8px;min-width:0;box-shadow:inset 1px 0 0 color-mix(in srgb,currentColor 14%,transparent)}
.qsd .qsbody>section:first-child{box-shadow:none;padding-left:2px}
.qsd .qsh,.qsd .qsh0{height:18px;min-height:18px;padding:0 2px;border:0;background:none;text-align:left;font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 74%,transparent);white-space:nowrap;display:block}
.qsd .qsh{cursor:pointer}.qsd .qsh:hover{color:inherit}.qsd .qsglob>.qsh0,.qsd .qsfate>.qsh0{color:#e8a255}
.qsd .qsh::before{content:'';display:inline-block;width:0;height:0;margin:0 5px 1px 0;border:3.5px solid transparent;border-top:4.5px solid currentColor;border-bottom:0;vertical-align:middle}
.qsd .qsf{padding:0 2px!important}.qsd .qsf>.qsh{writing-mode:vertical-rl;height:auto;min-height:0;flex:1;width:18px;text-align:start;padding:4px 0}
.qsd .qsf>.qsh::before{border:3.5px solid transparent;border-left:4.5px solid currentColor;border-right:0;margin:0 0 5px 0}
.qsd .qshole{padding:0 2px!important}.qsd .qshole>.qsh{writing-mode:vertical-rl;height:auto;min-height:0;flex:1;width:18px;text-align:start;padding:4px 0}
.qsd .qshole.on>.qsh{color:#e8a255}.qsd .qshole.on>.qsh::before{border:3.5px solid transparent;border-top:4.5px solid currentColor;border-bottom:0;margin:0 0 5px 0}
/* the frame's preset bar floats over the top right corner: the last column starts below it */
.qsd .qsscale{grid-row:1/-1;display:flex;flex-direction:column;align-items:center;gap:4px;padding-top:34px;width:112px}.qsd .qsscale>.smtg{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}.qsd .qsscale>.qsro{text-align:center}
.qsd .qsk{display:grid;grid-template-rows:repeat(3,auto);grid-auto-flow:column;grid-auto-columns:max-content;gap:3px 4px;align-content:start}
.qsd .qsk>.kn{margin:0!important}.qsd .qsk>.qsoff{opacity:.38}.qsd .qsk>.qsevk>label,.qsd .qsk>.qsevk span{color:#e8a255}.qsd .qsk>.qslev output{color:#e8a255}
.qsd .qssw{grid-row:1/-1;display:grid;grid-template-rows:repeat(4,auto);grid-auto-flow:column;grid-auto-columns:minmax(84px,112px);gap:3px 6px;padding-top:2px;align-content:start}
.qsd .qssel{display:flex;flex-direction:column;align-items:stretch;gap:1px;font-size:10px;color:color-mix(in srgb,currentColor 74%,transparent);white-space:nowrap;margin:0}
.qsd select{height:22px;font-size:11px;padding:0 4px;width:100%;color:#dcdee6}.qsd select option{color:initial}
.qsd .qssw>.smtg{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}
.qsd .qsro{font-size:11px;line-height:1.25;color:inherit;max-width:112px;white-space:normal}
.qsd .qsfate{width:236px;gap:4px}.qsd .qsfg{display:grid;grid-template-columns:repeat(3,1fr);gap:4px}
.qsd .qsfg .smtg{height:30px;font-size:13px;font-weight:600;padding:0 4px;margin:0}
.qsd .qswhat{margin:0;font-size:11.5px;line-height:1.3;min-height:30px;color:color-mix(in srgb,currentColor 88%,transparent);white-space:normal}
.qsd .qsrow{display:flex;align-items:flex-end;gap:6px}.qsd .qsev{flex:1}.qsd .qsev.on span{color:#e8a255}.qsd .qsshot{height:22px;font-size:11px;min-width:76px;margin:0}
.qsd .smtg.on{background:#e8a255;color:#140a02;border-color:#e8a255}.qsd .qsrend{border-color:#e8a255}`;document.head.appendChild(st)}
/* ===== end task QS3 Q2 ===== */
