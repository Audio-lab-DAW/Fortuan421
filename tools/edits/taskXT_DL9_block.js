/* ===================== CUSTOMISATION FILE (v0.717, task XT-DL9) =====================
   docs/extensions-plan.md 9.6 g and 9.7 DL9, in the page (browser and desktop app alike): every customisation (settings, the Workshop's values, shortcuts,
   layout, UI rules, commands and macros) saved as ONE file, fortuan-customisations.json, and read back from one. Audio devices, buffers, the interface size,
   the safety limiter and every locked value are never in the file. Reading shows what the file holds before anything changes; it REPLACES the customisations
   (a backup is kept first, so "Bring them back" in What is changed undoes it). A file with a wrong checksum is refused. Nothing runs per frame.
   The desktop app's own folder with separate files is left for a later step (desktop/ shell). */
const XTCF={FMT:'customisations',MAXB:1000000,
  NOT:['dac','buf','sr','inDev','inCh','inMon','outPair','bitPerfect','rateFollow','recOff','ceil','limiter','headroom','scale','ltPlayBuf','ltOutChk','ltFast','fpsCap']};
function xtCfKeys(){return XT_SAFE.K.filter(k=>!XTCF.NOT.includes(k))}
function xtCfClone(v){return JSON.parse(JSON.stringify(v))}
function xtCfEmpty(v){return v==null||(typeof v==='object'&&!Array.isArray(v)&&!Object.keys(v).length)}
/* the file as an object: only what differs from the defaults */
function xtCfBuild(){const U=XT_SAFE.on?(XT_SAFE.stored||{}):UI,ui={};
  for(const k of xtCfKeys()){if(!(k in U))continue;const v=U[k];if(xtCfEmpty(v))continue;if(k in XT_UI0&&JSON.stringify(v)===JSON.stringify(XT_UI0[k]))continue;ui[k]=xtCfClone(v)}
  if(ui.xtSet){const o={};for(const id of Object.keys(ui.xtSet)){const r=xtSetRow(id);if(r&&(r.kind==='lock'||r.kind==='glass'||r.kind==='list'))continue;o[id]=ui.xtSet[id]}if(Object.keys(o).length)ui.xtSet=o;else delete ui.xtSet}
  return{audiolab:XTCF.FMT,version:1,app:'Fortuan 4:2:1',saved:new Date().toISOString().slice(0,10),ui}}
/* what a file holds, in counts: {sets, keys, layout, rules, commands} */
function xtCfCount(ui){const lay=new Set();try{for(const L of XT_SFM.LAY)for(const k of L[1])lay.add(k)}catch(e){}
  const c={sets:0,keys:Object.keys(ui.keys||{}).length,layout:0,rules:0,commands:0};
  for(const k of Object.keys(ui)){if(k==='keys')continue;if(k==='xtRules'){const L=ui[k]&&ui[k].layouts||{};for(const n of Object.keys(L))c.rules+=Array.isArray(L[n])?L[n].length:0;if(!c.rules)c.rules=1}
    else if(k==='xtCmd'){const o=ui[k]||{};c.commands=Object.keys(o.macros||{}).length+Object.keys(o.keys||{}).length+(o.toolbar||[]).length||1}
    else if(k==='xtSet')c.sets+=Object.keys(ui[k]).length;else if(lay.has(k))c.layout++;else c.sets++}
  return c}
