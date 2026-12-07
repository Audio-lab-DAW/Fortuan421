#!/usr/bin/env python3
"""Task API-94b: a sidechain key that names a deleted track. The page keeps f.p.src after the key track is deleted (delTrack
   does not clear it; taskAPI_94 shows it for the Black Hole, the same for the Ducker and the Sidechain effect), so the scene
   names an unknown track. Today albus (the same scene_load/bus_graph as alengine) refuses the whole scene with
   'the Ducker on <id> listens to an unknown track <src>', so the song would not load in 421Thalamus.
   Also a key that became a loop: the Black Hole (or Ducker) keyed on Return A, and later the track sends into Return A (the
   key menu checks loops only when the key is picked): bus_graph refuses with 'the routing has a loop'.
   Third: the Black Hole's Hawking output sent to Kick first, then Kick picked as its key: the key menu still offers Kick
   (abxReach, lane K's one loop check, does not follow Hawking outputs), and bus_graph refuses the loop.
   Wanted (NB): an unknown key, or a key that would close a loop, plays as no key (the web engine's way); the song loads.
   python3 tools/native-lab/api_key_gone_check.py path/to/albus [workdir]
   The app's lenient load (engine_main.cpp ~1704, which skips missing devices) does not help: bus_graph's prepare runs after it.
   Exit 0 when every case renders; prints 'known (NB needs)' for each refused case and exits 1."""
import json, os, subprocess, sys
albus = sys.argv[1]; W = sys.argv[2] if len(sys.argv) > 2 else '/tmp/api-key-gone'
os.makedirs(W, exist_ok=True)
CASES = {'no key': [], 'Ducker, key gone': [{"type": "duck", "p": {"src": "gone"}}],
         'Black Hole Sidechain, key gone': [{"type": "bhole", "p": {"trig": "Sidechain", "src": "gone"}}],
         'Black Hole, lane K row key gone': [{"type": "bhole", "p": {"trig": "Sidechain", "sc": {"src": "gone"}}}]}
LOOP = {'Black Hole keyed on a return it sends into': {"type": "bhole", "p": {"trig": "Sidechain", "src": "r"}},
        'Ducker keyed on a return it sends into': {"type": "duck", "p": {"src": "r"}}}
LOOP['Black Hole keyed on the track its Hawking output feeds'] = {"type": "bhole", "id": "bh1", "p": {"trig": "Sidechain", "src": "r", "hto": "r", "hout": True}}
bad = 0
for name, fx in list(CASES.items()) + [(k, v) for k, v in LOOP.items()]:
    loop = name in LOOP
    if loop: fx = [fx]
    sc = {"sr": 48000, "frames": 4800, "quantum": 512, "master": 0.8, "bpm": 120,
          "nodes": [{"id": "a", "kind": "midi", "inst": {"preset": "psyb"}, "fx": fx, "vol": 0.8, "pan": 0,
                     "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 40, "s": 0, "l": 0.5, "v": 0.9}]}]}],
          "inputs": {"@master": [{"from": "a"}]}}
    if loop:
        sc["nodes"].append({"id": "r", "kind": "return", "vol": 0.8, "pan": 0, "fx": []})
        sc["inputs"] = {"@master": [{"from": "a"}, {"from": "r"}], "r": [{"from": "a", "dev": "bh1"} if 'Hawking' in name else {"from": "a", "send": 0.5}]}
    p = os.path.join(W, 'scene.json'); json.dump(sc, open(p, 'w'))
    r = subprocess.run([albus, p, os.path.join(W, 'out.wav')], capture_output=True, text=True)
    good = r.returncode == 0 and os.path.exists(os.path.join(W, 'out.wav'))
    if os.path.exists(os.path.join(W, 'out.wav')): os.remove(os.path.join(W, 'out.wav'))
    print(('ok   ' if good else 'FAIL ') + name + ('' if good else '   known (NB needs): ' + (r.stderr or r.stdout).strip().splitlines()[-1]))
    bad += not good
print('%d cases, %d refused' % (len(CASES) + len(LOOP), bad))
sys.exit(1 if bad else 0)
