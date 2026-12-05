#!/usr/bin/env python3
# for: task NP 9
"""Task NP 9 (lane V): racks read right in 421Brain. With a stand-in 421Brain: the track's meter line is the after-rack node's
   (no rack: its own line, unchanged); the chains' and the after-rack node's costs count for the track and the chains' for the
   Rack's badge, and the engine's status is left as it came; the Rack's Output lane goes as a volume lane on each playing chain
   node (Output x chain level), on the dry node of an empty rack, none without a lane; a rack switched off: nothing.
   python3 tools/ui-tests/taskNP_9.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPC=[];const NPAPI={live(o){},
  cmd(c,o){NPC.push([c,JSON.parse(JSON.stringify(o||{}))]);return Promise.resolve({ok:true})},on(f){return()=>{}},
  project(scene,bufs){NPC.push(['project',JSON.parse(JSON.stringify(scene)),(bufs||[]).length]);return Promise.resolve({ok:true})},
  bounce(){return Promise.resolve({ok:false})}};
  Object.freeze(NPAPI);window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NPAPI;
  NBE.ready=true;NBE.on=true"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}, {'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof npRkOutLanes==='function'&&typeof NPRK==='object'&&typeof npRkCosts==='function'"), 'the block is there (npRkOutLanes, npRkCosts, NPRK)')
    R("""(()=>{const t=S.tracks[0];t.fx=(t.fx||[]).filter(f=>f.type!=='ftrack');const r=FT_HOOKS.racks.wrap(t);window.NPT=t;window.NPR=r;
      FT_HOOKS.racks.addChain(r,'A');const c2=FT_HOOKS.racks.addChain(r,'B');c2.g=-6;NPRK.at=0;return true})()""")
    tid = J("String(NPT.id)"); i = J("(NPT.fx||[]).filter(f=>f&&f.on!==false&&f.type).indexOf(NPR)")
    other = J("String(S.tracks[1].id)")
    fin = tid + '~rk%d' % i
    ok(i >= 0 and J("ftF33NbPlan(NPT).fin") == fin, 'the plan: the after-rack node', [i, J("ftF33NbPlan(NPT).fin")])
    # (1) meters: the track's line is the after-rack node's
    line = {'ids': [tid, fin + 'c0', fin + 'c1', fin, other], 't': [.1, .1, .05, .05, 1, .3, .3, .2, .2, 1, .2, .2, .1, .1, 1, .6, .5, .4, .3, .9, .7, .7, .5, .5, 1], 'm': [.6, .6, .4, .4, 1], 'sr': 48000, 'playing': True}
    R("NPRK.at=0;nbMIn(%s)" % json.dumps(line))
    ok(J("Array.from(NBM.t.get(%s))" % json.dumps(tid)) == [.6, .5, .4, .3, .9], 'meters: the track reads the after-rack node (fader, pan, all chains)', J("Array.from(NBM.t.get(%s))" % json.dumps(tid)))
    ok(J("Array.from(NBM.t.get(%s))" % json.dumps(other)) == [.7, .7, .5, .5, 1], 'meters: a track without a rack keeps its own line')
    # (2) costs
    R("""window.NP9ST={rate:48000,buffer:480,costs:[{track:%s,device:'instrument',us:100},{track:%s,device:'track',us:50},{track:%s,device:'track',us:30},{track:%s,device:'track',us:20},{track:%s,device:'instrument',us:200}]};NBE.st=NP9ST;window.NP9C0=NP9ST.costs""" % (json.dumps(tid), json.dumps(fin + 'c0'), json.dumps(fin + 'c1'), json.dumps(fin), json.dumps(other)))
    o = J("(()=>{NBE.st=NP9ST;const o=ftF37Nat();return o&&{tr:o.tr,fx:o.fx,inst:o.inst,src:o.src}})()")
    blk = 480 / 48000 * 1e6
    ok(o and o['src'] == '421Thalamus' and abs(o['tr'][tid] - 200 / blk * 100) < 1e-6, 'costs: the chains and the after-rack node count for the track', o)
    ok(o and abs(o['fx'].get(J("NPR.id"), 0) - 80 / blk * 100) < 1e-6, 'costs: the chains count for the Rack\'s badge', o and o['fx'])
    ok(o and abs(o['tr'][other] - 200 / blk * 100) < 1e-6 and abs(o['inst'][other] - 200 / blk * 100) < 1e-6, 'costs: the other track as before')
    ok(R("NBE.st=NP9ST;ftF37Nat();NP9ST.costs===NP9C0&&NP9ST.costs[1].track.indexOf('~rk')>0"), 'the engine\'s status is left as it came')
    # (3) the Output lane
    ok(J("npRkOutLanes()") == [], 'no Output lane: no lanes')
    R("S.pauto=S.pauto||{};S.pauto['f:'+NPT.id+':'+NPR.id+':out']=[{b:0,v:2/3},{b:4,v:.5}]")
    L = J("nbAutoList().filter(l=>l.k==='vol'&&String(l.n).indexOf('~rk')>0)")
    ok(sorted(l['n'] for l in L) == [fin + 'c0', fin + 'c1'] and all(len(l['map']) == 65 and l['pts'][:2] == [0, 2 / 3] for l in L), 'the Output lane: a volume lane on each chain node', [l['n'] for l in L])
    if len(L) == 2:
        a = [l for l in L if l['n'] == fin + 'c0'][0]['map']; c = [l for l in L if l['n'] == fin + 'c1'][0]['map']
        ok(abs(a[0] - 10 ** (-24 / 20)) < 1e-5 and abs(a[-1] - 10 ** (12 / 20)) < 1e-4 and abs(c[-1] / a[-1] - 10 ** (-6 / 20)) < 1e-4, 'its map: -24 to +12 dB, times the chain level', [a[0], a[-1], c[-1]])
    ok(not any(l.get('k') == 'fx' and str(l.get('n', '')).startswith(tid) and l.get('key') == 'out' for l in J("nbAutoList()")), 'no stray device lane for the Rack')
    R("NPR.p.ch[1].m=true")
    ok([l['n'] for l in J("npRkOutLanes()")] == [fin + 'c0'], 'a muted chain gets no lane')
    R("NPR.p.ch=[]")
    ok([l['n'] for l in J("npRkOutLanes()")] == [fin + 'c'], 'an empty rack: the lane on its dry node')
    R("NPR.on=false")
    ok(J("npRkOutLanes()") == [], 'a rack switched off: no lane')
    R("NPR.on=true;NBE.on=false")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
