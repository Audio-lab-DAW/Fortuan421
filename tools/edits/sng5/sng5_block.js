/* ===== task SNG5 (19 Dec 2026): Sing's harmony voices. docs/sing/sing-plan.md stage 5.
   Harmony Off / Third above / Third and fifth / Third below / Octave below / Chord lane, and Harmony level (% of the sung note's
   velocity). Thirds and fifths step through the project key (no key: a major third and a fifth); Chord lane takes the next two
   chord tones above the sung note from the chord lane at the song position (no chord there: third and fifth). The page plays the
   harmony with each note (voiceOn) and writes it into the take with the note. An engine that answers caps with singh (alengine
   1.61) plays the harmony itself while it hears the voice: the page sends km / kr (the key), hc (the chord at the playhead) and hcl
   (the chord lane, "beat,length,mask;...") with Sing's settings. One rule: sg5Harm here and Sing::harmony in dev_midi.h. */
const SG5={caps:null,busy:false,at:0,eng:null,seg:[],
 MODES:[['off','Off'],['3','Third above'],['35','Third and fifth'],['3dn','Third below'],['8dn','Octave below'],['chord','Chord lane']]};
/* the harmony notes for the played note q: km = the key's scale as a 12-bit mask from its root kr (0: no key), cm = the chord's pitch
   classes as a 12-bit mask (0: no chord). At most 2, never q itself, inside 0..127. */
function sg5Harm(q,mode,km,kr,cm){if(!mode||mode==='off')return[];
 const inK=x=>(km>>((((x-kr)%12)+12)%12))&1,step=(x,n)=>{let b=x;for(let i=0;i<12&&!inK(b);i++)b--;const d=n>0?1:-1;for(let k=0;k<Math.abs(n);k++){b+=d;for(let i=0;i<12&&!inK(b);i++)b+=d}return b};
 const third=x=>km?step(x,2):x+4,fifth=x=>km?step(x,4):x+7,c=[];
 if(mode==='3')c.push(third(q));else if(mode==='35')c.push(third(q),fifth(q));else if(mode==='3dn')c.push(km?step(q,-2):q-3);else if(mode==='8dn')c.push(q-12);
 else if(mode==='chord'){if(cm){for(let x=q+1;x<=q+12&&c.length<2;x++)if((x%12)!==(q%12)&&((cm>>(x%12))&1))c.push(x)}else c.push(third(q),fifth(q))}
 const o=[];for(const x of c)if(x>=0&&x<=127&&x!==q&&!o.includes(x))o.push(x);return o}
function sg5KeyMask(){try{const k=FT_HOOKS.projectKey(),sc=k&&SCALES[k.scale];if(!sc)return{km:0,kr:0};let km=0;for(const pc of sc)km|=1<<pc;return{km,kr:(k.root|0)%12}}catch(e){return{km:0,kr:0}}}
function sg5Mask(pcs){let m=0;for(const pc of pcs||[])m|=1<<(((pc%12)+12)%12);return m}
function sg5ChordNow(){try{const x=typeof ftcAt==='function'?ftcAt(curDisp()):null;return x?sg5Mask(x.pcs):0}catch(e){return 0}}
function sg5Lane(){try{return(typeof ftcList==='function'?ftcList():[]).slice(0,128).map(c=>[+(+c.b).toFixed(4),+(+c.l).toFixed(4),sg5Mask(ftcPcs(c))].join(',')).join(';')}catch(e){return''}}
/* does the engine that hears the voice play the harmony itself? */
function sg5Caps(){if(!sg3Caps())return false;let A=null;try{A=nbApi()}catch(e){}if(!A)return false;if(SG5.eng!==A){SG5.eng=A;SG5.caps=null}
 if(SG5.caps===null&&!SG5.busy&&performance.now()-SG5.at>3000){SG5.busy=true;SG5.at=performance.now();
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{SG5.caps=!!(r&&r.ok&&r.singh)}).catch(()=>{SG5.caps=false}).finally(()=>{SG5.busy=false})}
 return SG5.caps===true}
