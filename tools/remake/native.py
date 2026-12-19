"""Remake framework, native renders (task RMK, 19 Dec 2026).

`NativeLab` is the AudioLab bridge client (alab.py) running inside the real desktop app (Electron + desktop/ main
process) with 421Thalamus (alengine) attached, so every render the remake loop scores is what the native app plays.

    from native import NativeLab
    al = NativeLab(repo="/path/to/Fortuan421", engine="/tmp/nb/alengine",
                   electron="/tmp/el/node_modules/electron/dist/electron").start()
    al.build(recipe)
    x, sr = al.render_native(b0=0, b1=64)            # the mix, rendered offline by 421Thalamus
    k, sr = al.render_native(b0=0, b1=64, only="Kick")
    al.save("song.421"); al.stop()

Set up once (Linux, see tools/native-lab README): `cmake -S native -B /tmp/nb -G Ninja && ninja -C /tmp/nb alengine`,
`npm i electron@45` in /tmp/el, `npm ci --ignore-scripts` in desktop/, pip `playwright`. Runs under `xvfb-run -a`.
`al.render()` (web engine) still works for a quick look; only `render_native` counts for scores.
"""
import base64, os, shutil, socket, subprocess, tempfile, time

import numpy as np
from playwright.sync_api import sync_playwright

from alab import AudioLab, CHUNK


def _free_port():
    s = socket.socket(); s.bind(("127.0.0.1", 0)); p = s.getsockname()[1]; s.close(); return p


class NativeLab(AudioLab):
    def __init__(self, repo, engine, electron, page=None):
        self.repo = os.path.abspath(repo)
        self.engine = os.path.abspath(engine)
        self.electron = electron
        self.page_src = page or os.path.join(self.repo, "index.html")
        self.tracks, self.fx = {}, {}

    def start(self, timeout=180):
        desk = os.path.join(self.repo, "desktop")
        os.makedirs(os.path.join(desk, "app"), exist_ok=True)
        shutil.copyfile(self.page_src, os.path.join(desk, "app", "index.html"))
        shutil.copyfile(os.path.join(self.repo, "native/bridge/engine-bridge.js"), os.path.join(desk, "app", "engine-bridge.js"))
        self.ud = tempfile.mkdtemp(prefix="rmk-")
        port = _free_port()
        env = dict(os.environ, XDG_CONFIG_HOME=self.ud, HOME=self.ud, AL_ENGINE_TEST="1", AL_ENGINE=self.engine)
        self.proc = subprocess.Popen([self.electron, "--no-sandbox", f"--remote-debugging-port={port}", desk], env=env,
                                     stdout=open(os.path.join(self.ud, "electron.log"), "w"), stderr=subprocess.STDOUT)
        self._pw = sync_playwright().start()
        t = time.time()
        while True:
            try:
                self.browser = self._pw.chromium.connect_over_cdp(f"http://127.0.0.1:{port}"); break
            except Exception:
                if time.time() - t > 60: raise
                time.sleep(1)
        self.page = None
        while time.time() - t < timeout:
            for c in self.browser.contexts:
                for p in c.pages:
                    try:
                        if p.evaluate("() => !!(window.AudioLab && window.AudioLab.version && window.audiolabHost)"):
                            self.page = p
                    except Exception:
                        pass
            if self.page: break
            time.sleep(1)
        if not self.page:
            raise RuntimeError("the app page did not come up; see " + os.path.join(self.ud, "electron.log"))
        self.errors = []
        self.page.on("pageerror", lambda e: self.errors.append(str(e)[:400]))
        self.page.wait_for_function("() => window.audiolabHost.ready && window.audiolabHost.ready()", timeout=120000)
        self.version = self.js("() => AudioLab.version")
        self.run("ensureCtx();0")
        ok = False
        for _ in range(120):
            ok = self.page.evaluate("() => AudioLab.nativeStart()")
            if ok: break
            time.sleep(0.5)
        if not ok:
            raise RuntimeError("421Thalamus did not start: %s" % self.js("() => JSON.stringify(AudioLab.nativeInfo())"))
        return self

    def stop(self):
        try:
            self.browser.close()
        except Exception:
            pass
        try:
            self._pw.stop()
        finally:
            self.proc.terminate()
            try: self.proc.wait(10)
            except Exception: self.proc.kill()

    def render_native(self, b0=0, b1=None, sr=48000, only=None, tracks=None, tail=0):
        """Render beats b0..b1 offline through 421Thalamus. `only`: one track (with the master chain), `tracks`: several.
        Returns (array (2, n), sr). `self.skipped` lists devices the engine left out (not native yet)."""
        o = {"b0": b0, "sr": sr, "tail": tail}
        if b1 is not None: o["b1"] = b1
        if only is not None: o["only"] = self.tid(only)
        if tracks: o["tracks"] = [self.tid(t) for t in tracks]
        t0 = time.time()
        h = self.page.evaluate("o => AudioLab.renderNative(o)", o)
        out = np.zeros((h["ch"], h["len"]), dtype=np.float32)
        for ch in range(h["ch"]):
            for off in range(0, h["len"], CHUNK):
                n = min(CHUNK, h["len"] - off)
                b = self.page.evaluate("a => AudioLab.pullNative(a[0],a[1],a[2],a[3])", [h["id"], ch, off, n])
                out[ch, off:off + n] = np.frombuffer(base64.b64decode(b), dtype=np.float32)
        self.page.evaluate("i => AudioLab.freeNative(i)", h["id"])
        self.skipped = h.get("skipped") or []
        self.last_render_s = time.time() - t0
        if self.errors:
            raise RuntimeError("app error during native render: " + self.errors[-1])
        return out, h["sr"]
