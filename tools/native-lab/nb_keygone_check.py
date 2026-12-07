#!/usr/bin/env python3
"""task NB (7 Dec, task API-94's 'NB needs'): a sidechain key that names a deleted track, or a key that would close a loop,
   plays as no key and the song loads (api_key_gone_check.py's 7 cases); a loop of the routing itself is still refused.
   python3 tools/native-lab/nb_keygone_check.py build/alengine build/albus workdir"""
import json, os, subprocess, sys
albus = sys.argv[2]; W = sys.argv[3] if len(sys.argv) > 3 else '/tmp/nb-keygone'
os.makedirs(W, exist_ok=True)
here = os.path.dirname(os.path.abspath(__file__))
r = subprocess.run([sys.executable, os.path.join(here, 'api_key_gone_check.py'), albus, W], capture_output=True, text=True)
print(r.stdout.strip()); bad = r.returncode != 0
if bad: print('FAIL a gone or looping key still refuses the song')
# a real routing loop (a sends to r, r feeds a) must still be refused
sc = {"sr": 48000, "frames": 2400, "quantum": 512, "master": 0.8, "bpm": 120,
      "nodes": [{"id": "a", "kind": "midi", "inst": {"preset": "psyb"}, "fx": [], "vol": 0.8, "pan": 0,
                 "clips": [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 40, "s": 0, "l": 0.5, "v": 0.9}]}]},
                {"id": "r", "kind": "return", "vol": 0.8, "pan": 0, "fx": []}],
      "inputs": {"@master": [{"from": "a"}], "r": [{"from": "a", "send": 0.5}], "a": [{"from": "r", "send": 0.5}]}}
p = os.path.join(W, 'loop.json'); json.dump(sc, open(p, 'w')); out = os.path.join(W, 'loop.wav')
if os.path.exists(out): os.remove(out)
q = subprocess.run([albus, p, out], capture_output=True, text=True)
if q.returncode == 0: print('FAIL a routing loop (a -> r -> a) was not refused'); bad = True
else: print('ok   a routing loop is still refused: ' + ((q.stderr or q.stdout).strip().splitlines() or [''])[-1][:120])
print('nb_keygone_check: ' + ('FAIL' if bad else 'ok'))
sys.exit(1 if bad else 0)
