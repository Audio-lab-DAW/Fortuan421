#!/usr/bin/env python3
"""task PCR 2 (Ilja, 12 Dec 2026): Proxima Centauri's picture redone in 3D inside its own cockpit engine (same layers, same dirty
rectangles and zone signatures, so nothing new runs per frame). pcr_parts.js holds the new drawing functions, each under a line
'//@@ <start marker> @@ <end marker>': the text of the cockpit from the start marker up to the end marker is replaced.
Also: hover (the control under the pointer lights up, a small tag shows its name and value, also while dragging), the wider compact layout.
Run from the repository root AFTER tools/edits/ivt/ivt_edit.py: python3 tools/edits/pcr/pcr_edit.py [--version X.YYY]   (once per fresh index.html)"""
import io, os, re, sys
H = os.path.dirname(os.path.abspath(__file__)); P = 'index.html'
s = io.open(P, encoding='utf-8').read()
MARK = '/* task PCR 2 applied */'
if MARK in s: sys.exit('task PCR 2 is already in this index.html')
A = "function asCockpit(host,S,R,opt){"; Z = "/* the cockpit's view of the settings:"
assert s.count(A) == 1 and s.count(Z) == 1
a = s.index(A); z = s.index(Z); ck = s[a:z]
parts = io.open(os.path.join(H, 'pcr_parts.js'), encoding='utf-8').read().split('//@@ ')[1:]
for p in parts:
    head, body = p.split('\n', 1); st, en = [x.strip() for x in head.split(' @@ ')]
    assert ck.count(st) == 1 and ck.count(en) >= 1, (st, ck.count(st), en, ck.count(en))
    i = ck.index(st); j = ck.index(en, i + 1); ck = ck[:i] + body + ck[j:]
def rep(a, b, n=1):
    global ck
    assert ck.count(a) == n, (a[:70], ck.count(a)); ck = ck.replace(a, b)
rep("function asCockpit(host,S,R,opt){", "function asCockpit(host,S,R,opt){" + MARK)
# the whole dome is the reactor's control picture (its rim lights up under the pointer)
rep("bx:q.x-q.r*.4,by:q.y-q.r*1.1,bw:q.r*.8,bh:q.r*1.15,ids:['e115','iso']", "bx:q.x-q.r-2,by:q.y-q.r-2,bw:q.r*2+4,bh:q.r*1.25+4,ids:['e115','iso']")
# hover: light the control under the pointer and show its tag; the tag follows the value while it is dragged
rep("function asRead(id){asSay(asName(id)+'  '+asFmt(id))}", "function asRead(id){asSay(asName(id)+'  '+asFmt(id));if(asTagO)asTagTxt()}")
rep("ring=asMk('div','as-ring',1),aimEl=asMk('div','as-aim',1);", "ring=asMk('div','as-ring',1),aimEl=asMk('div','as-aim',1),tagEl=asMk('div','as-tag',1);")
rep("'.as-cock .as-txt:focus{border-bottom-color:#63ccff}'",
    "'.as-cock .as-tag{position:absolute;display:none;transform:translate(-50%,-100%);padding:2px 6px;border-radius:5px;background:rgba(6,10,20,.92);border:1px solid rgba(99,204,255,.55);color:#e6f6ff;font:600 10px/13px Inter,system-ui,sans-serif;font-variant-numeric:tabular-nums;white-space:pre;pointer-events:none;z-index:2}'+"
    "'.as-cock .as-txt:focus{border-bottom-color:#63ccff}'")
rep("function asHotSet(a,b){", """let asHv='',asTagO=null;
function asTagTxt(){const o=asTagO;if(!o)return;let t='';for(const id of [o.id,o.id2])if(id&&(AS_P[id]||AS_C[id]))t+=(t?'\\n':'')+asShort(id)+'  '+asFmt(id);if(tagEl.textContent!==t)tagEl.textContent=t}
function asTag(o){if(!o||!(AS_P[o.id]||AS_C[o.id])||window.AS_PCR_TAG===false){if(asTagO){asTagO=null;tagEl.style.display='none'}return}if(asTagO===o)return;asTagO=o;asTagTxt();
  const two=o.id2&&(AS_P[o.id2]||AS_C[o.id2]),y=asOy+o.y*asK-3,low=y<(two?32:19);tagEl.style.left=Math.max(34,Math.min(asW-34,asOx+(o.x+o.w/2)*asK))+'px';tagEl.style.top=(low?asOy+(o.y+o.h)*asK+3:y)+'px';tagEl.style.transform=low?'translate(-50%,0)':'translate(-50%,-100%)';tagEl.style.display='block'}
function asHover(ev){const p=asPt(ev),o=asHit(p.x,p.y),id=o?o.id:'';if(id===asHv)return;asHv=id;asHotSet(id,o&&(o.kind==='dome'||o.kind==='bay'||o.kind==='em')?o.id2:'');
  host.style.cursor=!o?'':o.kind==='kn'||o.kind==='cry'?'ns-resize':o.kind==='bay'||o.kind==='em'||o.kind==='dome'?'move':'pointer';asTag(o)}
function asHotCt(id){if(!id)return;for(let i=0;i<asCt.length;i++){const o=asCt[i];if(o.id===id||o.id2===id)asInvCt(o)}}
function asHotSet(a,b){asHotCt(asHot);asHotCt(asHot2);asHotCt(a);asHotCt(b);""")
rep("cock.addEventListener('pointermove',ev=>{const d=asDrag;if(!d||d.o.kind==='hold')return;",
    "cock.addEventListener('pointerenter',()=>{if(!asDrag)asRc=null});cock.addEventListener('pointerleave',()=>{if(asDrag)return;asHv='';if(asHot||asHot2)asHotSet('');host.style.cursor='';asTag(null)});\n"
    "cock.addEventListener('pointermove',ev=>{const d=asDrag;if(!d){if(ev.pointerType!=='touch')asHover(ev);return}if(d.o.kind==='hold')return;")
rep("  asDrag={o,x:p.x,y:p.y,n:AS_P[o.id]?asN(o.id):0,n2:o.id2?asN(o.id2):0};", "  asTag(o);asDrag={o,x:p.x,y:p.y,n:AS_P[o.id]?asN(o.id):0,n2:o.id2?asN(o.id2):0};")
rep("const asUp=ev=>{const d=asDrag;if(!d)return;asDrag=null;const o=d.o;", "const asUp=ev=>{const d=asDrag;if(!d)return;asDrag=null;asHv='';asTag(null);const o=d.o;")
ck += "/* task PCR: the off switches (UI.pcrFx=false: the picture without its sparks, plasma threads, flares and dust; UI.pcrDial=false: the dials as plain arcs) */\ntry{if(UI.pcrFx===false)window.AS_PCR_FX=false;if(UI.pcrDial===false)document.body.classList.add('pcrDialOff')}catch(e){}\n"
s = s[:a] + ck + s[z:]
def rs(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:70], s.count(a)); s = s.replace(a, b)
rs("#fxin .acxd .acxL .as4ck{flex:none;height:100%;width:auto;max-width:none;aspect-ratio:560/236;", "#fxin .acxd .acxL .as4ck{flex:none;height:100%;width:auto;max-width:none;aspect-ratio:640/232;")
rs("aspect-ratio:560/300;max-width:calc(100vw - 80px)", "aspect-ratio:640/300;max-width:calc(100vw - 80px)")
if '--version' in sys.argv:
    v = sys.argv[sys.argv.index('--version') + 1]
    s = re.sub(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % v, s, count=1)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('task PCR 2 applied')
