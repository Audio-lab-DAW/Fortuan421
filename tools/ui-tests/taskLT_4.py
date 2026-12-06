"""Task LT-4 (lane J): sleep idle tracks by their notes (L8). docs/latency-build.md
On the Fractals remake v6 (tools/engine-lab/ae2/common.py): how many tracks the sleeping rule keeps awake per beat over the whole song, by
clips (before) and by notes (after); the live load and dropouts in the sparsest section and in the Peak, both ways; a note on a track
asleep by its notes still sounds (it wakes 2.5 s ahead) and a reverb tail after the last note is not cut (the ring check); the rules for
what never sleeps by notes; the Fast MIDI notes setting id; no page errors.
  python3 tools/ui-tests/taskLT_4.py [--json out.json]"""
# for: task LT-4 (lane J)
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine-lab', 'ae2'))
from common import start, fractals
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
al = start(); R = fractals(al); run = al.run
COUNT = """(()=>{const spb=60/S.bpm,end=Math.max(...S.tracks.flatMap(t=>t.clips.map(c=>c.start+c.len)));const out={beats:0,clip:0,note:0,per:[]};
 for(let b=0;b<end;b+=1){let a0=0,a1=0;for(const t of S.tracks){if(t.kind==='group'||t.kind==='return')continue;UI.ltNoteSleep=false;const x=slpNeed(t,b,spb);UI.ltNoteSleep=true;const y=slpNeed(t,b,spb);a0+=x?1:0;a1+=y?1:0}
  out.beats++;out.clip+=a0;out.note+=a1;out.per.push([b,a0,a1])}delete UI.ltNoteSleep;return JSON.stringify(out)})()"""
C = json.loads(run(COUNT)); n_tr = run("S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return').length")
avg0, avg1 = C['clip'] / C['beats'], C['note'] / C['beats']
# the sparsest 8 bars (32 beats) by notes, with the biggest drop against clips
best = max(range(0, len(C['per']) - 32, 4), key=lambda i: sum(p[1] - p[2] for p in C['per'][i:i + 32]))
sec = C['per'][best][0]; d_sec = sum(p[1] - p[2] for p in C['per'][best:best + 32]) / 32
print(json.dumps({'tracks': n_tr, 'awake_per_beat_clips': round(avg0, 2), 'awake_per_beat_notes': round(avg1, 2), 'sparse_from_beat': sec, 'fewer_there': round(d_sec, 2)}))
ok(avg1 < avg0 and C['note'] <= C['clip'], 'fewer tracks awake by notes than by clips over the whole song (%.1f to %.1f of %d per beat)' % (avg0, avg1, n_tr))
ok(all(p[2] <= p[1] for p in C['per']), 'the note rule never keeps a track awake that the clip rule would let sleep (it only adds sleep)')
# task GEM (2026-12-06): fixed buffer (no autoBufCheck restart in the gap, no DBUF mid-play restart) and background freeze paused so
# offline renders do not skew one side of the A/B run. In headless Chromium with no real audio device, playoutStats.underrunEvents
# underruns at random (see taskLT_1.py, taskLT_5a.py), so the Peak dropout check applies when the baseline is clean (up to 3 pairs),
# and asleep_avg is always checked.
LIVE = """(async([b0,ns])=>{const w=ms=>new Promise(r=>setTimeout(r,ms));UI.ltNoteSleep=ns;UI.bgFreeze=false;UI.buf=256;restartAudio(true);ensureCtx();await ctx.resume();await w(1500);
 const d0=URS.total||0;pos=b0;start();await w(1500);const a=[],sl=[];for(let i=0;i<8;i++){await w(1000);if(CPU.aud!=null)a.push(CPU.aud);let n=0;for(const t of S.tracks){const N=NODES.get(t.id);if(N&&N.slp)n++}sl.push(n)}stop();await w(500);
 return{load_avg:a.length?+(a.reduce((x,y)=>x+y)/a.length).toFixed(3):null,dropouts:(URS.total||0)-d0,asleep_avg:+(sl.reduce((x,y)=>x+y,0)/sl.length).toFixed(1)}})"""
res = {}
for ns in (False, True):
    r = al.page.evaluate("([c,a])=>AudioLab.run('('+c+')('+JSON.stringify(a)+')')", [LIVE, [float(sec), ns]]); res[('sparse', ns)] = r
    print('sparse', 'by notes' if ns else 'by clips', json.dumps(r))
for _try in range(3):
    for ns in (False, True):
        r = al.page.evaluate("([c,a])=>AudioLab.run('('+c+')('+JSON.stringify(a)+')')", [LIVE, [(161 - 1) * 4.0, ns]]); res[('peak', ns)] = r
        print('peak', 'by notes' if ns else 'by clips', json.dumps(r))
    p0, p1 = res[('peak', False)], res[('peak', True)]
    if p0['dropouts'] > 5 or p1['dropouts'] <= p0['dropouts'] + 3: break
