/* ===== task SDL (12 Dec 2026, Ilja): short names in the mixer's effects rack, and the Sample Delay device =====
   1) Short names (Logic-style) for every effect and instrument slot in the mixer: at most 7 characters for effects (an effect slot has its
      power dot and icon, 7 is what fits a strip), 8 for instruments. One table (SDL_FX, SDL_INST);
      anything not in it (VST3 plug-ins, user devices, new devices) goes through sdlShort's rules:
      - a name that fits (8 characters without spaces) stays, joined in CamelCase: "Step FX" -> StepFX (CamelCase names count as words);
      - filler words go (and, of, the, &, /);
      - known audio words take their usual studio short form (Delay Dly, Sample Smpl, Reverb Verb, Filter Flt, Frequency Freq, ...);
      - capitals-only words (EQ, OTT, FM6, VST3, LFO) are kept whole;
      - still too long: the vowels after a word's first letter go, longest word first (Shifter -> Shftr);
      - last resort: cut to the length.
      The tooltip keeps the full name; the device panel, browser and menus keep the full name.
   2) Sample Delay ('sdly'): lane J's timing nudge (t.ltNg, task LT H29) leaves the mixer strips and becomes a device, like Logic's
      Sample Delay: Delay knob, Unit ms or Samples, ‹ › one step (1 ms or 1 sample, Shift x10), a typed value. Negative = earlier
      (the other tracks wait, as before). The audio path is unchanged: ltNgMs(t) adds the device's value, so the live graph,
      renders, stems and 421Thalamus (nudgeUs) all use the same plan; the device node itself is a plain pass-through (zero cost),
      and it is not sent to 421Thalamus as an effect. CPU rules: no loop, timer, canvas or meter of its own; its picture is a
      static drawing in the shared device-display pass (drawViz), like Phase Rotate. */
const SDL_FX={eq:'ProEQ',comp:'Comp',delay:'EchoDly',reverb:'SpcVerb',drive:'Drive',filter:'LPF',chord:'Chord',side:'SideCh',ott:'OTT',tdelay:'TmlsDly',blur:'Blur',
  phaser:'Phaser',bnotes:'BncNote',spec:'Spectrm',loud:'Loudns',limit:'Limiter',clip:'Clipper',afilt:'AutoFlt',filter2:'Filter',hall:'Hall',sat:'Saturat',
  comb:'CombRes',clouds:'Clouds',chorus:'ChrFlng',crush:'BitCrsh',gate:'Gate',shaper:'LFOShp',arp:'Arp',ftvs:'VolShp',ftms:'MltShp',ftsf:'StepFX',ftrot:'PhsRot',
  mutil:'MIDITlk',tuner:'Tuner',imager:'StImgr',mband:'MBDyn',trans:'TrnShp',deess:'DeEsser',vocoder:'Vocoder',fshift:'FrqShft',pshift:'PtchFmt',pcorr:'PtchCor',
  conv:'ConvVrb',reson:'ResSupr',tstop:'TapStop',vdelay:'VecDly',bdelay:'BncDly',measure:'Meter',crk:'Fractal',voice:'Voice',duck:'Ducker',vst3:'VST3',etape:'EchTape',
  bhole:'BlkHole',prism:'Prism',rmat:'ResMatr',fila:'Filamnt',ftrack:'Rack',sdly:'SmplDly'};
const SDL_INST={saw:'SawLead',square:'SqrLead',sub:'SubBass',bass:'SqrBass',reese:'Reese',pad:'SoftPad',strings:'Strings',pluck:'Pluck',keys:'SoftKeys',drums:'DrumKit',
  acid:'Acid',sfx:'FX',plant:'Plant',perc:'Perc',sampler:'Sampler',grid:'Grid',kick:'KickDsgn',wtab:'WaveTbl',zsnare:'SnrDsgn',zclap:'ClapDsgn',zhat:'HatDsgn',ztom:'TomDsgn',
  growl:'Growl',emit:'Emit',vgrain:'VecGrain',vfm:'VecFM',fm6:'FM6',orb:'Orbit',sbass:'Sub',bball:'Bounce',psyb:'PsyBass',crk:'Fractal',vxsyn:'SingSyn',vxkit:'MouthKit',
  venom:'Venom',vst3:'VST3',rmat:'ResMattr',fila:'Filament',acen:'Proxima',quasar:'Quasar'};
