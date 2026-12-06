"""task NB 1.03 (the user, 6 Dec 16:37 and 16:50): at EVERY start 421Thalamus said it "could not open the chosen output" and
played nothing; choosing the same output again worked. The fix is general (any output, any computer, no device names in the
code): a strict open whose output is not there yet waits for it (every 250 ms for 10 s, then on every device-list change),
matches by name when the uid changed, and opens it as soon as it is there. Any machine: the engine on its null device.

    python3 tools/native-lab/nb_startout_check.py build/alengine build/albus [outdir]

Checks: a chosen output that appears 2 s after the engine starts is opened by itself (event "open"), nothing plays on the
default meanwhile; one that stays away says "missing" once after 10 s, and still opens when it comes back later; a uid
that changed is found by name at once, and while waiting; the system default (no uid) waits for a first output; a name two
devices share is never guessed; a new choice or "close" ends the wait; the page's side (index.html) waits quietly.
"""
import json, os, re, subprocess, sys, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
exe = sys.argv[1]
results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if ok or extra is None else "  " + json.dumps(extra)[:400]), flush=True)

class Eng:
    def __init__(self, before=None):
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.answers, self.events = [], []; self.cv = threading.Condition()
        threading.Thread(target=self._read, daemon=True).start()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            with self.cv:
                (self.events if "ev" in m else self.answers).append(m); self.cv.notify_all()
    def cmd(self, timeout=20, **o):
        with self.cv: n = len(self.answers)
        self.p.stdin.write(json.dumps(o) + "\n"); self.p.stdin.flush()
        t = time.time() + timeout
        with self.cv:
            while True:
                for a in self.answers[n:]:
                    if a.get("re") == o["cmd"]: self.answers.remove(a); return a
                left = t - time.time()
                if left <= 0: return {"ok": False, "error": "no answer to " + o["cmd"]}
                self.cv.wait(left)
    def ev(self, state, since, timeout):   # the first "chosen-output" event with that state after index since
        t = time.time() + timeout
        with self.cv:
            while True:
                for e in self.events[since:]:
                    if e.get("ev") == "chosen-output" and e.get("state") == state: return e
                left = t - time.time()
                if left <= 0: return None
                self.cv.wait(left)
    def mark(self):
        with self.cv: return len(self.events)
    def null(self, change, id, value=0): return self.cmd(cmd="null", change=change, value=value, id=id)
    def st(self): return self.cmd(cmd="status")
    def runs(self):
        a = self.st().get("callbacks", 0); time.sleep(0.25); return self.st().get("callbacks", 0) > a
    def end(self): self.cmd(cmd="close"); self.cmd(cmd="quit"); self.p.wait(10)

pick = lambda s: {k: s.get(k) for k in ("ok", "waiting", "error", "open", "device", "uid", "chosenUid", "followsDefault", "onChosen", "waitingForChosen", "openedAfterWaiting", "state", "waitedMilliseconds")}
N2 = "AudioLab null output 2"

# 1. the app starts, the chosen output is not there yet and appears 2 s later (a USB interface, a virtual device)
E = Eng(); E.null("unplug", 2)
k = E.mark(); t0 = time.time()
o = E.cmd(cmd="open", strict=True, uid="al-null-2", name=N2, rate=48000)
w = E.ev("waiting", k, 2)
s = E.st()
check(o.get("ok") is False and o.get("waiting") is True and w and w.get("name") == N2 and s.get("open") is False and s.get("waitingForChosen") is True,
      "start-up, the chosen output not there yet: the answer says waiting, the event names it, nothing is open", pick(o))
time.sleep(max(0, 2 - (time.time() - t0))); E.null("plug", 2)
e = E.ev("open", k, 3); s = E.st()
check(e and e.get("ok") is True and s.get("uid") == "al-null-2" and s.get("onChosen") is True and s.get("waitingForChosen") is False and E.runs(),
      "it appears 2 s after start: 421Thalamus opens it by itself (event open, ~%s ms waited) and plays there" % (e or {}).get("waitedMilliseconds"), pick(e or s))
check(not any(x.get("ev") == "chosen-output" and x.get("state") == "missing" for x in E.events[k:]), "no 'missing' sentence for an output that came within 10 s")

# 2. it stays away: one 'missing' after 10 s, and it still opens when it comes back later (a device-list change)
E.null("unplug", 2); time.sleep(0.3)
k = E.mark(); o = E.cmd(cmd="open", strict=True, uid="al-null-2", name=N2, rate=48000)
m = E.ev("missing", k, 12); s = E.st()
check(m and N2 in (m.get("error") or "") and s.get("open") is False and s.get("uid") != "al-null-1",
      "away for 10 s: one sentence naming it (the real name), nothing plays on another output", pick(m or s))
time.sleep(1.0)
check(sum(1 for x in E.events[k:] if x.get("ev") == "chosen-output" and x.get("state") == "missing") == 1, "the sentence comes once")
E.null("plug", 2); e = E.ev("open", k, 3); s = E.st()
check(e and s.get("uid") == "al-null-2" and E.runs(), "back after a minute or an hour: opened on the device-list change", pick(e or s))

