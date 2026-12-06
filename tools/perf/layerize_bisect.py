#!/usr/bin/env python3
"""Task PX 2i: which part of the frame makes Chromium redo its layer list ('Layerize') or its commit?
Runs tools/perf/style_trace.py once per experiment (same setup: Fractals, 4k at zoom 1.5, playing, mixer + Settings + devices)
and prints one line each: Commit, Layerize, Paint and style (UpdateLayoutTree) as ms a second = ms each x times a second.

An experiment is NAME=CODE, run in the app (AudioLab.run) before recording. Typical:
  knock out one part:   glow="playGlow=function(){}"
  knock in only parts:  mix="frame0=function(now){FRN++;trackMeters(.008);drawMixer()}"
  neutralise a style:   s="{const st=document.createElement('style');st.textContent='.fm s{display:none!important}';document.head.appendChild(st)}"
--pre CODE runs before every experiment (e.g. close the mixer: "document.getElementById('mixWin').hidden=true;").

  python3 tools/perf/layerize_bisect.py --index x.html --pre "..." base="0" glow="playGlow=function(){}"
About 75 s an experiment in the cloud; per-commit Layerize varies about +-1 ms between identical runs, so repeat a winner.
Findings so far: docs/perf/plan.md (PX 2g to 2i)."""
import argparse, os, re, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
KEYS = ('Commit', 'Layerize', 'Paint', 'UpdateLayoutTree')

def summary(t):
    o = []
    for k in KEYS:
        m = re.search(r'([\d.]+) \(\s*([\d.]+)\)\s+' + k + r'\n', t)
        if m:
            ms, n = float(m.group(1)), float(m.group(2))
            o.append('%s %.0f/s = %.1f x %.1f' % ('style' if k == 'UpdateLayoutTree' else k, ms, ms / max(n, .01), n))
    return ' | '.join(o)

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--index', default=os.path.join(HERE, '..', '..', 'index.html'))
    ap.add_argument('--pre', default='')
    ap.add_argument('--no-settings', action='store_true')
    ap.add_argument('--keep', help='folder for each run\'s full style_trace output')
    ap.add_argument('exp', nargs='+', help='NAME=CODE')
    a = ap.parse_args()
    for e in a.exp:
        name, _, code = e.partition('=')
        cmd = [sys.executable, os.path.join(HERE, 'style_trace.py'), '--index', a.index, '--eval', a.pre + (code or '0') + ";'ok'"]
        if not a.no_settings: cmd.append('--settings')
        r = subprocess.run(cmd, capture_output=True, text=True)
        out = r.stdout + r.stderr
        if a.keep:
            os.makedirs(a.keep, exist_ok=True); open(os.path.join(a.keep, name + '.txt'), 'w').write(out)
        print('%-10s %s' % (name, summary(out) or 'FAILED: ' + out[-300:]), flush=True)

if __name__ == '__main__':
    main()