const SDL_AB={delay:'Dly',sample:'Smpl',reverb:'Verb',filter:'Flt',compressor:'Comp',limiter:'Lim',shaper:'Shp',vector:'Vec',stereo:'St',multiband:'MB',frequency:'Freq',
  pitch:'Ptch',resonance:'Res',resonant:'Res',resonator:'Res',designer:'Dsgn',channel:'Chn',distortion:'Dist',chorus:'Chor',flanger:'Flng',phaser:'Phsr',transient:'Trn',
  correction:'Corr',convolution:'Conv',bounce:'Bnc',square:'Sqr',synth:'Syn',synthesizer:'Syn',modulation:'Mod',modulator:'Mod',envelope:'Env',generator:'Gen',spectrum:'Spec',
  analyzer:'Anlz',analyser:'Anlz',equalizer:'EQ',dynamics:'Dyn',saturation:'Sat',saturator:'Sat',amplifier:'Amp',instrument:'Inst',percussion:'Perc',keyboard:'Keys',
  formant:'Frmt',suppressor:'Supr',bitcrusher:'BitCrush',expander:'Exp',enhancer:'Enh',exciter:'Exc',harmonizer:'Harm',granular:'Gran',wavetable:'WaveTbl',plugin:'',effect:'FX',effects:'FX'};
