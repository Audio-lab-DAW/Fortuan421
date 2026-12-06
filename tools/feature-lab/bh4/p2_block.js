/* ===== task BH4 P2: Black Hole's panel. The display on the left, then the global row (Listen, Mix, Level, Morph, Set B, A/B),
   then the contract's sections (Mass, Horizon, Freeze, Redshift, Tidal, Spin, Disk, Photon ring, Hawking, Orbit, Space), each a
   column of knobs with its switches beside them. Every section folds to a thin strip (click its name); the folds are kept in
   UI.bhFold for all Black Holes. A note picker shows only when its Sync is not Free; Grid only when Trigger uses the grid.
   Tooltips say what each knob does in black hole terms and in sound terms. Runs only when the frame lays the device out
   (dv4): nothing per frame. ===== */
const BH4P={
  sec:[['Mass',['mass','depth','sense','hold','tex'],[]],
    ['Horizon',['hor','plunge','edge'],['hsync','hnote','trig','gsync','gnote','pol']],
    ['Freeze',['hang','linger'],[]],
    ['Redshift',['shift','bend','dim','dilate'],['blue']],
    ['Tidal',['tilt','tstr','smear','tear'],[]],
    ['Spin',['spin','srate','kepler','dopp','swid'],['ssync','snote','sdir']],
    ['Disk',['grain','heat','turb'],['q']],
    ['Photon ring',['ring','orbits','pgap','pfade','glow'],[]],
    ['Hawking',['hawk','htemp','hdel'],['hdsync','hdnote','hout']],
    ['Orbit',['cap','oper','odec','insp'],['osync','onote']],
    ['Space',['sp','curve','exp','pdel','lo','hi','res','drift','drate','loop'],['place','pdsync','pdnote','shold','smute']]],
  glob:[['mix','level','morph'],['listen']],
  /* folded the first time (the user opens what he needs; the choice is kept) */
  fold0:['Disk','Photon ring','Hawking','Orbit','Space'],
  short:{hsync:'Sync',hnote:'Note',trig:'Trigger',gsync:'Grid sync',gnote:'Grid',pol:'Polarity',blue:'Blueshift',ssync:'Sync',snote:'Note',sdir:'Direction',q:'Quality',
    hdsync:'Delay sync',hdnote:'Delay note',hout:'To output 2',osync:'Sync',onote:'Note',place:'Place',pdsync:'Delay sync',pdnote:'Delay note',shold:'Hold',smute:'Mute',listen:'Listen'},
  /* which knob a sync switch replaces with a note, and its note picker */
  syn:{hsync:['hor','hnote'],ssync:['srate','snote'],hdsync:['hdel','hdnote'],osync:['oper','onote'],pdsync:['pdel','pdnote']},
  tip:{mass:'Mass: how strong the pull is. More mass swallows tails sooner and harder; at 0 nothing falls in.',
    depth:'Depth: how deep the hole is. How far a swallowed sound drops in level; -90 dB is gone completely.',
    sense:'Sense: how close to the edge a band must come before it falls. In sound terms, the level drop below the attack that counts as a tail.',
    hold:'Stable orbit: how long a sound may circle safely before the fall starts. Keeps the start of every note untouched for this long.',
    tex:'Texture: how much of the tail is taken band by band (crisp, grainy) rather than all at once (smooth).',
    hsync:'Sync: the horizon time free in ms or locked to the beat (a note, dotted or triplet).',hnote:'Note: the horizon time as a note length.',
    hor:'Horizon: where no light comes back. How long a tail lives after the attack before it is gone.',
    plunge:'Plunge: how steep the fall over the horizon is. Low is a gentle fade, high a sudden cut.',
    edge:'Edge: how sharp the horizon is. Soft lets a little of the tail leak past; hard cuts it clean.',
    trig:'Trigger: what starts each fall. Onsets follows the attacks in the sound, Grid the beat, Sidechain another track, Both onsets and grid.',
    gnote:'Grid: the note length of the beat grid that starts each fall.',gsync:'Grid sync: straight, dotted or triplet grid.',
    pol:'Polarity: Black hole swallows the tail; White hole does the reverse, the tail comes out and the attack is held back.',
    hang:'Hang: frozen light at the horizon. Keeps a faint copy of the swallowed sound hanging at this level; -90 dB is off.',
    linger:'Linger: how long the frozen copy hangs before it fades.',
    shift:'Redshift: how far the pitch of the dying tail sinks, in semitones.',bend:'Bend: how the redshift sinks over time; below 1 it drops early, above 1 it drops late.',
    dim:'Dim: light loses energy as it climbs out. The tail gets darker (less treble) as it falls.',
    dilate:'Dilate: time slows near the hole. The falling tail is stretched and slowed down.',
    blue:'Blueshift: the pitch rises instead of sinking, as light falling inward would.',
    tilt:'Tilt: tides pull lows and highs apart. Positive swallows the lows first, negative the highs first.',
    tstr:'Stretch: how far apart in time the bands fall, in octaves of spread.',smear:'Smear: tidal smearing. The tail is blurred into a wash as it falls.',
    tear:'Tear: spaghettification. The falling sound is torn into stringy, broken pieces.',
    spin:'Spin: how fast the hole turns. The falling tail is swirled around the stereo field.',srate:'Rate: how fast the swirl turns.',
    ssync:'Sync: the swirl rate free in Hz or locked to the beat.',snote:'Note: the swirl rate as a note length.',
    kepler:'Kepler: inner orbits are faster. High bands swirl faster than low ones.',dopp:'Doppler: the side coming toward you is brighter and higher; the side going away darker and lower.',
    swid:'Width: how wide the swirl spreads across left and right.',sdir:'Direction: which way the disk turns, left, right or both ways.',
    grain:'Grain: how many rings the disk is cut into. More bands follow the sound more closely; fewer sound coarser.',
    heat:'Heat: the disk glows. Adds warm saturation to the falling tail.',turb:'Turbulence: restless gas. Small random wobbles in level and pitch of each band.',
    q:'Quality: Live is light on the computer; Deep is finer, for mixing and export.',
    ring:'Ring: the photon ring. Light that circles once and comes back: an echo of the attack, louder or softer.',
    orbits:'Orbits: how many times the light circles. More copies of the attack, each fainter.',pgap:'Gap: the time between one circle and the next.',
    pfade:'Fade: how much fainter each circle comes back.',glow:'Glow: the ring blurs into a shimmer instead of clear copies.',
    hawk:'Radiation: Hawking radiation. A faint hiss and shimmer that leaks out of what was swallowed; -90 dB is off.',
    htemp:'Temperature: a hotter hole radiates brighter, higher noise; a cold one dark and low.',hdel:'Delay: how long after the swallow the radiation comes out.',
    hdsync:'Delay sync: the radiation delay free in ms or locked to the beat.',hdnote:'Delay note: the radiation delay as a note length.',
    hout:'To output 2: the radiation goes to the second output instead of the main one, to mix it on its own track.',
    cap:'Capture: some sound is caught in orbit instead of falling. It comes back around again and again.',oper:'Period: how long one orbit takes, the time between the returns.',
    osync:'Sync: the orbit period free in ms or locked to the beat.',onote:'Note: the orbit period as a note length.',
    odec:'Decay: how much quieter the caught sound gets on each turn.',insp:'Inspiral: each orbit gets shorter and faster, spiralling in, until it falls.',
    sp:'Space: how much of the hole\'s space you hear (a reverb, wet amount).',place:'Place: the space before the hole, after it, or only on the Hawking radiation.',
    curve:'Curve: the shape of the space\'s decay, bending fast or slow.',exp:'Expanse: how big the space is.',
    pdel:'Light delay: how long the light takes to reach the space (pre-delay).',pdsync:'Delay sync: the light delay free in ms or locked to the beat.',pdnote:'Delay note: the light delay as a note length.',
    lo:'Low: the lows of the space, up or down.',hi:'High: the highs of the space, up or down.',res:'Resonance: the space rings at its own pitches.',
    drift:'Drift: the space slowly wanders, a gentle chorus in the tail.',drate:'Drift rate: how fast the space wanders.',
    loop:'Loop: how much of the space feeds back into itself; 100 % is infinite, it never ends.',
    shold:'Hold: freezes the space as it is now, forever.',smute:'Mute: stops new sound entering the space, the tail rings out.',
    listen:'Listen: hear everything, only what stays outside (Kept), or only what the hole swallows (Swallowed).',
    mix:'Mix: how much of the black hole you hear against the dry sound.',level:'Level: the output level after the hole.',
    morph:'Morph: moves every knob from its value to state B. Automate it or put it on a macro.',
    setb:'Set B: store the knobs as they are now as state B. Morph moves toward it.',ab:'A/B: jump between the knobs as they are (A) and state B.'}};
