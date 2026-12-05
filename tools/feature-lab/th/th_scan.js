// for: task TH. Lists every '421Brain' in index.html by kind: string literal / template text (shown), comment, HTML text, other.
// node tools/feature-lab/th/th_scan.js [file]
const fs=require('fs'),path=require('path');
const acorn=require(path.resolve(__dirname,'../../../.deps/node_modules/acorn'));
const F=process.argv[2]||path.join(__dirname,'../../../index.html');
const html=fs.readFileSync(F,'utf8');const lineOf=i=>html.slice(0,i).split('\n').length;
const hits=[];let m;const re=/421Brain/g;while((m=re.exec(html)))hits.push(m.index);
const ranges=[];// [start,end,kind]
const sre=/<script\b([^>]*)>([\s\S]*?)<\/script>/gi;
while((m=sre.exec(html))){const at=m.index+m[0].indexOf('>')+1;const code=m[2];ranges.push([at,at+code.length,'script']);
 const comments=[];let ast;try{ast=acorn.parse(code,{ecmaVersion:'latest',sourceType:/module/.test(m[1])?'module':'script',allowReturnOutsideFunction:true,allowHashBang:true,onComment:(b,t,s,e)=>comments.push([s,e])})}catch(e){if(code.includes('421Brain'))console.error('noparse',lineOf(at),e.message);continue}
 for(const c of comments)ranges.push([at+c[0],at+c[1],'comment']);
 (function walk(n){if(!n||typeof n.type!=='string')return;if(n.type==='Literal'&&typeof n.value==='string')ranges.push([at+n.start,at+n.end,'str']);if(n.type==='TemplateElement')ranges.push([at+n.start,at+n.end,'str']);for(const k in n){const v=n[k];if(Array.isArray(v))v.forEach(walk);else if(v&&typeof v.type==='string')walk(v)}})(ast);}
const out={str:[],comment:[],html:[],other:[]};
for(const h of hits){let kind='html';for(const r of ranges)if(h>=r[0]&&h<r[1]){if(r[2]==='script'){if(kind==='html')kind='other'}else kind=r[2]}out[kind].push(h)}
module.exports={html,hits,out,lineOf};
if(require.main===module){for(const k in out){console.log('##',k,out[k].length);for(const h of out[k]){const ls=html.lastIndexOf('\n',h)+1;console.log(lineOf(h)+': '+html.slice(Math.max(ls,h-110),h+70).replace(/\n/g,' '))}}}
