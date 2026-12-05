# Task QA: failing UI tests still to look at

From the full sweep of task QA 2 (4 Dec 2026, v0.631, 2 tests at a time on 2 cores, so timing checks may be load). One line each: the first failure seen. Remove a line when the test passes; add the cause when found.

- glass_gs1.py: (QA 5: runs with the GV switches off, Settings on Appearance; 64 checks, 6 fail: free-edge lens on the headers, transport rim, rectangle list resent on scroll/zoom, playhead-only frames, Follow centre redraws, Light tint 0; look whether H2-era code or load)
- glass_gs2.py: (QA 5: GV switches off, Settings text; 48 checks, 3 fail: display flats upload 25280 px (limit size/16), rectangle list resent while scrolling and playing, mixer drag flat pyramids rebuilt each frame)
- taskAO.py: (QA 9: logos follow SM and FB, passes alone but for "restored: the first frame starts after 23.1 ms" (limit 20, one sample, 2 cores); rerun alone)
- taskFT_F7b.py: (QA 10: no TypeError now; 6 fail) a note played at beat 1.70 (240 bpm) is recorded at beat 3.11 (about 350 ms late), so the take range is wrong and Take 3 is not made; look at the recording compensation (ltRecSec reads CPU.pdc after syncGraph, lane J) against FT-F7b (lane C); also warnings "context is closed" counted as console errors
- taskLT_3a_electron.js: FAIL the armed Lead (plant) is played by the worklet {"on":true,"tracks":[{"id":"8971sy33","ready":false,"kind
- taskLT_4.py: FAIL the Peak: no more dropouts (247 to 412), load 0.601 to 0.601 (QA 15: alone too, 64 to 322; by clips and by notes swap places between runs (sparse 313 to 201): headless underruns at random, the test's own comment in taskLT_1; no app fault found)
- taskLT_3b_electron.js: FAIL Bouncing ball: left to the page, which plays it as before {"pk":0} (QA 13: it opens Fractals in the desktop app without window.AL_TEST_SONGS, so the song never loads there since WS-F; give it the songs as taskAO_electron does, then read what is left)
- taskLT_5b.py: FAIL playing with automated tracks rendered ahead: windows 0, errors 0, automated tracks handed over 0 (QA 15: not stuck: a 32-beat window of an automated track takes 6.7 s to render on 2 cores while playing, so it is late and the 9 s play ends before the next one; rerun on a faster runner)
- taskOV1.py: (QA 9: OV-S16 times and the live fix tipDelay updated) only "track menu open call under 6.9 ms": here v0.228 itself measures 7.4 ms and v0.688 8.2 ms (machine; not an app fault found)
- taskOV6a.py: (QA 9: LOOK times updated) contradicts the v0.456 live fix: the T3 callout card is now the thin tooltip bar at the bottom (no leader, tipDelay 1000 ms); lane F to rewrite the test for the bar
- taskOV2a.py: FAIL track menu open call under 6.9 ms of JS (section 1, median of 15); clip menu and frames printed only (sof
- taskOV2b.py: FAIL open calls in the range of the track menu limit (6.9 ms; printed, software renderer) [16.799999999813735,
- taskPF_P4.py: playwright._impl._errors.Error: Page.evaluate: Target crashed
- taskPF_P5.py: FAIL pictures drawn in 4237 ms (cloud), icon 36 KB, wide 62 KB; whole Save 9486 ms {'icon': 37565, 'wide': 637
- taskSC_B.py: (QA 18: machine-bound: here every About picture draws 11 to 18 a second, v0.332 itself 11 to 23; idle frames 45/s now vs 54/s at v0.332, a page-wide cost for the performance lanes PX/PA/PM, not About) the orbit check wants 18 to 32
- taskRG2_electron.js: FAIL crashed: electron.launch: Timeout 120000ms exceeded.
- taskSG2_2.py: playwright._impl._errors.TimeoutError: Page.screenshot: Timeout 30000ms exceeded. (QA 19: hangs after "Neural split, first time (stand-in engine)" for over 10 min, 2 at a time; rerun alone with a longer wait)
- taskSG2_1.py: FAIL the idle page is quiet (no long task in 3 s) before the measurement None
- taskSG2_3.py: playwright._impl._errors.TimeoutError: Page.click: Timeout 30000ms exceeded. (QA 19: hangs after "Neural split, first time (stand-in engine)" for over 10 min, 2 at a time; rerun alone with a longer wait)
- taskSG2_4.py: FAIL after the pop-up redraws its body the lanes are back, drawn so far {'a': 253, 'st': 340, 'n': 1}
- taskSND_H21b.py: (QA 4: alone too) one instrument missed each run (kick: level before 0, the note never sounded in the window); a machine-load miss, not a late fade; look at the GitHub gate result
- taskSQ1.py: FAIL Clean: DC under -90 dBFS (asymmetry 25 %; Classic -240.0) ({'dc': -240, 'ac': -7.4102999465156, 'h': -186
- taskSP1.py: FAIL 1280x720 moons: forced picture shown, one canvas, drawn ['fg3', [382, 283], 5048]
- taskSQ3b.py: FAIL light: live, the first note plays as before and asks the worker; the next one plays the copy ({'miss': 1,
- taskU.py: playwright._impl._errors.TimeoutError: Locator.click: Timeout 30000ms exceeded.
- taskUF_3.py: FAIL one scope frame for all headers on screen stays cheap 6.85 ms
- taskUV_3.py: (QA 4: fails alone too) the left-drag fling only: here each mouse move takes about 100 ms (slow drawing on 2 cores), so the last point is older than the 60 ms still limit at release; no app fault found, look at the GitHub gate result
- taskUV_1.py: FAIL at rest (dark) the arrangement is pixel for pixel a fresh drawing ('2544915102:3840x1754', '3463214887:38
- taskVX_2.py: FAIL each note about as long as hummed (0.7 s = 1.4 beats at 120) [1.352, 1.713, 1.201, 1.532, 1.506, 0.872, 1
- taskVX_4.py: FAIL the take holds the pattern as pad notes (kick 36, snare 38, hats 42 and 46) ('HSHKHSOKHSHKHSOKHSHKHSOKHSH
- taskWS_2.py: FAIL the set: 22 drawings of WS-2, the Mandelbrot zoom among them, and the 4 of WS-3 (26) 34
- taskWS_F.py: FAIL the file is under 5 MB (was 7.09 MB) 7.85 MB
- taskXT_DL1.py: FAIL every control in the transport bar, the track headers and the mixer has an id ['track: button.ltmon in .z (QA 3: still; ltmon, ltngE/L, ftth, mdhgS/R, .fhrow buttons have no id: lanes J, C, G, F)
- taskXT_DL12.py: FAIL the local server saw no request from the sandbox ['/tools/test-songs/fractals.json', '/tools/test-songs/f
