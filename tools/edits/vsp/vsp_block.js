/* ===== task VSP (Ilja, 17 Dec 2026: "fixed before but it's exactly the same problem again"): six reports in one block.
   1. The rail's window button shows for every VST3 device, also one still loading (a key-less spec), so it never disappears
      (the key-less browser try itself is task VSB's fix, PR 981).
   2. VST3 parameter panel: the presets / parameter-group / find row sits on the same line as the picture / controls buttons;
      values never leave their dial (short units, smaller type for long values, cut with … as a last resort); long names keep the
      words that tell them apart (Delay Time and Delay Time Ratio no longer both read "Delay Time").
   3. Mixer: the cable-lane grip sits in its own gap under the channels, never on a channel or a cable jack.
   4. Track groups: one closed frame round the group's header and tracks, inside the header column; no bar in the arrangement.
   5. VST3 scan: the list refreshes by itself once per start of 421Thalamus (quiet, only says something when plug-ins were added),
      every plug-in that could not be opened is listed with the reason (Intel-only plug-ins named as such), and the Instruments tab
      says where the VST3 effects are.
   Off: UI.vspX=true (all of it). VSP_HOOKS.stat(). ===== */
const VSP={scan:0,n:{scan:0,grip:0}};
function vspOn(){try{return UI.vspX!==true}catch(e){return true}}
/* ---- 1. the rail's window button also for a plug-in that is still loading (key-less spec); task VSB (PR 981) gives a browser-tried plug-in its key ---- */
{const _vh=vrcHead;vrcHead=function(t,sp,fi){const h=_vh.apply(this,arguments);if(h||!vspOn()||!sp||sp.key)return h;
  return`<span class="vrchb"><button class="vrcw" data-vrcw="${esc(String(t&&t.id||''))}" data-vrcf="${esc(String(fi))}" data-vrcwk="" aria-pressed="false" title="Show the plug-in's own window"${NBE.on?'':' disabled'}>${VRC_WIC}</button></span>`}}
/* ---- 2. parameter panel: names, values ---- */
const VSP_AB=[[/\bFrequency\b/i,'Freq'],[/\bResonance\b/i,'Reso'],[/\bAmount\b/i,'Amt'],[/\bBrightness\b/i,'Bright'],[/\bPredelay\b/i,'Predly'],[/\bFeedback\b/i,'Fdbk'],
  [/\bEnabled?\b/i,'On'],[/\bThreshold\b/i,'Thresh'],[/\bEnvelope\b/i,'Env'],[/\bOscillator\b/i,'Osc'],[/\bModulation\b/i,'Mod'],[/\bVelocity\b/i,'Vel'],[/\bDistortion\b/i,'Dist'],
  [/\bAttack\b/i,'Atk'],[/\bRelease\b/i,'Rel'],[/\bSustain\b/i,'Sus'],[/\bParameter\b/i,'Par'],[/\bVolume\b/i,'Vol'],[/\bDelay\b/i,'Dly'],[/\bReverb\b/i,'Rev'],[/\bFilter\b/i,'Flt'],
  [/\bStereo\b/i,'St'],[/\bChannel\b/i,'Ch'],[/\bOutput\b/i,'Out'],[/\bInput\b/i,'In'],[/\bRouting\b/i,'Route'],[/\bDetune\b/i,'Det'],[/\bPosition\b/i,'Pos'],[/\bSaturation\b/i,'Sat']];
function vspName(s){s=String(s||'').replace(/\s+/g,' ').trim();if(s.length<=12)return s;let t=s;
  for(const[re,ab]of VSP_AB){if(t.length<=12)break;t=t.replace(re,ab)}
  /* still long: middle words shrink to their first letter, the first and last word stay (they tell the controls apart) */
  const w=t.split(' ');for(let n=0;t.length>12&&n<w.length;n++){let j=-1,m=1;for(let i=1;i<w.length-1;i++)if(w[i].length>m&&!/\.$/.test(w[i])&&/^[A-Za-z]/.test(w[i])){m=w[i].length;j=i}if(j<0)break;w[j]=w[j][0]+'.';t=w.join(' ')}
  if(t.length<=12)return t;return t.slice(0,11).trimEnd()+'…'}
