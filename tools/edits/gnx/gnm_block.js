/* v0.000 (task GNM): Generate window, stage 3 (Ilja, 13-14 Dec 2026): the Match tab. Pick a vocal or any other clip (audio or MIDI) that
   plays with the open clip; the app listens to it once and finds, bar by bar, the key (it may change during the clip) and a chord per bar
   or half bar, then makes pads, keys, stabs, a bass line or a counter melody that fills the gaps of the vocal, all following those chords.
   How: audio goes through Convert to MIDI's analysis (a2mCore) in its worker (a2dRegion / a2dAnalyseBuf): the 61-note salience map and the
   pitch line are folded into 12 notes per beat (beat starts count more); MIDI clips use their notes. Key per bar = Krumhansl-Schmuckler
   on a 5-bar window, smoothed with a Viterbi pass (a key change must pay a cost, so one odd note does not switch it); chords = major/minor
   (optionally 7th) templates scored against each segment, chords of the local key preferred, smoothed with a second Viterbi pass.
   The result is cached per clip (not saved) and also goes on the song's chord track (switchable). No loop, timer, canvas or observer;
   analysis runs once per clip in the existing worker, never per frame. Off with the rest: UI.gnxX=false. */
FTG.ma={src:'',rate:1,q7:false,make:'pad',song:true,mode:'rep',seed:1};
GNX.mt=new Map();GNX.mbusy='';
const GNM_MAJ=[6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88],GNM_MIN=[6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17];
const gnmNN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
function gnmSources(o){const out=[];if(!o)return out;const a=o.c.start,b=o.c.start+o.c.len;
 for(const t of S.tracks||[])for(const c of t.clips||[]){if(c===o.c||c.start>=b-1e-6||c.start+c.len<=a+1e-6)continue;const au=!!c.buf&&!Array.isArray(c.notes),mi=Array.isArray(c.notes)&&c.notes.length>0;if(!au&&!mi)continue;
  out.push({k:t.id+':'+c.id,t,c,au,label:(t.name||'Track')+' · '+(c.name||'clip')+(au?' (audio)':' (MIDI)')})}
 out.sort((x,y)=>(y.au-x.au)||(x.c.start-y.c.start));return out}
function gnmSrc(o){const L=gnmSources(o);return L.find(x=>x.k===FTG.ma.src)||L[0]||null}
const gnmSig=s=>s.k+'|'+s.c.start+'|'+s.c.len+'|'+(s.c.off||0)+'|'+(s.au?s.c.buf:(s.c.notes.length+':'+s.c.notes.reduce((h,n)=>h+n.p*7+n.s*13,0).toFixed(2)))+'|'+S.bpm;
/* beats: Map(song beat index -> {ch:Float64Array(12), e:energy, v:voiced share, p:[pitches]}) */
function gnmBeat(M,i){let x=M.get(i);if(!x){x={ch:new Float64Array(12),e:0,v:0,n:0,p:[]};M.set(i,x)}return x}
function gnmMidi(s){const c=s.c,M=new Map(),a=c.off||0;
 for(const n of c.notes){const s0=c.start+n.s-a,s1=s0+n.l;if(s1<=c.start||s0>=c.start+c.len)continue;for(let b=Math.floor(s0);b<s1-1e-9;b++){const ov=Math.min(s1,b+1)-Math.max(s0,b);if(ov<=0)continue;const x=gnmBeat(M,b),on=Math.abs(Math.max(s0,b)-b)<.13?1.5:1;
  x.ch[((n.p%12)+12)%12]+=ov*(n.v==null?.8:n.v)*on;x.e+=ov;x.v=1;x.n=1;x.p.push(n.p)}}return M}
