#!/usr/bin/env python3
"""Task GNM: Generate window stage 3 (Match tab). Needs tasks GNX and GNC in index.html.
   python3 tools/edits/gnx/gnm_edit.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task GNM)' in s: sys.exit('already applied')
assert '(task GNC)' in s, 'task GNC first'
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:90]); s = s.replace(a, b)
m = re.search(r"const VERSION='(\d+)\.(\d{3})'", s); cur = m.group(1) + '.' + m.group(2)
if not VER:
    n = int(m.group(1)) * 1000 + int(m.group(2)) + 1; VER = '%d.%03d' % (n // 1000, n % 1000)
rep("kind:FTG.tab==='me'||FTG.tab==='ch'?FTG.tab:'eu'};", "kind:FTG.tab==='me'||FTG.tab==='ch'||FTG.tab==='ma'?FTG.tab:'eu'};")
rep("mode=P.kind==='me'?FTG.me.mode:P.kind==='ch'?FTG.ch.mode:gnxCurEuMode();", "mode=P.kind==='me'?FTG.me.mode:P.kind==='ch'?FTG.ch.mode:P.kind==='ma'?FTG.ma.mode:gnxCurEuMode();")
rep("function gnxMake(kind,o){if(kind==='ch'&&typeof gncMake==='function')return gncMake(o);", "function gnxMake(kind,o){if(kind==='ma'&&typeof gnmMake==='function')return gnmMake(o);if(kind==='ch'&&typeof gncMake==='function')return gncMake(o);")
rep("(k==='eu'||k==='me'||k==='ch')?gnxRun(k)", "(k==='eu'||k==='me'||k==='ch'||k==='ma')?gnxRun(k)")
rep("if(kind==='ch'&&typeof gncSongChords==='function')gncSongChords(o);toast('Kept the preview: '+(kind==='me'?'melody':kind==='ch'?'chords':'pattern')",
    "if(kind==='ch'&&typeof gncSongChords==='function')gncSongChords(o);if(kind==='ma'&&typeof gnmSongChords==='function')gnmSongChords(o);toast('Kept the preview: '+(kind==='me'?'melody':kind==='ch'?'chords':kind==='ma'?'match':'pattern')")
rep("const K=kind==='me'||kind==='ch'?kind:'eu',notes=gnxMake(K,o),mode=K==='me'?FTG.me.mode:K==='ch'?FTG.ch.mode:FTG.eu.mode,n=ftgPlace(o,notes,mode);if(K==='ch'&&typeof gncSongChords==='function')gncSongChords(o);",
    "const K=kind==='me'||kind==='ch'||kind==='ma'?kind:'eu',notes=gnxMake(K,o),mode=K==='me'?FTG.me.mode:K==='ch'?FTG.ch.mode:K==='ma'?FTG.ma.mode:FTG.eu.mode;if(K==='ma'&&!notes.length){toast('Listen to a clip first, or nothing fits here.');return 0}const n=ftgPlace(o,notes,mode);if(K==='ch'&&typeof gncSongChords==='function')gncSongChords(o);if(K==='ma'&&typeof gnmSongChords==='function')gnmSongChords(o);")
rep("else if(FTG.tab==='ch'&&typeof gncVary==='function')gncVary();", "else if(FTG.tab==='ch'&&typeof gncVary==='function')gncVary();else if(FTG.tab==='ma'&&FTG.ma)FTG.ma.seed=s;")
blk = open(os.path.join(H, 'gnm_block.js'), encoding='utf-8').read().rstrip('\n').replace('/* v0.000 (task GNM)', '/* v%s (task GNM)' % VER, 1)
a = " Object.assign(FT_HOOKS.generators.gnx,{chords:gncChords,"
assert s.count(a) == 1
i = s.index(a); j = s.index("\n", i) + 1
s = s[:j] + blk + "\n" + s[j:]
rep("const VERSION='%s'" % cur, "const VERSION='%s'" % VER)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
