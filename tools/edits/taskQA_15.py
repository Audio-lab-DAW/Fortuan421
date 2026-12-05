#!/usr/bin/env python3
"""Task QA 15 (lane A, a fix in lane L's wlLoad, marked inline): an audio engine that was closed while its worklet module loaded (a fast
restart: the Live buffer switching, restartAudio) rejects the load with AbortError; that is not a failure, so it is no longer reported
as 'worklet failed' in the console (taskLT_1 counts it). A live engine still warns as before.
Run on a fresh index.html: python3 tools/edits/taskQA_15.py [index.html]"""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
TAG = '/* task QA 15 (lane A, for lane L):'
if TAG in s: print('already in'); sys.exit(0)
A = ".catch(e=>{console.warn('worklet failed',e)})}"
assert s.count(A) == 1, 'anchor wlLoad catch'
B = ".catch(e=>{if(c.state==='closed')return;console.warn('worklet failed',e)})}" + TAG + " a closed engine's aborted load is not a failure */"
s = s.replace(A, B)
open(F, 'w', encoding='utf-8').write(s); print('ok')