/* read text: {errs, warns, ui, o, count}. Nothing is applied. */
function xtCfRead(text){const R={errs:[],warns:[],ui:null,o:null,count:null};let o=null;
  if(String(text).length>XTCF.MAXB){R.errs.push('The file is larger than 1 MB: it is not a customisations file.');return R}
  try{o=JSON.parse(String(text))}catch(e){R.errs.push('The file is not readable text in the JSON form.');return R}
  if(!o||typeof o!=='object'||o.audiolab!==XTCF.FMT){R.errs.push('This is not a Fortuan 4:2:1 customisations file.');return R}
  if(typeof o.version!=='number'||o.version>1){R.errs.push('This file was made by a newer Fortuan 4:2:1 (file version '+o.version+'). Update Fortuan 4:2:1 first.');return R}
  if(!o.ui||typeof o.ui!=='object'||Array.isArray(o.ui)){R.errs.push('The file has no customisations in it.');return R}
  const ui={},keys=xtCfKeys();let left=0,unk=0;
  for(const k of Object.keys(o.ui)){if(XTCF.NOT.includes(k)){left++;continue}if(!keys.includes(k)){unk++;continue}const v=o.ui[k];
    if(!(v===null||['boolean','number','string','object'].includes(typeof v))){unk++;continue}
    if(k in XT_UI0&&XT_UI0[k]!=null&&typeof XT_UI0[k]!==typeof v&&!(typeof v==='object'&&typeof XT_UI0[k]==='object')){R.warns.push('“'+k+'” has the wrong kind of value and was left out.');continue}
    ui[k]=xtCfClone(v)}
  if(ui.xtSet){if(typeof ui.xtSet!=='object'||Array.isArray(ui.xtSet)){delete ui.xtSet;R.warns.push('The Workshop values are not in the right form and were left out.')}
    else{const s={};let bad=0;for(const id of Object.keys(ui.xtSet)){const r=xtSetRow(id),v=ui.xtSet[id];
      if(r&&(r.kind==='lock'||r.kind==='glass'||r.kind==='list')){bad++;continue}
      if(r&&r.t==='num'||r&&typeof r.d==='number'){const n=Number(v);if(typeof v==='boolean'||!isFinite(n)||(r.min!=null&&n<r.min)||(r.max!=null&&n>r.max)){bad++;continue}}
      s[id]=v}
      if(bad)R.warns.push(bad+' Workshop value'+(bad>1?'s were':' was')+' locked or out of range and left out.');
      if(Object.keys(s).length)ui.xtSet=s;else delete ui.xtSet}}
  if(ui.keys&&(typeof ui.keys!=='object'||Array.isArray(ui.keys)||Object.values(ui.keys).some(v=>v!=null&&typeof v!=='string'))){delete ui.keys;R.warns.push('The keyboard shortcuts are not in the right form and were left out.')}
  for(const k of['xtRules','xtCmd'])if(ui[k]&&(typeof ui[k]!=='object'||Array.isArray(ui[k]))){delete ui[k];R.warns.push('“'+k+'” is not in the right form and was left out.')}
  if(left)R.warns.push(left+' value'+(left>1?'s':'')+' about this computer (audio devices, buffers, interface size, safety limiter) '+(left>1?'were':'was')+' left out: they stay as they are.');
  if(unk)R.warns.push(unk+' value'+(unk>1?'s':'')+' this version does not use '+(unk>1?'were':'was')+' left out.');
  if(!Object.keys(ui).length&&!R.errs.length)R.warns.push('Nothing in the file differs from how Fortuan 4:2:1 came.');
  R.ui=ui;R.o=o;R.count=xtCfCount(ui);return R}
function xtCfSave(){const o=xtCfBuild();return xtIcSeal(o).then(s=>{pfDownload(new Blob([JSON.stringify(s,null,2)+'\n'],{type:'application/json'}),'fortuan-customisations.json');
  const n=Object.keys(o.ui).length;toast(n?'Your customisations were saved as one file.':'Nothing differs from the defaults; the file is empty.');return o}).catch(()=>o)}