const VSP_U=[[/\boctaves?\b/gi,'oct'],[/\bsemitones?\b/gi,'st'],[/\bmilliseconds?\b/gi,'ms'],[/\bseconds?\b/gi,'s'],[/\bpercent\b/gi,'%'],[/\bdecibels?\b/gi,'dB'],[/\bhertz\b/gi,'Hz'],[/\bsamples?\b/gi,'smp'],[/\bcents?\b/gi,'ct']];
function vspVal(t){t=String(t==null?'':t);if(t.length<=7)return t;for(const[re,ab]of VSP_U)t=t.replace(re,ab);
  if(t.length>9)t=t.replace(/\bLeft\b:?\s*/gi,'L ').replace(/\bRight\b:?\s*/gi,'R ').replace(/\s*\/\s*/g,' ').replace(/\s{2,}/g,' ').trim();return t}
{const _vu=vrcUnitTxt;vrcUnitTxt=function(d,p,v){const t=_vu.apply(this,arguments);return vspOn()?vspVal(t):t}}
{const _vc=vrcCtl;vrcCtl=function(key,d,p,label){return _vc.call(this,key,d,p,vspOn()?vspName(label):label)}}
/* a long value gets smaller type on its dial (set where the value is painted: no measuring) */
{const _pc=paintCtl;paintCtl=function(el){const r=_pc.apply(this,arguments);try{if(el&&el.classList&&el.classList.contains('kn')&&el.dataset.c&&el.dataset.c.startsWith('fx:vrc:')){const o=el.querySelector(':scope>output'),n=o?o.textContent.length:0;
  el.classList.toggle('vspL1',n>7&&n<=10);el.classList.toggle('vspL2',n>10&&n<=12);el.classList.toggle('vspL3',n>12)}}catch(e){}return r}}
/* ---- 3. Mixer: the cable lane starts 12 px lower, the grip lies in that gap (under the group frames, above the jacks) ---- */
const VSP_GAP=12;
{const _cg=cabGeo;cabGeo=function(){const G=_cg.apply(this,arguments);if(G&&vspOn())G.sy+=VSP_GAP;return G}}
{const _ct=cs2T;cs2T=function(){const v=_ct.apply(this,arguments);return vspOn()&&cabOn()?v+VSP_GAP:v}}
{const _gr=cabGrip;cabGrip=function(w,G){const r=_gr.apply(this,arguments);try{if(!vspOn()||!G)return r;const gp=w.querySelector('.cabrz');if(!gp)return r;
  if(G.over>0)return r;/* cables laid over the channels: the grip stays on the lane's top edge */
  const t0=parseFloat(gp.style.top);if(!isFinite(t0))return r;/* the original put it 13 px above the lane (sy - 10 - 3); the channels end at sy - 10 - gap */
  gp.style.top=(t0+10-VSP_GAP).toFixed(1)+'px';gp.style.height='7px';VSP.n.grip++}catch(e){}return r}}
/* ---- 4. groups: a closed frame in the header column, nothing in the arrangement ---- */
{const _tb=tgBrackets;tgBrackets=function(){const r=_tb.apply(this,arguments);try{vspGroupBoxes()}catch(e){}return r}}
function vspGroupBoxes(){if(typeof hdrin==='undefined'||!hdrin)return;const L=[...hdrin.querySelectorAll(':scope>.vspgb')];let n=0;
  if(vspOn()){const E=new Map();for(const el of hdrin.children){const id=el.dataset&&el.dataset.id;if(!id||!(el.classList.contains('hdr')||el.classList.contains('lhd')))continue;if(!E.has(id))E.set(id,[]);E.get(id).push(el)}
    const bot=t=>{let b=-1;for(const el of E.get(t.id)||[])if(el.offsetHeight>0)b=Math.max(b,el.offsetTop+el.offsetHeight+(TGO.get(t)||0));return b},dr=TG&&TG.drag&&TG.drag.ids;
    for(const g of S.tracks){if(g.kind!=='group')continue;const gh=(E.get(g.id)||[])[0];if(!gh||gh.offsetHeight<=0)continue;const top=gh.offsetTop+(TGO.get(g)||0);let b=bot(g);
      for(const m of grpMembers(g,true)){if(dr&&dr.has(m.id)&&!dr.has(g.id))continue;b=Math.max(b,bot(m))}
      let x=L[n++];if(!x){x=document.createElement('i');x.className='vspgb';x.setAttribute('aria-hidden','true');hdrin.appendChild(x)}
      const l=gh.offsetLeft,css=`top:${top.toFixed(2)}px;height:${Math.max(4,b-top).toFixed(2)}px;left:${l}px;width:calc(100% - ${l}px);--gc:${g.color}`;if(x._css!==css){x.style.cssText=css;x._css=css}}}
  for(;n<L.length;n++)L[n].remove();document.body.classList.toggle('vspG',vspOn())}
