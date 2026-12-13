#!/usr/bin/env python3
# task PRT 2 (Ilja, 13 Dec 2026 07:56): right-click on a note deletes it (undoable). Only when the clicked note is part of a
# selection of 2+ notes does right-click open the notes menu (pqzMenu). Right-click on empty space and right-drag box select stay.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
A="if(!m.mv)pqzMenu(e,m.n);return}"
if 'task PRT 2' in s: print('already applied');raise SystemExit
assert s.count(A)==1
s=s.replace(A,"if(!m.mv){const o=prClip(),n=m.n;if(o&&n&&!(n.sel&&o.c.notes.filter(q=>q.sel).length>1)){pushUndo();o.c.notes=o.c.notes.filter(q=>q!==n);fitClip(o.c);changed(false)}else pqzMenu(e,n)}return}/* task PRT 2: right-click a note = delete it; on a multi-selection = the notes menu */")
open(p,'w',encoding='utf-8').write(s);print('ok')
