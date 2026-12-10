#!/usr/bin/env python3
"""task IFG 3 (Ilja, 10 Dec 2026): with a Push connected the app goes to sleep in the background only after 5 minutes
without the Push being used, and any Push (or other MIDI) button press wakes it at once, so the lights breathe smoothly again.
- ifgSurfDev(): a connected, switched-on controller surface that was used (or the app went away) less than 5 min ago
  (UI.ifgSurfMs). Keeps the background mode at level 1 (no full freeze).
- While that holds, the page tells the desktop shell it is 'playing', so macOS App Nap cannot slow the timers (shell's
  existing powerSaveBlocker 'prevent-app-suspension'; no native build needed).
- Every MIDI channel message wakes the background mode at once (aoMidi, before the message is handled); after a full
  freeze the Push lights are repainted. Idempotent. Usage: python3 tools/edits/ifg_surface_5min.py index.html"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf8').read()

def rep(old, new, tag):
    global s
    if tag in s:
        return
    if s.count(old) != 1:
        sys.exit(f'anchor for {tag} found {s.count(old)} times')
    s = s.replace(old, new)

FN = ("/* task IFG 3 (Ilja, 10 Dec 2026): a connected controller surface keeps the app awake in the background for 5 minutes after it was last\n"
      "   used (or after the app went away); any press wakes it at once (ifgWake from the ctlMsg wrapper). UI.ifgSurfMs = the time, UI.ifgSurf=false = off. */\n"
      "function ifgSurfDev(){try{if(UI.ifgSurf===false||typeof CTL!=='object'||!CTL||!CTL.devs)return null;const now=performance.now();\n"
      "  if(AOS.lv&&now-Math.max(CTL.ifgT||0,AOS.bgT||0)>(+UI.ifgSurfMs>0?+UI.ifgSurfMs:300000))return null;\n"
      "  for(const d of CTL.devs.values())if(d&&d.prof&&!(typeof ctlOff==='function'&&ctlOff(d)))return d}catch(e){}return null}\n"
      "function ifgWake(d){const was=AOS.lv===2;if(d&&d.prof)CTL.ifgT=performance.now();aoMidi();\n"
      "  if(was&&d&&d.p1)AO.nst(()=>{try{if(typeof P1M==='object'&&P1M)P1M.sent={};if(typeof p1All==='function')p1All()}catch(e){}},0)}\n")
rep("function aoAudioKeep(){", FN + "function aoAudioKeep(){", 'function ifgSurfDev(')
rep("""  /* task IFG 2 */if(UI.ifgSurf!==false&&typeof CTL==='object'&&CTL&&CTL.devs)for(const d of CTL.devs.values())if(d&&d.prof&&!(typeof ctlOff==='function'&&ctlOff(d)))return 'the controller "'+d.name+'" is connected, so its lights and buttons stay live';""",
    """  /* task IFG 2, 3 */{const d=ifgSurfDev();if(d)return 'the controller "'+d.name+'" is connected and was used in the last 5 minutes, so its lights and buttons stay live'}""",
    '/* task IFG 2, 3 */')
rep("const s={playing:aoPlaying(),frozen:AOS.lv===2,level:AOS.lv}",
    "const s={playing:aoPlaying()||(AOS.lv>0&&!!ifgSurfDev())/* task IFG 3: no App Nap while a used controller keeps the app awake */,frozen:AOS.lv===2,level:AOS.lv}",
    'task IFG 3: no App Nap')
rep("LINT=PXF.wake;/* task IFG */return _cm.apply(this,arguments)}}",
    "LINT=PXF.wake;/* task IFG */if(data&&data[0]<0xF0)try{if(typeof ifgWake==='function')ifgWake(d)}catch(e){}/* task IFG 3 */return _cm.apply(this,arguments)}}",
    'ifgWake(d)}catch(e){}/* task IFG 3 */')
open(p, 'w', encoding='utf8').write(s)
print('ok')
