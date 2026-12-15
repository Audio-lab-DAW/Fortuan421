# task WFX stage 8 (Ilja 15 Dec 2026, 20:42: "research other DAWs, how they do it and how the algorithm is, and improve the warp algorithm").
# Adds Tones (Ableton Tones / Logic Monophonic idea): the grain follows the pitch of the clip, and the overlap search covers one period.
# Usage: python3 tools/edits/wfx/wfx8_edit.py index.html   (idempotent)
import sys;p=sys.argv[1];s=open(p,encoding='utf-8').read()
def rep(a,b):
  global s
  if b in s:return
  assert s.count(a)==1,a[:90];s=s.replace(a,b)
rep("""  const W = o && o.g ? Math.max(256, Math.min(8192, Math.pow(2, Math.round(Math.log2(o.g * sr / 1000))))) : 1024, H = W / 2, D = W / 4, DS = 4, DD = W / 16;     // grain, hop, search, decimation""",
"""  let W = o && o.g ? Math.max(256, Math.min(8192, Math.pow(2, Math.round(Math.log2(o.g * sr / 1000))))) : 1024, H = W / 2, D = W / 4, DS = 4, DD = W / 16;     // grain, hop, search, decimation
  /* task WFX stage 8, Tones: the grain is a few periods of the clip's pitch (o.gs scales it) and the search covers one period, so grains
     join on the same point of the wave (pitch-synchronous overlap, the idea behind Ableton's Tones and Logic's Monophonic) */
  if (o && o.ton) { const per = (() => { const x = chs[0], n = x.length, F = 2048, lo = Math.floor(sr / 1000), hi = Math.min(F - 1, Math.ceil(sr / 45)), fr = Math.max(1, Math.floor((n - F) / Math.max(1, Math.min(160, Math.floor(n / F)))));
      const L = [];for (let a = 0; a + F + hi < n; a += fr) { let e0 = 0; for (let i = 0; i < F; i++) e0 += x[a + i] * x[a + i]; if (e0 < 1e-6 * F) continue;
        let bk = 0, bv = 0, pv = 1, rising = false;
        for (let k = lo; k <= hi; k++) { let s = 0, e1 = 0; for (let i = 0; i < F; i += 2) { s += x[a + i] * x[a + i + k]; e1 += x[a + i + k] * x[a + i + k]; } const v = s / Math.sqrt(e0 / 2 * e1 + 1e-12);
          if (v > pv) rising = true; if (rising && v < pv && pv > .6) { bk = k - 1; bv = pv; break; } pv = v; if (v > bv) { bv = v; } }
        if (bk) L.push(bk); }
      if (L.length < 3) return 0; L.sort((p, q) => p - q); return L[L.length >> 1]; })();
    if (per) { W = Math.max(256, Math.min(8192, 2 * Math.round(Math.max(per * 4, sr * .025) * (o.gs || 1) / 2))); H = W / 2; D = per; DD = Math.max(2, Math.ceil(per / DS)); } }""")
import os
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx8_block.js'),encoding='utf-8').read()
if 'task WFX stage 8: Tones mode' not in s:
  a="/* task DCR (13 Dec 2026, Ilja): double-click";assert s.count(a)==1;s=s.replace(a,blk+a)
open(p,'w',encoding='utf-8').write(s);print('ok')
