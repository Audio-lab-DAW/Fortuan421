#!/usr/bin/env python3
# for: v0.907
"""Task API-80: undo, redo and duplicate for the three new devices (Black Hole 'bhole', Quasar, Proxima Centauri 'acen').
   For each: a preset chosen in the device's own preset menu changes the values; Undo brings every value back, Redo applies the
   preset again; Duplicate track gives a copy with every value equal, and a knob moved on the copy leaves the original alone;
   no console errors.
   python3 tools/ui-tests/taskAPI_80.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
# where each device keeps its values (track index i), and its preset menu in the panel
DEV = [
    ('Black Hole', "S.tracks[%d].fx.find(f=>f.type==='bhole').p", "#fxin .bhdev select[data-x=pre]"),
    ('Quasar', "S.tracks[%d].inst", "#fxin select[data-s=ipre]"),
    ('Proxima Centauri', "S.tracks[%d].inst", "#fxin .as4d select[data-s=\"ipre\"]"),
]
SKIP = ('ipk', 'pre')  # the menu's own 'chosen preset' marker
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole'}]}]})
    pg.wait_for_timeout(500)
    R("runCommand('inst.quasar.add')"); R("as4Add()")
    ok(J("S.tracks.map(t=>t.inst.preset)") == ['acid', 'quasar', 'acen'], 'a Black Hole track, a Quasar track and a Proxima Centauri track', J("S.tracks.map(t=>t.inst.preset)"))
    clean = lambda d: {k: v for k, v in d.items() if k not in SKIP}
    for i, (name, path, menu) in enumerate(DEV):
        p = path % i
        R("selT=S.tracks[%d].id;renderFx()" % i); pg.wait_for_timeout(300)
        opts = J("[...document.querySelectorAll(%s+' option')].map(o=>o.value)" % json.dumps(menu))
        before = clean(J(p))
        R("UNDO.length=0;REDO.length=0")
        chosen, after = None, None
        for v in opts[1:]:
            R("(()=>{const s=document.querySelector(%s);s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % (json.dumps(menu), json.dumps(v)))
            pg.wait_for_timeout(60)
            a = clean(J(p))
            if a != before: chosen, after = v, a; break
        ok(chosen is not None and J("UNDO.length") >= 1, '%s: a preset from its menu changes the values and can be undone' % name, (len(opts), chosen, J("UNDO.length")))
        while J("UNDO.length") > 0: R("undo()")
        pg.wait_for_timeout(60)
        u = clean(J(p))
        ok(u == before, '%s: Undo brings every value back' % name, [k for k in set(u) | set(before) if u.get(k) != before.get(k)][:6])
        while J("REDO.length") > 0: R("redo()")
        r = clean(J(p))
        ok(r == after, '%s: Redo applies the preset again' % name, [k for k in set(r) | set(after or {}) if r.get(k) != (after or {}).get(k)][:6])
        # duplicate: the copy goes right after the original
        n0 = J("S.tracks.length"); R("dupTrack(S.tracks[%d])" % i)
        ok(J("S.tracks.length") == n0 + 1 and J("S.tracks[%d].name" % (i + 1)).endswith(' copy'), '%s: Duplicate track adds the copy after it' % name)
        orig, copy = J(p), J(path % (i + 1))
        ok(orig == copy, '%s: the copy has every value equal' % name, [k for k in set(orig) | set(copy) if orig.get(k) != copy.get(k)][:6])
        num = sorted(k for k, v in copy.items() if isinstance(v, (int, float)) and not isinstance(v, bool) and k not in ('b',))
        k = num[0] if num else None
        if k:
            R("(()=>{const o=%s;o[%s]=o[%s]+0.123})()" % (path % (i + 1), json.dumps(k), json.dumps(k)))
            ok(J(p).get(k) == orig.get(k) and J("%s[%s]" % (path % (i + 1), json.dumps(k))) != orig.get(k), '%s: a knob moved on the copy (%s) leaves the original alone' % (name, k))
        R("S.tracks.splice(%d,1);changed(true)" % (i + 1))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
