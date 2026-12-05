/* ===================== SHARING: IMPORT CARD, CHECKSUM, OPTIONAL SIGNATURE (v0.702, task XT-EX9) =====================
   A theme or device file saved here carries "integrity": {"sha256": <checksum of everything else>, "sig": {"alg":"Ed25519","key":<public key>,"sig":<signature>}}.
   The checksum is over the file's content with sorted keys (xtIcCanon), so a file edited after it was saved says so. A hand-written file has no checksum and is still fine.
   The signature is optional: "Sign the files I save" (command share.sign) makes one Ed25519 key in this browser (WebCrypto; the private key never leaves it).
   Opening a device file shows the import card first: what it is, what it does, checksum and signature, and nothing is added until Add is pressed.
   A checksum or signature that does not match blocks the Add button. Nothing in a file is run by the card. XT_HOOKS.share. */
const XTIC={KEY:'audiolab-xtkey'};
function xtIcCanon(v){if(Array.isArray(v))return'['+v.map(xtIcCanon).join(',')+']';
  if(v&&typeof v==='object')return'{'+Object.keys(v).filter(k=>v[k]!==undefined).sort().map(k=>JSON.stringify(k)+':'+xtIcCanon(v[k])).join(',')+'}';return JSON.stringify(v)}
function xtIcB64(u){let s='';for(const b of new Uint8Array(u))s+=String.fromCharCode(b);return btoa(s).replace(/\+/g,'-').replace(/\//g,'_').replace(/=+$/,'')}
function xtIcUnB64(t){t=String(t).replace(/-/g,'+').replace(/_/g,'/');while(t.length%4)t+='=';const s=atob(t),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);return u}
async function xtIcSum(o){const c=Object.assign({},o);delete c.integrity;try{if(!(window.crypto&&crypto.subtle))return null;const d=new Uint8Array(await crypto.subtle.digest('SHA-256',new TextEncoder().encode(xtIcCanon(c))));let h='';for(const b of d)h+=b.toString(16).padStart(2,'0');return h}catch(e){return null}}
async function xtIcFp(pub){try{const d=new Uint8Array(await crypto.subtle.digest('SHA-256',xtIcUnB64(pub)));let h='';for(let i=0;i<4;i++)h+=d[i].toString(16).padStart(2,'0');return h.slice(0,4)+'-'+h.slice(4)}catch(e){return'????-????'}}
async function xtIcKey(make){try{let j=null;try{j=JSON.parse(localStorage.getItem(XTIC.KEY)||'null')}catch(e){}
    if(j&&j.priv&&j.pub){const priv=await crypto.subtle.importKey('jwk',j.priv,{name:'Ed25519'},false,['sign']);return{priv,pub:j.pub,fp:await xtIcFp(j.pub)}}
    if(!make)return null;const k=await crypto.subtle.generateKey({name:'Ed25519'},true,['sign','verify']),priv=await crypto.subtle.exportKey('jwk',k.privateKey),pub=xtIcB64(await crypto.subtle.exportKey('raw',k.publicKey));
    try{localStorage.setItem(XTIC.KEY,JSON.stringify({priv,pub}))}catch(e){return null}return xtIcKey(false)}catch(e){return null}}
const xtIcSign=()=>UI.xtSign===true;
async function xtIcSeal(o){const c=JSON.parse(JSON.stringify(o));delete c.integrity;const h=await xtIcSum(c);if(!h)return c;const I={sha256:h};
  if(xtIcSign()){const k=await xtIcKey(true);if(k){try{I.sig={alg:'Ed25519',key:k.pub,sig:xtIcB64(await crypto.subtle.sign({name:'Ed25519'},k.priv,new TextEncoder().encode('fortuan421:'+h)))}}catch(e){}}}
  c.integrity=I;return c}
async function xtIcVerify(o){const R={sum:'none',sig:'none',fp:'',known:false};const I=o&&o.integrity;if(!I||typeof I!=='object')return R;
  if(typeof I.sha256!=='string'){R.sum='bad';return R}const h=await xtIcSum(o);if(!h){R.sum='unchecked';return R}R.sum=h===I.sha256?'ok':'bad';
  if(I.sig&&typeof I.sig==='object'){try{if(R.sum!=='ok'){R.sig='bad';return R}const pk=await crypto.subtle.importKey('raw',xtIcUnB64(I.sig.key),{name:'Ed25519'},false,['verify']);
      R.sig=await crypto.subtle.verify({name:'Ed25519'},pk,xtIcUnB64(I.sig.sig),new TextEncoder().encode('fortuan421:'+h))?'ok':'bad';R.fp=await xtIcFp(I.sig.key);
      R.known=R.sig==='ok'&&xtIcTrusted().some(x=>x.k===I.sig.key)}catch(e){R.sig='unsupported'}}
  return R}
const xtIcTrusted=()=>Array.isArray(UI.xtTrust)?UI.xtTrust:[];
function xtIcTrust(o,name){try{const k=o&&o.integrity&&o.integrity.sig&&o.integrity.sig.key;if(!k||xtIcTrusted().some(x=>x.k===k))return;UI.xtTrust=xtIcTrusted().concat([{k,n:String(name||'').slice(0,40)}]).slice(-24);saveUI()}catch(e){}}
function xtIcLines(V){const L=[];
  L.push(V.sum==='ok'?['ok','Checksum matches: the file is as it was saved.']:V.sum==='bad'?['bad','The checksum does not match: the file was changed after it was saved, or is damaged.']:V.sum==='unchecked'?['warn','The checksum could not be checked in this browser.']:['warn','No checksum: written by hand or by an older version. That is fine, read what it does below.']);
  if(V.sig==='ok')L.push(['ok','Signed with key '+V.fp+(V.known?' (a key you added before).':' (first time you see this key; adding keeps it, it does not make the file safer).')]);
  else if(V.sig==='bad')L.push(['bad','The signature does not match the file.']);else if(V.sig==='unsupported')L.push(['warn','The file is signed, but this browser cannot check Ed25519 signatures.']);else L.push(['warn','Not signed. Signatures are optional; the safety limiter and the sandbox protect you either way.']);
  return L}
function xtIcWhat(d){if(d.script)return'A script device: '+d.params.length+' knob'+(d.params.length===1?'':'s')+', a small script in the safe language (no network, no files, no access to the page).';
  return'An effect built from '+d.blocks.length+' block'+(d.blocks.length===1?'':'s')+' with '+d.params.length+' knob'+(d.params.length===1?'':'s')+(d.presets&&Object.keys(d.presets).length?' and '+Object.keys(d.presets).length+' preset'+(Object.keys(d.presets).length===1?'':'s'):'')+'. It can only use Fortuan 4:2:1’s own blocks.'}
async function xtIcOffer(text,fname){let o=null;try{o=JSON.parse(String(text))}catch(e){}const r=XT_HOOKS.devices.read(text),V=o?await xtIcVerify(o):{sum:'none',sig:'none',fp:'',known:false};
  const bad=V.sum==='bad'||V.sig==='bad',E=r.errs.slice(),can=!!r.d&&!E.length&&!bad,L=xtIcLines(V),esc=xtThEsc;
  xtThCardClose();const d=document.createElement('div');d.id='xtThCard';d.className='xtic';d.setAttribute('role','dialog');d.setAttribute('aria-label','Device file');
  d.innerHTML='<div class="xtthb"><h4>'+(r.d?esc(r.d.name):'Device file')+'</h4><p class="xtths">'+esc(fname||'')+(r.d&&r.d.author?' · by '+esc(r.d.author):'')+(r.d?' · version '+esc(r.d.version):'')+'</p>'+
    (r.d?'<p class="xtthn">'+esc(xtIcWhat(r.d))+' Every sound passes the safety limiter.</p>':'')+
    '<ul class="xticv">'+L.map(x=>'<li class="xtic'+x[0]+'">'+esc(x[1])+'</li>').join('')+'</ul>'+
    (E.length?'<ul class="xtther">'+E.map(x=>'<li>'+esc(x)+'</li>').join('')+'</ul>':'')+
    (bad&&!E.length?'<p class="xtthn">Add is switched off because the file does not match what was saved.</p>':'')+
    (r.warns.length&&r.d?'<p class="xtthn"><b>Changed while reading:</b></p><ul class="xtthw">'+r.warns.slice(0,8).map(x=>'<li>'+esc(x)+'</li>').join('')+'</ul>':'')+
    '<div class="xtthbt">'+(can?'<button type="button" data-xic="add">Add to My devices</button>':'')+'<button type="button" data-xic="x">'+(can?'Cancel':'Close')+'</button></div></div>';
  d.onclick=e=>{if(e.target===d){xtThCardClose();return}const b=e.target.closest('[data-xic]');if(!b)return;if(b.dataset.xic==='add'&&can){const t=xtuAdd(text);if(t&&V.sig==='ok')xtIcTrust(o,r.d.author||r.d.name)}xtThCardClose()};
  document.body.appendChild(d);XTTH.card=d;document.addEventListener('keydown',xtThKey,true);const f=d.querySelector('button');if(f)f.focus();return{can,V,E}}
xtuImport=function(){const i=document.createElement('input');i.type='file';i.accept='.audiolabdevice,.alscript,.json,application/json';i.onchange=()=>{const f=i.files&&i.files[0];if(f)f.text().then(t=>xtIcOffer(xtScWrap(t,f.name),f.name))};i.click()};
{const _f=xtuFile;xtuFile=function(d,o){xtIcSeal(o).then(s=>_f(d,s)).catch(()=>_f(d,o))}}
{const _s=xtThSave;xtThSave=function(){const t=xtThLook();xtIcSeal(t).then(s=>pfDownload(new Blob([JSON.stringify(s,null,2)+'\n'],{type:'application/json'}),(t.name||'my-look').replace(/[^\p{L}\p{N} ._-]/gu,'').trim().replace(/ +/g,'-')+'.audiolabtheme')).catch(()=>{});toast('Your look was saved as a theme file.');return t}}
{const _tf=xtThFile;xtThFile=async function(f){let o=null;try{if(f.size<=200000)o=JSON.parse(await f.text())}catch(e){}
  if(o&&o.integrity){const V=await xtIcVerify(o);if(V.sum==='bad'||V.sig==='bad'){xtThCardOpen({errs:['The file does not match its checksum or signature: it was changed after it was saved, or is damaged. It was not read.'],warns:[],t:null},f.name);return}
    await _tf.call(this,f);const b=XTTH.card&&XTTH.card.querySelector('.xtthb');if(b){const h=b.querySelector('.xtths');if(h)h.insertAdjacentHTML('afterend','<ul class="xticv">'+xtIcLines(V).map(x=>'<li class="xtic'+x[0]+'">'+xtThEsc(x[1])+'</li>').join('')+'</ul>')}return}
  return _tf.apply(this,arguments)}}
try{SCA.push({id:'share.sign',g:'view',l:'Sign the files I save (on or off)',d:'',ic:'M4 14l3-1 8-8-2-2-8 8zM4 17h12',run:()=>{UI.xtSign=!xtIcSign();saveUI();if(UI.xtSign)xtIcKey(true).then(k=>toast(k?'Files you save are now signed with key '+k.fp+'. The key stays in this browser.':'This browser cannot make a signing key; files will only carry a checksum.'));else toast('Files you save carry a checksum only.');return true}});SCM.set('share.sign',SCA[SCA.length-1])}catch(e){}
try{XT_HOOKS.themes.save=xtThSave;XT_HOOKS.themes.file=xtThFile;XT_HOOKS.userDevices.import=xtuImport}catch(e){}
XT_HOOKS.share={canon:xtIcCanon,seal:xtIcSeal,verify:xtIcVerify,offer:xtIcOffer,key:xtIcKey,sum:xtIcSum};
