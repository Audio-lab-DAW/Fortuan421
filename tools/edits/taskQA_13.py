#!/usr/bin/env python3
"""Task QA 13 (lane A, a fix in lane Q's WS-F code, marked block): the desktop app ships no test songs (task WS-F, v0.336), so it does not
fetch them without window.AL_TEST_SONGS (the Electron tests give them that way): no 404 'Failed to load resource' in the console at every
start; the song is 'not here' as before (empty project). Run on a fresh index.html: python3 tools/edits/taskQA_13.py [index.html]"""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
TAG = '/* task QA 13 (lane A, for lane Q):'
if TAG in s: print('already in'); sys.exit(0)
A = "async function frxProject(){const M=await wsfSong(),"
assert s.count(A) == 1, 'anchor frxProject'
i = s.index('\n', s.index(A)) + 1
B = (TAG + " the desktop app ships no test songs (WS-F), so without window.AL_TEST_SONGS it does not ask for them: no 404 in the console at every start; the song is not here, as before */\n"
     "{const _wg=wsfGet;wsfGet=function(p){const T=window.AL_TEST_SONGS;if(window.audiolabDesktop&&!(T&&T[p]!=null))return Promise.reject(new Error('the test song file '+p+' is not here'));return _wg.apply(this,arguments)}}\n")
s = s[:i] + B + s[i:]
open(F, 'w', encoding='utf-8').write(s); print('ok')