tgCanvas=function(g,w,h){for(const[t,k]of TGKV){const i=S.tracks.indexOf(t),y=AY+TRY[i]-V.y,hh=tgRowH(t)*k;if(hh<.5||y>h||y+hh<AY)continue;g.fillStyle=i%2?TH.lane1:TH.lane0;g.fillRect(0,y,w,hh);g.fillStyle=t.color+'55';g.fillRect(X0,y,2,hh)}
  for(const s of tgSpans()){const y0=AY+s.top-V.y,y1=AY+s.bot-V.y;if(y1<AY||y0>h)continue;const c=s.g.color;g.save();
    if(s.bot-s.hb>1){g.globalAlpha=.05;g.fillStyle=c;g.fillRect(X0,AY+s.hb-V.y,w-X0,s.bot-s.hb)}
    if(!vspOn()){g.globalAlpha=.9;g.fillStyle=c;const x=X0+3+s.d*4;g.beginPath();if(g.roundRect)g.roundRect(x,y0+3,1.5,Math.max(3,y1-y0-6),.75);else g.rect(x,y0+3,1.5,Math.max(3,y1-y0-6));g.fill()}g.restore()}};
/* ---- 5. VST3 scan: quiet refresh, every failure with its reason ---- */
function vspWhy(e){e=String(e||'');if(/current architecture|built for .* only/i.test(e))return'intel';if(/longer than/i.test(e))return'slow';if(/crashed/i.test(e))return'crash';return'other'}
/* the scan keeps every bundle it could not open as "name.vst3: reason" (NBV.list.bad); here each gets its kind */
function vspFails(){const B=(NBV.list&&NBV.list.bad)||[];return B.map(x=>{const s=String(x),i=s.indexOf(': ');const n=(i>=0?s.slice(0,i):s).replace(/\.vst3$/i,''),e=i>=0?s.slice(i+2):'';return{n,e,why:vspWhy(e)}})}
{const _sc=nbVstScan;nbVstScan=async function(){const q=VSP.quiet,before=new Set(((NBV.list&&NBV.list.plugins)||[]).map(p=>p.path+'|'+p.uid));let t0=null;
  if(q){t0=toast;toast=function(){}}
  let res;try{res=await _sc.apply(this,arguments)}finally{if(q)toast=t0;try{if(VSP.put&&document.getElementById('nbVst'))VSP.put()}catch(e){}}
  try{if(res){VSP.n.scan++;if(q){const add=res.plugins.filter(p=>!before.has(p.path+'|'+p.uid));if(add.length&&before.size)toast(add.length+' new VST3 plug-in'+(add.length>1?'s':'')+' found: '+add.slice(0,4).map(p=>p.name).join(', ')+(add.length>4?' …':'')+'.')}}}catch(e){}
  return res}}
