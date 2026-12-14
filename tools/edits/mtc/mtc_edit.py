#!/usr/bin/env python3
"""task MTC (Ilja, 14 Dec 2026, benchmark B1 v1.371 fixes 5-11): main-thread cost at Heavy. Same look and behaviour, less work.
Idempotent: python3 tools/edits/mtc/mtc_edit.py [index.html]. The block goes at the end of the app's main block.
Every change has an off switch: UI.mtc=false (all) or UI.mtc<Part>=false (one part), see mtc_block.js."""
import sys, pathlib
here = pathlib.Path(__file__).resolve().parent
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else here.parents[2] / 'index.html')
s = p.read_text()
START, END = '/* ===== task MTC (Ilja, 14 Dec 2026', '/* ===== end task MTC ===== */\n'
LSPOBS = "new MutationObserver(()=>{epoch++;lspDirty()}).observe(document.%s,{attributes:true,attributeFilter:['class','style','data-theme']});"
LSPNEW = ("new MutationObserver(ms=>{/* task MTC: a class or style written again with the same value is no new look (the envelope click rewrote the body class:"
          " every room relit with all colours read again) */if(window.MTC&&MTC.on('Lsp')&&MTC.same(ms))return;epoch++;lspDirty()})"
          ".observe(document.%s,{attributes:true,attributeOldValue:true,attributeFilter:['class','style','data-theme']});")
R = [
 (LSPOBS % 'documentElement', LSPNEW % 'documentElement'),
 (LSPOBS % 'body', LSPNEW % 'body'),
 # fix 8: a room whose lamps, controls and rows are where they were (and nothing else made it dirty) keeps its lights: the pass stops after measuring
 ("   /* the pool of each lamp: wide lamps spread and soften, small ones stay tight; the lamp itself is cut out */",
  "   /* task MTC (fix 8): every input of this room's lights, measured above; the same as last time = the lights already there are right (a click, a key and"
  " the second pass half a second later relit every room from scratch, about 300 ms at Heavy in the cloud for one click) */"
  "let mtcS=null;if(window.MTC&&MTC.on('Lsig')&&!room.flatDirty)mtcS=MTC.lsig(epoch,k,DPR,sx,sy,Ls,ALL,RW);"
  "if(mtcS&&mtcS===room.mtcS&&lay&&lay.isConnected&&lay.parentElement===fx&&room.lay===lay)return;room.mtcS=null;room.mtcN=mtcS;\n"
  "   /* the pool of each lamp: wide lamps spread and soften, small ones stay tight; the lamp itself is cut out */"),
 ("  else sync(lay,out);", "  else sync(lay,out);room.mtcS=room.mtcN;/* task MTC */"),
 # fix 10: the loudness read-out wrote the same text and tooltip 4 times a second, also while stopped: each write was a layout and a layer list rebuild
 ("b.querySelector('span').textContent=(s>-69?s.toFixed(1):'–')+' LUFS';", "ltTx(b.querySelector('span'),(s>-69?s.toFixed(1):'–')+' LUFS');/* task MTC */"),
 ("b.title=`Master loudness:", "mtcTitle(b,`Master loudness:"),
 ("Click for details.`}", "Click for details.`)}"),
 ("if(e){const s=LM.S;e.textContent=s>-69?s.toFixed(1):'–'}", "if(e){const s=LM.S;ltTx(e,s>-69?s.toFixed(1):'–')}"),
]
if START in s:
    a = s.index(START); b = s.index(END, a) + len(END)
    s = s[:a] + s[b:]
for x, y in R:
    if y in s:
        continue
    n = s.count(x)
    if n != 1:
        sys.exit(f'anchor found {n} times: {x[:80]}')
    s = s.replace(x, y)
anchor = "}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor) != 1:
    sys.exit('main block end anchor missing')
blk = (here / 'mtc_block.js').read_text()
if not blk.endswith('\n'):
    blk += '\n'
s = s.replace(anchor, blk + anchor)
p.write_text(s)
print('task MTC applied')
