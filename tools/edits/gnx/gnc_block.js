/* v0.000 (task GNC): Generate window, stage 2 (Ilja, 14 Dec 2026). A Chords tab: progressions per genre (two each), classics, the song's
   chord track or the Chord memory strip, in the piano roll key; colour (triads, 7ths, 9ths, sus), voicing (smooth voice leading, block,
   wide pad, open drop 2), rhythm (held, pushed, off-beat stabs, strum, arpeggio, the Euclid tab's pattern), chord length, register;
   it also writes the song's chord track (Ilja's pick) so Euclid bass, Melody and the Push chord strip follow; "Bass track from chords".
   Chord roles in the Instrument menu (Pad, Keys, Stabs, Guitar strum, Arpeggiated chords). Nine more genres (20 in all).
   Save your own presets (all settings of the window, kept in this browser) under "My presets" in the Instrument menu.
   Same off switch as GNX (UI.gnxX=false). No loop, timer or canvas of its own. */
FTG.ch={prog:'g0',bpc:1,ext:'7',voi:'lead',rh:'whole',oct:60,len:2,mode:'rep',song:true};
Object.assign(GNX.G,{
 'Trance':{sw:50,prog:[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']],alt:[[0,'min'],[10,'maj'],[8,'maj'],[7,'maj']],kick:[16,4,0,.25,.4,'flat',100,0],snare:[16,2,4,.25,.5,'flat',100,0],hats:[16,12,0,.25,.25,'beat',100,0],ohat:[16,4,2,.25,.5,'flat',100,0],perc:[16,5,2,.25,.3,'rand',80,0],bass:[16,12,1,.25,.6,'flat',100,0]},
 'Dubstep':{sw:50,prog:[[0,'min'],[1,'maj'],[0,'min'],[8,'maj']],alt:[[0,'min'],[5,'min'],[8,'maj'],[7,'maj']],kick:[16,3,0,.25,.6,'flat',100,0],snare:[8,1,4,.5,.6,'flat',100,0],hats:[16,8,0,.25,.3,'beat',100,10],ohat:[16,1,14,.25,.6,'flat',60,0],perc:[16,3,5,.25,.3,'rand',70,0],bass:[8,3,0,.5,1.5,'flat',100,0,1]},
 'UK garage':{sw:62,prog:[[0,'min7'],[5,'min7'],[10,'dom7'],[3,'maj7']],alt:[[8,'maj7'],[7,'min7'],[0,'min7'],[0,'min7']],kick:[16,3,0,.25,.5,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,8,1,.25,.3,'beat',100,10],ohat:[16,4,2,.25,.5,'flat',90,0],perc:[16,5,3,.25,.3,'rand',80,0],bass:[16,3,0,.25,1.2,'flat',100,0]},
 'Hip-hop (boom bap)':{sw:58,prog:[[0,'min7'],[5,'min7'],[0,'min7'],[8,'maj7']],alt:[[0,'min'],[10,'maj'],[8,'maj'],[7,'maj']],kick:[16,3,0,.25,.6,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,8,0,.25,.4,'beat',100,0],ohat:[16,1,14,.25,.6,'flat',60,0],perc:[16,2,7,.25,.4,'flat',70,0],bass:[16,3,0,.25,1.5,'flat',100,0,1]},
 'R&B / neo-soul':{sw:60,prog:[[5,'min7'],[10,'dom7'],[3,'maj7'],[8,'maj7']],alt:[[8,'maj7'],[7,'min7'],[0,'min7'],[5,'min7']],kick:[16,3,0,.25,.6,'flat',100,0],snare:[16,2,4,.25,.7,'flat',100,0],hats:[16,8,0,.25,.4,'rand',95,0],ohat:[16,1,14,.25,.6,'flat',60,0],perc:[16,5,1,.25,.3,'rand',60,0],bass:[16,4,0,.25,1.2,'flat',100,0]},
 'Amapiano':{sw:56,prog:[[3,'maj7'],[5,'min7'],[0,'min7'],[10,'maj']],alt:[[0,'min7'],[8,'maj7'],[5,'min7'],[10,'dom7']],kick:[16,4,0,.25,.5,'flat',100,0],snare:[16,2,4,.25,.5,'flat',100,0],hats:[16,12,0,.25,.25,'rand',90,0],ohat:[16,4,2,.25,.5,'flat',90,0],perc:[16,16,0,.25,.2,'ramp',90,0],bass:[16,5,3,.25,.8,'beat',100,0]},
 'Reggaeton':{sw:50,prog:[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']],alt:[[0,'min'],[5,'min'],[10,'maj'],[3,'maj']],kick:[16,4,0,.25,.5,'flat',100,0],snare:[8,3,0,.25,.4,'beat',100,0],hats:[16,8,0,.25,.3,'beat',100,0],ohat:[16,2,6,.25,.5,'flat',80,0],perc:[16,5,0,.25,.3,'rand',80,0],bass:[8,3,0,.25,.9,'flat',100,0]},
 'Synthwave':{sw:50,bm:'oct',prog:[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']],alt:[[8,'maj'],[10,'maj'],[0,'min'],[0,'min']],kick:[16,4,0,.25,.5,'flat',100,0],snare:[16,2,4,.25,.7,'flat',100,0],hats:[16,8,0,.25,.4,'beat',100,0],ohat:[16,4,2,.25,.5,'flat',70,0],perc:[16,4,2,.25,.3,'flat',80,0],bass:[8,8,0,.5,.8,'beat',100,0]},
 'Ambient / cinematic':{sw:50,prog:[[0,'min'],[8,'maj7'],[5,'min'],[3,'maj7']],alt:[[0,'min7'],[10,'maj'],[8,'maj7'],[8,'maj7']],kick:[16,1,0,.25,1,'flat',100,0],snare:[16,1,8,.25,1,'flat',60,0],hats:[16,4,2,.25,.5,'rand',70,0],ohat:[16,1,14,.25,1,'flat',40,0],perc:[16,3,5,.25,.5,'rand',50,0],bass:[16,1,0,.25,16,'flat',100,0,1]}});
{const A={'House':[[0,'min'],[5,'min7'],[8,'maj7'],[7,'min7']],'Techno':[[0,'min'],[1,'maj'],[0,'min'],[10,'maj']],'Eurotechno':[[0,'min'],[10,'maj'],[8,'maj'],[10,'maj']],'Trap':[[0,'min'],[1,'maj'],[8,'maj'],[7,'maj']],
 'Phonk':[[0,'min'],[1,'maj'],[0,'min'],[7,'maj']],'Drum & bass':[[0,'min7'],[5,'min7'],[8,'maj7'],[10,'dom7']],'Afrobeats':[[3,'maj'],[10,'maj'],[0,'min'],[8,'maj']],'Lo-fi hip-hop':[[8,'maj7'],[7,'min7'],[5,'min7'],[3,'maj7']],
 'Pop':[[3,'maj'],[10,'maj'],[0,'min'],[8,'maj']],'Psytrance':[[0,'min'],[1,'maj'],[0,'min'],[0,'min']],'Hardcore / hardstyle':[[0,'min'],[10,'maj'],[8,'maj'],[7,'maj']]};for(const k in A)if(GNX.G[k]&&!GNX.G[k].alt)GNX.G[k].alt=A[k]}
GNX.CLS=[['pop','Pop: I V vi IV',[[3,'maj'],[10,'maj'],[0,'min'],[8,'maj']]],['sad','Sad: vi IV I V',[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']]],['fif','50s: I vi IV V',[[3,'maj'],[0,'min'],[8,'maj'],[10,'maj']]],
 ['epic','Epic: i VI VII i',[[0,'min'],[8,'maj'],[10,'maj'],[0,'min']]],['and','Andalusian: i VII VI V',[[0,'min'],[10,'maj'],[8,'maj'],[7,'maj']]],['jazz','Jazz: ii V I I',[[5,'min7'],[10,'dom7'],[3,'maj7'],[3,'maj7']]],
 ['soul','Neo-soul: ii V I vi',[[5,'min7'],[10,'dom7'],[3,'maj7'],[0,'min7']]],['dor','Dorian: i IV',[[0,'min7'],[5,'dom7']]],['dark','Dark: i iv i V',[[0,'min'],[5,'min'],[0,'min'],[7,'maj']]]];
GNX.ROLES.push(['pad','Pad','ch'],['keys','Keys / piano','ch'],['stabs','Stabs and chops','ch'],['strum','Guitar strum','ch'],['arpch','Arpeggiated chords','ch']);
GNX.CR={pad:{voi:'spread',rh:'whole',ext:'7',oct:60,bpc:1},keys:{voi:'lead',rh:'push',ext:'7',oct:60,bpc:1},stabs:{voi:'lead',rh:'stab',ext:'tri',oct:64,len:2,bpc:1},strum:{voi:'drop2',rh:'strum',ext:'tri',oct:57,len:2,bpc:1},arpch:{voi:'lead',rh:'arp',ext:'7',oct:60,len:3,bpc:1}};
GNX.urole='';
const GNC_KEY='fortuan.gnx.presets';
function gncUser(){try{const a=JSON.parse(localStorage.getItem(GNC_KEY)||'[]');return Array.isArray(a)?a:[]}catch(e){return[]}}
function gncUserSet(a){try{localStorage.setItem(GNC_KEY,JSON.stringify(a))}catch(e){toast('Could not save the preset here.')}}
const gncCopy=x=>x==null?x:JSON.parse(JSON.stringify(x));
async function gncSave(){const r=gnxRole(),nm=await askText('Name of the preset',(r?r[1]:FTG.tab==='me'?'Melody':FTG.tab==='ch'?'Chords':'Pattern')+' · '+GNX.g);if(!nm||!String(nm).trim())return;
 const a=gncUser(),p={name:String(nm).trim().slice(0,60),g:GNX.g,base:GNX.role,tab:FTG.tab==='tr'?'eu':FTG.tab,eu:gncCopy(FTG.eu),kit:gncCopy(FTG.kit),me:gncCopy(FTG.me),ch:gncCopy(FTG.ch),kitL:GNX.kitL};
 const i=a.findIndex(x=>x.name===p.name);if(i>=0)a[i]=p;else a.push(p);gncUserSet(a);GNX.urole='u:'+(i>=0?i:a.length-1);gncRoleOpts();ftgPaint();toast('Saved the preset "'+p.name+'".')}
function gncLoad(i){const p=gncUser()[i];if(!p)return false;GNX.g=GNX.G[p.g]?p.g:GNX.g;GNX.role=p.base||'';GNX.urole='u:'+i;
 if(p.eu)Object.assign(FTG.eu,p.eu);FTG.kit=p.kit||null;if(p.me)Object.assign(FTG.me,p.me);if(p.ch)Object.assign(FTG.ch,p.ch);GNX.kitL=p.kitL||'kick';FTG.tab=p.tab||'eu';return true}
function gncDel(){const m=/^u:(\d+)$/.exec(GNX.urole||'');if(!m)return;const a=gncUser(),p=a[+m[1]];if(!p)return;a.splice(+m[1],1);gncUserSet(a);GNX.urole='';gncRoleOpts();ftgPaint();toast('Deleted the preset "'+p.name+'".')}
function gncRoleOpts(){const el=FTG.el;if(!el)return;const s=el.querySelector('[data-a="g.role"]');if(!s)return;let g=s.querySelector('optgroup[data-u]');const a=gncUser();
 if(!g){g=document.createElement('optgroup');g.dataset.u='1';g.label='My presets';s.appendChild(g)}g.innerHTML=a.map((p,i)=>`<option value="u:${i}">${String(p.name).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';')}</option>`).join('');g.hidden=!a.length}
/* chords */
const gncName=(r,q)=>((typeof FTC==='object'&&FTC.NN)||['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'])[((r%12)+12)%12]+(((typeof FTC==='object'&&FTC.Q&&FTC.Q[q])||['',0])[0]);
function gncQual(q,ext,r){const base=gnxQ(q),minor=base[1]===3,dim=base[2]===6;let iv=base.slice(0,3),out=q;
 if(ext==='7'||ext==='9'){let dom=q==='dom7';if(base.length<=3&&!minor&&!dim&&r!=null){const K=gnxKey(),sc=K.pcs.length===7?K.pcs:[0,2,3,5,7,8,10].map(x=>(x+K.tonic)%12);dom=!sc.includes((r+11)%12)}
  if(base.length>3)iv=base.slice();else iv.push(minor?10:dim?9:(dom?10:11));out=dom?'dom7':minor&&!dim?'min7':dim?q:(base.length>3?q:'maj7');if(ext==='9')iv.push(14)}
 else if(ext==='sus2'&&!dim){iv=[0,2,7];out='sus2'}else if(ext==='sus4'&&!dim){iv=[0,5,7];out='sus4'}else out=(q==='min7'?'min':q==='maj7'||q==='dom7'?'maj':q);return{iv,q:out}}
/* chord list over the clip: [{s (clip beat), l, r, q}] */
function gncChords(o){const c=o.c,a=c.off||0,len=c.len,C=FTG.ch,K=gnxKey(),out=[];
 if(C.prog==='track'){for(const h of(typeof ftcList==='function'?ftcList():[])){const s0=Math.max(h.b,c.start),e0=Math.min(h.b+h.l,c.start+len);if(e0-s0>1e-6)out.push({s:a+s0-c.start,l:e0-s0,r:h.r,q:h.q})}return out}
 let seq=null;
 if(C.prog==='memory'){try{const cf=cmbCfg(),st=cf.ps&&cf.ps[cf.p];seq=(st&&st.ch||[]).filter(Boolean).map(x=>{const iv=cmbQ(x.q)[3]||[0,4,7],m=iv[1]===3;return{r:x.r|0,q:iv.length>3?(m?'min7':iv[3]===10?'dom7':'maj7'):(m?(iv[2]===6?'dim':'min'):'maj')}})}catch(e){seq=null}if(!seq||!seq.length)return[]}
 else{const G=GNX.G[GNX.g]||GNX.G.House,cl=GNX.CLS.find(x=>'c:'+x[0]===C.prog),pr=cl?cl[2]:C.prog==='g1'&&G.alt?G.alt:G.prog;seq=pr.map(p=>({r:(K.tonic+p[0])%12,q:p[1]}))}
 const L=Math.max(.5,C.bpc||1)*4;for(let i=0,s=0;s<len-1e-9;i++,s+=L){const h=seq[i%seq.length];out.push({s:a+s,l:Math.min(L,len-s),r:h.r,q:h.q})}return out}
function gncVoice(r,iv,voi,center,prev){const root=gnxNear(r,center-5),close=iv.map(i=>root+i);let ps=close;
 if(voi==='spread'){ps=[root-12,root+(iv[2]||7),root+(iv[1]||4)+12].concat(iv.slice(3).map(i=>root+i+12))}
 else if(voi==='lead'||voi==='drop2'){const cand=[];for(let inv=0;inv<iv.length;inv++)for(const sh of[-12,0,12])cand.push(close.map((p,k)=>p+(k<inv?12:0)+sh).sort((x,y)=>x-y));
  const mid=v=>v.reduce((s,p)=>s+p,0)/v.length,cost=v=>{let m=Math.abs(mid(v)-center)*(prev?.35:1);if(prev){const a=v,b=prev;for(let k=0;k<Math.min(a.length,b.length);k++)m+=Math.abs(a[k]-b[k])}return m};
  ps=cand.sort((x,y)=>cost(x)-cost(y))[0].slice();if(voi==='drop2'&&ps.length>2){const d=ps.splice(ps.length-2,1)[0];ps.unshift(d-12)}}
 return ps.filter(p=>p>=0&&p<=127).sort((x,y)=>x-y)}
function gncMake(o){const C=FTG.ch,list=gncChords(o),out=[],nl=gnxLenFrom(gnxLenTo(C.len,.25),.25)*.25;let prev=null;
 list.forEach((h,ci)=>{const Q=gncQual(h.q,C.ext,h.r),ps=gncVoice(h.r,Q.iv,C.voi,C.oct,prev);prev=C.voi==='lead'?ps:null;if(!ps.length)return;
  const add=(s,l,v,strum)=>{if(s>=h.s+h.l-1e-9)return;ps.forEach((p,k)=>{const off=strum?(strum>0?k:ps.length-1-k)*.03:0;out.push({p,s:s+off,l:Math.max(1/64,Math.min(l,h.s+h.l-s)-off),v})})};
  const bars=Math.max(1,Math.round(h.l/4));
  if(C.rh==='whole')add(h.s,h.l-.02,.78);
  else if(C.rh==='push'){const s=ci>0?h.s-.5:h.s;ps.forEach(p=>out.push({p,s:Math.max(0,s),l:h.l+(ci>0?.5:0)-.02,v:.8}))}
  else if(C.rh==='stab'){for(let b=0;b*4<h.l-1e-9;b++)for(const x of[.5,1.5,2.5,3.5])add(h.s+b*4+x,nl,.88)}
  else if(C.rh==='strum'){for(let b=0;b*4<h.l-1e-9;b++)[[0,1,.86],[1.5,-1,.66],[2,1,.8],[3,-1,.66]].forEach(([x,dir,v])=>add(h.s+b*4+x,Math.max(nl,.4),v,dir))}
  else if(C.rh==='arp'){const seq=ps.concat(ps.map(p=>p+12)).filter(p=>p<=127);for(let k=0;k*.25<h.l-1e-9;k++){out.push({p:seq[k%seq.length],s:h.s+k*.25,l:Math.max(1/64,Math.min(nl,h.l-k*.25)),v:k%4?.62:.86})}}
  else if(C.rh==='euclid'){const E=FTG.eu,pat=ftgEuclid(E.steps,E.hits,E.rot),d=E.res;for(let j=0;j*d<h.l-1e-9;j++){const g=Math.round((h.s-(o.c.off||0))/d)+j;if(pat[g%E.steps])add(h.s+j*d,d*Math.max(.25,E.len),.85)}}});
 return gnxCutSame(out)}
function gncSongChords(o){const C=FTG.ch;if(!C.song||C.prog==='track')return 0;const c=o.c,list=gncChords(o);if(!list.length)return 0;const a=c.off||0,b0=c.start,b1=c.start+c.len;
 if(!Array.isArray(S.chords))S.chords=[];S.chords=S.chords.filter(x=>x.b+x.l<=b0+1e-6||x.b>=b1-1e-6);
 for(const h of list)S.chords.push({b:+(b0+h.s-a).toFixed(5),l:+h.l.toFixed(5),r:h.r,q:gncQual(h.q,C.ext,h.r).q});S.chords.sort((x,y)=>x.b-y.b);
 try{if(typeof FTC==='object'&&FTC.open)ftcPaint()}catch(e){}changed(false);dirty=true;return list.length}
function gncBass(){const o=ftgClip();if(!o){toast('Open a MIDI clip in the piano roll first.');return}if(FTG.ch.prog!=='track'){const k=FTG.ch.song;FTG.ch.song=true;gncSongChords(o);FTG.ch.song=k}if(typeof ftcToTrack==='function')ftcToTrack('bass')}
function gncPreset(role){const d=GNX.CR[role]||GNX.CR.pad;Object.assign(FTG.ch,d);if(/Lo-fi|R&B|garage|Amapiano/.test(GNX.g)&&FTG.ch.ext!=='tri')FTG.ch.ext='9';if(FTG.ch.prog==='track'||FTG.ch.prog==='memory'){}else FTG.ch.prog='g0';FTG.tab='ch'}
function gncVary(){const C=FTG.ch,order=['g0','g1'].concat(GNX.CLS.map(x=>'c:'+x[0]));if(C.prog==='track'||C.prog==='memory'){C.voi=C.voi==='lead'?'drop2':C.voi==='drop2'?'spread':'lead';return}const i=order.indexOf(C.prog);C.prog=order[(i+1)%order.length]}
function gncPaint(){const el=FTG.el;if(!el)return;const q=s=>el.querySelector(s),C=FTG.ch,o=ftgClip(),v=(a,x)=>{const e=q('[data-a="'+a+'"]');if(!e)return;if(e.type==='checkbox')e.checked=!!x;else if(e.value!==String(x))e.value=x};
 const G=GNX.G[GNX.g]||GNX.G.House,K=gnxKey(),nm=pr=>pr.map(p=>gncName((K.tonic+p[0])%12,p[1])).join(' ');
 const ps=q('[data-a="ch.prog"]');if(ps){ps.innerHTML=`<optgroup label="${GNX.g}"><option value="g0">${nm(G.prog)}</option>${G.alt?`<option value="g1">${nm(G.alt)}</option>`:''}</optgroup><optgroup label="Classics">${GNX.CLS.map(x=>`<option value="c:${x[0]}">${x[1]}</option>`).join('')}</optgroup><optgroup label="From the song"><option value="track">The song's chord track</option><option value="memory">The Chord memory strip</option></optgroup>`}
 for(const k of['prog','bpc','ext','voi','rh','oct','mode','song'])v('ch.'+k,C[k]);v('ch.lenv',gnxLenTo(C.len,.25));const lo=q('[data-o="ch.lenv"]');if(lo)lo.textContent=gnxLenTxt(C.len,.25);
 const lr=q('[data-a="ch.lenrow"]');if(lr)lr.hidden=!(C.rh==='stab'||C.rh==='strum'||C.rh==='arp');
 const chips=q('[data-a="ch.chips"]');if(chips){let L=[];try{L=o?gncChords(o):[]}catch(e){}chips.textContent=L.length?L.slice(0,8).map(h=>gncName(h.r,gncQual(h.q,C.ext,h.r).q)).join('  ·  ')+(L.length>8?'  …':''):(C.prog==='track'?'The song has no chords here yet.':C.prog==='memory'?'The Chord memory strip is empty.':'')}
 const sr=q('[data-a="g.role"]');if(sr&&GNX.urole)sr.value=GNX.urole;const dl=q('[data-a="udel"]');if(dl)dl.hidden=!/^u:/.test(GNX.urole||'')}
function gncInject(el){if(!el||el._gnc)return el;el._gnc=true;
 const tb=el.querySelector('[data-tab="me"]');if(tb)tb.insertAdjacentHTML('afterend','<button data-tab="ch" title="Chord progressions in the key, as pads, keys, stabs, strums or arpeggios">Chords</button>');
 const rs=el.querySelector('[data-a="g.role"]');if(rs){const g=document.createElement('optgroup');g.label='Chords';g.innerHTML=GNX.ROLES.filter(r=>r[2]==='ch').map(r=>`<option value="${r[0]}">${r[1]}</option>`).join('');const u=rs.querySelector('optgroup[data-u]');rs.insertBefore(g,u||null)}
 const sel=(a,t,opts,x)=>`<div class="ftgr"><span>${t}</span><select data-a="${a}" title="${x||''}">${opts}</select></div>`,O=a=>a.map(v=>`<option value="${v[0]}">${v[1]}</option>`).join('');
 const pane=document.createElement('div');pane.dataset.pane='ch';pane.hidden=true;
 pane.innerHTML=`${sel('ch.prog','Chords','','In the piano roll key; A minor when there is none')}<div class="ftgr"><span></span><small data-a="ch.chips" style="width:auto;flex:1;text-align:left;white-space:normal;font-size:12px;color:var(--tm-ink,#ececf1)"></small></div>
 ${sel('ch.bpc','Each chord',O([[.5,'Half a bar'],[1,'One bar'],[2,'Two bars']]))}${sel('ch.ext','Colour',O([['tri','Triads'],['7','Add 7ths'],['9','Add 7ths and 9ths'],['sus2','Sus 2'],['sus4','Sus 4']]))}
 ${sel('ch.voi','Voicing',O([['lead','Smooth (voice leading)'],['block','Block'],['spread','Wide pad'],['drop2','Open (drop 2)']]),'How the notes of each chord are stacked')}
 ${sel('ch.rh','Rhythm',O([['whole','Held'],['push','Pushed (comes in early)'],['stab','Off-beat stabs'],['strum','Strum'],['arp','Arpeggio'],['euclid','The Euclid tab\u2019s pattern']]))}
 ${sel('ch.oct','Register',O([[48,'Low (around C3)'],[60,'Middle (around C4)'],[72,'High (around C5)']]))}
 <div data-a="ch.lenrow"><div class="ftgr"><span>Length</span><input type="range" min="0" max="1000" step="1" data-a="ch.lenv" title="Note length of stabs, strums and arpeggios"><small data-o="ch.lenv"></small></div></div>
 <div class="ftgr"><span></span><label class="gnxc" title="The song's chord track gets these chords, so Euclid bass, Melody and the Push chord strip follow them"><input type="checkbox" data-a="ch.song">Also set the song's chords</label></div>
 ${sel('ch.mode','Apply',`<option value="rep">Replace the clip's notes</option><option value="add">Add to the notes</option>`)}
 <div class="ftgr"><span></span><button data-a="chbass" title="A new track with the chord roots, from the song's chord track">Bass track from chords</button></div>`;
 const mp=el.querySelector('[data-pane="me"]');if(mp)mp.insertAdjacentElement('afterend',pane);
 const f=el.querySelector('.gnxf');if(f){const v=f.querySelector('[data-a="var"]');if(v)v.insertAdjacentHTML('afterend','<button data-a="usave" title="Save all settings of this window as your own preset">Save</button><button data-a="udel" title="Delete this preset" hidden>Delete</button>')}
 el.addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;const a=b.dataset.a;if(a==='usave'){gncSave();e.stopPropagation()}else if(a==='udel'){gncDel();e.stopPropagation()}else if(a==='chbass'){gncBass();e.stopPropagation()}},true);
 el.addEventListener('change',e=>{const t=e.target,a=t.dataset&&t.dataset.a;if(!a)return;
  if(a==='g.role'&&/^u:\d+$/.test(t.value)){e.stopImmediatePropagation();if(GNX.prev)gnxPrevOff(false);gncLoad(+t.value.slice(2));ftgPaint();return}
  if(a==='g.role'||a==='g.genre'){GNX.urole=''}
  if(!a.startsWith('ch.'))return;e.stopImmediatePropagation();const k=a.slice(3),C=FTG.ch;
  if(k==='lenv')C.len=gnxLenFrom(+t.value,.25);else if(k==='song')C.song=t.checked;else if(k==='bpc'||k==='oct')C[k]=+t.value;else C[k]=t.value;ftgPaint();gnxPrevSoon()},true);
 el.addEventListener('input',e=>{const t=e.target;if(t.dataset&&t.dataset.a==='ch.lenv'){e.stopImmediatePropagation();FTG.ch.len=gnxLenFrom(+t.value,.25);ftgPaint();gnxPrevSoon()}},true);
 gncRoleOpts();return el}
{const B=gnxBuild,P=gnxPaint;gnxBuild=function(){return gncInject(B())};gnxPaint=function(){P();if(FTG.el&&FTG.el._gnc)gncPaint()};
 Object.assign(FT_HOOKS.generators.gnx,{chords:gncChords,chordMake:gncMake,songChords:gncSongChords,save:gncSave,load:gncLoad,user:gncUser,bass:gncBass,voice:gncVoice})}
