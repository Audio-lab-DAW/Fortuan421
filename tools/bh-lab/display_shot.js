// task BH3: one fixed frame of the display lab as a PNG. usage: node display_shot.js out.png "query" [dsf] [vw] [vh]
const {chromium}=require('playwright');
(async()=>{const [,,out,q,dsf,vw,vh]=process.argv;
const b=await chromium.launch();const c=await b.newContext({viewport:{width:+(vw||1400),height:+(vh||800)},deviceScaleFactor:+(dsf||2)});
const p=await c.newPage();const errs=[];p.on('pageerror',e=>errs.push(String(e)));p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
await p.goto('file://'+require('path').join(__dirname,'display.html')+'?'+q+'&still=1');
await p.waitForSelector('body[data-ready]',{timeout:8000}).catch(()=>errs.push('not ready'));
await (await p.$('#cv')).screenshot({path:out});
if(errs.length)console.log('ERR',errs.join('\n'));await b.close()})();