function bhOfD(D){try{const t=curT();return t&&D&&D.dataset.d==='fx'?(t.fx||[]).find(q=>q.id===D.dataset.id):null}catch(e){return null}}
function bhFolded(n){const F=UI.bhFold;return F&&typeof F==='object'?!!F[n]:BH4P.fold0.includes(n)}
function bhFoldSet(n,v){if(!UI.bhFold||typeof UI.bhFold!=='object'){UI.bhFold={};for(const s of BH4P.sec)UI.bhFold[s[0]]=BH4P.fold0.includes(s[0])}UI.bhFold[n]=!!v;try{saveUI()}catch(e){}}
/* which pickers and knobs show for the switches as they are now (no layout reads) */
function bhVis(D,f){const p=f.p||{},q=k=>D.querySelector('.bhsecs [data-bk="'+k+'"]');
  for(const sy in BH4P.syn){const[kn,nt]=BH4P.syn[sy],free=String(p[sy]||'Free')==='Free',a=q(kn),b=q(nt);if(a)a.classList.toggle('bhoff',!free);if(b)b.hidden=free}
  const gr=p.trig==='Grid'||p.trig==='Both';for(const k of['gnote','gsync']){const e=q(k);if(e)e.hidden=!gr}}
function bhArrange(D){const f=bhOfD(D);if(!f||f.type!=='bhole')return;const B=D.querySelector(':scope>.devb'),S0=B&&B.querySelector(':scope>.dfs');if(!B||!S0)return;
  D.classList.add('bhdev');const D0=FXDEF.bhole,TIP=BH4P.tip;
  let host=S0.querySelector(':scope>.bhsecs');if(host)host.remove();host=document.createElement('div');host.className='bhsecs';
  /* every control becomes a knob (the frame makes some of them bars), with its plain tooltip */
  const all={};for(const el of [...S0.querySelectorAll('[data-c]')].filter(e=>/^fx:/.test(e.dataset.c))){const k=el.dataset.c.split(':').pop(),d=D0.p[k];if(!d)continue;let n=el;
    if(!el.classList.contains('kn')){const w=document.createElement('div');w.innerHTML=ctl('kn','fx:'+f.id+':'+k,D0.lab[k]||k,specD(d),()=>f.p[k]??d[2],v=>{f.p[k]=v;changed(false)});n=w.firstElementChild;if(!n)continue;el.replaceWith(n)}
    n.dataset.bk=k;if(TIP[k])n.title=TIP[k]+' Drag up or down, shift for fine, double-click to reset.';all[k]=n}
  const sel={};for(const s of S0.querySelectorAll('select[data-x],input[data-x],button[data-nact]')){const k=s.dataset.x||s.dataset.nact,lab=s.tagName==='BUTTON'?s:(s.closest('label')||s);
    lab.dataset.bk=k;if(TIP[k])lab.title=TIP[k];const sh=BH4P.short[k];if(sh&&lab!==s)for(const t of lab.childNodes)if(t.nodeType===3&&t.textContent.trim()){t.textContent=t.textContent.replace(t.textContent.trim(),sh);break}
    sel[k]=lab}
  const col=(name,kn,sw,fold)=>{const c=document.createElement('section');c.className='bhs';c.dataset.s=name;if(fold)c.classList.add('bhf');
    const h=document.createElement('button');h.type='button';h.className='bhh';h.textContent=name;h.setAttribute('aria-expanded',!fold);h.title=(fold?'Open ':'Fold ')+name;c.append(h);
    const g=document.createElement('div');g.className='bhk';for(const k of kn)if(all[k])g.append(all[k]);
    if(sw.length){const st=document.createElement('div');st.className='bhsw';for(const k of sw)if(sel[k])st.append(sel[k]);g.append(st)}
    c.append(g);return c};
  const gl=col('Black Hole',BH4P.glob[0],BH4P.glob[1].concat(['setb','ab']),false);gl.classList.add('bhglob');gl.querySelector('.bhh').disabled=true;gl.querySelector('.bhh').removeAttribute('title');host.append(gl);
  for(const[n,kn,sw]of BH4P.sec)host.append(col(n,kn,sw,bhFolded(n)));
  S0.append(host);bhVis(D,f);
  for(const x of S0.querySelectorAll('.fxs,.ndtb,.dfc,.pg-hb,.pg-lv,.pg-env'))if(!x.querySelector('[data-c],select,input,button'))x.remove()}
