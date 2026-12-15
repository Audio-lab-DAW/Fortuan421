"""task UHX (Ilja, 15 Dec 2026): compact undo / redo history pop-ups. Run from the repo root: python3 tools/edits/uhx/uhx_edit.py"""
import sys
P='index.html';s=open(P,encoding='utf-8').read()
if 'task UHX' in s:sys.exit('already applied')
ANCHOR="/* ===== end of live fix: visual undo history ===== */"
assert s.count(ANCHOR)==1
BLOCK=r'''
/* ===== task UHX (Ilja, 15 Dec 2026): the undo history, redone. Right-click Undo = the steps you can undo, right-click Redo = the steps
   you can redo (the Time Machine button keeps the undo list). One compact pop-up of its own (#uhx) that scrolls (wheel, trackpad,
   scroll bar; its own scroller, so nothing behind it catches the wheel), wider, smaller text. Each row: a floating line icon in the
   changed track's colour (no tile), the action (Moved, Deleted, Quantized ...), the name of what changed (cut short when long) and,
   in a smaller line under it, what exactly changed (bar 5 → bar 7, gain −3.0 → −1.0 dB, quantize 1/16, Compressor · threshold ...).
   The exact action comes from a diff of the two states, and where the app said what it did (the quiet 'you did X' notice right after
   the step, or the menu item that made it) that text is kept with the step (UHX.meta, by snapshot) and wins.
   Clicking a row jumps to that state with ONE restore (the old menu ran undo() once per step). Rows fill in a few at a time
   (8 ms slices on a timer: the app's frame batch may sleep while idle) and are cached per pair of snapshots, so a long history never freezes; nothing runs while it is closed.
   UI.uhx=false brings the old menu back. */
const UHX={v:'1.595',/*REL*/meta:new Map(),desc:new Map(),last:{t:0,k:''},act:{t:0,l:''},el:null,job:0,
 on(){try{return UI.uhx!==false}catch(e){return true}},
 key(x){return !x?'':x[0]==='@'?x.slice(1,x.indexOf('|'))+':'+x.length:'n:'+x.length},
 setMeta(k,m){if(!k||!m)return;UHX.meta.set(k,m);if(UHX.meta.size>400)UHX.meta.delete(UHX.meta.keys().next().value)},
 short(t){t=String(t||'').replace(/\s+/g,' ').trim();const m=/^(.{6,90}?[.!?])(\s|$)/.exec(t);t=(m?m[1]:t).replace(/[.!]$/,'');return t.length>80?t.slice(0,78)+'…':t}};
/* the step's own words: the menu item that made it, or what the app said right after it */
document.addEventListener('pointerup',e=>{try{const b=e.target.closest&&e.target.closest('#ctxm button[data-i],#ctxm [role=menuitem]');if(b){const l=(b.querySelector('.ml,span')||b).textContent.replace(/\s+/g,' ').trim();if(l)UHX.act={t:performance.now(),l:l.slice(0,60)}}}catch(x){}},true);
{const _p=pushUndo;pushUndo=function(){const n=UNDO.length,top=UNDO[n-1];const r=_p.apply(this,arguments);try{const t2=UNDO[UNDO.length-1];if(t2&&t2!==top){const k=UHX.key(t2),now=performance.now();UHX.last={t:now,k};if(now-UHX.act.t<900)UHX.setMeta(k,{a:UHX.act.l})}}catch(e){}return r}}
{const _n=notify;notify=function(o){try{const t=typeof o==='string'?o:o&&o.text;if(t&&UHX.last.k&&performance.now()-UHX.last.t<900&&(typeof NTQ!=='object'||NTQ.kind(typeof o==='string'?{text:o}:o)==='quiet')){const m=UHX.meta.get(UHX.last.k)||{};if(!m.h){m.h=UHX.short(t);UHX.setMeta(UHX.last.k,m)}}}catch(e){}return _n.apply(this,arguments)}}
try{window.notify=notify;OV_HOOKS.notify=notify}catch(e){}
/* a step's words follow it from the undo stack to the redo stack and back */
{const _u=undo,_r=redo;
 undo=function(){const k=UHX.key(UNDO[UNDO.length-1]),n=REDO.length;const r=_u.apply(this,arguments);try{if(REDO.length>n&&UHX.meta.has(k))UHX.setMeta(UHX.key(REDO[REDO.length-1]),UHX.meta.get(k))}catch(e){}return r};
 redo=function(){const k=UHX.key(REDO[REDO.length-1]),n=UNDO.length;const r=_r.apply(this,arguments);try{if(UNDO.length>n&&UHX.meta.has(k))UHX.setMeta(UHX.key(UNDO[UNDO.length-1]),UHX.meta.get(k))}catch(e){}return r}}
/* jump n steps back (or forward) with one restore */
function uhxJump(dir,n){if(n<1)return;try{if(typeof chgOn==='function'&&chgOn())return}catch(e){}
 const from=dir<0?UNDO:REDO,to=dir<0?REDO:UNDO;if(n>from.length)n=from.length;if(!n)return;if(n===1){dir<0?undo():redo();return}
 const k0=UHX.key(from[from.length-1]),s0=undoSnap();to.push(s0);if(UHX.meta.has(k0))UHX.setMeta(UHX.key(s0),UHX.meta.get(k0));
 for(let i=1;i<n;i++)to.push(from.pop());const target=from.pop();restore(target);try{if(typeof p1bAny==='function'&&p1bAny())p1All()}catch(e){}}
/* ---- what changed between two states ---- */
const UHX_F={fi:'fade in',fo:'fade out',gain:'gain',rev:'reverse',warp:'warp',loop:'loop',color:'colour',envShow:'shown lanes',env:'automation',envL:'automation',tr:'transpose',pitch:'pitch',st:'semitones',vel:'velocity',speed:'speed',cd:'clip devices',rp:'repeats',kind:'kind',link:'link',sends:'sends',arm:'arm',out:'output',in:'input',h:'height',fold:'fold',grp:'group',inst:'instrument',fx:'effects',lanes:'lanes',auto:'automation',cmp:'comping',takes:'takes'};
function uhxBar(b){try{const p=barPos(b);const ib=p.inBar;return 'bar '+(p.bar+1)+(ib>1e-6?'.'+(Math.floor(ib+1e-6)+1)+(Math.abs(ib-Math.round(ib))>1e-3?'+':''):'')}catch(e){return 'bar '+(Math.floor(b/4)+1)}}
function uhxLen(b){b=Math.abs(+b||0);if(b>=4&&Math.abs(b/4-Math.round(b/4))<1e-6){const n=Math.round(b/4);return n+' bar'+(n>1?'s':'')}
 const F=[[1,'1 beat'],[2,'2 beats'],[3,'3 beats'],[.5,'1/8'],[.25,'1/16'],[.125,'1/32'],[1/3,'1/8T'],[1/6,'1/16T'],[.75,'3/16'],[1.5,'1.5 beats']];for(const[v,l]of F)if(Math.abs(b-v)<1e-4)return l;return (Math.round(b*100)/100)+' beats'}
const uhxDb=v=>{v=+v;if(!(v>0))return '−∞ dB';const d=20*Math.log10(v);return (d>0?'+':d<0?'−':'')+Math.abs(d).toFixed(1)+' dB'};
const uhxPan=v=>{v=+v||0;if(Math.abs(v)<.005)return 'C';return (v<0?'L':'R')+Math.round(Math.abs(v)*100)};
const uhxNum=(v,u)=>{if(typeof v!=='number')return String(v);const a=Math.abs(v),s=a>=100?Math.round(v):a>=10?v.toFixed(1):a>=1?v.toFixed(2):v.toFixed(3);return (+s===Math.round(+s)?String(Math.round(+s)):String(+s))+(u?(/^[%:]/.test(u)?'':' ')+u:'')};
const uhxJ=x=>{try{return JSON.stringify(x)}catch(e){return ''}};
/* automation compared by its points only (a restore re-normalises envL/env, which is no change) */
const UHX_ENV=new Set(['env','envL','envShow','envBox','envCov','envFull']);
function uhxEnvSig(c){const P=[];const L=c&&c.envL;if(L&&Object.keys(L).length){for(const k in L)for(const b of L[k]||[])for(const q of(b&&b.pts)||[])P.push(k+':'+(+q.b).toFixed(5)+':'+(+q.v).toFixed(5))}else for(const k in(c&&c.env)||{})for(const q of c.env[k]||[])if(q)P.push(k+':'+(+q.b).toFixed(5)+':'+(+q.v).toFixed(5));return P.sort().join('|')}
function uhxClipReal(o,c){for(const k of new Set([...Object.keys(o),...Object.keys(c)]))if(!UHX_ENV.has(k)&&uhxJ(o[k])!==uhxJ(c[k]))return true;return uhxEnvSig(o)!==uhxEnvSig(c)}
const uhxNote=p=>{try{return nname(p)}catch(e){return 'note '+p}};
function uhxNotes(a,b){a=a||[];b=b||[];const d=b.length-a.length;
 if(d>0){const nw=b.filter(n=>!a.some(o=>o.p===n.p&&Math.abs(o.s-n.s)<1e-6));return['Added',d===1&&nw[0]?uhxNote(nw[0].p)+' at '+uhxBar(nw[0].s):d+' notes','note']}
 if(d<0){const gone=a.filter(n=>!b.some(o=>o.p===n.p&&Math.abs(o.s-n.s)<1e-6));return['Removed',d===-1&&gone[0]?uhxNote(gone[0].p)+' at '+uhxBar(gone[0].s):(-d)+' notes','note']}
 const ch=[];for(let i=0;i<a.length;i++){const x=a[i],y=b[i];if(!x||!y)continue;if(x.p!==y.p||Math.abs(x.s-y.s)>1e-7||Math.abs(x.l-y.l)>1e-7||Math.abs((x.v||0)-(y.v||0))>1e-6)ch.push([x,y])}
 if(!ch.length)return['Edited','note details','note'];const n=ch.length,N=n===1?uhxNote(ch[0][1].p):n+' notes';
 const dp=ch.map(([x,y])=>y.p-x.p),ds=ch.map(([x,y])=>y.s-x.s),dl=ch.map(([x,y])=>y.l-x.l),dv=ch.map(([x,y])=>(y.v||0)-(x.v||0));
 const same=A=>A.every(v=>Math.abs(v-A[0])<1e-6),zero=A=>A.every(v=>Math.abs(v)<1e-7);
 if(!zero(dp)&&zero(ds)&&zero(dl)&&same(dp)){const k=dp[0];return['Transposed',N+(Math.abs(k)===12?(k>0?' up an octave':' down an octave'):' '+(k>0?'+':'−')+Math.abs(k)+' semitone'+(Math.abs(k)>1?'s':'')),'note']}
 if(zero(dp)&&!zero(ds)&&zero(dl)){if(same(ds))return['Moved',N+' '+(ds[0]>0?'later':'earlier')+' by '+uhxLen(ds[0]),'note'];
  for(const g of[1,.5,.25,.125,1/3,1/6,1/12,.0625])if(ch.every(([x,y])=>Math.abs(y.s/g-Math.round(y.s/g))<1e-4)&&ch.some(([x,y])=>Math.abs(x.s/g-Math.round(x.s/g))>1e-4))return['Quantized',N+' to '+uhxLen(g),'quant'];return['Moved',N+' (timing)','note']}
 if(zero(dp)&&zero(ds)&&!zero(dl)&&zero(dv))return['Changed',(same(dl)?N+' '+(dl[0]>0?'longer':'shorter')+' by '+uhxLen(dl[0]):'length of '+N),'note'];
 if(zero(dp)&&zero(ds)&&zero(dl)&&!zero(dv)){const v0=ch.reduce((s,[x])=>s+(x.v||0),0)/n,v1=ch.reduce((s,[,y])=>s+(y.v||0),0)/n;return['Velocity',N+' '+Math.round(v0*127)+' → '+Math.round(v1*127),'vel']}
 return['Edited',N,'note']}
function uhxParams(pa,pb,def){pa=pa||{};pb=pb||{};const out=[];for(const k of new Set([...Object.keys(pa),...Object.keys(pb)])){const x=pa[k],y=pb[k];if(uhxJ(x)===uhxJ(y))continue;const u=def&&def[k]&&def[k][3]||'';out.push(typeof x==='number'&&typeof y==='number'?k+' '+uhxNum(x,u)+' → '+uhxNum(y,u):k)}return out}
function uhxFxName(f){try{return f.type==='vst3'?(f.name||f.p&&f.p.name||'VST3'):((FXDEF[f.type]||{}).name||f.name||f.type||'Effect')}catch(e){return 'Effect'}}
function uhxFx(fa,fb,where){fa=fa||[];fb=fb||[];const ia=new Map(fa.map(f=>[f.id,f])),ib=new Map(fb.map(f=>[f.id,f]));
 const ad=fb.filter(f=>!ia.has(f.id)),dl=fa.filter(f=>!ib.has(f.id));if(ad.length)return['Added',uhxFxName(ad[0]),'effect on '+where,'fx'];if(dl.length)return['Removed',uhxFxName(dl[0]),'effect from '+where,'fx'];
 if(fa.map(f=>f.id).join()!==fb.map(f=>f.id).join())return['Reordered','effects','on '+where,'fx'];
 for(const f of fb){const o=ia.get(f.id);if(!o||uhxJ(o)===uhxJ(f))continue;if(!!o.on!==!!f.on)return[f.on?'Turned on':'Bypassed',uhxFxName(f),'on '+where,'fx'];
  const ps=uhxParams(o.p,f.p,(FXDEF[f.type]||{}).p);return['Changed',uhxFxName(f),(ps.length?ps.slice(0,2).join(', ')+(ps.length>2?' +'+(ps.length-2):''):'settings')+' · '+where,'fx']}
 return null}
function uhxClip(o,c,ot,t){const nm=c.name||'clip';if(ot.id!==t.id)return['Moved',nm,ot.name+' → '+t.name+(o.start!==c.start?', '+uhxBar(o.start)+' → '+uhxBar(c.start):''),'move'];
 if(Math.abs((o.start||0)-(c.start||0))>1e-7&&Math.abs((o.len||0)-(c.len||0))<1e-7)return['Moved',nm,uhxBar(o.start)+' → '+uhxBar(c.start)+' ('+(c.start>o.start?'+':'−')+uhxLen(c.start-o.start)+')','move'];
 if(Math.abs((o.start||0)-(c.start||0))>1e-7)return['Trimmed',nm,'start '+uhxBar(o.start)+' → '+uhxBar(c.start),'resize'];
 if(Math.abs((o.len||0)-(c.len||0))>1e-7)return['Resized',nm,'length '+uhxLen(o.len)+' → '+uhxLen(c.len),'resize'];
 if(Math.abs((o.off||0)-(c.off||0))>1e-7)return['Slipped',nm,'content '+((c.off||0)>(o.off||0)?'later':'earlier')+' by '+uhxLen((c.off||0)-(o.off||0)),'move'];
 if(uhxJ(o.notes)!==uhxJ(c.notes)){const[v,d,k]=uhxNotes(o.notes,c.notes);return[v,nm,d,k]}
 if((o.gain||0)!==(c.gain||0)){const g=x=>(x>0?'+':x<0?'−':'')+Math.abs(x||0).toFixed(1)+' dB';return['Gain',nm,g(o.gain||0)+' → '+g(c.gain||0),'gain']}
 if((o.fi||0)!==(c.fi||0))return['Fade',nm,'fade in '+uhxLen(o.fi||0)+' → '+uhxLen(c.fi||0),'fade'];if((o.fo||0)!==(c.fo||0))return['Fade',nm,'fade out '+uhxLen(o.fo||0)+' → '+uhxLen(c.fo||0),'fade'];
 if(!!o.mute!==!!c.mute)return[c.mute?'Muted':'Unmuted',nm,'clip','mute'];if(o.name!==c.name)return['Renamed',nm,'“'+(o.name||'')+'” → “'+(c.name||'')+'”','name'];
 if(uhxEnvSig(o)!==uhxEnvSig(c)){const cnt=x=>{let n=0;for(const k in x||{}){const v=x[k];if(Array.isArray(v))for(const L of v)n+=L&&L.pts?L.pts.length:1}return n},a=cnt(o.envL||o.env),b=cnt(c.envL||c.env);return['Automation',nm,b>a?(b-a)+' point'+(b-a>1?'s':'')+' added':b<a?(a-b)+' point'+(a-b>1?'s':'')+' removed':'points moved','auto']}
 if(uhxJ(o.warp)!==uhxJ(c.warp)){const w0=o.warp||{},w1=c.warp||{};if(!!w0.on!==!!w1.on)return[w1.on?'Warped':'Unwarped',nm,'warp '+(w1.on?'on':'off'),'warp'];if(w0.mode!==w1.mode)return['Warped',nm,'mode '+(w0.mode||'?')+' → '+(w1.mode||'?'),'warp'];const m0=(w0.m||w0.markers||[]).length,m1=(w1.m||w1.markers||[]).length;return['Warped',nm,m0!==m1?'markers '+m0+' → '+m1:'warp markers moved','warp']}
 const ks=[];for(const k of new Set([...Object.keys(o),...Object.keys(c)]))if(!UHX_ENV.has(k)&&uhxJ(o[k])!==uhxJ(c[k]))ks.push(UHX_F[k]||k);return['Edited',nm,ks.slice(0,3).join(', ')||'clip','edit']}
function uhxTrack(a,b){const nm=b.name||'track';if(uhxJ(a.fx)!==uhxJ(b.fx)){const r=uhxFx(a.fx,b.fx,nm);if(r)return r}
 if(uhxJ(a.inst)!==uhxJ(b.inst)){const x=a.inst||{},y=b.inst||{};if(x.preset!==y.preset)return['Instrument',nm,'preset '+(x.preset||'—')+' → '+(y.preset||'—'),'inst'];const ps=uhxParams(x.p||x,y.p||y);return['Instrument',nm,ps.slice(0,2).join(', ')||'settings','inst']}
 if(a.vol!==b.vol)return['Volume',nm,uhxDb(a.vol)+' → '+uhxDb(b.vol),'vol'];if(a.pan!==b.pan)return['Pan',nm,uhxPan(a.pan)+' → '+uhxPan(b.pan),'pan'];
 if(!!a.mute!==!!b.mute)return[b.mute?'Muted':'Unmuted',nm,'track','mute'];if(!!a.solo!==!!b.solo)return[b.solo?'Soloed':'Unsoloed',nm,'track','solo'];
 if(a.name!==b.name)return['Renamed',nm,'“'+(a.name||'')+'” → “'+(b.name||'')+'”','name'];if(a.color!==b.color)return['Colour',nm,'track colour','color'];
 const ks=[];for(const k of new Set([...Object.keys(a),...Object.keys(b)]))if(k!=='clips'&&uhxJ(a[k])!==uhxJ(b[k]))ks.push(UHX_F[k]||k);return ks.length?['Edited',nm,ks.slice(0,3).join(', '),'edit']:null}
function uhxDesc(A,B){const R=(verb,name,detail,kind,col)=>({verb,name:name||'',detail:detail||'',kind:kind||'edit',col:col||''});if(!A||!B)return R('Edited','','');
 const ta=A.tracks||[],tb=B.tracks||[],ia=new Map(ta.map(t=>[t.id,t])),ib=new Map(tb.map(t=>[t.id,t])),nm=L=>L.map(t=>t.name).join(', ');
 const add=tb.filter(t=>!ia.has(t.id)),del=ta.filter(t=>!ib.has(t.id));
 if(add.length)return R('Added',nm(add),add.length>1?add.length+' tracks':'new '+(add[0].kind==='audio'?'audio':add[0].kind==='inst'?'instrument':add[0].kind||'')+' track','tadd',add[0].color);
 if(del.length)return R('Deleted',nm(del),del.length>1?del.length+' tracks':'track with its clips','tdel',del[0].color);
 const oa=ta.map(t=>t.id),ob=tb.map(t=>t.id);if(oa.join()!==ob.join()){let best=null,bd=0;ob.forEach((id,i)=>{const d=i-oa.indexOf(id);if(Math.abs(d)>Math.abs(bd)){bd=d;best=ib.get(id)}});return R('Reordered',best?best.name:'tracks',best?'moved '+(bd<0?'up ':'down ')+Math.abs(bd)+' place'+(Math.abs(bd)>1?'s':''):'track order','reord',best&&best.color)}
 if(A.bpm!==B.bpm)return R('Tempo','Song',uhxNum(A.bpm)+' → '+uhxNum(B.bpm)+' BPM','tempo','#f5c84c');
 const ca=new Map(),cb=new Map();for(const t of ta)for(const c of t.clips||[])ca.set(c.id,[c,t]);for(const t of tb)for(const c of t.clips||[])cb.set(c.id,[c,t]);
 const cAdd=[],cDel=[];for(const[id,v]of cb)if(!ca.has(id))cAdd.push(v);for(const[id,v]of ca)if(!cb.has(id))cDel.push(v);
 if(cAdd.length&&cDel.length){const[o,ot]=cDel[0];if(cDel.length===1&&cAdd.length>1){const cuts=cAdd.map(x=>x[0].start).filter(s=>s>o.start+1e-6).sort((x,y)=>x-y);return R('Split',o.name||'clip','into '+cAdd.length+' parts'+(cuts.length?' at '+uhxBar(cuts[0]):''),'split',ot.color)}
  if(cAdd.length===1&&cDel.length>1)return R('Joined',cAdd[0][0].name||'clip',cDel.length+' clips into one','split',cAdd[0][1].color);return R('Replaced',cAdd[0][0].name||'clip',cDel.length+' clip'+(cDel.length>1?'s':'')+' → '+cAdd.length,'split',cAdd[0][1].color)}
 if(cAdd.length){const[c,t]=cAdd[0];return R('Added',cAdd.length>1?cAdd.length+' clips':c.name||'clip','on '+t.name+' at '+uhxBar(c.start),'cadd',t.color)}
 if(cDel.length){const[c,t]=cDel[0];return R('Deleted',cDel.length>1?cDel.length+' clips':c.name||'clip','from '+t.name+(cDel.length>1?'':' at '+uhxBar(c.start)),'cdel',t.color)}
 const chg=[];for(const[id,[c,t]]of cb){const[o,ot]=ca.get(id);if(o!==c&&(ot.id!==t.id||uhxClipReal(o,c)))chg.push([o,c,ot,t])}
 if(chg.length){const[o,c,ot,t]=chg[0],r=uhxClip(o,c,ot,t);if(chg.length>1){const ds=chg.map(([o,c])=>c.start-o.start);if(r[0]==='Moved'&&ds.every(v=>Math.abs(v-ds[0])<1e-7)&&chg.every(([o,c,ot,t])=>ot.id===t.id))return R('Moved',chg.length+' clips',(ds[0]>0?'later':'earlier')+' by '+uhxLen(ds[0]),'move',t.color);r[2]=r[2]+' (+'+(chg.length-1)+' more)'}return R(r[0],r[1],r[2],r[3],t.color)}
 for(const b of tb){const a=ia.get(b.id);if(!a||a===b)continue;const r=uhxTrack(a,b);if(r)return R(r[0],r[1],r[2],r[3],b.color)}
 const sa=A.sections||[],sb=B.sections||[];if(uhxJ(sa)!==uhxJ(sb)){const ma=new Map(sa.map(x=>[x.id,x]));const nw=sb.filter(x=>!ma.has(x.id)),gone=sa.filter(x=>!sb.some(y=>y.id===x.id));
  if(nw.length)return R('Added',nw[0].name||'section','section at '+uhxBar(nw[0].start),'sect',nw[0].color);if(gone.length)return R('Deleted',gone[0].name||'section','section','sect',gone[0].color);
  for(const x of sb){const o=ma.get(x.id);if(!o||uhxJ(o)===uhxJ(x))continue;if(o.start!==x.start)return R('Moved',x.name||'section','marker '+uhxBar(o.start)+' → '+uhxBar(x.start),'sect',x.color);if(o.len!==x.len)return R('Resized',x.name||'section','section '+uhxLen(o.len)+' → '+uhxLen(x.len),'sect',x.color);if(o.name!==x.name)return R('Renamed',x.name||'section','“'+(o.name||'')+'” → “'+(x.name||'')+'”','sect',x.color);return R('Edited',x.name||'section','section','sect',x.color)}}
 if(uhxJ(A.loopRange)!==uhxJ(B.loopRange)){const L=B.loopRange;return R('Loop','Song',L&&L.length>1?uhxBar(L[0])+' – '+uhxBar(L[1]):L&&L.a!=null?uhxBar(L.a)+' – '+uhxBar(L.b):'loop off','loop','#4cc9f0')}
 if(uhxJ(A.mfx)!==uhxJ(B.mfx)){const r=uhxFx(A.mfx,B.mfx,'Master');if(r)return R(r[0],r[1],r[2],r[3],'#b583ff')}
 if(uhxJ(A.pauto)!==uhxJ(B.pauto)){const pa=A.pauto||{},pb=B.pauto||{};for(const k of new Set([...Object.keys(pa),...Object.keys(pb)]))if(uhxJ(pa[k])!==uhxJ(pb[k])){const n0=(pa[k]||[]).length,n1=(pb[k]||[]).length;return R('Automation',k.replace(/^p:/,'').replace(/:/g,' · '),n1>n0?(n1-n0)+' point'+(n1-n0>1?'s':'')+' added':n1<n0?(n0-n1)+' point'+(n0-n1>1?'s':'')+' removed':'points moved','auto','#ff9a3c')}}
 const ks=[];for(const k of new Set([...Object.keys(A),...Object.keys(B)]))if(k!=='tracks'&&uhxJ(A[k])!==uhxJ(B[k]))ks.push(UHX_F[k]||k);return R('Edited','Song',ks.slice(0,3).join(', ')||'no visible change','edit')}
/* ---- the pop-up ---- */
const UHXI={gain:'<path d="M2 12h3l3-8 3 8h3"/><path d="M8 4v-2"/>',fade:'<path d="M2 13C6 13 8 3 14 3"/><path d="M2 13h12"/>',warp:'<path d="M2 8h3l1.5-4 3 8L11 8h3"/>',quant:'<path d="M3 3v10M8 3v10M13 3v10"/><circle cx="5.5" cy="6" r="1.3"/><circle cx="10.5" cy="10" r="1.3"/>',vel:'<path d="M3 13V9M6.5 13V6M10 13V8M13.5 13V3"/>'};
function uhxIc(k,c){const p=UHXI[k]||(typeof LFUDI==='object'&&LFUDI[k])||(typeof LFUDI==='object'&&LFUDI.edit)||'';return '<svg viewBox="0 0 16 16" width="16" height="16" fill="none" stroke="'+(c||'currentColor')+'" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">'+p+'</svg>'}
const uhxEsc=t=>String(t==null?'':t).replace(/[&<>"]/g,m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[m]));
function uhxClose(){const w=UHX.el;clearTimeout(UHX.job);UHX.job=0;if(w){w.hidden=true;w.textContent=''}}
function uhxOpen(dir,anchor){if(!UHX.on())return false;uhxClose();try{if(!ctxm.hidden)ctxm.hidden=true}catch(e){}
 let w=UHX.el;if(!w){w=UHX.el=document.createElement('div');w.id='uhx';w.setAttribute('role','menu');w.hidden=true;document.body.appendChild(w);
  w.addEventListener('wheel',e=>e.stopPropagation(),{passive:true});w.addEventListener('pointerdown',e=>e.stopPropagation());
  addEventListener('pointerdown',e=>{if(!w.hidden&&!w.contains(e.target))uhxClose()},true);addEventListener('keydown',e=>{if(!w.hidden&&e.key==='Escape'){e.stopPropagation();uhxClose()}},true);addEventListener('blur',()=>uhxClose());
  try{const cs=getComputedStyle(ctxm);w.style.background=cs.backgroundColor;w.style.backdropFilter=cs.backdropFilter;w.style.webkitBackdropFilter=cs.backdropFilter;w.style.borderColor=cs.borderTopColor}catch(e){}}
 const stack=dir<0?UNDO:REDO,n=stack.length,z=ZOOM||1;
 w.innerHTML='<div class="uhh"><span>'+(dir<0?'Undo history':'Redo history')+'</span><small>'+n+' step'+(n===1?'':'s')+'</small></div><div class="uhl" tabindex="-1"><div class="uhnow"><i></i><span>Now</span><i></i></div></div>'+(dir<0&&n>=xtV('edit.undoSteps',80)?'<button type="button" class="uhf">Older steps are in the Time Machine</button>':'');
 const L=w.querySelector('.uhl'),rows=[];
 if(!n)L.insertAdjacentHTML('beforeend','<div class="uhe">'+(dir<0?'Nothing to undo yet':'Nothing to redo')+'</div>');
 for(let i=0;i<n;i++){const b=document.createElement('button');b.type='button';b.className='uhr';b.dataset.n=i+1;b.innerHTML='<span class="uhi"></span><span class="uht"><b>…</b><span class="uhn"></span></span><span class="uha">'+uhxEsc(agoTxt(undoTime(stack[n-1-i])))+'</span><span class="uhd"></span>';
  b.addEventListener('click',()=>{uhxClose();uhxJump(dir,i+1)});b.addEventListener('pointerenter',()=>{for(const r of rows)r.classList.toggle('uhw',+r.dataset.n<=i+1)});L.appendChild(b);rows.push(b)}
 L.addEventListener('pointerleave',()=>{for(const r of rows)r.classList.remove('uhw')});
 const f=w.querySelector('.uhf');if(f)f.addEventListener('click',()=>{uhxClose();try{tmOpenWin()}catch(e){}});
 w.hidden=false;const r=anchor?anchor.getBoundingClientRect():{left:innerWidth/2,right:innerWidth/2,bottom:60};const ww=w.offsetWidth*z;let x=r.left;if(x+ww>innerWidth-8)x=Math.max(8,innerWidth-8-ww);
 w.style.left=x/z+'px';w.style.top=(r.bottom+6)/z+'px';w.style.maxHeight=Math.max(160,Math.min(560,innerHeight-r.bottom-16))/z+'px';
 /* fill the rows a few per frame */
 const P=new Map(),parse=k=>{if(k===-1)return S;if(P.has(k))return P.get(k);let v=null;try{v=JSON.parse(undoBody(stack[k]))}catch(e){}P.set(k,v);if(P.size>3)P.delete(P.keys().next().value);return v};
 let i=0;const step=()=>{UHX.job=0;if(w.hidden)return;const t0=performance.now();
  while(i<n&&performance.now()-t0<8){const si=n-1-i,ks=UHX.key(stack[si]),kn=i===0?'S':UHX.key(stack[si+1]),ck=dir+'|'+ks+'|'+kn;let d=i>0?UHX.desc.get(ck):null;
   if(!d){const A=dir<0?parse(si):parse(i===0?-1:si+1),B=dir<0?parse(i===0?-1:si+1):parse(si);try{d=uhxDesc(A,B)}catch(e){d={verb:'Edited',name:'',detail:'',kind:'edit',col:''}}if(i>0){UHX.desc.set(ck,d);if(UHX.desc.size>600)UHX.desc.delete(UHX.desc.keys().next().value)}}
   const m=UHX.meta.get(ks)||{},said=m.h||m.a||'',row=rows[i],live=d.col;let verb=d.verb,sd=said;{const q=/^([A-Z][a-z]{2,}ed)\s+(.+)$/.exec(said);if(q){verb=q[1];sd=q[2]}}
   row.querySelector('.uhi').innerHTML=uhxIc(d.kind,live||'#aeb3bf');row.querySelector('b').textContent=verb;row.querySelector('.uhn').textContent=d.name;
   const det=sd||d.detail;row.querySelector('.uhd').textContent=det;row.title=verb+' '+d.name+(det?'\n'+det:'');i++}
  if(i<n)UHX.job=setTimeout(step,0)};step();return true}
{const _um=undoMenu;undoMenu=function(x,y,dir,anchor){if(UHX.on()&&uhxOpen(dir||-1,anchor||document.getElementById('bUndo')))return;return _um.apply(this,arguments)}}
document.addEventListener('contextmenu',e=>{if(!UHX.on())return;const b=e.target.closest&&e.target.closest('#bUndo,#bRedo,#bTM');if(!b)return;e.preventDefault();e.stopPropagation();uhxOpen(b.id==='bRedo'?1:-1,b)},true);
{const st=document.createElement('style');st.id='uhxCss';st.textContent=
 'html body #uhx{position:fixed;z-index:2147481100;width:380px;max-width:calc(100vw - 16px);display:flex;flex-direction:column;border:1px solid rgba(255,255,255,.14);border-radius:11px;padding:4px;box-shadow:0 18px 50px rgba(0,0,0,.55),inset 0 1px 0 rgba(255,255,255,.08);background:#1b1d23;color:var(--ov-in,#e6e8ee);font-size:12px;line-height:1.25}'+
 '#uhx[hidden]{display:none}'+
 '#uhx .uhh{display:flex;align-items:baseline;justify-content:space-between;padding:5px 9px 4px;font-size:11px;font-weight:600;letter-spacing:.02em;color:color-mix(in srgb,currentColor 70%,transparent)}#uhx .uhh small{font-weight:400;font-size:10.5px}'+
 '#uhx .uhl{overflow-y:auto;overscroll-behavior:contain;min-height:0;flex:1 1 auto;scrollbar-width:thin;padding-right:1px}'+
 '#uhx .uhnow{display:flex;align-items:center;gap:7px;padding:2px 9px 4px;font-size:10px;font-weight:600;text-transform:uppercase;letter-spacing:.08em;color:color-mix(in srgb,currentColor 55%,transparent)}#uhx .uhnow i{flex:1;height:1px;background:currentColor;opacity:.45}#uhx .uhnow i:first-child{flex:0 0 10px}'+
 '#uhx .uhr{display:grid;grid-template-columns:18px minmax(0,1fr) auto;column-gap:9px;row-gap:1px;align-items:center;width:100%;padding:4px 9px;border:0;border-radius:7px;background:none;color:inherit;font:inherit;text-align:left;cursor:pointer;box-shadow:none;margin:0;min-height:0;height:auto;line-height:1.25}'+
 '#uhx .uhr:hover,#uhx .uhr:focus-visible{background:rgba(255,255,255,.08);outline:none}#uhx .uhr.uhw:not(:hover){background:rgba(255,255,255,.035)}'+
 '#uhx .uhi{grid-row:1/3;display:grid;place-items:center;width:18px;height:18px;background:none;filter:drop-shadow(0 1px 0 rgba(0,0,0,.35))}'+
 '#uhx .uht{display:flex;gap:6px;min-width:0;white-space:nowrap}#uhx .uht b{font-weight:600;flex:none}#uhx .uhn{overflow:hidden;text-overflow:ellipsis;color:color-mix(in srgb,currentColor 82%,transparent)}'+
 '#uhx .uha{font-size:10px;color:color-mix(in srgb,currentColor 48%,transparent);white-space:nowrap}'+
 '#uhx .uhd{grid-column:2/4;font-size:10.5px;color:color-mix(in srgb,currentColor 55%,transparent);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;min-height:13px}'+
 '#uhx .uhe{padding:10px 9px;color:color-mix(in srgb,currentColor 55%,transparent)}'+
 '#uhx .uhf{margin-top:3px;padding:6px 9px;border:0;border-top:1px solid rgba(255,255,255,.08);background:none;color:var(--ov-hi,#8ab4ff);font:inherit;font-size:11px;text-align:left;cursor:pointer}';
 document.head.appendChild(st)}
/* ===== end of task UHX ===== */
'''
s=s.replace(ANCHOR,ANCHOR+BLOCK,1)
open(P,'w',encoding='utf-8').write(s)
print('ok')
