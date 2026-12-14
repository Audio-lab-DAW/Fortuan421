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
 # fix 10 (idle writers, Ilja 14 Dec: no pause in front, only less work): the live buffer read-out, the latency tooltip and the Time Machine flag
 # wrote the same text or tooltip again every few hundred ms while stopped
 ("m.textContent=pb?Math.round(ltMs(pb)*10)/10+' ms':'off'", "ltTx(m,pb?Math.round(ltMs(pb)*10)/10+' ms':'off')/* task MTC */"),
 ("el.classList.toggle('vhi',ms>=40);el.title=`Latency", "el.classList.toggle('vhi',ms>=40);mtcTitle(el,`Latency"),
 ("in Settings › Audio.`},1500);", "in Settings › Audio.`)},1500);"),
 ("f.title=TM.err?", "mtcTitle(f,TM.err?"),
 ("Click to go back in time.'}", "Click to go back in time.')}"),
 # fix 5 (layer list rebuilt on every frame while playing): the slider knob moves with a held transform instead of 'left'
 ("if(C.kind==='hb'){el.querySelector('.hk').style.left=(n*100).toFixed(2)+'%';", "if(C.kind==='hb'){mtcHk(el,n);/* task MTC */"),
 # fix 5: a peak mark that falls below the scale stays in place, see-through, instead of display:none (taking a box out and putting it back rebuilt the layer list)
 ("if(u._d!==!!ps){u._d=!!ps;u.style.display=ps?'':'none'}if(!ps)return;if(!u._hm)",
  "if(window.MTC&&MTC.on('Pk')){if(u._d===false){u._d=true;u.style.display=''}if(!ps){if(u._mz!==1){u._mz=1;u.style.background=MTC.CLR;u._b=null}return}u._mz=0}else{if(u._d!==!!ps){u._d=!!ps;u.style.display=ps?'':'none'}if(!ps)return}/* task MTC */if(!u._hm)"),
 ("if(s._d!==!!b2){s._d=!!b2;s.style.display=b2?'block':'none'}if(!b2)return;",
  "if(window.MTC&&MTC.on('Pk')){if(s._d!==true){s._d=true;s.style.display='block'}if(!b2){if(s._mz!==1){s._mz=1;s.style.background=MTC.CLR;s._pk=null}return}s._mz=0}else{if(s._d!==!!b2){s._d=!!b2;s.style.display=b2?'block':'none'}if(!b2)return}/* task MTC */"),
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
# fix 7: the block's mapHash copy writes the same clip list as the original; stop if the original changed
MAPCL = "cl.push([c.start,c.len,c.off,c.mute,c.buf,c.gain,c.fi,c.fo,c.notes?c.notes.length+':'+(c.notes.reduce((a,n)=>a+n.p*7+n.s*13+n.l*3+(n.m?1:0),0)):0,c.env?JSON.stringify(c.env):0,c.warp?warpSig(c):0,c.cd?cdvSig(c):0]);if(cl.length)o.push(SG.get(t.id),cl)}return JSON.stringify(o)}"
if s.count(MAPCL) != 1:
    sys.exit('mapHash changed: update the copy in mtc_block.js (fix 7)')
anchor = "}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor) != 1:
    sys.exit('main block end anchor missing')
blk = (here / 'mtc_block.js').read_text()
if not blk.endswith('\n'):
    blk += '\n'
s = s.replace(anchor, blk + anchor)
p.write_text(s)
print('task MTC applied')