async function gnmAudio(s){const c=s.c,R=a2dRegion(c),A=await a2dAnalyseBuf(R.B,R.s0,R.n0,R.spb),M=new Map(),spb=R.spb;let mx=-1e9;for(let f=0;f<A.F;f++)if(A.rms[f]>mx)mx=A.rms[f];const thr=mx-30;/* rms is in dB */
 for(let f=0;f<A.F;f++){const t=f*A.H/A.sr,sb=c.start+t/spb,b=Math.floor(sb+1e-9);if(sb>=c.start+c.len)break;const x=gnmBeat(M,b),w=(sb-b)<.25?1.5:1,r=Math.pow(10,(A.rms[f]-mx)/20);x.n++;
  if(A.rms[f]>thr){x.e+=r;x.v++;let sm=0;for(let q=0;q<A.NB;q++){const v=A.sal[f*A.NB+q];if(v>sm)sm=v}
   if(sm>0)for(let q=0;q<A.NB;q++){const v=A.sal[f*A.NB+q]/sm;if(v>.35)x.ch[(36+q)%12]+=(v-.35)*w*r}
   const f0=A.f0[f];if(f0>40&&A.ap[f]<.35){const m=69+12*Math.log2(f0/440),pc=((Math.round(m)%12)+12)%12;x.ch[pc]+=1.5*r*w;x.p.push(m)}}}
 for(const x of M.values())x.v=x.n?x.v/x.n:0;return M}
async function gnmAnalyse(s){if(!s)return null;const sig=gnmSig(s);if(GNX.mt.has(sig))return GNX.mt.get(sig);if(GNX.mbusy===sig)return null;GNX.mbusy=sig;if(FTG.el&&!FTG.el.hidden)ftgPaint();
 try{const beats=s.au?await gnmAudio(s):gnmMidi(s),r={beats,a:s.c.start,b:s.c.start+s.c.len,au:s.au};const ps=[];for(const x of beats.values())for(const p of x.p)ps.push(p);ps.sort((x,y)=>x-y);r.med=ps.length?ps[ps.length>>1]:null;
  GNX.mt.set(sig,r);while(GNX.mt.size>12)GNX.mt.delete(GNX.mt.keys().next().value);return r}
 catch(e){toast('Could not listen to that clip: '+(e&&e.message||e));return null}finally{if(GNX.mbusy===sig)GNX.mbusy='';if(FTG.el&&!FTG.el.hidden)ftgPaint()}}
function gnmCos(a,b){let s=0,x=0,y=0;for(let i=0;i<12;i++){s+=a[i]*b[i];x+=a[i]*a[i];y+=b[i]*b[i]}return x&&y?s/Math.sqrt(x*y):0}
function gnmCorr(h,P,r){let mp=0,mc=0;for(let i=0;i<12;i++){mp+=P[i];mc+=h[(i+r)%12]}mp/=12;mc/=12;let a=0,b=0,d=0;for(let i=0;i<12;i++){const u=P[i]-mp,v=h[(i+r)%12]-mc;a+=u*v;b+=u*u;d+=v*v}return b&&d?a/Math.sqrt(b*d):0}
function gnmViterbi(sc,pen){const T=sc.length;if(!T)return[];const N=sc[0].length;let prev=sc[0].slice(),bk=[];for(let t=1;t<T;t++){const cur=new Array(N),bt=new Array(N);let bi=0;for(let j=1;j<N;j++)if(prev[j]>prev[bi])bi=j;
  for(let j=0;j<N;j++){const stay=prev[j],mv=prev[bi]-pen;if(stay>=mv){cur[j]=stay+sc[t][j];bt[j]=j}else{cur[j]=mv+sc[t][j];bt[j]=bi}}bk.push(bt);prev=cur}
 let j=0;for(let k=1;k<N;k++)if(prev[k]>prev[j])j=k;const out=[j];for(let t=bk.length-1;t>=0;t--){j=bk[t][j];out.unshift(j)}return out}
