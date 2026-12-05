/* ===================== ASSISTANT TOOLS FOR THEMES, DEVICES AND SCRIPTS (v0.697, task XT-EX8) =====================
   Three Assistant tools: make_theme, make_device (a device file or a script), edit_device (change the draft in the Workshop's Make box).
   They only fill the Make tab's text (XTMK drafts) after the same checkers as a file from disk (xtMkCheck) say it reads. They never add, apply or
   run anything: the user presses the button there (Apply, Add to My themes, Add to My devices, Test run). Text that does not read is not written
   to the box; the problems go back to the assistant to fix. The previous draft of that kind is kept under UI.xtMk.<kind>Prev.
   Offline (no model): the built-in rules make a theme from a colour word ("make a purple theme"). */
const XTAI={FMT:'A device file is JSON ("format":"audiolab.device","formatVersion":1,"kind":"effect", params, layout, a "dsp" graph); call edit_device for the kind "device" with no find to read the starter. A script is plain text: name, param lines, "block:" and "sample:" sections (docs/script-language.md). Example script:\n'+XTMK.START.script,
  COL:{red:[0,'#ff5a5a'],orange:[28,'#ff9a3c'],yellow:[48,'#ffd23c'],green:[150,'#3ecf8e'],teal:[172,'#2ec4b6'],cyan:[190,'#38d0f0'],blue:[215,'#4c8dff'],purple:[270,'#b583ff'],violet:[260,'#9b7bff'],pink:[330,'#ff6fb5'],magenta:[310,'#e04fd0']}};
function xtAiKind(k,d){k=String(k||d||'').toLowerCase();return XTMK.KINDS.some(x=>x[0]===k)?k:null}
function xtAiText(inp,keys){for(const k of keys){let t=inp&&inp[k];if(t&&typeof t==='object')t=JSON.stringify(t,null,2);if(typeof t==='string')return t}return null}
function xtAiCur(kind){const w=XT_WS.el,ta=w&&w.querySelector('.xtmkta');if(ta&&ta.dataset.k===kind)return ta.value;const v=xtMkGet(kind);return v===null?xtMkStart(kind):v}
function xtAiPut(kind,txt){const prev=xtAiCur(kind);if(prev!==txt)xtMkPut(kind+'Prev',prev);XTMK.kind=kind;xtMkPut(kind,txt);xtMkOpen();
  const w=XT_WS.el,ta=w&&w.querySelector('.xtmkta');if(ta){ta.value=txt;ta.dataset.k=kind}xtMkDraw()}
function xtAiNameOf(R){return(R.theme&&R.theme.name)||(R.dev&&R.dev.name)||(R.sc&&R.sc.name)||'it'}
function xtAiDone(kind,txt,what){if(txt.length>XTAI.MAX)throw new Error('That text is over '+XTAI.MAX+' characters: too long.');
  const R=xtMkCheck(kind,txt);if(R.errs.length)throw new Error('The checker does not accept it yet ('+R.errs.length+' problem'+(R.errs.length===1?'':'s')+'): '+R.errs.slice(0,8).join(' | ')+'. Nothing was written. Fix these and call again.');
  xtAiPut(kind,txt);const nm=xtAiNameOf(R);aiLog(what+' "'+nm+'" in the Make tab');
  return what+' "'+nm+'" is ready in Workshop > Make ('+kind+'). It reads'+(R.warns.length?' with these changes: '+R.warns.slice(0,5).join(' | '):'')+'. Nothing is added yet: tell the user to press '+(kind==='theme'?'Apply or Add to My themes':kind==='script'?'Test run, then Add to My devices':'Add to My devices')+'.'}
Object.assign(AIT,{
 make_theme(inp){const t=xtAiText(inp,['text','theme','file']);if(t===null)throw new Error('Give the theme file as text (JSON, format audiolab.theme).');return xtAiDone('theme',t,'Theme')},
 make_device(inp){const k=xtAiKind(inp&&inp.kind,'device');if(!k||k==='theme')throw new Error('kind must be "device" (a device file) or "script".');const t=xtAiText(inp,['text','file','script']);if(t===null)throw new Error('Give the file as text.');return xtAiDone(k,t,k==='script'?'Script':'Device')},
 edit_device(inp){const k=xtAiKind(inp&&inp.kind,XTMK.kind==='theme'?'device':XTMK.kind);if(!k)throw new Error('kind must be theme, device or script.');const cur=xtAiCur(k);
  if(!inp||typeof inp.find!=='string'||!inp.find)return'Current '+k+' text in the Make box:\n'+cur;
  const n=cur.split(inp.find).length-1;if(!n)throw new Error('The text to find is not in the '+k+' draft. Read it first: call edit_device with no find.');if(n>1&&!inp.all)throw new Error('The text to find occurs '+n+' times; make it longer, or set all to true.');
  const rp=typeof inp.replace==='string'?inp.replace:'';return xtAiDone(k,cur.split(inp.find).join(rp),'Edited '+k)}});
AITOOLS.push(
 {name:'make_theme',description:'Write a look for the app as a theme file into the Workshop Make tab after the checker reads it. Does not apply it: the user presses Apply or Add to My themes. text is JSON: {"format":"audiolab.theme","formatVersion":1,"name","mode":"dark"|"bright","colors":{"accent":"#3ecf8e","second":"#4c8dff","tracks":[up to 12 colours]},"background":{"brightness":0..100,"tintHue":0..360,"tintAmount":0..100},"glass":{"level":"engine"|"blur"|"solid","blur":"light"|"regular"|"heavy","transparency":0..100,"edge":0..100},"clips":{"opacity":10..100,"grid":0..100}}. Colours that are hard to read are nudged and reported.',inputSchema:{type:'object',properties:{text:{type:'string',description:'The theme file text'}},required:['text']}},
 {name:'make_device',description:'Write a user device (an effect from a device file) or a script device into the Workshop Make tab after the checker reads it. Does not add it: the user presses Add to My devices. All sound goes through the safety stage. kind "device" or "script". '+XTAI.FMT,inputSchema:{type:'object',properties:{kind:{type:'string',description:'device or script'},text:{type:'string'}},required:['kind','text']}},
 {name:'edit_device',description:'Change the draft in the Make box without rewriting it: replace the text find by replace (find must occur once, or set all). With no find it returns the current text. kind: device, script or theme. The result is checked like make_device and only written when it reads.',inputSchema:{type:'object',properties:{kind:{type:'string'},find:{type:'string'},replace:{type:'string'},all:{type:'boolean'}}}});
/* offline helper: a theme from a colour word */
function xtAiRule(q){const s=String(q||'').toLowerCase();if(!/\btheme\b|\blook\b/.test(s)||!/\b(make|create|build|write|give me|design)\b/.test(s))return null;
  const w=Object.keys(XTAI.COL).find(c=>new RegExp('\\b'+c+'\\b').test(s));if(!w)return'Say a colour and I will write a theme for it, for example "make a purple theme". The text comes up in Workshop > Make.';
  const o=xtThLook();o.name=w[0].toUpperCase()+w.slice(1)+' look';o.id='user.'+w+'-look';o.colors.accent=XTAI.COL[w][1];o.background.tintHue=XTAI.COL[w][0];
  try{return AIT.make_theme({text:JSON.stringify(o,null,2)})}catch(e){return'I could not write that theme: '+e.message}}
{const _l=aiLocal;aiLocal=function(q){const r=xtAiRule(q);return r!==null?r:_l.apply(this,arguments)}}