# 3. the uid changed (another USB port, a re-paired Bluetooth device): found by its name, at once
E.null("reuid", 2, 3); time.sleep(0.3)
o = E.cmd(cmd="open", strict=True, uid="al-null-2", name=N2, rate=48000); s = E.st()
check(o.get("ok") is True and s.get("uid") == "al-null-2-port3" and s.get("device") == N2 and E.runs(), "a changed uid: opened by its name at once", pick(s))
# ... and while waiting: away at start, comes back with a new uid
E.null("unplug", 2); time.sleep(0.3); k = E.mark()
o = E.cmd(cmd="open", strict=True, uid="al-null-2-port3", name=N2, rate=48000)
time.sleep(1.0); E.null("reuid", 2, 4); E.null("plug", 2)
e = E.ev("open", k, 3); s = E.st()
check(o.get("waiting") is True and e and s.get("uid") == "al-null-2-port4", "late AND with a new uid: opened by its name when it appears", pick(e or s))

# 4. the page knew only the name (its own list was not ready): "missing:" uid plus the name
o = E.cmd(cmd="open", strict=True, uid="missing:%s" % N2, name=N2, rate=48000); s = E.st()
check(o.get("ok") is True and s.get("device") == N2, "a 'missing:' uid with the real name: opened by name", pick(s))

# 5. never a guess: a part of a name is no match; the system's label extras are; the exact name wins over a longer one
k = E.mark(); o = E.cmd(cmd="open", strict=True, uid="missing:x", name="null output", rate=48000); s = E.st()
check(o.get("ok") is False and o.get("waiting") is True and s.get("open") is False, "a part of two outputs' names: not guessed, it waits", pick(o))
o = E.cmd(cmd="open", strict=True, uid="missing:x", name="Default - AudioLab null output 2 (Virtual)", rate=48000); s = E.st()
check(o.get("ok") is True and s.get("device") == N2, "the system's label ('Default - ', '(Virtual)') finds the same output", pick(s))
o = E.cmd(cmd="open", strict=True, uid="missing:x", name="AudioLab null output", rate=48000); s = E.st()
check(o.get("ok") is True and s.get("uid") == "al-null-1", "the exact name wins over a longer one that contains it", pick(s))

# 6. a new choice ends the wait: the late device does not take over afterwards
E.null("unplug", 2); time.sleep(0.3)
o = E.cmd(cmd="open", strict=True, uid="al-null-2-port4", name=N2, rate=48000)
o2 = E.cmd(cmd="open", strict=True, uid="al-null-1", name="AudioLab null output", rate=48000)
k = E.mark(); E.null("plug", 2); time.sleep(1.0); s = E.st()
check(o.get("waiting") and o2.get("ok") and s.get("uid") == "al-null-1" and s.get("waitingForChosen") is False and E.ev("open", k, 0.1) is None,
      "another output chosen while waiting: the late one never takes over", pick(s))
# 7. "close" ends the wait too
E.null("unplug", 2); time.sleep(0.3)
E.cmd(cmd="open", strict=True, uid="al-null-2-port4", name=N2, rate=48000); E.cmd(cmd="close")
k = E.mark(); E.null("plug", 2); time.sleep(1.0); s = E.st()
check(s.get("open") is False and s.get("waitingForChosen") is False, "close while waiting: nothing opens later", pick(s))
E.end()

# 8. the system default (no uid): a computer whose outputs are not there yet at start waits for the first one
E = Eng(); E.null("unplug", 1); E.null("unplug", 2); k = E.mark()
o = E.cmd(cmd="open", strict=True, rate=48000); s = E.st()
check(o.get("ok") is False and o.get("waiting") is True and s.get("open") is False, "System default with no output yet: waits", pick(o))
time.sleep(1.0); E.null("plug", 1)
e = E.ev("open", k, 3); s = E.st()
check(e and s.get("uid") == "al-null-1" and s.get("followsDefault") is True and E.runs(), "the first output appears: System default plays there", pick(e or s))
E.end()

# 9. the page's side: the name comes from the system's own list (not the Settings list, which is filled only when opened),
# a waiting answer shows no notice, the engine's "open" clears it, and "missing" gives ONE sentence (not the error inside another)
src = open(os.path.join(ROOT, "index.html")).read()
blk = re.search(r"/\* ===== task NB 1\.03 start-up output.*?/\* end task NB 1\.03 \*/", src, re.S)
check(blk is not None, "index.html has the block 'task NB 1.03 start-up output'")
if blk:
    b = blk.group(0)
    check("enumerateDevices" in b and "UI.nbOutName" in b, "the page finds the chosen output's name in the system's list and remembers it", None)
    check("'chosen-output'" in b and "waiting" in b and "missing" in b, "the page follows the engine's waiting, open and missing events", None)
n2 = re.search(r"function nbN2Out\(o\)\{.*?notify\(", src, re.S)
check(n2 and "plays nowhere" in n2.group(0) and "o.waiting" in n2.group(0), "nbN2Out: silent while waiting, one sentence (not the engine's inside another)")
print("nb_startout_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