function vspAutoScan(){if(!vspOn()||VSP.scan||!nbApi()||!NBE.on||!NBE.ready||NBV.scanning)return;VSP.scan=1;
  setTimeout(()=>{if(!NBE.on||NBV.scanning)return;VSP.quiet=true;Promise.resolve(nbVstScan()).catch(()=>{}).finally(()=>{VSP.quiet=false})},15000)}
{const _rf=nbVbRefresh;nbVbRefresh=function(){const r=_rf.apply(this,arguments);try{vspAutoScan()}catch(e){}return r}}
function vspFailHtml(){const F=vspFails();if(!F||!F.length)return'';const I=F.filter(f=>f.why==='intel'),O=F.filter(f=>f.why!=='intel');
  const W={slow:'took too long to open',crash:'crashed while opening',other:'could not be opened'};
  return`<details class="vspf"><summary>${F.length} plug-in${F.length>1?'s':''} could not be opened</summary>`+
    (I.length?`<p><b>Intel only (${I.length})</b>: built for Intel Macs only, so Fortuan on Apple silicon cannot load them. An Apple silicon (or Universal) version from the maker fixes it. ${I.map(f=>esc(f.n)).join(', ')}</p>`:'')+
    (O.length?`<p><b>Other (${O.length})</b>: ${O.map(f=>esc(f.n)+' <small>('+esc(W[f.why]+(f.e?': '+f.e:''))+')</small>').join(', ')}</p>`:'')+'</details>'}
{const _vo=nbVstOpen;nbVstOpen=function(){const r=_vo.apply(this,arguments);try{const m=document.getElementById('nbVst');if(m&&vspOn()){const info=m.querySelector('.nbvi'),put=()=>{m.querySelector('.vspf')?.remove();const h=vspFailHtml();if(h&&info)info.insertAdjacentHTML('afterend',h);
      if(info&&NBV.list)info.textContent=info.textContent.replace(/ Not opened: .*$/,'')};put();VSP.put=put}}catch(e){}return r}}
/* the Instruments tab's VST3 group says where the VST3 effects are */
{const _ri=renderIB;renderIB=function(){const r=_ri.apply(this,arguments);try{vspIbHint()}catch(e){}return r}}
{const _dl=dsB1List;dsB1List=function(){const r=_dl.apply(this,arguments);try{vspIbHint()}catch(e){}return r}}
function vspIbHint(){const h=document.getElementById('ibxHint');if(!h)return;if(h._vsp0==null)h._vsp0=h.textContent;const G=IBGR(),g=G&&DSB.cat>=0?G[DSB.cat]:null;
  if(vspOn()&&ib&&ib.mode!=='fx'&&g&&g[0]===NBVB.grp&&NBVB.fx.length){const t=`VST3 effects (${NBVB.fx.length}, such as ${NBVB.fx.slice(0,2).map(k=>FXDEF[k]&&FXDEF[k].name).filter(Boolean).join(', ')}) are in the Effects tab`;if(h.textContent!==t)h.textContent=t}
  else if(h.textContent!==h._vsp0)h.textContent=h._vsp0}
(function(){const st=document.createElement('style');st.id='vspCss';st.textContent=`
body:not(.vspX) .dfs:has(>.dfc>.vrcs){position:relative}
.dfs:has(>.dfc>.vrcs)>.dspr{position:absolute;left:0;top:0;z-index:3;height:24px;display:flex;align-items:center}
.dfs:has(>.dfc>.vrcs)>.dfc>.vrcs>.vrct{padding-left:58px}
.vrcs .kn>output{display:block;max-width:calc(100% + 10px);margin-left:auto;margin-right:auto;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.vrcs .kn.vspL1>output{font-size:.86em;letter-spacing:-.01em}.vrcs .kn.vspL2>output{font-size:.74em;letter-spacing:-.02em}.vrcs .kn.vspL3>output{font-size:.64em;letter-spacing:-.03em}
.vrcs .kn .krwMw{display:none}
body.vspG #hdrin>.tgbr{border:0!important;border-radius:0!important}
body.vspG #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin#hdrin#hdrin .hdr.hdr.tggrp,body.vspG #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin#hdrin#hdrin .hdr.hdr.tggrp.tgfold{box-shadow:none!important}
#hdrin>.vspgb{position:absolute;pointer-events:none;z-index:7;box-sizing:border-box;border:1px solid var(--gc);border-radius:11px}
#nbVst .vspf{font-size:12px;opacity:.85}#nbVst .vspf summary{cursor:pointer}#nbVst .vspf p{margin:4px 0;line-height:1.35}`;document.head.appendChild(st)})();
window.VSP_HOOKS={stat:()=>Object.assign({},VSP.n,{autoScan:VSP.scan,fail:vspFails().length}),name:vspName,val:vspVal,boxes:vspGroupBoxes};
/* ===== end task VSP ===== */
