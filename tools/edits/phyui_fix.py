"""task PHYUI (9 Dec 2026, Ilja): Resonant Matter and Filament panels use the standard split (display left, parameters
right with the preset row), every dial visible, the preset row's play button no longer under the pin, and the play
button says what it does (and plays through 421Thalamus for these two). Re-runnable on a fresh index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    if b and b in s: return
    if not b and a not in s: return
    assert s.count(a)==1,a[:80]; s=s.replace(a,b)
PLAY0='<button data-ip="play" aria-label="Play">▶</button>'
PLAY1='<button data-ip="play" aria-label="Preview" title="Preview: plays one middle C with this sound, so you can hear the preset without writing any notes.">▶</button>'
rep(PLAY0,PLAY1)
# the parameters column is the device's side column (devFill moves it into .dfs with the preset row)
rep('<div class="phibody">${body}${glob}</div>','<div class="phibody spside">${body}${glob}</div>')
# the panel's play button: a labelled Preview that plays through 421Thalamus (the web preview path is silent for these)
rep("""<div class="phibody spside">${body}${glob}</div>`,'phid')}""",
    """<div class="phibody spside">${body}${glob}</div>`,'phid').replace('"""+PLAY1.replace("'","\\'")+"""','<button data-ip="play" class="phiplay" aria-label="Preview" title="'+esc('Preview: plays middle C with this sound, so you can hear the preset without writing any notes. Hold it down for a longer note. Plays in 421Thalamus.')+'">▶ Preview</button>')}""")
# the old hold-to-hear button in the device's own section is now the preset row's Preview
rep("""<button class="smtg phihear" data-phb="hear" title="Preview: hold to hear middle C" aria-label="Preview: hold to hear middle C">Preview</button>""","")
HOOK="/* ---------- Resonant Matter ---------- */"
BLK="""/* task PHYUI: the preset row's Preview on Resonant Matter and Filament: press plays middle C in 421Thalamus, release (at least 0.35 s later) lets it ring out */
{let pv=null,pvT=0,pvB=null;const off=()=>{const h=pv;pv=null;if(pvB){pvB.classList.remove('on');pvB=null}try{if(h&&h.off)h.off()}catch(e){}};
  fxin.addEventListener('pointerdown',e=>{const b=e.target.closest&&e.target.closest('.phid [data-ip="play"]');if(!b||e.button)return;const t=curT(),ty=t&&t.inst&&t.inst.preset;if(ty!=='rmat'&&ty!=='fila')return;
    e.preventDefault();e.stopPropagation();off();if(!phyNative()){try{toast((PRESETS[ty]||{}).name+' plays in 421Thalamus only. '+(typeof nbApi==='function'&&nbApi()?'Turn it on in View > Play Through 421Thalamus.':'It plays in the Fortuan 4:2:1 desktop app.'))}catch(x){}return}
    try{pv=voiceOn(t,60,.85)}catch(x){pv=null}pvT=performance.now();pvB=b;b.classList.add('on')},true);
  fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.phid [data-ip="play"]');if(b){e.stopPropagation();e.preventDefault()}},true);
  const up=()=>{if(!pv)return;setTimeout(off,Math.max(0,350-(performance.now()-pvT)))};addEventListener('pointerup',up);addEventListener('pointercancel',up);addEventListener('blur',up)}
"""
if 'task PHYUI: the preset row' not in s:
    assert s.count(HOOK)==1; s=s.replace(HOOK,BLK+HOOK)
CSS0=".phid .phisw>button{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}"
rep(CSS0,CSS0+"\n#fxin .phid .dspr>button.phiplay{width:auto;padding:0 9px;white-space:nowrap}#fxin .phid .dspr>button.phiplay.on{color:#c9b27c}#fxin .phid .phik{column-gap:12px}#fxin .phid .phik>.kn{min-width:max-content}")
open(p,'w',encoding='utf-8').write(s);print('ok')