function sdlShort(name,max){max=max||8;const raw=String(name||'').trim();if(!raw)return'';
  const W=raw.replace(/[()[\]{}.,:;'"!?]/g,' ').replace(/([a-z])([A-Z])/g,'$1 $2').split(/[\s\/&+_\-·]+/).filter(w=>w&&!/^(and|or|of|the|a|an|for|by|with)$/i.test(w));if(!W.length)return raw.slice(0,max);
  const cap=w=>/^[A-Z0-9]+$/.test(w)?w:w[0].toUpperCase()+w.slice(1),join=a=>a.join('');let a=W.map(cap);if(join(a).length<=max)return join(a);
  a=a.map(w=>{const k=w.toLowerCase();return/^[A-Z0-9]+$/.test(w)?w:(k in SDL_AB?SDL_AB[k]:w)}).filter(Boolean);if(join(a).length<=max)return join(a);
  const dv=w=>w[0]+w.slice(1).replace(/[aeiou]/g,'').replace(/(.)\1+/g,'$1');
  for(let n=0;n<a.length&&join(a).length>max;n++){let i=-1,L=0;a.forEach((w,j)=>{if(!/^[A-Z0-9]+$/.test(w)&&w===a[j]&&w.length>L&&dv(w)!==w){L=w.length;i=j}});if(i<0)break;a[i]=dv(a[i])}
  if(join(a).length<=max)return join(a);
  while(a.length>1&&join(a).length>max){const i=a.length-1;if(a[i].length>3)a[i]=a[i].slice(0,3);else break}
  return join(a).slice(0,max)}
function sdlFx(type){if(SDL_FX[type])return SDL_FX[type];const d=FXDEF[type];return sdlShort(d&&d.name?d.name:String(type||'Effect'),7)}
function sdlInst(k){if(SDL_INST[k])return SDL_INST[k];const d=PRESETS[k];return sdlShort(d&&d.name?d.name:'Instrument')}
/* ---- the Sample Delay device ---- */
const SDL={MAX:200};
function sdlSr(){return(typeof ctx!=='undefined'&&ctx&&ctx.sampleRate)||48000}
function sdlMs(f){const v=+((f&&f.p&&f.p.ms)||0);return isFinite(v)?Math.max(-SDL.MAX,Math.min(SDL.MAX,v)):0}
function sdlSmp(ms){return Math.round(ms*sdlSr()/1000)}
function sdlTxt(ms,u){if(u==='smp'){const n=sdlSmp(ms);return(n>0?'+':n<0?'−':'')+Math.abs(n)+' smp'}const a=Math.abs(ms),s=a<10?a.toFixed(2).replace(/0$/,''):a.toFixed(1).replace(/\.0$/,'');return(ms>0?'+':ms<0?'−':'')+s+' ms'}
function sdlOwner(f){for(const t of S.tracks)if((t.fx||[]).includes(f))return t;return null}
function sdlSet(f,ms){const t=sdlOwner(f);if(!f)return;ms=+ms;if(!isFinite(ms))return;ms=Math.max(-SDL.MAX,Math.min(SDL.MAX,Math.round(ms*1e4)/1e4));
  if(t&&t.kind==='return'&&ltNgMs(t)-sdlMs(f)+ms<0){ms=Math.max(ms,-(ltNgMs(t)-sdlMs(f)));toast('A return can only be played later: its sound comes from the sends.')}
  if(ms===sdlMs(f))return;pushUndo();f.p.ms=ms;f.p.pre='';changed(false);renderFx()}
ND('sdly',{name:'Sample Delay',vw:300,grp:['Stereo & utility','#8fb7ff'],
  desc:'Plays this track a little later or earlier, in milliseconds or samples, to line tracks up (the timing nudge that used to sit on each mixer strip)',
  hint:'Turn Delay, or click ‹ › for one step (1 ms, or 1 sample with Samples; Shift: 10). Type a value in the box. Negative is earlier: every other track waits by that much.',
  logo:['#8fb7ff','#f5a54c','<path d="M6 30h12M30 30h12" stroke-width="2.4"/><path d="M18 30V18M30 30V18" stroke-width="2.4" opacity=".6"/><path d="M20 24h8M25 21l3 3-3 3" stroke-width="2"/>','SMPL'],
  p:{ms:[-SDL.MAX,SDL.MAX,0,'sdlM']},dial:['ms'],lab:{ms:'Delay'},init:{u:'ms'},
  pre:Object.fromEntries([['zero','In time (0)',0],['l1','1 ms later',1],['e1','1 ms earlier',-1],['l5','5 ms later',5],['e5','5 ms earlier',-5],['l10','10 ms later',10],['e10','10 ms earlier',-10]].map(([k,n,v])=>[k,['Basics|'+n,{ms:v}]])),
  node:c=>{const g=c.createGain();return{in:g,out:g,set(){}}},
  draw:(g,w,h,f)=>{const L=lkT(),ms=sdlMs(f),u=f.p.u==='smp'?'smp':'ms',cx=Math.round(w/2)+.5,y=Math.round(h*.56),x0=14,x1=w-14;vbg(g,w,h);
    const m=S.mfx&&S.mfx.includes(f);txt(g,'SAMPLE DELAY',10,14,'#8fb7ff',9);
    g.fillStyle=L.gMid;g.fillRect(x0,y,x1-x0,1);g.fillRect(cx-.5,y-12,1,24);txt(g,'earlier',x0,y+22,L.mut,8);txt(g,'later',x1,y+22,L.mut,8,'right');txt(g,'in time',cx,y-16,L.mut,8,'center');
    if(ms){const fr=Math.min(1,Math.sqrt(Math.abs(ms)/SDL.MAX)),x=cx+Math.sign(ms)*fr*(x1-cx),col=ms<0?'#7fd0ff':'#f5a54c';g.fillStyle=col;g.fillRect(Math.min(cx,x),y-2,Math.abs(x-cx),4);
      g.beginPath();g.arc(x,y,4.5,0,7);g.fill()}
    txt(g,ms?sdlTxt(ms,u)+'  ·  '+(u==='smp'?sdlTxt(ms,'ms'):sdlTxt(ms,'smp')):'0 · in time',cx,h-12,ms?'#e6eaf2':L.mut,11,'center');
    if(m)txt(g,'On the master it does nothing: use it on a track',cx,26,'#f5a54c',8,'center');
    else if(ms<0)txt(g,'the other tracks wait '+sdlTxt(-ms,'ms').slice(1),cx,26,'#7fd0ff',8,'center')}});
/* the Delay knob reads in the device's own unit (a fresh spec array per device, so two devices can differ) */
{const _f=fmt;fmt=function(v,u){if(u==='sdlM')return sdlTxt(v,'ms');if(u==='sdlS')return sdlTxt(v,'smp');return _f.apply(this,arguments)}}
{const _d=fxDevHtml;fxDevHtml=function(t,f,kn){if(f&&f.type==='sdly'){const D=FXDEF.sdly;D.p={ms:[-SDL.MAX,SDL.MAX,0,f.p.u==='smp'?'sdlS':'sdlM']}}return _d.apply(this,arguments)}}
/* its toolbar: Unit (ms | Samples), ‹ value › and 0 */
{const _t=ndTb;ndTb=function(f){if(!f||f.type!=='sdly')return _t.apply(this,arguments);const u=f.p.u==='smp'?'smp':'ms',ms=sdlMs(f),val=u==='smp'?String(sdlSmp(ms)):String(Math.round(ms*100)/100);
  return`<div class="ndtb sdltb"><span class="sdlu" role="group" aria-label="Unit"><button class="nbtn${u==='ms'?' on':''}" data-sdu="ms" aria-pressed="${u==='ms'}" title="Show and step in milliseconds">ms</button><button class="nbtn${u==='smp'?' on':''}" data-sdu="smp" aria-pressed="${u==='smp'}" title="Show and step in samples (at ${sdlSr()} Hz)">Samples</button></span>`+
    `<button class="nbtn" data-sds="-1" title="One step earlier (Shift: 10)">‹</button><input class="sdlv" type="text" inputmode="decimal" value="${val}" aria-label="Delay in ${u==='smp'?'samples':'ms'}, negative is earlier" title="Type a value, negative is earlier"><span class="sdlun">${u==='smp'?'smp':'ms'}</span><button class="nbtn" data-sds="1" title="One step later (Shift: 10)">›</button><button class="nbtn" data-sds="0" title="Back in time (0)">0</button></div>`}}
{const st=document.createElement('style');st.id='sdlCss';st.textContent='#fxin .sdltb{display:flex;align-items:center;gap:4px;flex-wrap:wrap}#fxin .sdltb .sdlu{display:inline-flex;gap:0}#fxin .sdltb .sdlu .nbtn:first-child{border-top-right-radius:0;border-bottom-right-radius:0}#fxin .sdltb .sdlu .nbtn:last-child{border-top-left-radius:0;border-bottom-left-radius:0}'+
  '#fxin .sdltb .sdlv{width:62px;height:20px;padding:0 4px;border:1px solid rgba(255,255,255,.14);border-radius:4px;background:rgba(0,0,0,.35);color:#e6eaf2;font:600 11px/1 var(--ffu,Inter);text-align:right;font-variant-numeric:tabular-nums}#fxin .sdltb .sdlv:focus{outline:none;border-color:#7fd0ff}#fxin .sdltb .sdlun{font-size:10px;color:#8d93a0}';document.head.appendChild(st)}
function sdlDev(el){const dv=el.closest('.dev'),t=curT();return t&&dv?t.fx.find(q=>q.id===dv.dataset.id)||(S.mfx||[]).find(q=>q.id===dv.dataset.id):null}
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.sdltb [data-sdu],.sdltb [data-sds]');if(!b)return;e.stopPropagation();const f=sdlDev(b);if(!f)return;
  if(b.dataset.sdu){if(f.p.u!==b.dataset.sdu){pushUndo();f.p.u=b.dataset.sdu;changed(false);renderFx()}return}
  const d=+b.dataset.sds,n=e.shiftKey?10:1;if(!d){sdlSet(f,0);return}sdlSet(f,sdlMs(f)+d*n*(f.p.u==='smp'?1000/sdlSr():1))},true);
{const end=(i,ok)=>{const f=sdlDev(i);if(!f)return;const s=i.value.replace('−','-').replace(',','.').replace(/ms|smp|samples?/i,'').trim(),v=parseFloat(s);if(ok&&s!==''&&isFinite(v))sdlSet(f,f.p.u==='smp'?v*1000/sdlSr():v);else renderFx()};
  fxin.addEventListener('keydown',e=>{const i=e.target.closest&&e.target.closest('.sdltb .sdlv');if(!i)return;e.stopPropagation();if(e.key==='Enter'){e.preventDefault();i.blur()}else if(e.key==='Escape'){i.dataset.esc=1;i.blur()}},true);
  fxin.addEventListener('focusout',e=>{const i=e.target.closest&&e.target.closest('.sdltb .sdlv');if(!i)return;const esc=!!i.dataset.esc;delete i.dataset.esc;setTimeout(()=>end(i,!esc),0)},true);
  fxin.addEventListener('pointerdown',e=>{if(e.target.closest&&e.target.closest('.sdltb'))e.stopPropagation()},true)}