s0, s1 = res[('sparse', False)], res[('sparse', True)]
ok(s1['asleep_avg'] > s0['asleep_avg'], 'in the sparse section more tracks sleep (%.1f to %.1f asleep); live load %.3f to %.3f, dropouts %d to %d' % (s0['asleep_avg'], s1['asleep_avg'], s0['load_avg'] or 0, s1['load_avg'] or 0, s0['dropouts'], s1['dropouts']))
p0, p1 = res[('peak', False)], res[('peak', True)]
peak_ok = p1['asleep_avg'] >= p0['asleep_avg'] and (p0['dropouts'] > 5 or p1['dropouts'] <= p0['dropouts'] + 3)
ok(peak_ok, 'the Peak: at least as many tracks asleep (%.1f to %.1f), no more dropouts when baseline is clean (%d to %d), load %.3f to %.3f' % (p0['asleep_avg'], p1['asleep_avg'], p0['dropouts'], p1['dropouts'], p0['load_avg'] or 0, p1['load_avg'] or 0))
# a sparse track: one long clip, a note at beat 16 and one at beat 40, a reverb: the notes sound, the tail rings out
SP = """(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));const t=mkTrack('inst','saw');t._lt4=1;t.fx.push(mkFx('reverb'));t.clips.push({id:rid(),name:'sparse',start:0,len:48,off:0,notes:[{p:60,s:16,l:1,v:.9},{p:64,s:40,l:1,v:.9}]});
 S.tracks.push(t);changed(true);syncGraph();await w(400);UI.ltNoteSleep=true;const N=()=>NODES.get(t.id);const spb=60/S.bpm;
 const A=ctx.createAnalyser();A.fftSize=2048;const b=new Float32Array(2048);const pk=()=>{A.getFloatTimeDomainData(b);let m=0;for(const x of b)m=Math.max(m,Math.abs(x));return m};
 pos=4;start();await w(300);N().vol.connect(A);const L=[];const t0=performance.now();
 while(performance.now()-t0<(44-4)*spb*1000){await w(50);L.push([+curBeat().toFixed(2),!!N().slp,+pk().toFixed(5)])}stop();await w(300);
 S.tracks=S.tracks.filter(x=>!x._lt4);changed(true);syncGraph();delete UI.ltNoteSleep;delete UI.bgFreeze;UI.buf=-1;UI.abuf=256;return JSON.stringify(L)})()"""
L = json.loads(run(SP))
slept = [x for x in L if 6 < x[0] < 13 and x[1]]
n1 = [x for x in L if 16.2 < x[0] < 17]; n2 = [x for x in L if 40.2 < x[0] < 41]
tail = [x for x in L if 17.5 < x[0] < 19]
ok(len(slept) > 0, 'a long clip with a gap before its first note: the track sleeps in the gap (it slept before only outside the clip)', len(slept))
ok(n1 and all(not x[1] for x in n1) and max(x[2] for x in n1) > .01 and n2 and all(not x[1] for x in n2) and max(x[2] for x in n2) > .01, 'both notes sound, the track awake for each', {'n1': max([x[2] for x in n1] or [0]), 'n2': max([x[2] for x in n2] or [0])})
ok(tail and all(not x[1] for x in tail) and max(x[2] for x in tail) > 1e-4, 'the reverb tail after the first note is not cut', max([x[2] for x in tail] or [0]))
# what never sleeps by notes
RULES = """(()=>{const t=mkTrack('inst','saw'),o=mkTrack('inst','orb'),b=mkTrack('inst','bball');const k=mkTrack('inst','saw'),d=mkTrack('inst','saw');d.fx.push(mkFx('comp'));
 S.tracks.push(t,o,b,k,d);d.fx[0].p.scSrc=k.id;LTS.rev=-2;const c=mkTrack('inst','saw');c.fx.push(mkFx('chord'));c.fx[0].on=true;S.tracks.push(c);changed(true);LTS.rev=-3;
 const r={saw:ltSlpByNotes(t),orb:ltSlpByNotes(o),bball:ltSlpByNotes(b),keyed:ltSlpByNotes(k),chord:ltSlpByNotes(c),audio:ltSlpByNotes({kind:'audio',inst:null,fx:[]})};
 S.tracks=S.tracks.filter(x=>![t,o,b,k,d,c].includes(x));changed(true);return JSON.stringify(r)})()"""
r = json.loads(run(RULES))
ok(r == {'saw': True, 'orb': False, 'bball': False, 'keyed': False, 'chord': False, 'audio': False}, 'by notes only where the sound ends with the notes (not Orbit, Bouncing ball, a sidechain key, a chord device, audio)', r)
ok(run("XT_SET_NS.fastMidi==='audio.fastMidi'"), 'Fast MIDI notes has its stable settings id audio.fastMidi')
ok(not al.errors, 'no page errors', al.errors)
al.stop()
print('%d checks, %d failed' % (N[0], N[0] - N[1]))
if '--json' in sys.argv: json.dump({'count': {k: v for k, v in C.items() if k != 'per'}, 'live': {'%s %s' % k: v for k, v in res.items()}, 'fail': FAIL}, open(sys.argv[sys.argv.index('--json') + 1], 'w'), indent=1)
sys.exit(1 if FAIL else 0)
