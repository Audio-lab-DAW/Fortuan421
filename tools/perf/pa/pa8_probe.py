#!/usr/bin/env python3
"""Task PA 8 (tried 6 Dec, REVERTED): Layerize/Commit of the playing frame (playhead-only set of px2j_probe) with the time flag
moved by left (both), off (noFlag) or by transform (flagT, flagTwc). python3 tools/perf/pa/pa8_probe.py index.html [names]
Run from the repository root. Result (cloud 4k): both 8.0, flagT 9.3 ms Layerize a commit: the flag is not the trigger; the first
experiment of a run reads high (18.6), so repeat a winner."""
import subprocess,sys,os
sys.path.insert(0,'tools/perf/px'); import px2j_probe as P
N='function(){}'
FT=("tmFlag=function(x,w){const f=TMF||(TMF=$('#phFlag'));if(!f)return;if(!(x>=X0&&x<=w)||(UI.ph&&UI.ph.t===false)){if(!f.hidden)f.hidden=true;return}if(f.hidden){f.hidden=false;TMFX=-1e9}"
 "const t=dsA2Txt(curDisp());if(t!==TMFT){TMFT=t;const k=t.indexOf(' ');f.querySelector('b').textContent=t.slice(0,k);f.querySelector('u').textContent=t.slice(k+1)}"
 "if(Math.abs(x-TMFX)>.25){TMFX=x;f.style.left='0px';f.style.transform='translateX('+x.toFixed(1)+'px) translateX(-50%)';tmClip(f,x)}};")
ex={'both':'0','noFlag':'tmFlag=%s;'%N,'flagT':FT,'flagTwc':FT+P.CSS('#ptabs>#phFlag{will-change:transform!important}')}
names=sys.argv[2:] or list(ex)
subprocess.run([sys.executable,'tools/perf/layerize_bisect.py','--index',sys.argv[1],'--pre',P.ONLY]+['%s=%s'%(n,ex[n]) for n in names])