/* the timing plan reads the device (lane J's ltNgPlan, pdcMap and 421Thalamus nudgeUs stay as they are) */
{const _m=ltNgMs;ltNgMs=function(t){let v=_m(t);if(t&&t.fx)for(const f of t.fx)if(f&&f.type==='sdly'&&f.on)v+=sdlMs(f);return Math.max(-LTN.MAX,Math.min(LTN.MAX,Math.round(v*1e4)/1e4))}}
/* the nudge commands (lt.nudgeEarly / Late / Reset) move the track's first Sample Delay, adding one at the start of the chain when needed */
ltNgSet=function(t,v){if(!t)return;v=+v;if(!isFinite(v))return;v=Math.max(-LTN.MAX,Math.min(LTN.MAX,Math.round(v*1e4)/1e4));if(t.kind==='return'&&v<0)v=0;if(v===ltNgMs(t))return;
  let f=(t.fx||[]).find(q=>q.type==='sdly'&&q.on);const old=+t.ltNg||0,rest=ltNgMs(t)-old-(f?sdlMs(f):0);pushUndo();delete t.ltNg;/* an old song's nudge moves into the device */
  let add=false;if(!f){if(Math.abs(v-rest)<1e-9){changed(false);return}f=mkFx('sdly');t.fx.unshift(f);add=true}
  f.p.ms=Math.max(-SDL.MAX,Math.min(SDL.MAX,Math.round((v-rest)*1e4)/1e4));f.p.pre='';changed(add);if(!add)try{renderFx()}catch(e){}try{mxLatPaint()}catch(e){}};
/* 421Thalamus: the device is not an effect there (its time goes as nudgeUs) */
{const _n=nbFx;nbFx=function(list){return _n.call(this,(list||[]).filter(f=>!(f&&f.type==='sdly')))}}
/* ===== end of task SDL ===== */
