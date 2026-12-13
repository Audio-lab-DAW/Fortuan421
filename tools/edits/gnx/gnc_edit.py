#!/usr/bin/env python3
"""Task GNC: Generate window stage 2 (Chords tab, 9 more genres, own presets). Needs task GNX in index.html.
   python3 tools/edits/gnx/gnc_edit.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task GNC)' in s: sys.exit('already applied')
assert '(task GNX)' in s, 'task GNX first'
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:90]); s = s.replace(a, b)
m = re.search(r"const VERSION='(\d+)\.(\d{3})'", s); cur = m.group(1) + '.' + m.group(2)
if not VER:
    n = int(m.group(1)) * 1000 + int(m.group(2)) + 1; VER = '%d.%03d' % (n // 1000, n % 1000)
# the GNX code learns the 'ch' kind
rep("kind:FTG.tab==='me'?'me':'eu'};", "kind:FTG.tab==='me'||FTG.tab==='ch'?FTG.tab:'eu'};")
rep("mode=P.kind==='me'?FTG.me.mode:gnxCurEuMode();", "mode=P.kind==='me'?FTG.me.mode:P.kind==='ch'?FTG.ch.mode:gnxCurEuMode();")
rep("function gnxMake(kind,o){const c=o.c,a=c.off||0,len=c.len;", "function gnxMake(kind,o){if(kind==='ch'&&typeof gncMake==='function')return gncMake(o);const c=o.c,a=c.off||0,len=c.len;")
rep("if(d.a==='go'){ftgRun(FTG.tab==='me'?'me':'eu');return}", "if(d.a==='go'){ftgRun(FTG.tab==='tr'?'eu':FTG.tab);return}")
rep("if(FTG.tab==='me')FTG.me.seed=s;else{", "if(FTG.tab==='me')FTG.me.seed=s;else if(FTG.tab==='ch'&&typeof gncVary==='function')gncVary();else{")
rep("ftgRun=function(k){return gnxOn()&&(k==='eu'||k==='me')?gnxRun(k):O.r(k)};", "ftgRun=function(k){return gnxOn()&&(k==='eu'||k==='me'||k==='ch')?gnxRun(k):O.r(k)};")
rep("if(GNX.prev){const n=gnxPrevOff(true);toast('Kept the preview: '+(kind==='me'?'melody':'pattern')+' in the clip. One undo step.');return Math.max(0,n)}\n const notes=gnxMake(kind==='me'?'me':'eu',o),mode=kind==='me'?FTG.me.mode:FTG.eu.mode,n=ftgPlace(o,notes,mode);",
    "if(GNX.prev){const n=gnxPrevOff(true);if(kind==='ch'&&typeof gncSongChords==='function')gncSongChords(o);toast('Kept the preview: '+(kind==='me'?'melody':kind==='ch'?'chords':'pattern')+' in the clip. One undo step.');return Math.max(0,n)}\n const K=kind==='me'||kind==='ch'?kind:'eu',notes=gnxMake(K,o),mode=K==='me'?FTG.me.mode:K==='ch'?FTG.ch.mode:FTG.eu.mode,n=ftgPlace(o,notes,mode);if(K==='ch'&&typeof gncSongChords==='function')gncSongChords(o);")
rep(" FTG.tab='me';const M=FTG.me,d=GNX.ME[r[0]],K=gnxKey();", " if(r[2]==='ch'&&typeof gncPreset==='function'){gncPreset(r[0]);return}\n FTG.tab='me';const M=FTG.me,d=GNX.ME[r[0]],K=gnxKey();")
rep("function gnxPreset(){const G=GNX.G[GNX.g]||GNX.G.House,", "function gnxPreset(){GNX.urole='';const G=GNX.G[GNX.g]||GNX.G.House,")
blk = open(os.path.join(H, 'gnc_block.js'), encoding='utf-8').read().rstrip('\n').replace('/* v0.000 (task GNC)', '/* v%s (task GNC)' % VER, 1)
a = "'Generate: drums, bass and melodies by genre and instrument, plus note transforms, for this clip.'}}"
assert s.count(a) == 1
i = s.index(a); j = s.index("\n", i) + 1
s = s[:j] + blk + "\n" + s[j:]
rep("const VERSION='%s'" % cur, "const VERSION='%s'" % VER)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
