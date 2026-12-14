// for: task VE2
/* task VE2 test body, run in the page by ve2_test.py (AudioLab.run). Plays the Heavy song with automation on many parameters and measures,
   with the one paint pass off (old searches) and on (the default): page searches for controls per frame, time in the painters, and stale controls. */
async()=>{const out={};const sl=ms=>new Promise(r=>setTimeout(r,ms));const fr=()=>new Promise(r=>requestAnimationFrame(r));
 // count every page search for controls ([data-c] selectors), from anywhere
 let qsa=0,qsaDoc=0;const Q=(P)=>{const o=P.querySelectorAll;P.querySelectorAll=function(s){if(typeof s==='string'&&s.indexOf('[data-c')>=0){qsa++;if(this===document||this===document.documentElement||this===document.body)qsaDoc++;if(window.__stk){const k=(new Error().stack.split('\n').slice(2,6).join(' < ')||'').replace(/https:\/\/app.test\/:/g,'').slice(0,260)+' | '+s.slice(0,60);__stk[k]=(__stk[k]||0)+1}}return o.apply(this,arguments)}};Q(Document.prototype);Q(Element.prototype);
 // time spent in the painters (outermost)
 let pms=0,calls=0;for(const k of['mglPaintAuto','pcaPaint','pwauPaint']){const g=AudioLab.run(k);const f=function(){const t0=performance.now();try{return g.apply(this,arguments)}finally{pms+=performance.now()-t0;calls++}};AudioLab.run('(f)=>{'+k+'=f}')(f)}
 // automation on every track's volume and pan (and the selected track's first device knobs): a slow sine
 let lanes=0;const pa=S.pauto=S.pauto||{};const E=paEnum();for(const e of E){if(!/^t:[^:]+:(vol|pan)$/.test(e.id)&&!e.id.startsWith('f:'))continue;if(lanes>=400)break;
   if(!pa[e.id]||!pa[e.id].length){const pts=[];for(let b=0;b<=64;b+=1)pts.push({b,v:.5+.4*Math.sin(b*.7+lanes)});pa[e.id]=pts}lanes++}
 out.lanes=lanes;out.ctls=document.querySelectorAll('[data-c]').length;qsa=0;
 const stale=()=>{let n=0,ids=[];for(const el of document.querySelectorAll('[data-c]')){const C=CT.get(el.dataset.c);if(!C)continue;let h=el.closest('#hdrin .hdr');if(h&&CUL.v.get(h)===false)continue;let v;try{v=C.get()}catch(e){continue}if(v!==el._mglV){n++;if(ids.length<6)ids.push(el.dataset.c)}}return{n,ids}};
 const runMode=async(label,on)=>{UI.vePaint=on;UI.ve=true;pmScan(performance.now());if(on)VE_HOOKS.paint();await fr();
   if(!play.on)toggle();await sl(600);veStat(true);qsa=0;qsaDoc=0;pms=0;calls=0;window.__stk={};const t0=performance.now();let F=0;for(let i=0;i<120;i++){await fr();F++}const dt=performance.now()-t0;
   const q=qsa,qd=qsaDoc,p=pms,c=calls;const stk=window.__stk;window.__stk=null;if(play.on)stop();await sl(300);qsa=0;const st=stale();const s=veStat();
   out[label]={qsaPerFrame:+(q/F).toFixed(2),pageSearchPerFrame:+((qd-(s.ve2?s.ve2.x:0))/F).toFixed(3),xPerFrame:+((s.ve2?s.ve2.x:0)/F).toFixed(3),paintMsPerFrame:+(p/F).toFixed(3),calls:c,fps:+(F/dt*1000).toFixed(1),stk:Object.entries(stk||{}).sort((a,b)=>b[1]-a[1]).slice(0,12),stale:st,ve2:s.ve2,x:s.ve0&&s.ve0.x,mgl:MGL_HOOKS.paint(),pca:PCA_HOOKS.stat()};await sl(300)};
 await runMode('off',false);
 await runMode('on',true);
 // a render right before a paint (same task): new elements are seen
 UI.vePaint=true;{const t=S.tracks.find(x=>x.fx&&x.fx.length)||S.tracks[0];selT=t.id;renderFx();const el=document.querySelector('#fxin [data-c]');let ok=false;
   if(el){const C=CT.get(el.dataset.c);el._mglV=undefined;pcaPaint(document.getElementById('fxin'));ok=el._mglV===C.get()}out.renderThenPaint=ok}
 // ctlPaintId repaints the control after a direct value change
 {const t=S.tracks[0],id='hd:'+t.id,C=CT.get(id);const els=VE_HOOKS.els(id);qsa=0;C.set(C.spec.v(.25));for(const el of els)el._mglV=undefined;qsa=0;ctlPaintId(id);out.ctlPaintId={els:els.length,ok:els.length>0&&els.every(el=>el._mglV===C.get()),qsa}}
 // a data-c change and a removed control are followed
 {const el=document.querySelector('#fxin [data-c]');const c0=el.dataset.c;el.dataset.c=c0+'__x';const a=VE_HOOKS.els(c0+'__x').includes(el);el.dataset.c=c0;el.remove();VE_HOOKS.paint();out.follow={attr:a,removed:!VE_HOOKS.els(c0).includes(el)}}
 // cost of one whole-page pass when nothing changed (old pcaPaint vs index)
 {UI.vePaint=false;let t0=performance.now();for(let i=0;i<20;i++)pcaPaint(document);out.passMsOld=+((performance.now()-t0)/20).toFixed(3);UI.vePaint=true;VE_HOOKS.paint();t0=performance.now();for(let i=0;i<20;i++)pcaPaint(document);out.passMsNew=+((performance.now()-t0)/20).toFixed(3);}
 UI.vePaint=false;VE_HOOKS.paint();out.offAgain=veStat().ve2.on===false;delete UI.vePaint;VE_HOOKS.paint();out.onDefault=veStat().ve2.on===true;
 return out}
