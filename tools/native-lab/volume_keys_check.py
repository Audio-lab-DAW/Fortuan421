"""Task VKS (Ilja, 14 Dec: "when you change the volume on my Mac, louder or less loud, the sound kind of skips").
The real engine (alengine) on the null device. Runs on any machine, pure Python, no packages.

    python3 tools/native-lab/volume_keys_check.py path/to/alengine

Core Audio tells a listener about a volume step once per channel element, and tells it again about rate, buffer
and format with nothing changed when another program (the volume key's feedback click) starts its own sound on the
same device. Before VKS the engine took every repeat as a change: a rate repeat with "deepest" on set the device's
format again (the device starts over, an audible skip) and every repeat went to the page as an event.

Checks, while a tone plays with "bits":"deepest":
  60 volume steps, each with two element repeats and a rate, buffer and format repeat: one volume event per step,
  no rate, buffer, format or deepest event, no stream restart, the device's thread never stops, no overload, and no look
  through all devices of the computer (slow with virtual and Bluetooth ones; it was done for every notice until 23 Dec);
  a real rate change and a real format change are still reported (and the format one still restarts the stream).
"""
import json, os, subprocess, sys, threading, time

exe = sys.argv[1]
results = []


def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if ok or extra is None else "  (" + json.dumps(extra)[:400] + ")"), flush=True)