function sg5EngineHarm(){try{return sg3Heard(SGD.t)&&sg5Caps()}catch(e){return false}}
/* the page's harmony: with the note, off with the note, into the take with the note */
{const _on=sgdNoteOn;sgdNoteOn=function(p,db,tb){const r=_on.apply(this,arguments);const f=SGD.f,t=SGD.t,C=SGD.cur;if(!f||!t||!C)return r;
 const mode=f.p.harm||'off';if(mode==='off')return r;const K=sg5KeyMask(),hs=sg5Harm(C.q,mode,K.km,K.kr,mode==='chord'?sg5ChordNow():0),hv=C.v*((f.p.hlev!=null?f.p.hlev:70)/100);
 C.hh=hs.map(q=>({q,v:hv,h:null}));if(hv>0&&!sg5EngineHarm())for(const x of C.hh){try{x.h=voiceOn(t,x.q,Math.max(.02,hv))}catch(e){}}
 SG5.seg.push({t0:ctx.currentTime,t1:0,ps:hs});if(SG5.seg.length>64)SG5.seg.splice(0,16);return r}}
{const _off=sgdNoteOff;sgdNoteOff=function(tf){const C=SGD.cur,id=SGD.t&&SGD.t.id,L=id!=null&&REC.notes.get(id),n0=L?L.length:0;const r=_off.apply(this,arguments);
 if(C&&C.hh){for(const x of C.hh)try{x.h&&x.h.off()}catch(e){}const s=SG5.seg[SG5.seg.length-1];if(s&&!s.t1)s.t1=ctx.currentTime;
  const L2=id!=null&&REC.notes.get(id);if(L2&&L2.length>n0){const m=L2[L2.length-1];for(const x of C.hh)L2.push({p:x.q,s:m.s,l:m.l,v:+Math.min(1,x.v).toFixed(3)})}}
 return r}}
/* what goes to 421Thalamus with Sing's settings */
{const _p=nbFxP;nbFxP=function(f){const p=_p.apply(this,arguments);if(!f||f.type!=='sing'||!p.harm||p.harm==='off')return p;const o=Object.assign({},p);
 if(!o.km){const K=sg5KeyMask();o.km=K.km;o.kr=K.kr}o.hc=sg5ChordNow();o.hcl=p.harm==='chord'?sg5Lane():'';return o}}
/* the device: the Harmony column, its presets, its marks in the picture and its word in the top line */
try{const D=FXDEF.sing;if(D&&!D.p.hlev){D.vw=440;   // a narrower picture so the four parameter columns fit
 D.p.hlev=[0,100,70,'%'];D.dial.push('hlev');D.lab.hlev='Level';
 (FXSEL.sing=FXSEL.sing||[]).push(['harm','Harmony',SG5.MODES]);
 const R=PHY.reg.sing;if(R){R.sec.push(['Harmony',['hlev'],['harm']]);Object.assign(R.tip,{harm:'Harmony: voices sung with you. Thirds and fifths stay in the song\'s key; Chord lane follows the chords of the chord lane.',hlev:'Harmony level: how loud the harmony voices play next to your note.'})}
 for(const k in FXPRE.sing){const v=FXPRE.sing[k][1];if(v.harm==null)v.harm='off';if(v.hlev==null)v.hlev=70}
 const base=FXPRE.sing.default[1];
 FXPRE.sing.choir=['Starting points|Harmony choir',Object.assign({},base,{harm:'35',hlev:60,key:'project',resp:'steady'})];
 FXPRE.sing.chordvoices=['Starting points|Chord lane voices',Object.assign({},base,{harm:'chord',hlev:65,key:'project'})];
 FXPRE.sing.lowdouble=['Starting points|Octave double',Object.assign({},base,{harm:'8dn',hlev:80})];
 Object.assign(FXMETA.sing=FXMETA.sing||{},{choir:{t:'A third and a fifth sung with you, kept in the song\'s key.'},chordvoices:{t:'Two voices that follow the chord lane\'s chords.'},lowdouble:{t:'Your note doubled an octave lower.'}})}}catch(e){console.warn('task SNG5 device',e)}
{const _t=sg4Tag;sg4Tag=function(f){const a=_t.apply(this,arguments),m=f.p.harm;if(!m||m==='off')return a;const n=(SG5.MODES.find(x=>x[0]===m)||[0,''])[1].toLowerCase();return(a?a+' · ':'')+'+ '+n}}
{const _m=sg4More;sg4More=function(g,w,h,f,Y,X,lo,hi){_m.apply(this,arguments);if(!f.p.harm||f.p.harm==='off')return;const now=ctx.currentTime;g.save();g.strokeStyle='rgba(181,131,255,.85)';g.lineWidth=2;g.beginPath();
 for(const s of SG5.seg){const e=s.t1||now;if(e<now-3)continue;const x0=X(Math.max(s.t0,now-3)),x1=X(e);for(const q of s.ps){if(q<lo||q>hi)continue;const y=Y(q);g.moveTo(x0,y);g.lineTo(x1,y)}}g.stroke();g.restore()}}
FT_HOOKS.singHarmony={harm:sg5Harm,lane:sg5Lane,state:SG5};
/* ===== end task SNG5 ===== */
