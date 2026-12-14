"""task VE0 helper: the page in a headless browser (tools/remake/alab.py) and its Fractals demo scene as the engine takes it.
Used by ve_same_check.py and ve_latency_probe.py. Any machine with playwright and a Chrome (AL_CHROME=/path/to/chrome when playwright's own
browser is not installed)."""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
INDEX = os.path.join(HERE, "..", "..", "index.html")


def open_page(index=None):
    sys.path.insert(0, os.path.join(HERE, "..", "remake"))
    import alab
    chrome = os.environ.get("AL_CHROME") or next((p for p in ("/usr/bin/google-chrome", "/usr/bin/chromium") if os.path.exists(p)), None)
    if chrome and not os.environ.get("AL_PW_BUNDLED"):
        from playwright.sync_api import sync_playwright as sp

        class W:
            def __init__(self): self.o = sp()
            def start(self):
                r = self.o.start(); c = r.chromium; l = c.launch
                c.launch = lambda **k: l(executable_path=chrome, args=["--no-sandbox"] + k.get("args", []))
                return r
        alab.sync_playwright = W
    return alab.AudioLab(os.path.abspath(index or INDEX)).start()


def fractals_scene(al):
    """The Fractals demo as the page sends it to 421Thalamus, without the audio-clip tracks (their WAV files are made by the shell)."""
    o = json.loads(al.run("JSON.stringify(nbScene(false))"))
    sc = o["scene"]
    drop = {n["id"] for n in sc["nodes"] if n.get("aclips") or "sfile" in json.dumps(n.get("inst", {}))}
    sc["nodes"] = [n for n in sc["nodes"] if n["id"] not in drop]
    for k, v in list(sc.get("inputs", {}).items()):
        sc["inputs"][k] = [x for x in v if x.get("from") not in drop]
    sc["inputs"] = {k: v for k, v in sc["inputs"].items() if k not in drop}
    return sc, sorted(drop)
