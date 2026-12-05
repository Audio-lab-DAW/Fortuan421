# Two reports from the user, v0.721 native, 5 Dec 2026 (scheduling chat note for PX, PA, PM, PW)
- 21:43, devices panel only: 187 fps, scripts 2.0 ms, style/paint 2.9 ms a frame.
- 21:47, MIXER + SETTINGS + devices open (and zoom, scroll, stop/play): 41 fps, scripts 11.9 ms, style/paint 9.8 ms a frame, 9840 elements, 136 canvases, GPU 13 %.
  Scripts: paTick 1.74 (back up from 0.29), arrangement 1.89, mixer 1.41, devices 1.15, glass 1.07, lfMvTick 0.86, unnamed rAF 0.71, upd (own rAF) 0.60, ovReach 0.45, uvPRun 0.29, s1Loop 0.27, w9PanTick 0.25.
- So: the remaining cost is the MIXER WINDOW (#mixWin) and the SETTINGS WINDOW open while playing: their layout and paint (about 7 ms more style/paint) and their loops. Measure the harness with the mixer open (and once with Settings open); the target holds with every panel open: 240 fps with mixer open while playing.
- PM: mixer drawing and paTick with the mixer open; PX: style/paint of open windows (containment, content-visibility, layers, glass behind open windows); PA: arrangement 1.9 ms during zoom and scroll; PW: 13 worklets still live (Master Clipper, meter, Riff Imager, Riff plant voices).
