#!/usr/bin/env python3
"""Task PX (performance lead): what does the compositor carry? Same setup as frame_budget.py (Fractals, mixer and devices
open, playing). Lists every composited layer (Chromium's LayerTree domain): how many, their pixels, and WHY each one is a
layer (compositing reasons), grouped by the element it belongs to. Every layer costs commit and layerize time each frame
(the 'Commit' and 'Layerize' rows of style_trace.py) and GPU memory.

  python3 tools/perf/layer_census.py                    playing, 4k, glass solid
  python3 tools/perf/layer_census.py --idle --size gate
  python3 tools/perf/layer_census.py --index other.html --json out.json
  python3 tools/perf/layer_census.py --settings --paints 4  ends with the layers repainted a second (the big ones cost Layerize)

Read it right: the cloud rasterises in software, so 2D canvases there may not be layers the way they are on the Mac (GPU
canvases always are). Count reasons other than canvas first."""
import sys, os, json, argparse, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, HERE)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--index', default=os.path.join(ROOT, 'index.html'))
    ap.add_argument('--size', default='4k'); ap.add_argument('--glass', default='solid')
    ap.add_argument('--idle', action='store_true'); ap.add_argument('--settings', action='store_true', help='also open the Settings window'); ap.add_argument('--json'); ap.add_argument('--top', type=int, default=30)
    ap.add_argument('--paints', type=float, default=3, help='seconds to count which layers are repainted (LayerTree.layerPainted)'); ap.add_argument('--eval', help='an experiment: run this code in the app (AudioLab.run) first')
    a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        try:
            cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
            pg = cx.new_page(); pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
            pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
            pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
            pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, 'px_measure.js'), encoding='utf-8').read())
            pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=a.settings, bars=16, beat=0, glass=a.glass))
            pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
            if a.idle: pg.evaluate('__PX.stop()'); pg.wait_for_timeout(5000)
            cdp = cx.new_cdp_session(pg); got = []; painted = collections.Counter(); parea = collections.Counter()
            cdp.on('LayerTree.layerTreeDidChange', lambda e: got.append(e.get('layers') or []))
            def lp(e):
                c = e.get('clip') or {}; painted[e.get('layerId')] += 1; parea[e.get('layerId')] += c.get('width', 0) * c.get('height', 0)
            cdp.on('LayerTree.layerPainted', lp)
            cdp.send('DOM.enable'); cdp.send('DOM.getDocument', {'depth': -1}); cdp.send('LayerTree.enable')
            if a.eval: print('eval:', pg.evaluate('c=>{try{return String(AudioLab.run(c))}catch(e){return "error "+e}}', a.eval))
            pg.wait_for_timeout(1500); painted.clear(); parea.clear(); k0 = len(got)
            p0 = {L['layerId']: L.get('paintCount', 0) for L in next((l for l in reversed(got) if l), [])}
            pg.wait_for_timeout(int(a.paints * 1000))
            if not sum(painted.values()):  # no layerPainted events in this Chromium: use paintCount from the layer tree updates
                for L in next((l for l in reversed(got) if l), []):
                    if L['layerId'] in p0: painted[L['layerId']] = L.get('paintCount', 0) - p0[L['layerId']]; parea[L['layerId']] = painted[L['layerId']] * L.get('width', 0) * L.get('height', 0)
            print('layer tree updates seen:', len(got) - k0)
            layers = next((l for l in reversed(got) if l), [])
            rows = []
            for L in layers:
                if not L.get('drawsContent'): continue
                why = []
                try: why = cdp.send('LayerTree.compositingReasons', {'layerId': L['layerId']}).get('compositingReasonIds') or []
                except Exception: pass
                desc = '?'
                nid = L.get('backendNodeId')
                if nid:
                    try:
                        d = cdp.send('DOM.describeNode', {'backendNodeId': nid}).get('node', {})
                        at = d.get('attributes') or []; ad = dict(zip(at[::2], at[1::2]))
                        desc = d.get('localName', '?') + ('#' + ad['id'] if ad.get('id') else '') + ('.' + '.'.join(ad.get('class', '').split()[:2]) if ad.get('class') else '')
                    except Exception: pass
                rows.append(dict(el=desc, w=L.get('width', 0), h=L.get('height', 0), why=why, paints=L.get('paintCount', 0),
                                 painted=painted[L['layerId']] / a.paints, paintedMpx=parea[L['layerId']] / a.paints / 1e6))
            if a.idle is False: pg.evaluate('__PX.stop()')
        finally:
            b.close()
    px = sum(r['w'] * r['h'] for r in rows)
    print('%d layers that draw, %.1f million pixels (%s, %s)' % (len(rows), px / 1e6, a.size, 'idle' if a.idle else 'playing'))
    byw = collections.Counter(); byp = collections.Counter()
    for r in rows:
        for w in (r['why'] or ['(none: the root or a squashing layer)']): byw[w] += 1; byp[w] += r['w'] * r['h']
    print('\nby reason: layers, million pixels'); [print('  %4d %7.2f  %s' % (n, byp[w] / 1e6, w)) for w, n in byw.most_common()]
    byel = collections.Counter(); bpx = collections.Counter(); bwhy = {}
    for r in rows: byel[r['el']] += 1; bpx[r['el']] += r['w'] * r['h']; bwhy.setdefault(r['el'], set()).update(r['why'])
    print('\nby element (top %d): layers, million pixels, reasons' % a.top)
    for e, n in byel.most_common(a.top): print('  %4d %7.2f  %-40s %s' % (n, bpx[e] / 1e6, e[:40], ','.join(sorted(bwhy[e]))[:120]))
    print('\nrepainted layers (%.0f s): paints a second, million pixels repainted a second, layer size, element' % a.paints)
    for r in sorted(rows, key=lambda r: -r['paintedMpx'])[:a.top]:
        if r['painted']: print('  %6.1f %7.2f  %5dx%-5d %s' % (r['painted'], r['paintedMpx'], r['w'], r['h'], r['el'][:60]))
    if a.json: json.dump(dict(layers=rows, pixels=px), open(a.json, 'w'), indent=1)


if __name__ == '__main__':
    main()
