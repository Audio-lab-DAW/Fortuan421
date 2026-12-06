// task BH3: runs display_test.html (the checks of bh-display.js) in headless Chromium. usage: node display_test.js [shot.png]
const {chromium}=require('playwright'),path=require('path');
(async()=>{const b=await chromium.launch();const c=await b.newContext({viewport:{width:1254,height:900},deviceScaleFactor:1.75});const p=await c.newPage();const errs=[];
p.on('pageerror',e=>errs.push(String(e)));p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
await p.goto('file://'+path.join(__dirname,'display_test.html'));await p.waitForSelector('body[data-done]',{timeout:20000});
const r=await p.evaluate(()=>window.BH_TEST);for(const x of r.res)console.log((x.ok?'ok   ':'FAIL ')+x.name+(x.note?'   ['+x.note+']':''));
if(process.argv[2])await(await p.$('#cv')).screenshot({path:process.argv[2]});
console.log(r.pass+'/'+r.total+' checks pass'+(errs.length?'   page errors: '+errs.join('; '):''));await b.close();process.exit(r.pass===r.total&&!errs.length?0:1)})();