/* keys per bar and chords per segment from the beats */
function gnmResult(an){if(!an)return null;const C=FTG.ma,ck=C.rate+'|'+(C.q7?1:0);if(an.res&&an.res.ck===ck)return an.res;
 const b0=Math.floor(an.a/4)*4,nb=Math.max(1,Math.ceil((an.b-b0)/4-1e-9)),bar=[];
 for(let i=0;i<nb;i++){const h=new Float64Array(12);let e=0;for(let k=0;k<4;k++){const x=an.beats.get(b0+i*4+k);if(x){for(let j=0;j<12;j++)h[j]+=x.ch[j];e+=x.e}}bar.push({h,e})}
 const ks=[];for(let i=0;i<nb;i++){const h=new Float64Array(12);for(let k=Math.max(0,i-2);k<=Math.min(nb-1,i+2);k++){const w=k===i?1.5:1;for(let j=0;j<12;j++)h[j]+=bar[k].h[j]*w}
  const s=[];for(let r=0;r<12;r++){s.push(gnmCorr(h,GNM_MAJ,r));s.push(gnmCorr(h,GNM_MIN,r))}ks.push(s)}
 const kp=gnmViterbi(ks,.35).map(j=>({r:j>>1,minor:(j&1)===1}));
 const T=[];for(let r=0;r<12;r++){T.push([r,'maj',[0,4,7]],[r,'min',[0,3,7]]);if(C.q7)T.push([r,'dom7',[0,4,7,10]],[r,'min7',[0,3,7,10]],[r,'maj7',[0,4,7,11]])}
 const tv=T.map(([r,q,iv])=>{const v=new Float64Array(12);iv.forEach((i,k)=>v[(r+i)%12]=k===0?1.3:k===1?1.1:1);return v});
 const L=Math.max(.5,C.rate||1)*4,segs=[],sc=[];
 for(let s=b0;s<an.b-1e-9;s+=L){const h=new Float64Array(12);let e=0;for(let k=Math.floor(s);k<s+L-1e-9;k++){const x=an.beats.get(k);if(x){for(let j=0;j<12;j++)h[j]+=x.ch[j];e+=x.e}}
  const K=kp[Math.min(nb-1,Math.floor((s-b0)/4))],kt=K.minor?K.r:(K.r+9)%12,dia=[0,2,3,5,7,8,10].map(x=>(x+kt)%12);
  segs.push({b:Math.max(an.a,s),l:Math.min(an.b,s+L)-Math.max(an.a,s),e});
  sc.push(T.map(([r,q,iv],i)=>(e>0?gnmCos(h,tv[i]):0)+(iv.every(x=>dia.includes((r+x)%12))?.12:0)+(r===kt&&(q==='min'||q==='min7')===K.minor?.04:0)-(iv.length>3?.03:0)))}
 const cp=gnmViterbi(sc,.1),chords=segs.map((g,i)=>({b:g.b,l:g.l,r:T[cp[i]][0],q:T[cp[i]][1]})).filter(x=>x.l>1e-6);
 const keys=kp.map((k,i)=>({bar:i,b:b0+i*4,r:k.r,minor:k.minor}));an.res={ck,keys,chords,b0};return an.res}
function gnmKeyText(res){if(!res||!res.keys.length)return'';const g=[];for(const k of res.keys){const l=g[g.length-1];if(l&&l.r===k.r&&l.minor===k.minor)l.to=k.bar;else g.push({r:k.r,minor:k.minor,from:k.bar,to:k.bar})}
 return g.map(x=>'Bars '+(x.from+1)+(x.to>x.from?'–'+(x.to+1):'')+': '+gnmNN[x.r]+(x.minor?' minor':' major')).join(' · ')}
