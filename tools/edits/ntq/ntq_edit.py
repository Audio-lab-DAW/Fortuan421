"""task NTQ (Ilja, 15 Dec 2026): far fewer notifications. Run from the repo root: python3 tools/edits/ntq/ntq_edit.py"""
import sys
P='index.html';s=open(P,encoding='utf-8').read()
if 'task NTQ' in s:sys.exit('already applied')
ANCHOR="window.OV_HOOKS=window.OV_HOOKS||{};OV_HOOKS.notify=notify;OV_HOOKS.notifyLog=()=>{ovnEl();ovnLog()};"
assert s.count(ANCHOR)==1
BLOCK=r'''
/* ===== task NTQ (Ilja, 15 Dec 2026: "lower a lot of the notifications ... when you're doing small things there shouldn't be a notification
   telling you each time what you're doing"). One gate in front of notify() (toast() goes through it too) sorts every notice:
   show   errors and warnings, "do this first" answers when an action could not run, long jobs and important state changes
          (export, save, recovery, engine, update, recording), and every notice with a button, a link or its own element.
   once   tips that explain how something works (a second sentence or a colon that tells you what to click, drag, hold ...):
          shown the first time ever, then quiet. Kept in UI.ntqOnce (numbers and quoted names do not count, so "2 repeats" = "3 repeats").
   quiet  everything else, the small "you just did X" confirmations (Quantized, Pasted, Snap: 1/16, Loop removed ...): no card;
          it still goes into the bell's list, without raising the bell's count.
   A caller can force a card with {loud:true}. UI.ntfQ=false turns the gate off (every notice shows, as before). Costs one regex
   test per notice, nothing while idle. */
const NTQ={v:'1.593',
 on(){try{return UI.ntfQ!==false}catch(e){return true}},
 ERR:/could ?n[o']t|can[’']t|cannot|failed|failure|\berror|⚠|not (?:allowed|offered|available|supported|found|enough|loaded|read|stored|kept)|disconnect|unplugged|crash|overload|missing|blocked|denied|too (?:large|long|big|many|quiet|loud)|keeps failing|no longer|\bstopped\b|problem|invalid|refused|out of (?:space|memory)|silent|clipp|did not|would not|won[’']t|not possible|reserved|too short|\bup to \d|at least|always stays|, not here|is gone|unfreeze|go(?:es)? on (?:a|an|instrument|audio)\b|didn[’']t|\b(?:is|are|was|were) not\b|\b(?:isn|aren|wasn|weren)[’']t|unexpected/i,
 NEED:/\bfirst\b|^nothing\b|^no |^select |^pick |^arm |^add |^type |^choose |^stop |^close |try again|still (?:being|loading|running)|\bneeds?\b|only (?:in|on|works|plays)|is busy|^wait|^turn on|^drop it|^connect |\bno \w+ (?:to|yet|here)\b|\bha(?:s|ve) no\b|shows no|\bstill\b|\balready\b|at most|\bonly\b|\bdo(?:es)? not\b|\bdo(?:es)?n[’']t|\bempty\b/i,
 STATE:/\b(?:connected|disconnected|reconnected|installs?|installed|restarts?|updates?)\b|…$|\.\.\.$|^(?:export|saved|saving|recover|opened|restart|update|download|install|record|rendered|bounced|frozen|imported|audio (?:output|input|engine)|421thalamus|reconnect|connected|plugged|offline|online|back online|brought back|went back|benchmark|crash|bounc|freez|encod|consolidat|render)/i,
 HINT:/(?:^|[.:;]\s+|,\s+then\s+)(?:right-click|click|double-click|drag|shift|alt|option|hold|press|point|use|turn|tap|⌘|ctrl|cmd|undo|open|pick|play|move|scroll|type)\b|\btip\b/i,
 norm(t){return String(t).replace(/[“"«][^”"»]{0,60}[”"»]/g,'"x"').replace(/\d+(?:[.,]\d+)?/g,'#').replace(/\s+/g,' ').trim().slice(0,160)},
 kind(o){const t=String(o.text||'');if(!NTQ.on())return'show';
  if(o.loud||o.keep||o.node||o.action||o.go||o.mute||o.kind==='warn'||o.kind==='error')return'show';
  if(NTQ.ERR.test(t)||NTQ.NEED.test(t)||NTQ.STATE.test(t))return'show';
  const two=/[.!?]\s+\S/.test(t.replace(/[.!?]\s*$/,''));
  if(NTQ.HINT.test(t)||(two&&t.length>70)||(t.length>90&&/:\s/.test(t)))return'once';
  return'quiet'},
 seen(t){try{const k=NTQ.norm(t),m=UI.ntqOnce||(UI.ntqOnce={});if(m[k])return true;m[k]=1;const ks=Object.keys(m);if(ks.length>400)delete m[ks[0]];try{saveUIq()}catch(e){saveUI()}return false}catch(e){return false}},
 n:{show:0,once:0,quiet:0},
 log(o){const text=String(o.text||'');if(!text)return;const L=OVN.log,last=L[L.length-1];if(last&&last.text===text&&Date.now()-last.t<3000){last.t=Date.now();return}
  L.push({t:Date.now(),text,kind:'info',q:1,go:null,src:o.src||apiSrc(text),action:null});if(L.length>50)L.shift();ovnBell()}};
{const ntqBase=notify;notify=function(o){if(typeof o==='string')o={text:o};if(!o||(!o.text&&!o.node))return ntqBase.apply(this,arguments);
  let k='show';try{k=NTQ.kind(o);if(k==='once')k=NTQ.seen(o.text)?'quiet':'show'}catch(e){k='show'}NTQ.n[k]++;
  if(k==='quiet'){try{NTQ.log(o)}catch(e){}return null}return ntqBase.call(this,o)}}
/* the bell counts only the notices that came up as cards */
{const ntqBell=ovnBell;ovnBell=function(){const r=ntqBell.apply(this,arguments);try{const n=OVN.bell&&OVN.bell.querySelector('b');if(n){const u=OVN.log.filter(o=>!o.q&&o.t>(OVN.seen||0)).length;n.textContent=!u?'':u>9?'9+':String(u)}}catch(e){}return r}}
{const st=document.createElement('style');st.id='ntqCss';st.textContent='html body #ctxm.ovnLogM>button[data-i].lfNtq{opacity:.62}';document.head.appendChild(st)}
{const ntqLog=ovnLog;ovnLog=function(){const L=OVN.log.slice(-12).reverse();const r=ntqLog.apply(this,arguments);try{L.forEach((o,i)=>{if(o.q){const e=ctxm.querySelector('[data-i="'+(i+1)+'"]');if(e)e.classList.add('lfNtq')}})}catch(e){}return r}}
try{window.notify=notify;OV_HOOKS.notify=notify}catch(e){}
/* ===== end of task NTQ ===== */
'''
s=s.replace(ANCHOR,ANCHOR+BLOCK,1)
open(P,'w',encoding='utf-8').write(s)
print('ok')