function xtCfOpen(){const i=document.createElement('input');i.type='file';i.accept='.json,application/json';i.onchange=()=>{const f=i.files&&i.files[0];if(f)xtCfFile(f)};i.click()}
async function xtCfFile(f){let t='';try{if(f.size>XTCF.MAXB){toast('That file is too large to be a customisations file.');return null}t=await f.text()}catch(e){toast('The file could not be read.');return null}
  const R=xtCfRead(t);let V={sum:'none',sig:'none'};if(R.o&&!R.errs.length){try{V=await xtIcVerify(R.o)}catch(e){}if(V.sum==='bad'||V.sig==='bad')R.errs.push('The file does not match its checksum or signature: it was changed after it was saved, or is damaged. It was not read.')}
  return xtCfOffer(R,f.name,V)}
async function xtCfOffer(R,name,V){const c=R.count,L=[];
  if(!R.errs.length){if(c.sets)L.push(c.sets+' setting'+(c.sets>1?'s':''));if(c.keys)L.push(c.keys+' keyboard shortcut'+(c.keys>1?'s':''));if(c.layout)L.push(c.layout+' layout part'+(c.layout>1?'s':''));if(c.rules)L.push('UI rules');if(c.commands)L.push('commands and macros')}
  const msg=R.errs.length?R.errs.join(' '):'“'+(name||'file')+'” holds '+(L.join(', ')||'nothing')+'. '+(V&&V.sum==='ok'?'Its checksum matches. ':'')+'Reading it replaces the customisations you have now (a backup is kept: “Bring them back” in What is changed undoes it). Your projects are not touched. Fortuan 4:2:1 restarts.'+(R.warns.length?' '+R.warns.join(' '):'');
  if(R.errs.length){await askChoice('This file was not read',msg,[{label:'Close',v:null}]);return{ok:false,R}}
  const r=await askChoice('Use these customisations?',msg,[{label:'Cancel',v:null},{label:'Replace mine with these',v:1,cls:'pri'}]);if(r!==1)return{ok:false,R};
  return{ok:xtCfApply(R),R}}
/* replace: backup first, the keys of this version's list go back to default, then the file's values, then restart */
function xtCfApply(R){if(!R||R.errs.length||!R.ui)return false;let b=null;try{b=ST7.backup('before reading a customisations file')}catch(e){}
  try{if(b)localStorage.setItem(XT_SFM.RESET,String(b.at))}catch(e){}
  if(XT_SAFE.on){XT_SAFE.drop=true;try{sessionStorage.removeItem('al-safe')}catch(e){}}
  for(const k of xtCfKeys())delete UI[k];for(const k of Object.keys(R.ui))UI[k]=xtCfClone(R.ui[k]);saveUINow();restartApp();return true}
/* the two buttons in the foot of What is changed */
{const _d=xtChgDraw;xtChgDraw=function(){_d.apply(this,arguments);const w=XT_WS.el,f=w&&w.querySelector('.xtcfoot');if(f&&!f.querySelector('[data-xcf]'))
  f.insertAdjacentHTML('afterbegin','<span class="xtcf"><button type="button" data-xcf="save" title="Save every customisation as one file, fortuan-customisations.json. Audio devices and locked values are never in it">Save as a file…</button><button type="button" data-xcf="open" title="Read a customisations file. You see what it holds before anything changes">Open a file…</button></span>')}}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.xtchg [data-xcf]');if(!b)return;if(b.dataset.xcf==='save')xtCfSave();else xtCfOpen()});
try{SCA.push({id:'customise.save',g:'view',l:'Save my customisations as one file',d:'',ic:'M4 3h9l3 3v11H4zM7 3v4h5V3',run:()=>{xtCfSave();return true}},{id:'customise.open',g:'view',l:'Open a customisations file',d:'',ic:'M3 6h5l1.5 2H17v8H3z',run:()=>{xtCfOpen();return true}});SCM.set('customise.save',SCA[SCA.length-2]);SCM.set('customise.open',SCA[SCA.length-1])}catch(e){}
XT_HOOKS.customise={build:xtCfBuild,read:xtCfRead,save:xtCfSave,open:xtCfOpen,apply:xtCfApply,keys:xtCfKeys};
