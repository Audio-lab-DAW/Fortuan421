#!/usr/bin/env python3
"""task IFG 2 (Ilja, 10 Dec 2026): 'everything should stay as it is, even when the program is in the background, on the Ableton Push'.
While a controller surface (Push 1, Launchpad, APC, MCU...) is connected and switched on, the background mode never goes
to the full freeze (level 2): repeating timers (LED pulses, waves, arpeggiator, Push display) keep running, timeouts are not
held, the audio engine stays on and the desktop shell does not switch Chromium's timer throttling on. Screen drawing still
stops in the background as before. UI.ifgSurf=false = old rule. Idempotent.
Usage: python3 tools/edits/ifg_surface_live.py index.html"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf8').read()
TAG = '/* task IFG 2 */'
if TAG not in s:
    old = "  if(performance.now()-AOS.midiT<AOG.midi)return 'keys or a MIDI controller were played in the last 30 seconds'}catch(e){}return ''}"
    if s.count(old) != 1:
        sys.exit('anchor not found once')
    new = ("  " + TAG + "if(UI.ifgSurf!==false&&typeof CTL==='object'&&CTL&&CTL.devs)for(const d of CTL.devs.values())if(d&&d.prof&&!(typeof ctlOff==='function'&&ctlOff(d)))return 'the controller \"'+d.name+'\" is connected, so its lights and buttons stay live';\n"
           + old)
    s = s.replace(old, new)
open(p, 'w', encoding='utf8').write(s)
print('ok')
