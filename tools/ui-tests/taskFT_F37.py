#!/usr/bin/env python3
"""Task FT-F37 (lane I2): CPU per track and per device. The read-outs on headers, mixer strips and devices, the numbers tied to
   tracks and devices, UF_HOOKS.costs (the Performance screen) and 421Brain's per-node costs when it reports them (a fake status).
   python3 tools/ui-tests/taskFT_F37.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F37
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.cpu.set==='function'&&SCA.some(a=>a.id==='view.cpuPer')&&!document.querySelector('.ftcpu')"), 'hook and command exist; nothing shown while off')
    R("""(()=>{ensureCtx();const mk=(n,k)=>{const t=mkTrack('inst',k,n,'#4c8dff');t.clips.push(mkClip({start:0,len:16,name:'k',notes:[0,1,2,3,4,5,6,7].map(i=>({p:48+i,s:i*2,l:1.8,v:.8}))}));t.fx=[mkFx('reverb'),mkFx('delay')];return t};
      S.tracks=[mk('Orb','orb'),mk('Keys','keys')];selT=S.tracks[0].id;changed(true);start()})()""")
    pg.wait_for_timeout(4500)
    R("FT_HOOKS.cpu.set(true)"); pg.wait_for_timeout(1300)
    n = R("document.querySelectorAll('#hdrin .hdr .ftcpu').length")
    ok(n == 2, 'every track header shows a read-out', n)
    o = R("(()=>{const o=FT_HOOKS.cpu.last();return{src:o.src,tr:o.tr,fx:o.fx,inst:o.inst,timed:[...o.timed]}})()")
    ok(o['src'] == 'web engine' and len(o['timed']) >= 1, 'tracks with timed processors are measured', o)
    ok(all(v >= 0 for v in o['tr'].values()), 'percentages are not negative', o['tr'])
    ok(R("[...document.querySelectorAll('#fxin .dev[data-d=\"fx\"] .devh .ftcpu')].length") >= 1, 'devices in the device row show a read-out')
    ok(R("FT_HOOKS.cpu.txt(0.01)==='<0.1%'&&FT_HOOKS.cpu.txt(3.21)==='3.2%'&&FT_HOOKS.cpu.txt(null)==='–'"), 'read-out text')
    c = R("UF_HOOKS.perf.costs()")
    # QA 28: UP9 v0.679 drops the internal task name from the Performance screen's head ('web engine, per track', no '(task FT-F37)')
    ok(c and 'per track' in c['src'] and '(task' not in c['src'] and all(isinstance(x[0], str) for x in c['tracks']), 'the Performance screen gets per-track numbers from F37', c)
    ok(R("(()=>{UF_HOOKS.perf.open();const b=document.querySelector('#ufPerf [data-a=\"ftcpu\"]');const r=!!b&&b.getAttribute('aria-pressed')==='true';UF_HOOKS.perf.close();return r})()"), 'Show on tracks button in the Performance screen')
    nat = R("""(()=>{const k=['on','st'],sv={on:NBE.on,st:NBE.st};const a=S.tracks[0],f=a.fx[1];
      NBE.on=true;NBE.st={rate:48000,buffer:480,costs:[{track:a.id,device:f.id,us:500},{track:a.id,device:'instrument',us:1000}]};
      let o;try{o=FT_HOOKS.cpu.calc(3000)}finally{NBE.on=sv.on;NBE.st=sv.st}return{src:o.src,t:o.tr[a.id],f:o.fx[f.id],i:o.inst[a.id]}})()""")
    ok(nat['src'] == '421Thalamus' and abs(nat['t'] - 15) < 1e-6 and abs(nat['f'] - 5) < 1e-6 and abs(nat['i'] - 10) < 1e-6, "421Brain's per-node costs are used when its status reports them", nat)
    pg.screenshot(path=os.path.join(OUTD, 'ftF37_dark.png'))
    pg.emulate_media(color_scheme='light'); R("(()=>{UI.tmFollow=true;try{tmApply('blueprint')}catch(e){}})()"); pg.wait_for_timeout(1500)
    pg.screenshot(path=os.path.join(OUTD, 'ftF37_light.png'), clip={'x': 0, 'y': 0, 'width': 700, 'height': 200})
    R("stop()")
    R("FT_HOOKS.cpu.set(false)")
    ok(R("!document.querySelector('.ftcpu')&&UI.ftCpu===false"), 'off removes every read-out')
    errs = [l for l in logs if 'F37' in str(l) or 'ftF37' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d/%d' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