class Engine:
    def __init__(self, **env):
        self.p = subprocess.Popen([exe], env=dict(os.environ, **env), stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.cv = threading.Condition(); self.answers = []; self.events = []
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            with self.cv:
                (self.events if "ev" in m else self.answers).append(m); self.cv.notify_all()

    def cmd(self, timeout=10, **o):
        with self.cv: n = len(self.answers)
        self.p.stdin.write(json.dumps(o) + "\n"); self.p.stdin.flush()
        t = time.time() + timeout
        with self.cv:
            while True:
                for a in self.answers[n:]:
                    if a.get("re") == o["cmd"]:
                        self.answers.remove(a); return a
                left = t - time.time()
                if left <= 0: return {"ok": False, "error": "no answer to " + o["cmd"]}
                self.cv.wait(left)

    def wait_event(self, ev, timeout=3, since=0):
        t = time.time() + timeout
        with self.cv:
            while True:
                for e in self.events[since:]:
                    if e.get("ev") == ev: return e
                left = t - time.time()
                if left <= 0: return None
                self.cv.wait(left)

    def count(self, ev, since):
        with self.cv: return sum(1 for e in self.events[since:] if e.get("ev") == ev)


e = Engine()
check(e.wait_event("ready", 5) is not None, "the engine starts on the null device")
o = e.cmd(cmd="open", uid="al-null-1", rate=48000, buffer=128, bits="deepest")
check(o.get("ok"), "open the null output at 48 kHz, 128 frames, deepest integer format", o)
e.cmd(cmd="source", type="tone")
time.sleep(0.3)
st0 = e.cmd(cmd="status")
with e.cv: n0 = len(e.events)

steps = 60
cb_seen = [st0.get("callbacks", 0)]; stalls = 0
for k in range(steps):
    v = 0.3 + 0.6 * (k % 30) / 29.0 if (k // 30) % 2 == 0 else 0.9 - 0.6 * (k % 30) / 29.0
    v = round(v + (0.001 if k >= 30 else 0), 4)   # every step a new level
    e.cmd(cmd="null", change="volume", value=v)
    e.cmd(cmd="null", change="repeat-volume"); e.cmd(cmd="null", change="repeat-volume")   # elements 1 and 2
    for r in ("repeat-rate", "repeat-buffer", "repeat-format"): e.cmd(cmd="null", change=r)   # the feedback click
    time.sleep(0.02)
    if k % 10 == 9:
        cb = e.cmd(cmd="status").get("callbacks", 0)
        if cb <= cb_seen[-1]: stalls += 1
        cb_seen.append(cb)
time.sleep(0.5)
st1 = e.cmd(cmd="status")

vol = e.count("volume", n0)
check(vol == steps, "%d volume steps (each said three times by the system) give %d volume events" % (steps, vol), vol)
quiet = {x: e.count(x, n0) for x in ("rate", "buffer", "format", "deepest")}
check(not any(quiet.values()), "repeats with nothing changed give no rate, buffer, format or deepest event", quiet)
check(st1.get("formatRestarts") == st0.get("formatRestarts"), "the stream is never started again (format restarts %s -> %s)" % (st0.get("formatRestarts"), st1.get("formatRestarts")))
check(st1.get("watchRepeatsIgnored", 0) - st0.get("watchRepeatsIgnored", 0) >= steps * 5, "repeats counted as let go: %d" % (st1.get("watchRepeatsIgnored", 0) - st0.get("watchRepeatsIgnored", 0)))
check(stalls == 0 and st1.get("open") is True and st1.get("callbacks", 0) > st0.get("callbacks", 0), "the device's thread kept playing all along (callbacks %s)" % cb_seen, cb_seen)
check(st1.get("deviceScans") == st0.get("deviceScans"), "no notice looks through every device of the computer (%s -> %s)" % (st0.get("deviceScans"), st1.get("deviceScans")))
check(st1.get("deviceSkips") == 0, "the device's clock ran on without a skip", st1.get("deviceSkips"))
check(st1.get("overloads", 0) == st0.get("overloads", 0), "no overloads while the volume moved", [st0.get("overloads"), st1.get("overloads")])

# a device whose own clock leaves time out (a virtual device that starts over): counted apart from the engine's overloads
e.cmd(cmd="null", change="clock-jump", value=700); time.sleep(0.2)
sj = e.cmd(cmd="status")
check(sj.get("deviceSkips") == 1 and sj.get("overloads", 0) == st1.get("overloads", 0), "a jump of the device's clock is counted once, as the device's own", [sj.get("deviceSkips"), sj.get("overloads")])
check(e.cmd(cmd="running").get("deviceSkips") == 1, "Settings > Audio gets it too")

# real changes still count
with e.cv: n1 = len(e.events)
e.cmd(cmd="null", change="rate", value=96000)
r = e.wait_event("rate", 3, n1)
check(r is not None and r.get("value") == 96000, "a real rate change is still reported", r)
e.cmd(cmd="null", change="rate", value=48000); e.wait_event("deepest", 3, n1)
time.sleep(0.3)
st2 = e.cmd(cmd="status")
with e.cv: n2 = len(e.events)
e.cmd(cmd="null", change="format", value=24)   # 24-bit not mixed: handed to the engine as it is, a new layout
f = e.wait_event("format", 3, n2)
time.sleep(0.2)
st3 = e.cmd(cmd="status")
check(f is not None and f.get("restarted") is True and st3.get("formatRestarts", 0) > st2.get("formatRestarts", 0), "a real format change from outside still restarts the stream", f)

e.cmd(cmd="quit")
try: e.p.wait(3)
except Exception: e.p.kill()

# a Bluetooth speaker: its driver holds every program up at a volume step, longer than a small buffer lasts
b = Engine(AL_NULL_BLUETOOTH="1"); b.wait_event("ready", 5)
buf = lambda: b.cmd(cmd="running").get("buffer")
b.cmd(cmd="open", uid="al-null-1"); b.cmd(cmd="source", type="tone")
check(buf() == 1024, "Bluetooth with no buffer chosen plays with 1024 frames", buf())
b.cmd(cmd="null", change="rate", value=16000); time.sleep(0.3); call = buf()
b.cmd(cmd="null", change="rate", value=44100); time.sleep(0.3)
check(call == 320 and buf() == 1024, "back from its call mode (320 at most) it plays with 1024 again", [call, buf()])
b.cmd(cmd="open", uid="al-null-1", buffer=256)
check(buf() == 256, "a chosen buffer stays as chosen", buf())
b.cmd(cmd="null", change="rate", value=48000); time.sleep(0.3)
check(buf() == 256, "also after a change of rate", buf())
b.cmd(cmd="open", uid="al-null-2")
check(buf() == 256, "another kind of output keeps its own buffer", buf())
b.cmd(cmd="quit")
try: b.p.wait(3)
except Exception: b.p.kill()
print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
