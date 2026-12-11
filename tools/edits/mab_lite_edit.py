# task MAB 2 (Ilja, 11 Dec 22:31): clicking A or B in the Mixer rebuilt every track header (31), the whole Mixer twice
# (about 1,200 elements, 160 canvases) and the devices panel, so the pictures, pan screens and lights blinked off and on.
# A/B only changes volume, pan, mute and solo: now they are written in place (the same path as a Mute click, pr3MsPaint).
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a[:80]);s=s.replace(a,b)
rep("t.vol=r.vol;t.pan=r.pan;t.mute=r.mute;t.solo=r.solo}S.master=sn.master;changed(true);renderMixer()}",
    "t.vol=r.vol;t.pan=r.pan;t.mute=r.mute;t.solo=r.solo}S.master=sn.master;if(UI.mabLite===false){changed(true);renderMixer();return}mabLite()}\n"
    "/* task MAB 2 (Ilja, 11 Dec): A/B changes only volume, pan, mute and solo, so nothing is rebuilt: the sound path is updated at once and the\n"
    "   faders, knobs, read-outs and lit buttons are repainted where they are. Before, every header, the Mixer (twice) and the devices panel were\n"
    "   rebuilt and the pictures and lights blinked. UI.mabLite=false = old. */\n"
    "function mabLite(){changed(false);try{syncGraph()}catch(e){console.error('AudioLab A/B',e)}\n"
    "  const ids=['mx:master','hp:master','fx:vol','fx:pan'];for(const t of S.tracks)ids.push('mx:'+t.id+':vol','mx:'+t.id+':pan','hd:'+t.id,'hp:'+t.id);\n"
    "  for(const id of ids)try{paintSel(id)}catch(e){}try{lkOut($('#mBtnV'),SPEC_MASTER.f(S.master))}catch(e){}try{mxNums()}catch(e){}try{pr3MsPaint()}catch(e){}}")
rep("@keyframes lspIn{from{opacity:0}}","@keyframes lspIn{from{opacity:0}}.lspN{animation-duration:.05s!important}")
open(p,'w',encoding='utf-8').write(s)
