"""Task LT H14 (lane J): the performance report. docs/backlog-log.md 'task LT H14'
Plays the Fractals remake, opens the Performance panel, presses Copy report: the report has every part (setup, song, screen with
where the frame goes, sound with the audio thread per processor tied to tracks, memory), the timed draw calls are installed, the
worklet processors are timed only in live engines (an offline render gives the same samples as before is checked by
tools/engine-tests/export_same.py), NB_HOOKS.report is read, and no page errors.
  python3 tools/ui-tests/taskLT_H14.py"""
# for: task LT H14 (lane J)
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine-lab', 'ae2'))
from common import start, fractals
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
al = start(); fractals(al); run = al.run; pg = al.page
ok(json.loads(run("JSON.stringify(LTP.wrapped.length)")) >= 20, 'draw calls timed', run("LTP.wrapped.join(',')"))
run("NB_HOOKS.report=()=>['test line from NB'];0")
run("ensureCtx();ctx.resume();if(!play.on)start();0"); pg.wait_for_timeout(7000)
pg.evaluate("()=>document.getElementById('cpu').click()"); pg.wait_for_timeout(700)
# task QA 15: since task UF1 (v0.581) a click on the CPU read-out opens the Performance screen (#ufPerf); this report is its 'Full report' button
ok(pg.evaluate("()=>{const d=document.getElementById('ufPerf');return !!d&&!d.hidden&&!!d.querySelector('#ufpFull')&&!!d.querySelector('#ufpRec')}"), 'the two buttons in the Performance screen (Full report, Record 15 seconds)')
pg.evaluate("()=>document.getElementById('ufpFull').click()"); pg.wait_for_timeout(2500)
t = pg.evaluate("()=>{const d=document.getElementById('ltpDlg');return d&&d.style.display!=='none'?d.querySelector('textarea').value:''}")
for part in ('== SETUP', '== SONG', '== SCREEN', 'WHERE THE FRAME GOES', 'Time the page cannot see', '== SOUND', 'Audio thread per processor', 'Output latency', '== MEMORY', 'test line from NB', 'Cost of this report'):
    ok(part in t, 'report has ' + part)
ok(' > ' in t.split('Audio thread per processor')[1][:1500], 'processors tied to tracks or the master')
ok(run("JSON.stringify(LTP.idn>0)") == 'true', 'live worklet nodes numbered')
ok(not al.errors, 'no page errors', al.errors)
print('%d/%d' % (N[1], N[0])); al.stop(); sys.exit(1 if FAIL else 0)
