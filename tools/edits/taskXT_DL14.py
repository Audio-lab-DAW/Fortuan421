"""Task XT-DL14: USER SCRIPTS THAT STAY. Re-runnable.  python3 tools/edits/taskXT_DL14.py [index.html]"""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(HERE, 'taskXT_DL14_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
def rep(old, new, mark):
    global s
    if mark in s: return
    assert s.count(old) == 1, ('anchor', old[:60], s.count(old))
    s = s.replace(old, new, 1)
# 1 sandbox: stays map, page-to-worker relay in the frame
rep("const XT_SBX={n:0,runs:new Map(),", "const XT_SBX={n:0,runs:new Map(),stays:new Map(),", 'stays:new Map()')
rep("""'p.onmessage=function(ev){if(ev.data&&ev.data.t==="kill"){w.terminate();clearInterval(h)}};'+""",
    """'p.onmessage=function(ev){if(ev.data&&ev.data.t==="kill"){w.terminate();clearInterval(h)}else if(ev.data&&ev.data.t==="to")c.port1.postMessage(ev.data.v)};'+""", 'ev.data.t==="to"')
# 2 dynamic commands
rep("const XT_CMD={map:null,n:-1},XT_CMD_LOG=[];", "const XT_CMD={map:null,n:-1},XT_CMD_LOG=[],XT_CMD_DYN=new Map();", 'XT_CMD_DYN=new Map()')
rep("  XT_CMD.map=M;XT_CMD.n=L.length;return M}",
    "  for(const x of XT_CMD_DYN.values())if(!M.has(x.id))M.set(x.id,{id:x.id,name:x.l,group:x.g,defaultKey:'',key:'',legacy:null,gesture:false,when:'global',run:x.run});\n  XT_CMD.map=M;XT_CMD.n=L.length;return M}", 'XT_CMD_DYN.values()')
# 3 header
rep("""  if(R.runs&&R.runs!=='once')R.errs.push('“@runs '+R.runs+'” (scripts that stay: buttons, panels, events) comes with a later step. Only “@runs once” runs now.');
  if(R.asks&&R.asks.toLowerCase()!=='none')R.errs.push('“@asks '+R.asks+'”: scripts that ask for the network come with a later step. Only “@asks none” runs now (scripts never get network by themselves).');
  return R}""",
"""  R.askList=[];
  if(R.runs&&R.runs!=='once'&&R.runs!=='stay')R.errs.push('“@runs '+R.runs+'” is not known. Use “@runs once” (runs when you press Run) or “@runs stay” (keeps running: commands, panels, events).');
  if(R.asks&&R.asks.toLowerCase()!=='none'){const L=R.asks.toLowerCase().split(/[\\s,]+/).filter(Boolean),bad=L.filter(k=>!['events','commands','panel','project'].includes(k));
    if(L.includes('net')||L.includes('network'))R.errs.push('“@asks '+R.asks.slice(0,30)+'”: scripts never get the network by themselves. It comes with a later step, with its own permission card.');
    else if(bad.length)R.errs.push('“@asks '+bad[0].slice(0,20)+'” is not known. A script can ask for: events, commands, panel, project.');
    else if(R.runs!=='stay')R.errs.push('A script that runs once asks for nothing (“@asks none”). Use “@runs stay” to ask for events, commands, a panel or the project.');
    else R.askList=[...new Set(L)]}
  return R}""", "R.askList=[];")
rep("  if(head.errs.length){R.error=head.errs[0];return R}\n  let waits=0",
    "  if(head.errs.length){R.error=head.errs[0];return R}\n  if(head.runs==='stay'){R.error='This script stays running: use Start in the Scripts tab, not a single run.';return R}\n  let waits=0", "use Start in the Scripts tab")
# 4 Scripts tab
rep("""  if(a==='stop'){xtSandboxStop();return}
  if(!cur)return;""", """  if(a==='tb'){const on=(xtMcGet().toolbar||[]).includes(id);xtMcToolbar(id,!on);XTSR.msg=on?'Taken off your toolbar.':'Put on your toolbar.';return xtSrDraw(false)}
  if(a==='stop'){xtSandboxStop();return}
  if(!cur)return;""", "if(a==='tb')")
rep("  if(a==='run'||a==='dry'){if(XTSR.busy){", "  if((a==='run'||a==='dry')&&xtSrHead(xtSrText().slice(0,XTSR.LEN)).runs==='stay')return xtSyAct(a,cur);\n  if(a==='run'||a==='dry'){if(XTSR.busy){", "return xtSyAct(a,cur)")
rep("""  if(a==='del'){const r=await askChoice('Delete the script “'""", """  if(a==='del'){if(XTSY.run.has(cur.id))xtSyStop(cur.id);const r=await askChoice('Delete the script “'""", "xtSyStop(cur.id);const r=await")
rep("""(h.errs.length?`<div class="xtks bad">${esc(h.errs[0])}</div>`:'')+""", """(h.errs.length?`<div class="xtks bad">${esc(h.errs[0])}</div>`:(h.runs==='stay'?xtSyBadge(s):''))+""", "xtSyBadge(s)")
rep("p.querySelector('.xtsrrep').innerHTML=xtSrRep(XTSR.last);", "p.querySelector('.xtsrrep').innerHTML=xtSrRep(XTSR.last)+xtSyRep(cur);", "xtSyRep(cur)")
rep("""const sb=p.querySelector('[data-xr="stop"]');if(sb)sb.disabled=!XTSR.busy;""", """const sb=p.querySelector('[data-xr="stop"]');if(sb)sb.disabled=!XTSR.busy;xtSyBtns(p,cur);""", "xtSyBtns(p,cur)")
# 5 the block, after the scriptRun hook
MARK = '/* ===================== USER SCRIPTS THAT STAY (v0.'
if MARK in s:
    a = s.index(MARK); b = s.index('XT_HOOKS.scriptStay=', a); b = s.index('\n', b) + 1
    s = s[:a] + B + s[b:]; print('block replaced')
else:
    a0 = s.index("XT_HOOKS.scriptRun={"); assert s.count("XT_HOOKS.scriptRun={") == 1
    a1 = s.index('\n', a0) + 1
    s = s[:a1] + B + s[a1:]
    m = re.search(r"const VERSION='0\.(\d+)'", s); assert m
    s = s.replace(m.group(0), "const VERSION='0.%d'" % (int(m.group(1)) + 1), 1)
open(P, 'w', encoding='utf-8').write(s)
