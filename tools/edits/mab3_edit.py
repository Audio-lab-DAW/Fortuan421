# task MAB 3 (11 Dec): the other Mixer/header buttons that rebuilt every header, the Mixer and the devices panel
# (record arm, effect power in the Mixer, the device menu and the device frame, Read, automation Write) now update in place.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a[:80]);s=s.replace(a,b)
L="UI.mabLite===false"
rep("async function armTrack(t){pushUndo();t.arm=!t.arm;changed(true);initMidi();",
    "async function armTrack(t){pushUndo();t.arm=!t.arm;if("+L+")changed(true);else{changed(false);try{syncGraph()}catch(e){console.error('AudioLab arm',e)}mabTog(t)}initMidi();")
rep("if(k==='arm'){armTrack(t).then(renderMixer);return}","if(k==='arm'){armTrack(t).then(()=>{if("+L+")renderMixer()});return}")
rep("pushUndo();f.on=!f.on;agOnly(()=>{changed(true);renderMixer()});return}selectT","pushUndo();f.on=!f.on;mabFx(f,()=>agOnly(()=>{changed(true);renderMixer()}));return}selectT")
rep("act:()=>{pushUndo();f.on=!f.on;agOnly(()=>{changed(true);renderMixer()})}}","act:()=>{pushUndo();f.on=!f.on;mabFx(f,()=>agOnly(()=>{changed(true);renderMixer()}))}}")
rep("if(e.target.closest('.pw')){pushUndo();f.on=!f.on;changed(true)}","if(e.target.closest('.pw')){pushUndo();f.on=!f.on;mabFx(f,()=>changed(true))}")
rep("if(a==='read'){pushUndo();t.read=t.read===false;changed(true);","if(a==='read'){pushUndo();t.read=t.read===false;if("+L+")changed(true);else{changed(false);try{syncGraph()}catch(e){}mabTog(t)}")
rep("if(a==='aar'){t.autoArm=!t.autoArm;renderHeaders();changed(false)","if(a==='aar'){t.autoArm=!t.autoArm;if("+L+")renderHeaders();else mabTog(t);changed(false)")
rep("t.aw=!t.aw;renderHeaders();toast(","t.aw=!t.aw;if("+L+")renderHeaders();else mabTog(t);toast(")
rep("function mabLite(){",
 "/* task MAB 3: a track's lit buttons (arm, Read, automation Write) repainted where they are, in the headers, lane headers and the Mixer */\n"
 "function mabTog(t){const q=CSS.escape(String(t.id));for(const r of document.querySelectorAll('#hdrin .hdr[data-id=\"'+q+'\"],#hdrin .lhd[data-id=\"'+q+'\"],#mixWin .mx[data-id=\"'+q+'\"]')){\n"
 "  for(const b of r.querySelectorAll('[data-a=\"arm\"]'))b.classList.toggle('on',!!t.arm);for(const b of r.querySelectorAll('[data-a=\"read\"]'))b.classList.toggle('on',t.read!==false);\n"
 "  for(const b of r.querySelectorAll('[data-a=\"aar\"]')){b.classList.toggle('on',!!t.autoArm);b.setAttribute('aria-pressed',String(!!t.autoArm))}for(const b of r.querySelectorAll('[data-la=\"w\"]'))b.classList.toggle('on',!!t.aw)}\n"
 "  try{ltMonPaint()}catch(e){}dirty=true}\n"
 "/* task MAB 3: an effect switched on or off: the sound path at once, the device and its Mixer slot greyed in place (old: every header, the Mixer and the devices panel rebuilt) */\n"
 "function mabFx(f,old){if("+L+"){old();return}changed(false);try{syncGraph()}catch(e){console.error('AudioLab effect power',e)}const q=CSS.escape(String(f.id));\n"
 "  for(const d of document.querySelectorAll('#fxin .dev[data-d=\"fx\"][data-id=\"'+q+'\"],#mixWin .slot[data-fid=\"'+q+'\"]'))d.classList.toggle('off',!f.on);try{cabSoon()}catch(e){}dirty=true}\n"
 "function mabLite(){")
open(p,'w',encoding='utf-8').write(s)
