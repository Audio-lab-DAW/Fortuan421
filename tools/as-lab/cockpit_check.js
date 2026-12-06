// task AS2: checks and frame cost of tools/as-lab/cockpit.html.   node tools/as-lab/cockpit_check.js [measure]
// Checks: no page errors; every id of the contract is on the face or in the tray in both layouts; every control has a name;
// a drag and the arrow keys change a value; idle draws nothing. With 'measure': real frames at 3840x2160, zoom 1.5.
// Run 3: also runs cockpit_test.html (the drop-in code as_cockpit.js) and, with 'measure', writes cockpit_dropin_numbers.json.
const {chromium}=require('playwright'),path=require('path'),fs=require('fs');
const URL='file://'+path.join(__dirname,'cockpit.html');let fail=0;const ok=(c,t)=>{if(!c){fail++;console.log('FAIL '+t)}};
(async()=>{const b=await chromium.launch();
 for(const size of ['900x420','560x300']){const pg=await b.newPage({viewport:{width:1100,height:640}});const errs=[];pg.on('pageerror',e=>errs.push(e.message));
  await pg.goto(URL+'?size='+size);await pg.waitForTimeout(200);
  const r=await pg.evaluate(async()=>{const seen={},noName=[];let n=0;
    const scan=()=>{for(const o of asCt){for(const id of [o.id,o.id2])if(id)seen[id]=1}for(const el of cock.querySelectorAll('#ax *,#axt *')){n++;if(!el.getAttribute('aria-label'))noName.push(el.outerHTML.slice(0,60))}};
    for(let s=0;s<8;s++){asStation(s,0);scan();for(let p=1;p<4;p++){asStation(s,p);if(asPg!==p)break;scan()}}
    const want=Object.keys(AS_P).concat(Object.keys(AS_C),Object.keys(AS_AIM)).filter(id=>id!=='asel'),missing=want.filter(id=>!seen[id]);
    await new Promise(r=>setTimeout(r,300));const d0=asDraws,c0=asCtlN;await new Promise(r=>setTimeout(r,1000));
    return{missing,noName,n,idleDraws:asDraws-d0+asCtlN-c0,raf:asRaf,contrast:asContrast()}});
  ok(!errs.length,size+' page errors '+errs.join(' | '));ok(!r.missing.length,size+' ids not placed: '+r.missing);ok(!r.noName.length,size+' controls without a name: '+r.noName);
  ok(r.idleDraws===0&&r.raf===0,size+' idle draws '+r.idleDraws);ok(r.contrast.words>=4.5&&r.contrast.sections>=4.5,size+' contrast');
  // a drag on the Charge crystal and the arrow keys on Focus
  const box=await pg.$eval('#cock',e=>{const r=e.getBoundingClientRect();return{x:r.left,y:r.top}});
  const q=await pg.evaluate(()=>{const q=G.cry[0];return{x:asOx+q.x*asK,y:asOy+(q.y-q.h/2)*asK,v:P.charge,f:P.focus}});
  await pg.mouse.move(box.x+q.x,box.y+q.y);await pg.mouse.down();await pg.mouse.move(box.x+q.x,box.y+q.y-40,{steps:4});await pg.mouse.up();
  const v2=await pg.evaluate(()=>P.charge);ok(v2>q.v,size+' drag did not raise Charge');
  await pg.focus('#ax input[data-id=focus]');await pg.keyboard.press('ArrowLeft');await pg.keyboard.press('ArrowLeft');
  const f2=await pg.evaluate(()=>({f:P.focus,ring:getComputedStyle(document.getElementById('ring')).display,st:asStn}));ok(f2.f<q.f&&f2.ring==='block',size+' arrow keys or focus ring');
  // an aim: Wave 1 to Charge by the keyboard, then the crystal counts as moved
  const aim=await pg.evaluate(()=>{asStation(6,0);P.w1amt=50;asAimAdd('w1to','charge');return{n:asAimed.charge,ids:asMoIds.slice()}});ok(aim.n===1&&aim.ids[0]==='charge',size+' aim');
  console.log(size,'controls with a name',r.n,'contrast words',r.contrast.words.toFixed(1),'sections',r.contrast.sections.toFixed(1),'font px',r.contrast.fontPx.toFixed(1));await pg.close()}
 if(process.argv[2]==='measure'){const out={};
  for(const size of ['900x420','560x300'])for(const [name,qs] of [['Pulse bass','mode=1'],['Hover held','mode=0'],['Talk','mode=5'],['worst case','mode=0&focus=50&fiss=4&fus=60&abd=1&stab=70&w1amt=60&w1to=charge,focus&e115=130']])for(const flush of [0,1]){
   const pg=await b.newPage({viewport:{width:2560,height:1440},deviceScaleFactor:1.5});await pg.goto(URL+'?size='+size+'&lod=0&'+qs);await pg.waitForTimeout(400);
   const m=await pg.evaluate(f=>asMeasure(480,f),flush);const bn=flush?null:await pg.evaluate(()=>({l0:asBench(600,0),l1:asBench(600,1)}));
   out[size+' '+name+(flush?' (pixels forced out)':'')]=Object.assign({mean:+m.mean.toFixed(3),median:+m.median.toFixed(3),p95:+m.p95.toFixed(3),max:+m.max.toFixed(3),zones:+m.zonesPerFrame.toFixed(1),px:m.px},
     bn?{loop_full:+bn.l0.draw.toFixed(3),loop_cheaper:+bn.l1.draw.toFixed(3),one_control:+bn.l0.oneControl.toFixed(3),all_controls:+bn.l0.controlsAll.toFixed(3)}:{});
   await pg.close()}
  fs.writeFileSync(path.join(__dirname,'cockpit_numbers.json'),JSON.stringify(out,null,1));console.log(JSON.stringify(out,null,1))}
 // run 3: the drop-in code (as_cockpit.js) through its test page; with 'measure' the cost of its draw() in real frames
 {const TURL='file://'+path.join(__dirname,'cockpit_test.html');const pg=await b.newPage({viewport:{width:1500,height:900}});const errs=[];pg.on('pageerror',e=>errs.push(e.message));
  await pg.goto(TURL);await pg.waitForFunction('window.asTestResult',null,{timeout:20000}).catch(()=>{});const r=await pg.evaluate(()=>window.asTestResult||{fail:1,lines:['the test page did not finish']});
  ok(!errs.length,'drop-in page errors '+errs.join(' | '));ok(!r.fail,'drop-in test: '+r.lines.join(' | '));console.log('drop-in test page:',r.lines[r.lines.length-1]);await pg.close();
  if(process.argv[2]==='measure'){const out={};
   for(const which of ['wide','compact'])for(const scene of ['pulse','hover','talk','worst'])for(const lod of [0,1]){if(lod&&scene!=='worst')continue;
    const pg=await b.newPage({viewport:{width:2560,height:1440},deviceScaleFactor:1.5});await pg.goto(TURL);await pg.waitForFunction('window.asTestResult');
    const m=await pg.evaluate(([w,s,l])=>asTestMeasure(480,w,s,l),[which,scene,lod]);
    out[which+' '+scene+(lod?' (level 1)':'')]={mean:+m.mean.toFixed(3),median:+m.median.toFixed(3),p95:+m.p95.toFixed(3),max:+m.max.toFixed(3),zones:+m.zonesPerFrame.toFixed(1),of:m.of,px:m.px};await pg.close()}
   fs.writeFileSync(path.join(__dirname,'cockpit_dropin_numbers.json'),JSON.stringify(out,null,1));console.log(JSON.stringify(out,null,1))}}
 await b.close();console.log(fail?fail+' FAILED':'cockpit_check: all passed');process.exit(fail?1:0)})();