function gnmCur(o){const s=gnmSrc(o);if(!s)return{s:null,an:null,res:null};const an=GNX.mt.get(gnmSig(s))||null;return{s,an,res:gnmResult(an)}}
function gnmWithChords(o,res,f){const keep=S.chords,a=o.c.start,b=o.c.start+o.c.len;S.chords=(Array.isArray(keep)?keep:[]).filter(x=>x.b+x.l<=a+1e-6||x.b>=b-1e-6).concat(res.chords.map(x=>({...x}))).sort((x,y)=>x.b-y.b);try{return f()}finally{S.chords=keep}}
function gnmMake(o){const{an,res}=gnmCur(o);if(!res)return[];const C=FTG.ma,G=GNX.G[GNX.g]||GNX.G.House,c=o.c,a=c.off||0,len=c.len;
 return gnmWithChords(o,res,()=>{let out=[];
  if(C.make==='pad'||C.make==='keys'||C.make==='stab'){const sv={...FTG.ch};Object.assign(FTG.ch,{prog:'track',rh:C.make==='pad'?'whole':C.make==='keys'?'push':'stab',voi:C.make==='pad'?'spread':'lead',ext:C.q7?'7':(C.make==='pad'?'7':'tri'),oct:C.make==='stab'?64:60,len:2});try{out=gncMake(o)}finally{FTG.ch=sv}return out}
  if(C.make==='bass'){const P=gnxP(G.bass,G.sw,C.seed);P.fol=true;P.hum=0;P.bmove=G.bm||'root';const k=res.keys[0]||{r:9,minor:true};return gnxCutSame(gnxEuNotes(P,len,a,o,gnxNear(k.minor?k.r:(k.r+9)%12,40),true,ftgRng(C.seed)))}
  /* counter melody: away from the vocal's register, only where the source rests, notes snapped to the local key */
  const med=an.med==null?64:an.med,above=med<67,M={...FTG.me,role:'lead',form:'ABAB',fol:true,seed:C.seed,dens:55,leap:2,len:.9,res:.25,swing:G.sw,lo:Math.round(above?med+5:med-19),hi:Math.round(above?med+19:med-5)};
  if(M.lo<36){M.lo=36;M.hi=50}if(M.hi>96){M.hi=96;M.lo=82}const k0=res.keys[0]||{r:9,minor:true};M.scale=k0.minor?'minor':'major';M.root=k0.r;
  const busy=sb=>{const x=an.beats.get(Math.floor(sb));return!!x&&(an.au?x.v>.35:x.e>0)};
  out=gnxMeMake(M,len,a,o).filter(n=>!busy(c.start+n.s-a)&&!busy(c.start+n.s-a+Math.min(n.l,.5)));
  for(const n of out){const sb=c.start+n.s-a,K=res.keys[Math.max(0,Math.min(res.keys.length-1,Math.floor((sb-res.b0)/4)))],kt=K.minor?K.r:(K.r+9)%12,pcs=[0,2,3,5,7,8,10].map(x=>(x+kt)%12);
   if(!pcs.includes(((n.p%12)+12)%12)){let bp=n.p,bd=9;for(let p=n.p-2;p<=n.p+2;p++)if(pcs.includes(((p%12)+12)%12)&&Math.abs(p-n.p)<bd){bd=Math.abs(p-n.p);bp=p}n.p=bp}}
  return gnxCutSame(out)})}
function gnmSongChords(o){const C=FTG.ma,{res}=gnmCur(o);if(!C.song||!res)return 0;const a=o.c.start,b=o.c.start+o.c.len;if(!Array.isArray(S.chords))S.chords=[];
 S.chords=S.chords.filter(x=>x.b+x.l<=a+1e-6||x.b>=b-1e-6);for(const h of res.chords){const s0=Math.max(a,h.b),e0=Math.min(b,h.b+h.l);if(e0-s0>1e-6)S.chords.push({b:+s0.toFixed(5),l:+(e0-s0).toFixed(5),r:h.r,q:h.q})}
 S.chords.sort((x,y)=>x.b-y.b);try{if(typeof FTC==='object'&&FTC.open)ftcPaint()}catch(e){}changed(false);dirty=true;return 1}
function gnmPaint(){const el=FTG.el;if(!el)return;const q=s=>el.querySelector(s),C=FTG.ma,o=ftgClip(),L=gnmSources(o),v=(a,x)=>{const e=q('[data-a="'+a+'"]');if(!e)return;if(e.type==='checkbox')e.checked=!!x;else if(e.value!==String(x))e.value=x};
 const ss=q('[data-a="ma.src"]');if(ss){const h=L.length?L.map(s=>`<option value="${s.k}">${String(s.label).replace(/[&<>"']/g,ch=>'&#'+ch.charCodeAt(0)+';')}</option>`).join(''):'<option value="">No other clip plays here</option>';if(ss.innerHTML!==h)ss.innerHTML=h}
 const cur=gnmCur(o);if(cur.s&&C.src!==cur.s.k)C.src=cur.s.k;
 for(const k of['src','rate','make','mode','song'])v('ma.'+k,C[k]);v('ma.q7',C.q7);
 const st=q('[data-a="ma.st"]'),busy=cur.s&&GNX.mbusy===gnmSig(cur.s);
 if(st)st.textContent=!cur.s?'Put a vocal or another clip on a track under or over this clip.':busy?'Listening…':cur.res?'':'Not listened to yet.';
 const k=q('[data-a="ma.keys"]');if(k)k.textContent=cur.res?gnmKeyText(cur.res):'';
 const ch=q('[data-a="ma.chords"]');if(ch)ch.textContent=cur.res?cur.res.chords.slice(0,16).map(x=>gnmNN[x.r]+((typeof FTC==='object'&&FTC.Q&&FTC.Q[x.q])?FTC.Q[x.q][0]:x.q==='min'?'m':'')).join('  ·  ')+(cur.res.chords.length>16?'  …':''):'';
 const lb=q('[data-a="malisten"]');if(lb){lb.disabled=!cur.s||!!busy;lb.textContent=cur.res?'Listen again':'Listen'}
 if(FTG.tab==='ma'){const go=q('[data-a="go"]'),pl=q('[data-a="play"]');if(go)go.disabled=!cur.res;if(pl&&!GNX.prev)pl.disabled=!cur.res;if(cur.s&&!cur.an&&!busy)gnmAnalyse(cur.s)}else{const go=q('[data-a="go"]'),pl=q('[data-a="play"]');if(go)go.disabled=false;if(pl)pl.disabled=false}}
