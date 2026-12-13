# task AMF (automation strip under the Map scrolls with the playhead), 13 Dec 2026
- Done v1.324: lfAuFrame draws over amfWin(w): the Map wave view's window (lfSgAx anchor, UI.lfWv.z zoom, lfSgFol/LFMV.so/LFMV.sa), whole device px; redraws only when that offset/zoom/size/data changes. UI.amf=false = old arrangement window (V.x..V.x+arrW/V.ppb).
- Box fix: #lfAu was 100% wide but shifted by --lfmw (cut off past the right edge); now width calc(100% - --lfmw) with the analysers on, full width with them off.
- Tests: tools/ui-tests/taskAMF.py (playback scroll, rest, zoom), taskAOV.py runs with UI.amf=false.
- Open: strip has no own zoom/drag (pointer-events none); zoom is the wave view's.
