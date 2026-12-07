#!/usr/bin/env python3
# for: v0.904 (task SND-10; API 7 Dec: no index.html commit names SND-10, so the gate skipped this test)
"""Task SND-10 (lane L): full-band Wavetable tables and cubic table reads (Wavetable, Venom). python3 tools/ui-tests/taskSND_10.py [index.html] [old.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
A = [a for a in sys.argv[1:] if not a.startswith('--')]
NEW = A[0] if A else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../index.html'); OLD = A[1] if len(A) > 1 and os.path.isfile(A[1]) else None  # (API 7 Dec) the gate passes its out dir second
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
JS = """async()=>{const sr=44100,out={};
const rendV=async(ov,note,len)=>{const I={preset:'venom',...vnParams({}),...ov};const oc=new OfflineAudioContext(2,Math.round(sr*len),sr);await wlLoad(oc);PVCH=null;vnPlay(oc,I,oc.destination,note,0,len-.3,.9);const r=await oc.startRendering();return r.getChannelData(0)};
const rendW=async(ov,note,len)=>{const I={...PRESETS.wtab,...ov,preset:'wtab'};const oc=new OfflineAudioContext(2,Math.round(sr*len),sr);await wlLoad(oc);const ch={triv:true,dest:oc.destination,in:oc.destination,end:len};PVCH=ch;synth0(oc,I,oc.destination,note,0,len-.3,.9);const r=await oc.startRendering();PVCH=null;return r.getChannelData(0)};
const db=x=>20*Math.log10(Math.max(1e-9,x));
const fp=x=>{let h=2166136261>>>0;const u=new Uint32Array(new Float32Array(x).buffer);for(let i=0;i<u.length;i++)h=(Math.imul(h^u[i],16777619))>>>0;return h};
const rms=(x,a,b)=>{let s=0;a=Math.floor(a*sr);b=Math.floor(b*sr);for(let i=a;i<b;i++)s+=x[i]*x[i];return Math.sqrt(s/(b-a))};
/* power (dB) of one harmonic n of f0, and the mean power halfway between harmonics (what interpolation images look like) */
const dft=(x,fr)=>{const N=44100,a=Math.floor(.3*sr),o=2*Math.PI*fr/sr;let re=0,im=0;for(let i=0;i<N;i++){const w=.5-.5*Math.cos(2*Math.PI*i/N);re+=x[a+i]*w*Math.cos(o*i);im-=x[a+i]*w*Math.sin(o*i)}return re*re+im*im};
const spec=(x,f0)=>{const p1=dft(x,f0),nyq=sr/2*.9;let s=0,c=0;for(let n=8;n*f0<nyq&&c<40;n+=Math.max(1,Math.floor(nyq/f0/40))){s+=dft(x,(n+.5)*f0);c++}return{h100:f0*100<nyq?db(Math.sqrt(dft(x,f0*100)/p1)):-300,nh:db(Math.sqrt(s/c/p1))}};
const base={aw:0,ap:0,aun:1,bl:0,al:.8,fo:0,dt:0,s1:1,a1:.003,fc:20000,fr:0,vol:.5,cm:0,mono:0};
/* Venom: a bright table at a low note and at a high note, cubic against linear */
const v1=await rendV({...base,aw:9,ap:.6},36,1.3),v2=await rendV({...base,aw:4,ap:.5},84,1.3);
out.vn={fin:v1.every(Number.isFinite)&&v2.every(Number.isFinite),low:spec(v1,65.406),high:spec(v2,1046.5),rms:db(rms(v1,.3,1)),fp:fp(v1)};
/* Wavetable: the Basic table (saw frame) low and high; Growl */
const W={};for(const[nm,wt,pos,nt] of[['saw_a1','basic',.85,33],['saw_c4','basic',.85,60],['saw_c7','basic',.85,96],['digital','digital',.5,36]]){const x=await rendW({wt,pos,uni:1,cut:18000,res:.1,lamt:0,penv:0,sub:0,noise:0,a:.003,s:1,gain:.5},nt,1.3);W[nm]={fin:x.every(Number.isFinite),rms:db(rms(x,.3,1)),s:spec(x,440*Math.pow(2,(nt-69)/12)),fp:fp(x)}}
out.wt=W;
/* the read itself: table 9 (Saw Stack), frame 6, mip 2 (256 harmonics, a note near 80 Hz), against the exact band-limited value (a sum over its own spectrum) at 48 positions */
{const T=vnTab(9),TS=2048,TW=TS+1,o=(6*8+2)*TW,x=new Float64Array(TS);for(let i=0;i<TS;i++)x[i]=T[o+i];const re=new Float64Array(1025),im=new Float64Array(1025);for(let k=0;k<=1024;k++){let a=0,b=0;for(let i=0;i<TS;i++){const w=2*Math.PI*k*i/TS;a+=x[i]*Math.cos(w);b-=x[i]*Math.sin(w)}re[k]=a/TS;im[k]=b/TS}
 const ex=t=>{let v=re[0];for(let k=1;k<1024;k++){const w=2*Math.PI*k*t/TS;v+=2*(re[k]*Math.cos(w)-im[k]*Math.sin(w))}return v};
 let el=0,ec=0;for(let j=0;j<48;j++){const t=Math.floor(j*42.5)+((j*.37)%1),i=Math.floor(t),fx=t-i,a=x[(i+2047)&2047],b=x[i],c=x[(i+1)&2047],d=x[(i+2)&2047],lin=b+(c-b)*fx,cub=b+.5*fx*(c-a+fx*(2*a-5*b+4*c-d+fx*(3*(b-c)+d-a))),e=ex(t);el+=(lin-e)*(lin-e);ec+=(cub-e)*(cub-e)}out.rd={lin:db(Math.sqrt(el/48)),cub:db(Math.sqrt(ec/48))}}
return out}"""
def run(path):
    SRC = open(path, encoding='utf-8').read()
    with sync_playwright() as p:
        b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"]); pg = b.new_page(); errs = []
        pg.on('pageerror', lambda e: errs.append(str(e)[:200]))
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
        pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))")
        pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
        pg.evaluate("c=>AudioLab.run(c)", "(" + JS + ")().then(r=>{window.__r=JSON.stringify(r)}).catch(e=>{window.__r=JSON.stringify({err:String(e)})})"); pg.wait_for_function("()=>window.__r", timeout=300000)
        R = json.loads(pg.evaluate("()=>window.__r")); b.close(); return R, errs
R, errs = run(NEW); print(json.dumps(R)[:2500])
ok('err' not in R, 'ran', R.get('err', ''))
if 'err' not in R:
    ok(R['vn']['fin'] and all(R['wt'][k]['fin'] for k in R['wt']), 'Venom and Wavetable render finite')
    ok(all(-40 < R['wt'][k]['rms'] < 0 for k in R['wt']), 'Wavetable levels sane', str({k: round(R['wt'][k]['rms'], 1) for k in R['wt']}))
    ok(R['rd']['cub'] < R['rd']['lin'] - 12, 'Venom table read: the cubic error is at least 12 dB under the linear one', '%.1f vs %.1f dB' % (R['rd']['cub'], R['rd']['lin']))
    if OLD:
        O, _ = run(OLD); print('old', json.dumps(O)[:1500])
        ok(R['wt']['saw_a1']['s']['h100'] > O['wt']['saw_a1']['s']['h100'] + 40, 'Wavetable low note (A1): harmonic 100 is there now (the old table stopped at 63)', '%.1f vs %.1f dB' % (R['wt']['saw_a1']['s']['h100'], O['wt']['saw_a1']['s']['h100']))
        ok(abs(R['wt']['saw_c4']['rms'] - O['wt']['saw_c4']['rms']) < 1.5, 'Wavetable middle note level within 1.5 dB', '%.2f vs %.2f dB' % (R['wt']['saw_c4']['rms'], O['wt']['saw_c4']['rms']))
        ok(R['wt']['saw_c7']['s']['nh'] <= O['wt']['saw_c7']['s']['nh'] + 3, 'Wavetable high note (C7): in-between energy no worse than before', '%.1f vs %.1f dB' % (R['wt']['saw_c7']['s']['nh'], O['wt']['saw_c7']['s']['nh']))
        ok(R['vn']['fp'] != O['vn']['fp'], 'Venom now reads with the cubic (the render changed)')
        ok(R['vn']['high']['nh'] < O['vn']['high']['nh'] + 1, 'Venom high note: not worse', '%.1f vs %.1f dB' % (R['vn']['high']['nh'], O['vn']['high']['nh']))
        ok(abs(R['vn']['rms'] - O['vn']['rms']) < 1, 'Venom level unchanged within 1 dB', '%.2f vs %.2f' % (R['vn']['rms'], O['vn']['rms']))
ok(not errs, 'no page errors', str(errs[:2]))
print('%d/%d' % (N[1], N[0])); sys.exit(0 if not FAIL else 1)
