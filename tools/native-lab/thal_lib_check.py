"""task NUI1 (C++ stage 1, 21 Dec 2026): 421Thalamus as a library. Any machine; the engine on its null device.

    python3 tools/native-lab/thal_lib_check.py build/alengine build/albus [outdir] [--base OLD_ALENGINE]

Checks: build/thaltest (beside alengine) plays the test song of song_check.py through libthalamus in-process (typed calls:
open, project, play, position, stop, status; the export as a command line; quit, shutdown) and its export is byte for byte
alengine's export of the same scene (the program over the same library). With --base, an alengine built from an earlier
commit exports the same scene too and must give the same bytes (stage 1's rule: alengine identical after the split).
"""
# for: task NUI1
import json, os, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:]]
base = None
if '--base' in args:
    i = args.index('--base'); base = args[i + 1]; del args[i:i + 2]
exe, albus = args[0], args[1]
out = os.path.abspath(args[2] if len(args) > 2 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
thaltest = os.path.join(os.path.dirname(os.path.abspath(exe)), 'thaltest' + ('.exe' if exe.endswith('.exe') else ''))

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(('ok   ' if ok else 'FAIL ') + what + ('' if extra is None else '  ' + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, 'song_check.py'), albus, os.path.join(out, 'song')], capture_output=True, text=True)
if r.returncode: raise SystemExit('song_check failed: ' + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, 'song', 'song.json')))
BEATS, TAIL = 8, 0.5
scene['frames'] = round(BEATS * 48000 * 60 / scene['bpm']) + round(TAIL * 48000) + 48000
sp = os.path.join(out, 'scene.json'); json.dump(scene, open(sp, 'w'))

# 1. the library in-process
lw = os.path.join(out, 'lib.wav')
t0 = time.time()
r = subprocess.run([thaltest, sp, lw, str(BEATS), str(TAIL)], capture_output=True, text=True, timeout=300)
line = (r.stdout.strip().splitlines() or ['{}'])[-1]
try: res = json.loads(line)
except Exception: res = {}
check(r.returncode == 0 and res.get('ok'), 'thaltest plays the song through the library (open, load, play, playhead, meters, stop, status, export, quit)',
      {k: res.get(k) for k in ('why', 'frame', 'seconds', 'meters', 'bounceEvents')} if res else r.stderr[-300:])

# 2. alengine, the program, exports the same scene
def engine_bounce(binary, wav):
    p = subprocess.Popen([binary], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    cmds = [{'cmd': 'open', 'rate': 48000, 'buffer': 128, 'req': 1}, {'cmd': 'project', 'path': sp, 'req': 2},
            {'cmd': 'bounce', 'out': wav, 'to': BEATS, 'tail': TAIL, 'req': 3}]
    for c in cmds: p.stdin.write(json.dumps(c) + '\n')
    p.stdin.flush()
    ans = None; ready = None
    for l in p.stdout:
        try: m = json.loads(l)
        except Exception: continue
        if m.get('ev') == 'ready': ready = m
        if m.get('re') == 'bounce' and m.get('req') == 3: ans = m; break
    p.stdin.write(json.dumps({'cmd': 'quit'}) + '\n'); p.stdin.flush()
    try: p.wait(10)
    except Exception: p.kill()
    return ans, ready

ew = os.path.join(out, 'exe.wav')
ans, ready = engine_bounce(exe, ew)
check(ans and ans.get('ok'), 'alengine (the program over the library) exports the scene', {'engine': ready and ready.get('engine')})
same = os.path.exists(lw) and os.path.exists(ew) and open(lw, 'rb').read() == open(ew, 'rb').read()
check(same and os.path.getsize(ew) > 1000, 'the library in-process and alengine give the same bytes', {'bytes': os.path.getsize(ew) if os.path.exists(ew) else 0})
if base:
    bw = os.path.join(out, 'base.wav')
    bans, bready = engine_bounce(base, bw)
    check(bans and bans.get('ok') and os.path.exists(bw) and open(bw, 'rb').read() == open(ew, 'rb').read(),
          'alengine before the split (%s) gives the same bytes' % (bready and bready.get('engine')))
n = sum(1 for ok, _ in results if ok)
print('thal_lib_check: %s %d/%d' % ('PASS' if n == len(results) else 'FAIL', n, len(results)))
sys.exit(0 if n == len(results) else 1)
