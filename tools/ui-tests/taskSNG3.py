#!/usr/bin/env python3
# for: task SNG3
"""Task SNG3 (the Sing device inside 421Thalamus): with a stand-in 421Thalamus. An engine without 'sing' in caps: nothing changes
   (the track is not monitored, the page plays the notes with voiceOn). An engine with sing: a Listening Sing's track goes in the
   monitor list as In; the page then plays no notes and sends no bends itself (the engine does) but still finds the notes for the
   display and the take; the project key goes to the engine as km / kr; the read-out says 421Thalamus plays the voice; Listen off
   takes the track out of the list. A refused monitor list: the page plays again.
   python3 tools/ui-tests/taskSNG3.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.__SGC=[];window.__SGL=[];window.__SGCAPS=false;window.__SGMOK=true;const __SGAPI={live(o){__SGL.push(o)},
  cmd(c,o){__SGC.push([c,JSON.parse(JSON.stringify(o||{}))]);if(c==='caps')return Promise.resolve(__SGCAPS?{ok:true,instIn:true,sing:true}:{ok:true,instIn:true});return Promise.resolve({ok:true})},
  monitor(o){__SGC.push(['monitor',JSON.parse(JSON.stringify(o))]);return Promise.resolve(__SGMOK?{ok:true,monitoring:o.tracks.length,latencyMs:9}:{ok:false,error:'the input runs at 44100 Hz'})},
  on(f){return()=>{}},project(scene,bufs){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=__SGAPI;NBE.ready=true;NBE.on=true"""
# a sung C4 for 0.4 s, a gap, then E4 for 0.4 s (4 ms frames as the worklet sends them)
SING = """(()=>{const fr=[];let t=ctx.currentTime;const add=(m,n)=>{for(let i=0;i<n;i++){t+=.004;fr.push({t,m,v:m>0,db:m>0?-20:-90,dl:m>0?.008:0,per:.9})}};
  add(0,10);add(60.05,100);add(0,40);add(64.1,100);add(0,40);for(const d of fr)sgdFrame(d);return fr.length})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Voice', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof sg3Want==='function'&&typeof SG3==='object'&&typeof FT_HOOKS.singEngine==='object'"), 'the block is there (sg3Want, SG3, FT_HOOKS.singEngine)')
    R("""(()=>{const t=S.tracks[0];window.__t=t;const f=mkFx('sing');t.fx.unshift(f);window.__f=f;UI.inMon=false;
      window.__on=[];const _v=voiceOn;voiceOn=function(t,p,v){if(t===window.__t)window.__on.push(p);return _v.apply(this,arguments)};
      Object.assign(SGD,{f,t,S:sgdSeg(f),sig:sgdSig(f),node:{port:{postMessage(){}}},trace:[],cur:null,bend:0});f.p._live=true;
      window.__cur=[];const _n=sgdNoteOn;sgdNoteOn=function(p){window.__cur.push(p);return _n.apply(this,arguments)};return true})()""")
    tid = J("String(__t.id)")
    # (1) an engine without 'sing'
    R("SG3.at=0;SG3.caps=null;sg3Caps()"); pg.wait_for_timeout(300)
    ok(J("SG3.caps") is False and any(c[0] == 'caps' for c in J("__SGC")), "an engine without sing: asked, not able", J("SG3.caps"))
    ok(J("nbMonMode(__t)") == 'off', 'without sing: the Sing track is not monitored')
    R(SING)
    ok(J("__on") == [60, 64], 'without sing: the page plays the sung notes (voiceOn)', J("__on"))
    # (2) an engine with sing
    R("__SGCAPS=true;window.audiolabDesktop.nativeEngine=Object.assign({},window.audiolabDesktop.nativeEngine);SG3.at=0;sg3Caps()"); pg.wait_for_timeout(400)
    ok(J("SG3.caps") is True, 'an engine with sing: able')
    ok(J("nbMonMode(__t)") == 'in', 'a Listening Sing track asks for monitoring (mode In)')
    R("nbMonSync(true)"); pg.wait_for_timeout(400)
    mon = [c[1] for c in J("__SGC") if c[0] == 'monitor']
    ok(mon and any(x.get('id') == tid and x.get('mode') == 'in' for x in mon[-1].get('tracks', [])), 'the monitor list holds the Sing track as In', mon[-1:] )
    ok(R("sg3Heard(__t)"), 'the engine hears the track')
    R("__on.length=0;__cur.length=0;__SGL.length=0;__f.p.glide=100;SGD.sig=sgdSig(__f)")
    R(SING)
    ok(J("__on") == [], 'while the engine hears it the page plays no notes itself', J("__on"))
    ok(J("__cur") == [60, 64], 'but it still finds the notes (display and take)', J("__cur"))
    ok(not [x for x in J("__SGL") if x.get('t') == 'bend' and x.get('n') == tid], 'and sends no bends itself (Glide is the engine\'s)', J("__SGL")[:4])
    ok('421Thalamus plays your voice' in J("sgdLatText(__f,__t)"), 'the read-out says 421Thalamus plays the voice', J("sgdLatText(__f,__t)"))
    # the key for Stay in key
    R("__f.p.key='project';FT_HOOKS.projectKey=()=>({root:2,scale:'major'})")
    p = J("nbFxP(__f)")
    ok(p.get('km') == sum(1 << x for x in [0, 2, 4, 5, 7, 9, 11]) and p.get('kr') == 2, 'Project key goes to the engine as km / kr (D major)', {'km': p.get('km'), 'kr': p.get('kr')})
    R("__f.p.key='free'")
    ok(J("nbFxP(__f).km") == 0, 'Free: no key for the engine')
    # (3) a refused monitor list: the page plays again
    R("__SGMOK=false;nbMonSync(true)"); pg.wait_for_timeout(400)
    R("__on.length=0")
    R(SING)
    ok(J("__on") == [60, 64], 'a refused monitor list: the page plays the notes again', J("__on"))
    R("__SGMOK=true;nbMonSync(true)"); pg.wait_for_timeout(400)
    # (4) Listen off
    R("sgdStop()"); pg.wait_for_timeout(500)
    ok(J("nbMonMode(__t)") == 'off', 'Listen off: the track leaves the monitor list')
    R("NBE.on=false")
    bad = [l for l in logs if 'Failed to load resource' not in l]
    ok(not bad, 'no console errors', bad)
    b.close()
print('FAILED' if FAIL else 'all %d ok' % N[0]); sys.exit(1 if FAIL else 0)
