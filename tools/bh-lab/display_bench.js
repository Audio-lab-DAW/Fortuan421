// task BH3: frame cost of the display lab in headless Chromium. usage: node display_bench.js [viewW viewH scale] [cases size:play:lod,...]
// 3840x2160 at zoom 1.5 is: node display_bench.js 2560 1440 1.5 ; the user's screen: node display_bench.js 1254 651 1.75
// script = time inside the draw call in real frames; frameRaster = the same plus the drawing work (one pixel read back); warmRaster = the same in a tight loop
const {chromium}=require('playwright');
const vw=+(process.argv[2]||2560),vh=+(process.argv[3]||1440),dsf=+(process.argv[4]||1.5);
const cases=(process.argv[5]||'300x200:pad:0,300x200:drums:0,300x200:pad:1,300x200:drums:1,620x300:pad:0,620x300:drums:0,620x300:pad:1,620x300:drums:1').split(',');
(async()=>{
const b=await chromium.launch();const c=await b.newContext({viewport:{width:vw,height:vh},deviceScaleFactor:dsf});const rows=[];
for(const cs of cases){const [size,play,lod,look]=cs.split(':');
  const p=await c.newPage();const errs=[];p.on('pageerror',e=>errs.push(String(e)));
  await p.goto('file://'+require('path').join(__dirname,'display.html')+'?look='+(look||'a')+'&play='+play+'&size='+size+'&lod='+lod);await p.waitForTimeout(300);
  const r=await p.evaluate(async()=>{const med=a=>{a.sort((x,y)=>x-y);return a[a.length>>1]};const g=cv.getContext('2d');
    const sc=[],ra=[];for(let k=0;k<2;k++){sc.push((await bhBenchFrames(150,false)).script);ra.push((await bhBenchFrames(150,true)).raster)}
    benching=true;const warm=[];for(let k=0;k<3;k++){let t0=performance.now(),n=0;for(let i=0;i<1200;i++){fakeReport(i/60);if(labDraw((k+1)*1e7+i*1000/60)){n++;g.getImageData(0,0,1,1)}}warm.push((performance.now()-t0)/(n||1))}benching=false;
    const i=bhBenchIdle();return{px:cv.width+'x'+cv.height,script:+med(sc).toFixed(3),frameRaster:+med(ra).toFixed(3),warmRaster:+med(warm).toFixed(3),idle:i.idle,still:i.stillMs}});
  rows.push({case:cs,...r});console.log(cs,JSON.stringify(r),errs.join(';'));await p.close()}
console.log(JSON.stringify(rows));
await b.close()})();
