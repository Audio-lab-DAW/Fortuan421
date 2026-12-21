#!/usr/bin/env python3
"""task CPP (20 Dec, alengine 1.65): the engine's job threads. 1) the page's own waveform functions (from index.html) against the
   engine's ports (alajob), every float, five sounds (tools/native-lab/ajob_same_check.js); 2) the engine's 'ajob' command: answered
   when done, the same bytes as alajob, and a command sent after it ('status') is not held up by the job.
   python3 tools/native-lab/ajob_check.py build/alengine build/albus <out dir>"""
import sys, os, json, struct, subprocess, time
ENG = os.path.abspath(sys.argv[1]); OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-ajob'); os.makedirs(OUT, exist_ok=True)
AJ = os.path.join(os.path.dirname(ENG), 'alajob'); ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
bad = []
def ok(c, m):
    print(('ok   ' if c else 'FAIL ') + m, flush=True)
    if not c: bad.append(m)
r = subprocess.run(['node', os.path.join(ROOT, 'tools', 'native-lab', 'ajob_same_check.js'), AJ], capture_output=True, text=True)
print(r.stdout.strip())
ok(r.returncode == 0, 'page functions = engine ports, every float (peaks, bands, loudness body)')
sr = 48000; n = sr * 20; w = os.path.join(OUT, 'in.wav')
with open(w, 'wb') as h:
    h.write(b'RIFF' + struct.pack('<I', 36 + n * 8) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, sr, sr * 8, 8, 32) + b'data' + struct.pack('<I', n * 8))
    import math, random; random.seed(421)
    h.write(b''.join(struct.pack('<ff', .5 * math.sin(i * .013), random.random() - .5) for i in range(n)))
p = subprocess.Popen([ENG], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env=dict(os.environ, AL_NULL='1'))
def line(want, t=60):
    t0 = time.time()
    while time.time() - t0 < t:
        l = p.stdout.readline()
        if not l: break
        if want in l: return l
    return ''
ok('"ready"' in line('"ready"'), 'the engine starts')
p.stdin.write(json.dumps({'cmd': 'caps', 'req': 1}) + '\n'); p.stdin.flush()
ok('"ajob":["wave"' in line('"re":"caps"'), 'caps names the job kinds (wave first, then the later stages)')
eo = os.path.join(OUT, 'eng.f32'); co = os.path.join(OUT, 'cli.f32')
p.stdin.write(json.dumps({'cmd': 'ajob', 'req': 2, 'kind': 'wave', 'in': w, 'out': eo, 'bands': True, 'n': 6000}) + '\n')
p.stdin.write(json.dumps({'cmd': 'status', 'req': 3}) + '\n'); p.stdin.flush()
first = line('"req":'); a = first if '"re":"ajob"' in first else line('"re":"ajob"')
ok(first.startswith('{"re":"status"'), 'a command after the job is answered first (the job runs on its own thread)')
j = json.loads(a) if a else {}
ok(j.get('ok') is True and j.get('frames') == n and j.get('ch') == 2, 'the job is answered when done: %s' % (a[:160].strip()))
p.stdin.write(json.dumps({'cmd': 'ajob', 'req': 4, 'kind': 'nope', 'in': w, 'out': eo}) + '\n'); p.stdin.flush()
ok('"ok":false' in line('"req":4'), 'an unknown kind is refused')
p.stdin.write('{"cmd":"quit"}\n'); p.stdin.flush(); p.wait(15)
subprocess.check_output([AJ, json.dumps({'kind': 'wave', 'in': w, 'out': co, 'bands': True, 'n': 6000})])
ok(open(eo, 'rb').read() == open(co, 'rb').read(), 'the engine job wrote the same bytes as alajob')
print('ajob_check: %s' % ('FAIL ' + str(len(bad)) if bad else 'PASS')); sys.exit(1 if bad else 0)
