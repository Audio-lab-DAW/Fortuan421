/* ===== task SNG4 (19 Dec 2026): the Sing device to the device standard (Ilja 9 Dec: picture left, parameters right, presets at the
   top left of the parameter side) and a clearer picture. docs/sing/sing-plan.md stage 4.
   - The parameter side uses the shared physical-device panel (phyArrange, PHY.reg entry only: no phyReg, so Sing keeps its own MIDI
     node and picture): the Sing column (Listen, Instrument..., Response, Glide), then Pitch and Feel. Presets in FXPRE, so the
     preset pill sits at the top left like every other device.
   - The picture: the voice's level with the gate line on the left edge, the rows of the key shaded when Stay in key follows the
     project key, the sung pitch (thin) and the note played (bright), the sung note with how far off it is in cents, and a resting
     picture (a microphone over a stave) when Sing is not listening. Drawn by the device display engine (VIZX) as before: no loop,
     timer or canvas of its own. */
const SG4={};
function sg4Key(f){try{const p=f.p;if(p.key!=='project'&&!(p.harm&&p.harm!=='off'))return null;const k=FT_HOOKS.projectKey();const sc=k&&SCALES[k.scale];return sc?{root:k.root|0,sc,name:FTVCN[(k.root|0)%12]+' '+k.scale}:null}catch(e){return null}}
function sg4NoteName(m){m=Math.round(m);return FTVCN[((m%12)+12)%12]+Math.floor(m/12-1)}
/* the resting picture: a microphone over a five-line stave, the instrument it plays */
function sg4Rest(g,w,h,inst){const cx=w*.5,cy=h*.5;g.save();g.strokeStyle='rgba(255,255,255,.07)';g.lineWidth=1;
 for(let i=0;i<5;i++){const y=cy-24+i*12;g.beginPath();g.moveTo(16,y);g.lineTo(w-16,y);g.stroke()}
 g.strokeStyle='rgba(181,131,255,.55)';g.lineWidth=2.4;g.beginPath();g.roundRect?g.roundRect(cx-9,cy-30,18,34,9):g.rect(cx-9,cy-30,18,34);g.stroke();
 g.beginPath();g.arc(cx,cy-6,17,.1*Math.PI,.9*Math.PI);g.stroke();g.beginPath();g.moveTo(cx,cy+11);g.lineTo(cx,cy+22);g.moveTo(cx-9,cy+22);g.lineTo(cx+9,cy+22);g.stroke();g.restore();
 txt(g,'Press Listen and sing or hum: '+inst+' follows your voice',w/2,h-24,'rgba(255,255,255,.55)',10,'center');
 txt(g,'Use headphones, so the speakers do not feed back into the microphone',w/2,h-10,'rgba(255,255,255,.3)',8.5,'center')}
{const _d=sgdDraw;sgdDraw=function(g,w,h,f){if(UI.sg4Old)return _d.apply(this,arguments);
 vbg(g,w,h);const t=sgdTrack(f),on=SGD.f===f;if(f.p._live&&!on)f.p._live=false;
 const inst=t&&t.inst?((PRESETS[t.inst.preset]||{}).name||t.inst.name||t.inst.preset||'the instrument'):'nothing yet';
 txt(g,'PLAYS',10,14,'rgba(255,255,255,.4)',8);txt(g,inst,44,14,'#e9ecf3',10);
 const tag=sg4Tag(f);if(tag)txt(g,tag,w/2,14,'rgba(181,131,255,.85)',9,'center');
 if(!on){sg4Rest(g,w,h,inst);return}
 const now=ctx.currentTime,tr=SGD.trace,ms=[];for(const x of tr)if(x[0]>now-3&&x[1]>0)ms.push(x[1]);let lo=48,hi=72;
 if(ms.length){const a=Math.min(...ms),b=Math.max(...ms);lo=Math.min(lo,Math.floor(a)-2);hi=Math.max(hi,Math.ceil(b)+2);if(hi-lo>36){lo=Math.round(ms[ms.length-1]-18);hi=lo+36}}
 const L0=22,top=22,bot=h-16,Y=m=>bot-(m-lo)/(hi-lo)*(bot-top),X=tt=>L0+(tt-(now-3))/3*(w-L0-6),rh=(bot-top)/(hi-lo);
 /* the key's rows, the C lines and their names */
 const K=sg4Key(f);if(K&&rh>=2){g.fillStyle='rgba(181,131,255,.06)';for(let m=lo;m<=hi;m++){const pc=((m-K.root)%12+12)%12;if(K.sc.includes(pc))g.fillRect(L0,Y(m)-rh/2,w-L0,rh)}}
 for(let m=lo;m<=hi;m++){const pc=((m%12)+12)%12;if(pc===0){g.fillStyle='rgba(255,255,255,.08)';g.fillRect(L0,Y(m),w-L0,1);txt(g,'C'+(m/12-1),L0+2,Y(m)-2,'rgba(255,255,255,.3)',7)}}
 /* the level on the left edge, the gate as a line */
 const gate=f.p.gate!=null?f.p.gate:-48,lv=Math.max(0,Math.min(1,(SGD.db+70)/66)),gy=bot-Math.max(0,Math.min(1,(gate+70)/66))*(bot-top);
 g.fillStyle='rgba(255,255,255,.06)';g.fillRect(8,top,6,bot-top);g.fillStyle=SGD.db>gate?'#3ecf8e':'rgba(255,255,255,.3)';g.fillRect(8,bot-lv*(bot-top),6,lv*(bot-top));
 g.fillStyle='#f5c84c';g.fillRect(5,gy,12,1.5);
 const line=(k,col,lw)=>{g.strokeStyle=col;g.lineWidth=lw;g.beginPath();let open=false;for(const x of tr){if(x[0]<now-3)continue;if(x[k]>0){const y=Y(x[k]);open?g.lineTo(X(x[0]),y):g.moveTo(X(x[0]),y);open=true}else open=false}g.stroke()};
 line(2,'#3ecf8e',3);line(1,'rgba(255,255,255,.75)',1.2);sg4More(g,w,h,f,Y,X,lo,hi);
 /* the sung note: name and cents off the nearest note */
 let m=0;for(let i=tr.length-1;i>=0&&i>tr.length-4;i--)if(tr[i][1]>0){m=tr[i][1];break}
 if(m>0){const c=Math.round((m-Math.round(m))*100);txt(g,sg4NoteName(m),w-46,15,'#fff',12,'right');txt(g,(c>=0?'+':'')+c+' c',w-10,15,Math.abs(c)<15?'#3ecf8e':'#f5c84c',9,'right');
  if(SGD.cur){const p=SGD.cur.q;txt(g,'plays '+sg4NoteName(p),w-10,28,'rgba(255,255,255,.5)',8.5,'right')}}
 txt(g,sgdLatText(f,t),L0,h-5,'rgba(255,255,255,.35)',8)}}
