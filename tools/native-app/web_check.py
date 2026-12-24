#!/usr/bin/env python3
# task NUI stage 3: checks the browser (WASM) build of Fortuan Native in headless Chrome with WebGL 2 (SwiftShader).
#   python3 tools/native-app/web_check.py <web build dir> <out dir> [--chrome /usr/bin/google-chrome]
# Serves the folder, opens it (the widget gallery, idle), types text, opens the shapes test and lets it animate, pauses (Ctrl+P) and checks that no more frames are drawn,
# writes web-frame.png and web-summary.json. Needs: pip install playwright (Chrome itself is used, no download).
import argparse
import functools
import http.server
import json
import os
import sys
import threading
import time

from playwright.sync_api import sync_playwright


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('web')
    ap.add_argument('out')
    ap.add_argument('--chrome', default=os.environ.get('AL_CHROME', '/usr/bin/google-chrome'))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)

    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

    srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Quiet, directory=a.web))
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    url = 'http://127.0.0.1:%d/index.html' % srv.server_address[1]

    fails = []

    def check(ok, what):
        print(('ok   ' if ok else 'FAIL ') + what)
        if not ok:
            fails.append(what)

    logs = []
    with sync_playwright() as p:
        b = p.chromium.launch(executable_path=a.chrome, headless=True,
                              args=['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'])
        pg = b.new_page(viewport={'width': 1280, 'height': 800}, device_scale_factor=2)
        pg.on('console', lambda m: logs.append(m.text))
        pg.goto(url)
        pg.wait_for_function('typeof Module !== "undefined" && Module.calledRun === true', timeout=60000)
        stats = lambda: json.loads(pg.evaluate('UTF8ToString(Module._fn_web_stats())'))
        time.sleep(1.5)
        s0 = stats()
        # the start-up splash holds about 1.4 s, then dives out (0.8 s): wait for it to end
        t_end = time.time() + 15
        while s0.get('looping', True) and time.time() < t_end:
            time.sleep(0.25)
            s0 = stats()
        check(s0.get('frames', 0) >= 1 and not s0.get('looping', True),
              'the widget gallery draws, then the frame loop rests (%s)' % s0)
        # the page opens on the arrangement, where R records and Space plays: the text goes into the toolkit page's Name field
        pg.keyboard.press('Control+Alt+Shift+Digit1')
        time.sleep(1)
        pg.mouse.click(105, 67)  # its Text tab
        time.sleep(1)
        pg.mouse.click(340, 112)  # Name, behind the text that is there
        before = stats().get('typed', 0)
        pg.keyboard.type('Fortuan 4:2:1')
        time.sleep(0.3)
        s2 = stats()
        check(s2.get('typed', 0) == before + len('Fortuan 4:2:1'), 'typed text reaches the core (%d -> %d letters)' % (before, s2.get('typed', 0)))
        pg.keyboard.press('Escape')
        pg.keyboard.press('Control+Alt+Shift+Digit2')  # View > Shapes Test: animates every frame
        time.sleep(3)
        s1 = stats()
        # software drawing on a slow machine can be under 10 fps: the frames must come, not within 3 s
        t_end = time.time() + 12
        while s1['frames'] - s2['frames'] <= 20 and time.time() < t_end:
            time.sleep(0.25)
            s1 = stats()
        check(s1['frames'] - s2['frames'] > 20, 'the shapes test draws frames with WebGL 2 (%s)' % s1)
        pg.mouse.wheel(0, 120)
        pg.screenshot(path=os.path.join(a.out, 'web-frame.png'))
        pg.keyboard.press('Control+KeyP')
        # the key waits behind the frames still being drawn (a slow machine: several seconds): first the loop has to stop, then it has to stay stopped
        t_end = time.time() + 15
        time.sleep(1.0)
        s3 = stats()
        while (s3.get('animating', True) or s3.get('looping', True)) and time.time() < t_end:
            time.sleep(0.25)
            s3 = stats()
        time.sleep(1.0)
        s4 = stats()
        check(not s4.get('animating', True) and not s4.get('looping', True) and s4['frames'] == s3['frames'],
              'paused: the frame loop stops, no frames drawn (%d -> %d)' % (s3['frames'], s4['frames']))
        pg.keyboard.press('Control+Alt+Shift+Digit1')  # back to the gallery: one redraw
        time.sleep(0.3)
        s5 = stats()
        check(s5['frames'] > s4['frames'], 'input wakes the frame loop')
        pg.screenshot(path=os.path.join(a.out, 'web-gallery.png'))
        b.close()
    srv.shutdown()
    summary = {'fails': len(fails), 'running': s1, 'paused': s4, 'console': logs[-10:]}
    with open(os.path.join(a.out, 'web-summary.json'), 'w') as f:
        json.dump(summary, f, indent=1)
    print(json.dumps({'fails': len(fails), 'fps': s1.get('fps'), 'ui_ms': s1.get('ui_ms')}))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
