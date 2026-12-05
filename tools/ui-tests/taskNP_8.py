#!/usr/bin/env python3
# for: task NP 8
"""Task NP 8 (lane V): the Mastering page's album plays through 421Brain. With a stand-in 421Brain: Play sends the album as its
   own scene (one track per song at its second, 60 bpm, gain and fade curves, master 1, no master devices) after stop, loop off
   and no lanes, then play from the album second, not warped by a tempo map; the recordings go once; while it plays the song is
   not sent; Stop (and the song's own Play) stops 421Brain and sends the song back; a refusal plays on the web engine with one
   sentence; 421Brain off: the web engine as before.
   python3 tools/ui-tests/taskNP_8.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPC=[];window.NPREF=false;const NPAPI={live(o){},
  cmd(c,o){NPC.push([c,JSON.parse(JSON.stringify(o||{}))]);return Promise.resolve({ok:true})},on(f){return()=>{}},
  project(scene,bufs){NPC.push(['project',JSON.parse(JSON.stringify(scene)),(bufs||[]).length]);return Promise.resolve(NPREF?{ok:false,error:'test refusal'}:{ok:true})},
  bounce(){return Promise.resolve({ok:false})}};
  Object.freeze(NPAPI);window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NPAPI;
  NBE.ready=true;NBE.on=true"""
ALB = """(()=>{ensureCtx();const mk=(f,a)=>{const b=new AudioBuffer({numberOfChannels:2,length:96000,sampleRate:48000});for(let k=0;k<2;k++){const d=b.getChannelData(k);for(let i=0;i<d.length;i++)d[i]=a*Math.sin(2*Math.PI*f*i/48000)}return b};
  BUFS.set('np8a',{buf:mk(440,.5)});BUFS.set('np8b',{buf:mk(660,.5)});
  S.alb={v:1,it:[{id:'a',n:'A',buf:'np8a',g:0,gap:0,fi:.3,fo:.5,fc:'eq',len:2},{id:'b',n:'B',buf:'np8b',g:-6,gap:-.5,fi:.5,fo:.3,fc:'slow',len:2}]};return true})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(ALB)
    R(STUB)
    R("FT_HOOKS.album.open()")
    ok(R("typeof npAlScene==='function'&&typeof NPAL==='object'"), 'the block is there (npAlScene, NPAL)')
    # a tempo map must not move the album
    R("S.bpm=120;S.tempo=[{b:4,bpm:60}];S.tempoV=(S.tempoV||0)+1;NPC.length=0")
    ok(R("ftF28Play(0)===true&&FT28.pl&&FT28.pl.np===true"), 'Play: the album goes to 421Brain')
    pg.wait_for_timeout(400)
    c = J("NPC")
    ks = [x[0] for x in c]
    ok(ks[:5] == ['stop', 'loop', 'auto', 'project', 'play'], 'stop, loop off, no lanes, the album, play', ks)
    ok(c[1][1] == {'on': False} and c[2][1] == {'list': '[]'}, 'the loop off and no automation lanes', c[1:3])
    sc = c[3][1]; n = sc['nodes']
    ok(sc['bpm'] == 60 and sc['master'] == 1 and sc['masterFx'] == [] and len(n) == 2 and c[3][2] == 2, 'the album scene: 60 bpm, master 1, no master devices, two tracks, two recordings', [sc['bpm'], sc['master'], len(n), c[3][2]])
    a0, a1 = n[0]['aclips'][0], n[1]['aclips'][0]
    ok(a0['at'] == 0 and a1['at'] == 1.5 and a0['dur'] == 2 and abs(a1['gain'] - 10 ** (-6 / 20)) < 1e-9, 'songs at their seconds (not warped by the tempo map), the -6 dB', [a0, a1])
    ok(a0['fi'] == .3 and a0['ki'] == .5 and a0['fo'] == .5 and a1['ki'] == 2 and a1['ko'] == 2, 'fades and their curves (Smooth .5, Slow 2)', [a0, a1])
    ok(c[4][1] == {'beat': 0, 'inMs': 0}, 'play from the album start, second = beat', c[4])
    ok(R("NPAL.n===1&&!!NPAL.pl"), 'NPAL counts the play')
    # the song waits while the album plays
    R("NPC.length=0;NBE.sent='';nbSend(true);nbAutoSync(true)")
    pg.wait_for_timeout(200)
    ok(J("NPC.length") == 0, 'while the album plays, the song and its lanes are not sent')
    # play from 1 s again: the recordings are not sent twice
    R("NPC.length=0;ftF28Play(1)")
    pg.wait_for_timeout(400)
    c = J("NPC")
    pr = [x for x in c if x[0] == 'project']
    ok(len(pr) == 1 and pr[0][2] == 0 and [x for x in c if x[0] == 'play'][-1][1]['beat'] == 1, 'from 1 s: the album again, recordings already there, play at beat 1', [x[0] for x in c])
    # Stop
    R("NPC.length=0;ftF28Stop()")
    pg.wait_for_timeout(500)
    c = J("NPC")
    ok(R("!FT28.pl&&!NPAL.pl") and c and c[0][0] == 'stop', 'Stop: 421Brain stops', [x[0] for x in c])
    pr = [x for x in c if x[0] == 'project']
    ok(pr and any(nd['id'] == J("String(S.tracks[0].id)") for nd in pr[-1][1]['nodes']), 'the song goes back to 421Brain', [x[0] for x in c])
    # the song's Play stops the album first
    R("ftF28Play(0)")
    pg.wait_for_timeout(300)
    R("NPC.length=0;start()")
    pg.wait_for_timeout(500)
    ok(R("!FT28.pl&&!NPAL.pl") and J("NPC")[0][0] == 'stop', 'the song\'s Play stops the album first', [x[0] for x in J("NPC")][:4])
    R("stop()")
    pg.wait_for_timeout(300)
    # a refusal: the web engine plays it, one sentence
    R("NPREF=true;NPC.length=0;ftF28Play(0)")
    pg.wait_for_timeout(500)
    ok(R("!!FT28.pl&&!FT28.pl.np&&NPAL.err==='test refusal'&&!NPAL.pl"), 'refused: the web engine plays the album', J("NPAL.err"))
    R("ftF28Stop();NPREF=false")
    # 421Brain off: the web engine as before
    R("NBE.on=false;NPC.length=0;ftF28Play(0)")
    pg.wait_for_timeout(300)
    ok(R("!!FT28.pl&&!FT28.pl.np") and J("NPC") == [], '421Brain off: the web engine plays it, nothing to 421Brain')
    R("ftF28Stop()")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