/* later stages add their own words to the top line and their own marks (harmony notes, drum hits) */
function sg4Tag(f){const p=f.p,a=[];if(p.key==='project'){const K=sg4Key(f);a.push(K?'in '+K.name:'in key')}return a.join(' · ')}
function sg4More(g,w,h,f,Y,X,lo,hi){}
/* the parameter side: the shared panel of the physical devices, with its preset pill */
try{if(typeof PHY==='object'&&PHY.reg&&FXDEF.sing&&!PHY.reg.sing){FXDEF.sing.lab.vel='Loudness';   // the long name did not fit the column
 PHY.reg.sing={type:'sing',name:'Sing',p:FXDEF.sing.p,lab:FXDEF.sing.lab,
  glob:[['glide'],['live','inst','resp']],
  sec:[['Pitch',['oct'],['key','range']],['Feel',['gate','rel','vel'],[]]],fold0:[],
  tip:{glide:'Glide: how much the sound follows every bend of your voice. 0 plays clean steps.',oct:'Octave: play what you sing up to two octaves higher or lower.',
   gate:'Gate: below this level the voice is silence (the yellow line on the level at the left).',rel:'Release: how long the voice must be silent before the note ends.',
   vel:'Loudness to velocity: how much singing louder plays harder.',resp:'Response: Instant starts the note at once and corrects it with a slide; Fast waits two short frames; Steady waits for a sure note.',
   key:'Stay in key: Project key keeps every note in the song\'s key.',range:'Voice: Low and Middle also find low notes; High is quicker for high voices and whistling.',
   live:'Turn the microphone on: your voice plays this track\'s instrument (headphones advised).',inst:'Choose the instrument your voice plays (it plays inside Sing).'},short:{}};
 if(typeof DBX!=='undefined'&&DBX.T){DBX.T.sing='glide|';DBX.M=null}   // task DBX: Glide is Sing's main dial
}}catch(e){console.warn('task SNG4 panel',e)}
/* presets: built from the device's defaults, so a preset sets every value */
function sg4Pre(){const d=FXDEF.sing,D={};for(const k in d.p)D[k]=d.p[k][2];Object.assign(D,{resp:'fast',key:'free',range:'mid'});
 const L=[['default','Default',{},'Fast, free pitch, the middle voice.'],
  ['cleanlead','Clean lead',{key:'project',vel:60},'Every note in the song\'s key, played evenly: a clean synth lead.'],
  ['expressive','Expressive lead',{resp:'instant',glide:70,vel:100},'Starts at once and follows every bend and vibrato of your voice.'],
  ['bassvoice','Bass from your voice',{range:'low',oct:-1,resp:'steady',key:'project'},'Hum low: a steady bass line an octave down, kept in key.'],
  ['whistle','Whistle',{range:'high',resp:'instant',gate:-40,oct:-1},'For whistling: quick, high, played an octave lower.'],
  ['humpad','Hummed pad',{resp:'steady',rel:250,vel:30,glide:20},'Slow and soft: long notes that hold through short breaths.']];
 const o={},M={};for(const[s,n,v,note]of L){o[s]=[(s==='default'?'Basics':'Starting points')+'|'+n,Object.assign({},D,v)];M[s]={t:note}}return{o,M}}
try{const P=sg4Pre();SG4.pre=P;FXPRE.sing=P.o;FXMETA.sing=Object.assign(FXMETA.sing||{},P.M)}catch(e){console.warn('task SNG4 presets',e)}
VIZX.sing=(g,w,h,f)=>sgdDraw(g,w,h,f);   // ND kept the first sgdDraw; draw through the name so the wrappers run
{const st=document.createElement('style');st.textContent=`#fxin .phdev .phsw>button.nbtn[data-nact="live"].on{background:#3ecf8e;border-color:#3ecf8e;color:#06140d}`;document.head.appendChild(st)}
FT_HOOKS.singLook={rest:sg4Rest,tag:sg4Tag,key:sg4Key};
/* ===== end task SNG4 ===== */