try{const _dv4BH=dv4;dv4=function(D){let bh=false;try{const f=bhOfD(D);if(f&&f.type==='bhole'){bh=true;const B=D.querySelector(':scope>.devb');if(B)B.style.minWidth='';bhArrange(D)}}catch(e){console.warn('Fortuan 4:2:1 Black Hole panel',e)}
  const r=_dv4BH.apply(this,arguments);if(bh)try{if(typeof paintAll==='function')paintAll(D)}catch(e){}return r}}catch(e){}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.bhdev .bhs:not(.bhglob)>.bhh');if(!b)return;e.stopPropagation();const c=b.parentNode,n=c.dataset.s,v=!c.classList.contains('bhf');
  bhFoldSet(n,v);c.classList.toggle('bhf',v);b.setAttribute('aria-expanded',!v);b.title=(v?'Open ':'Fold ')+n;try{dvgDirty()}catch(x){}},true);
document.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('.bhdev .bhsecs');if(!s)return;const D=s.closest('.dev');setTimeout(()=>{const f=bhOfD(D);if(f)bhVis(D,f)},0)});
{const st=document.createElement('style');st.textContent=`#fxin .bhdev>.devb>.dfs{color:#ececf1;display:flex;flex-direction:column;min-width:0}
#fxin .bhdev .bhsecs{display:flex;align-items:stretch;gap:0;flex:1 1 auto;min-height:0}
#fxin .bhdev .bhs{display:flex;flex-direction:column;padding:0 8px;box-shadow:inset 1px 0 0 color-mix(in srgb,currentColor 14%,transparent)}
#fxin .bhdev .bhs:first-child{box-shadow:none;padding-left:0}
#fxin .bhdev .bhh{height:18px;min-height:18px;padding:0 2px;border:0;background:none;text-align:left;font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 70%,transparent);cursor:pointer;white-space:nowrap}
#fxin .bhdev .bhh:hover{color:inherit}#fxin .bhdev .bhglob>.bhh{cursor:default;color:#e8a255}#fxin .bhdev .bhglob>.bhh:hover{color:#e8a255}
#fxin .bhdev .bhs:not(.bhglob)>.bhh::before{content:'';display:inline-block;width:0;height:0;margin:0 5px 1px 0;border:3.5px solid transparent;border-top:4.5px solid currentColor;border-bottom:0;vertical-align:middle}
#fxin .bhdev .bhk{display:grid;grid-template-rows:repeat(3,auto);grid-auto-flow:column;grid-auto-columns:max-content;gap:3px 4px;align-content:start}
#fxin .bhdev .bhk>.kn{margin:0!important}
#fxin .bhdev .bhk>.bhoff{opacity:.38}
#fxin .bhdev .bhsw{grid-row:1/-1;display:grid;grid-template-rows:repeat(4,auto);grid-auto-flow:column;grid-auto-columns:minmax(84px,112px);gap:3px 6px;padding-top:2px;align-content:start}
#fxin .bhdev .bhsw>label{display:flex;flex-direction:column;align-items:stretch;gap:1px;font-size:10px;color:color-mix(in srgb,currentColor 72%,transparent);white-space:nowrap;margin:0!important}
#fxin .bhdev .bhsw>label:has(input[type=checkbox]){flex-direction:row;align-items:center;gap:4px;font-size:11px;color:inherit}
#fxin .bhdev .bhsw select{height:20px;font-size:11px;padding:0 4px;width:100%;color:#dcdee6}
#fxin .bhdev .bhsw select option{color:initial}
#fxin .bhdev .bhsw>button{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0!important}
#fxin .bhdev .bhsw>[hidden]{display:none!important}
#fxin .bhdev .bhs.bhf{padding:0 2px}#fxin .bhdev .bhs.bhf>.bhk{display:none}
#fxin .bhdev .bhs.bhf>.bhh{writing-mode:vertical-rl;height:auto;min-height:0;flex:1;width:18px;text-align:start;padding:4px 0}
#fxin .bhdev .bhs.bhf>.bhh::before{border:3.5px solid transparent;border-left:4.5px solid currentColor;border-right:0;margin:0 0 5px 0}`;document.head.append(st)}
/* ===== end task BH4 P2 ===== */
