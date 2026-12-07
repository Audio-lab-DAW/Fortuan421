#!/usr/bin/env python3
# for: v0.904 (task SND-8; API 7 Dec: no index.html commit names SND-8, so the gate skipped this test)
"""Task SND-8 (lane L), part a: Kick at 4x with ADAA drive and the Zap click, Hat designer with polyBLEP metal and 2x ADAA drive,
Vel to tone and Variation (round robin) on the four drum designers. python3 tools/ui-tests/taskSND_8.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(next((a for a in sys.argv[1:] if not a.startswith('--')), os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../index.html')), encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
JS = """async()=>{const sr=44100,out={};
const fp=x=>{let h=2166136261>>>0;const u=new Uint32Array(new Float32Array(x).buffer);for(let i=0;i<u.length;i++)h=(Math.imul(h^u[i],16777619))>>>0;return h};
const pk=x=>{let m=0;for(const v of x)m=Math.max(m,Math.abs(v));return m};
const rms=(x,a,b)=>{let s=0;a=Math.floor(a*sr);b=Math.min(x.length,Math.floor(b*sr));for(let i=a;i<b;i++)s+=x[i]*x[i];return Math.sqrt(s/Math.max(1,b-a))};
const hf=(x,a,b)=>{let s=0;a=Math.floor(a*sr);b=Math.min(x.length,Math.floor(b*sr));for(let i=a+1;i<b;i++){const d=x[i]-x[i-1];s+=d*d}return Math.sqrt(s/Math.max(1,b-a))};
const kb=(ov)=>kickRender({...kickParams('psyzap'),...ov},sr,0).getChannelData(0).slice();
const oldKick=(I,sr,tr)=>{tr=tr||0;const n=Math.ceil(I.len*sr)+8,d=new Float32Array(n),fE=hz(I.tune+tr),fS=Math.max(fE*1.02,I.start*Math.pow(2,tr/12)),lE=Math.log(fE),lS=Math.log(fS);
  const cp=1+I.bend/100*5,att=.0005,hold=I.len*(.04+.22*I.tail/100),tp=2.8-2.4*I.tail/100,fade=Math.min(.006,I.len*.05),TAU=2*Math.PI;let ph=0;
  for(let i=0;i<n;i++){const t=i/sr,x=Math.min(1,t/I.sweep),f=Math.exp(lE+(lS-lE)*Math.pow(1-x,cp));ph+=TAU*f/sr;if(ph>TAU)ph-=TAU;let a=t<att?t/att:1;const y=clamp((t-hold)/Math.max(1e-4,I.len-hold),0,1);a*=Math.pow(1-y,tp);if(t>I.len-fade)a*=Math.max(0,(I.len-t)/fade);d[i]=Math.sin(ph)*a}
  const g=1+I.drive/100*14,tg=Math.tanh(g);let pk=0;for(let i=0;i<n;i++){d[i]=Math.tanh(d[i]*g)/tg;pk=Math.max(pk,Math.abs(d[i]))}const nm=pk>0?.95/pk:1;for(let i=0;i<n;i++)d[i]*=nm;return d};
/* kick */
const k0=kb({});out.kfin=k0.every(Number.isFinite);out.kpk=pk(k0);out.kfp=fp(k0);out.kdet=fp(kb({}))===out.kfp;out.klen=k0.length;
const kd=kb({drive:100});out.kdFin=kd.every(Number.isFinite);out.kdPk=pk(kd);
const kd0=kb({drive:0});out.kd0Pk=pk(kd0);
out.kclick={};for(const t of ['tick','snap','knock','noise','zap','off']){const x=kb({ctype:t,drive:0,click:80});out.kclick[t]=[x.every(Number.isFinite),rms(x,0,.006),fp(x)]}
const nc=kb({ctype:'off',drive:0,click:80});out.kzapDiff=fp(kb({ctype:'zap',drive:0,click:80}))!==fp(nc);out.kzapHF=[hf(kb({ctype:'zap',drive:0,click:80}),0,.004),hf(nc,0,.004)];
/* aliasing: the old plain 1x tanh against ours, same settings, no click: energy of the first difference (grit) */
{const I={...kickParams('psyzap'),drive:100,click:0,ctype:'off',tune:40,start:900,len:.3};const o=oldKick(I,sr,0),nw=kickRender(I,sr,0).getChannelData(0);out.hfOld=hf(o,0,.3);out.hfNew=hf(nw,0,.3)}
/* hat */
const hzf=(ov)=>{const I={preset:'zhat',...PZPRE.hat.c909,...ov};return pzBuf(I,sr,0).slice()};
const h0=hzf({});out.hfin=h0.every(Number.isFinite);out.hpk=pk(h0);out.hfp=fp(h0);out.hdet=fp(hzf({}))===out.hfp;
const hd=hzf({drive:100,pitch:20,dec:.3});out.hdFin=hd.every(Number.isFinite);out.hdPk=pk(hd);
out.hdrive=[rms(hzf({drive:0}),0,.05),rms(hzf({drive:60}),0,.05)];
out.snFp=fp(pzBuf({preset:'zsnare',...PZPRE.snare.t909},sr,0));out.snFp1=fp(pzBuf({preset:'zsnare',...PZPRE.snare.t909},sr,1));
/* vel to tone + round robin through synth0 in an offline context */
const rd=async(ov,preset,notes)=>{const I={preset,...(PZPRE[{zhat:'hat',zsnare:'snare'}[preset]].c909||PZPRE.snare.t909),gain:.9,...ov};const oc=new OfflineAudioContext(2,sr*2,sr);for(const n of notes)synth0(oc,I,oc.destination,60,n[0],.1,n[1]);return (await oc.startRendering()).getChannelData(0).slice()};
const v0=await rd({vt:0},'zsnare',[[0,.25]]),v1=await rd({vt:100},'zsnare',[[0,.25]]),v2=await rd({vt:100},'zsnare',[[0,1]]),v3=await rd({vt:0},'zsnare',[[0,1]]);
out.vtSoft=[hf(v0,0,.2),hf(v1,0,.2)];out.vtLoud=[fp(v2)===fp(v3)];
const r0=await rd({rr:0},'zsnare',[[0,.8],[.5,.8],[1,.8],[1.5,.8]]),r1=await rd({rr:60},'zsnare',[[0,.8],[.5,.8],[1,.8],[1.5,.8]]),r1b=await rd({rr:60},'zsnare',[[0,.8],[.5,.8],[1,.8],[1.5,.8]]);
const seg=(x,i)=>fp(x.slice(Math.floor(sr*.5*i),Math.floor(sr*.5*i)+4000));
out.rr0=[0,1,2,3].map(i=>seg(r0,i));out.rr1=[0,1,2,3].map(i=>seg(r1,i));out.rrDet=fp(r1)===fp(r1b);
return out}"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"]); pg = b.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:200]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    pg.evaluate("c=>AudioLab.run(c)", "(" + JS + ")().then(r=>{window.__r=JSON.stringify(r)})"); pg.wait_for_function("()=>window.__r", timeout=180000)
    R = json.loads(pg.evaluate("()=>window.__r")); print(json.dumps(R)[:1500])
    ok(R['kfin'] and .9 < R['kpk'] <= 1.0, 'Kick: finite, body peak normalised to 0.95, overshoot rounded under 1.0', round(R['kpk'], 3))
    ok(R['kdet'], 'Kick: two renders of the same settings are identical')
    ok(R['kdFin'] and R['kdPk'] <= 1.0 and R['kd0Pk'] <= 1.0, 'Kick: drive 100 and 0 finite and bounded')
    ok(all(v[0] for v in R['kclick'].values()), 'Kick: every click type finite')
    ok(R['kzapHF'][0] > R['kzapHF'][1] * 1.5 and R['kzapDiff'], 'Kick: Zap adds a bright click in the first 4 ms', [round(x, 4) for x in R['kzapHF']])
    ok(R['hfNew'] < R['hfOld'], 'Kick: 4x ADAA drive has less high-frequency grit than the plain 1x tanh (%.4f vs %.4f)' % (R['hfNew'], R['hfOld']))
    ok(R['hfin'] and R['hdet'] and .9 < R['hpk'] < 1.0, 'Hat: finite, repeatable, normalised', round(R['hpk'], 3))
    ok(R['hdFin'] and R['hdPk'] < 1.0, 'Hat: drive 100 at pitch 20 finite and bounded')
    ok(R['hdrive'][1] > R['hdrive'][0] * .8, 'Hat: Drive keeps the level', [round(x, 4) for x in R['hdrive']])
    ok(R['snFp'] != R['snFp1'], 'Snare: noise seed 1 differs from seed 0')
    ok(R['vtSoft'][1] < R['vtSoft'][0] * .7, 'Vel to tone 100 %%: a soft hit is darker (%.4f vs %.4f)' % (R['vtSoft'][1], R['vtSoft'][0]))
    ok(R['vtLoud'][0], 'Vel to tone: a full-velocity hit is unchanged')
    ok(len(set(R['rr0'])) == 1, 'Variation 0: all four hits are identical')
    ok(len(set(R['rr1'])) >= 3 and all(R['rr1'][i] != R['rr1'][i+1] for i in range(3)), 'Variation 60 %%: hits differ and never repeat back to back')
    ok(R['rrDet'], 'Variation: two renders are identical (exports repeat)')
    print('fingerprints kick %s hat %s' % (R['kfp'], R['hfp']))
    PINS = {'kfp': 3114164852, 'hfp': 1985750137, 'snFp': 2935789549}  # snFp = the old snare, bit for bit (pzBuf with seed 0 unchanged)
    for k, v in PINS.items(): ok(R[k] == v, 'fingerprint pinned: ' + k, R[k])
    ok(errs == [], 'no page errors', errs[:2])
    b.close()
print('%d/%d' % (N[1], N[0])); sys.exit(0 if not FAIL else 1)