function gnmInject(el){if(!el||el._gnm)return el;el._gnm=true;
 const tb=el.querySelector('[data-tab="ch"]')||el.querySelector('[data-tab="me"]');if(tb)tb.insertAdjacentHTML('afterend','<button data-tab="ma" title="Listen to a vocal or another clip and make chords, pads, bass or a counter melody that follow it bar by bar">Match</button>');
 const sel=(a,t,opts,x)=>`<div class="ftgr"><span>${t}</span><select data-a="${a}" title="${x||''}">${opts}</select></div>`,O=a=>a.map(v=>`<option value="${v[0]}">${v[1]}</option>`).join(''),
  line=(a,st)=>`<div class="ftgr"><span></span><small data-a="${a}" style="width:auto;flex:1;text-align:left;white-space:normal;font-size:12px;${st||''}"></small></div>`;
 const pane=document.createElement('div');pane.dataset.pane='ma';pane.hidden=true;
 pane.innerHTML=`${sel('ma.src','Listen to','','A clip on another track that plays while this clip plays')}<div class="ftgr"><span></span><button data-a="malisten" title="Find the key and the chords, bar by bar">Listen</button><small data-a="ma.st" style="width:auto;flex:1;text-align:left;white-space:normal"></small></div>
 ${line('ma.keys','color:var(--tm-mut,#9f9fab)')}${line('ma.chords','color:var(--tm-ink,#ececf1)')}
 ${sel('ma.rate','Chord change',O([[1,'Every bar'],[.5,'Every half bar'],[2,'Every two bars']]))}<div class="ftgr"><span></span><label class="gnxc"><input type="checkbox" data-a="ma.q7">Allow 7th chords</label></div>
 ${sel('ma.make','Make',O([['pad','Pads under it'],['keys','Keys (pushed chords)'],['stab','Chord stabs'],['bass','Bass line'],['ctr','Counter melody in the gaps']]))}
 <div class="ftgr"><span></span><label class="gnxc" title="The song's chord track gets the chords found, so the other tabs and the Push chord strip follow them"><input type="checkbox" data-a="ma.song">Also set the song's chords</label></div>
 ${sel('ma.mode','Apply',`<option value="rep">Replace the clip's notes</option><option value="add">Add to the notes</option>`)}`;
 const cp=el.querySelector('[data-pane="ch"]')||el.querySelector('[data-pane="me"]');if(cp)cp.insertAdjacentElement('afterend',pane);
 el.addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;if(b.dataset.a==='malisten'){e.stopPropagation();const s=gnmSrc(ftgClip());if(s){GNX.mt.delete(gnmSig(s));gnmAnalyse(s).then(()=>{if(GNX.prev)gnxPrevApply()})}}},true);
 el.addEventListener('change',e=>{const t=e.target,a=t.dataset&&t.dataset.a;if(!a||!a.startsWith('ma.'))return;e.stopImmediatePropagation();const k=a.slice(3),C=FTG.ma;
  if(t.type==='checkbox')C[k]=t.checked;else if(k==='rate')C[k]=+t.value;else C[k]=t.value;ftgPaint();gnxPrevSoon()},true);
 return el}
{const B=gnxBuild,P=gnxPaint;gnxBuild=function(){return gnmInject(B())};gnxPaint=function(){P();if(FTG.el&&FTG.el._gnm)gnmPaint()};
 Object.assign(FT_HOOKS.generators.gnx,{sources:gnmSources,analyse:gnmAnalyse,result:gnmResult,matchMake:gnmMake,matchCur:gnmCur,matchSong:gnmSongChords,viterbi:gnmViterbi})}
