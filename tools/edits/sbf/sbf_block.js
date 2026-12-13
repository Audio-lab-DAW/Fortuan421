/* ===== task SBF (13 Dec 2026, Ilja: "Find similar samples" from a clip, the Sampler and a sample pad; Logic-style) =====
   Right-click an audio clip, the Sampler's picture or a drum-kit sample pad -> "Find similar samples": the sound (a clip's own part, at most
   the first 20 s) is listened to once (FT_HOOKS.sampleBrowser.analyseBuffer, task SBX) and SBD_HOOKS.similar opens the Samples tab ranked by likeness.
   Nothing runs while idle: no loop, timer, canvas or observer; it only reacts to the right-click. The clip item goes in through the existing
   clipMenu / openMenu wrapper pattern. Off switch UI.sbfX=false. Hook window.SBF_HOOKS={find(buf,name),clip(t,c)}. Source tools/edits/sbf/sbf_block.js. */
const SBF={MAX:20,clipMenu:null};
const sbfOn=()=>UI.sbfX!==false&&typeof SBD_HOOKS!=='undefined'&&!!SBD_HOOKS&&!!(FT_HOOKS.sampleBrowser&&FT_HOOKS.sampleBrowser.analyseBuffer);
function sbfCut(buf,s0,s1){const sr=buf.sampleRate,a=Math.max(0,Math.floor((s0||0)*sr)),b=Math.min(buf.length,Math.floor((s1==null?buf.duration:s1)*sr),a+Math.floor(SBF.MAX*sr));
  if(b-a<64)return null;if(a===0&&b===buf.length)return buf;const o=new AudioBuffer({length:b-a,sampleRate:sr,numberOfChannels:buf.numberOfChannels});
  for(let ch=0;ch<buf.numberOfChannels;ch++)o.getChannelData(ch).set(buf.getChannelData(ch).subarray(a,b));return o}
function sbfFind(buf,name){if(!sbfOn())return false;
  if(!FTSB.files.length){SBD_HOOKS.open();toast('Add a folder of samples in the Samples tab first, then Find similar can compare against it.');return false}
  if(!buf){toast('Nothing to listen to here.');return false}
  let an;try{an=FT_HOOKS.sampleBrowser.analyseBuffer(buf,name)}catch(e){console.warn('task SBF',e);toast('Could not listen to that sound.');return false}
  return SBD_HOOKS.similar(an,name)}
function sbfClip(t,c){const V=srcView(c);if(!V||!V.buf)return false;const D=V.buf.duration,full=V.full||1,s0=c.off/full*D,s1=(c.off+c.len)/full*D;return sbfFind(sbfCut(V.buf,s0,s1),c.name)}
const sbfItem=(act,dis)=>({label:'Find similar samples',sub:'sounds in your library that sound like this',dis:!!dis,act});
{const _cm=clipMenu;clipMenu=function(x,y,t,c){SBF.clipMenu=c&&!c.notes&&sbfOn()?{t,c}:null;try{return _cm.apply(this,arguments)}finally{SBF.clipMenu=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){const M=SBF.clipMenu;if(M&&Array.isArray(items)){SBF.clipMenu=null;try{const i=items.findIndex(o=>o&&o.label==='Slice…');
  if(i>=0){const{t,c}=M;items=items.slice(0,i+1).concat([sbfItem(()=>sbfClip(t,c),!BUFS.has(c.buf))],items.slice(i+1))}}catch(e){console.warn('task SBF',e)}}return _om.call(this,cx,cy,items)}}
/* the Sampler's picture and a sample pad of the drum kit (capture phase on the device panel: its own right-click handlers would otherwise open the chain menu) */
fxin.addEventListener('contextmenu',e=>{if(!sbfOn())return;const tg=e.target;if(!tg||!tg.closest)return;const t=curT();if(!t||!t.inst)return;const I=t.inst;let buf=null,name='',z=ZOOM;
  const cv=tg.closest('canvas.ivz[data-k=samp]');
  if(cv&&I.preset==='sampler'){buf=I.buf?sampleBuf(I.buf):null;name=(typeof SBUILT!=='undefined'&&SBUILT[I.buf]?SBUILT[I.buf]:null)||t.name||'Sampler';if(typeof name!=='string')name=String(t.name||'Sampler');if(buf)buf=sbfCut(buf,0,null)}
  else{const pb=tg.closest('button.pad[data-pad]');if(!pb||I.preset!=='drums'||!I.pads)return;const pd=I.pads[+pb.dataset.pad];if(!pd||pd.type!=='smp'||!pd.buf)return;const B=sampleBuf(pd.buf);if(!B)return;name=pd.name||'Pad';buf=sbfCut(B,pd.s||0,pd.e||B.duration)}
  e.preventDefault();e.stopImmediatePropagation();const b=buf;openMenu(e.clientX/z,e.clientY/z,[{head:name},sbfItem(()=>sbfFind(b,name),!b)])},true);
window.SBF_HOOKS={find:sbfFind,clip:sbfClip};
/* ===== end task SBF ===== */
