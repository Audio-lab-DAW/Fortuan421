#!/usr/bin/env python3
"""Task NUI9: write native/app/devices/catalog.json, the device catalog of the native app.

Loads index.html in headless Chrome (same set-up as parity_scan.py) and dumps, for every effect in FXDEF and every
instrument in PRESETS: name, group (FBG / IBG with colour), description, parameters [min, max, default, unit, log],
labels, which parameters are dials, tabs (when the page declares them) and presets (FXPRE and the instrument tables).
  AL_CHROME=/usr/bin/google-chrome python3 tools/native-ui/devices_dump.py [out.json]
"""
import json, os, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'native/app/devices/catalog.json')
S = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()

JS = r"""(()=>{
 const num=v=>typeof v==='number'&&isFinite(v);
 const spec=d=>Array.isArray(d)&&num(d[0])&&num(d[1])&&num(d[2])?[d[0],d[1],d[2],typeof d[3]==='string'?d[3]:'',d[4]?1:0]:null;
 const PLB={lo:'Low',mid:'Mid',hi:'High',up:'Upward',down:'Downward',out:'Output',lowcut:'Low cut',highcut:'High cut',predelay:'Pre-delay',freq:'Cutoff',q:'Resonance'};
 const DIALK=new Set(['tone','freq','q','damp','drive','wow','rate','width','shape','punch','sustain','ratio','attack','release','lo','mid','hi','out','makeup','vel','strum']);
 const grp=(G,k)=>{const g=(G||[]).find(g=>g[2]&&g[2].includes(k));return g?[g[0],g[1]]:['Other','#8a93a6']};
 const plain=v=>{try{return JSON.parse(JSON.stringify(v))}catch(e){return null}};
 const tabsOf=d=>d&&Array.isArray(d.tabs)&&Array.isArray(d.tabs[0]&&d.tabs[0][1])?d.tabs.map(t=>({name:String(t[0]),groups:(t[1]||[]).map(g=>g.map(String)),tip:String(t[2]||'')})):null;
 const secOf=d=>d&&Array.isArray(d.sec)?d.sec.map(x=>({name:String(x[0]),p:(x[1]||[]).map(String),sel:(x[2]||[]).map(String)})):null;
 const selOf=a=>Array.isArray(a)?a.filter(x=>Array.isArray(x)).map(x=>({k:String(x[0]),l:String(x[1]||x[0]),chk:x[3]==='chk'||x[2]===null,
   o:Array.isArray(x[2])?x[2].map(o=>Array.isArray(o)?[String(o[0]),String(o[1]??o[0])]:[String(o),String(o)]):[]})):[];
 const PR=(typeof PHY!=='undefined'&&PHY.reg)||{};
 const fx=[];
 for(const [k,d] of Object.entries(FXDEF)){if(!d)continue;
  const ps=[];for(const [pk,pd] of Object.entries(d.p||{})){const s=spec(pd);if(!s)continue;
   ps.push({k:pk,s,l:(d.lab&&d.lab[pk])||PLB[pk]||pk[0].toUpperCase()+pk.slice(1),dial:DIALK.has(pk)||!!(d.dial&&d.dial.includes(pk))})}
  const pre=[];const P=(typeof FXPRE!=='undefined'&&FXPRE[k])||{};
  for(const [pk,pv] of Object.entries(P)){if(Array.isArray(pv))pre.push({id:pk,name:String(pv[0]),v:plain(pv[1])||{}})}
  const g=grp(typeof FBG!=='undefined'?FBG:[],k);const R=PR[k];
  if(k==='eq'&&typeof EQPRE!=='undefined')for(const [pk,pv] of Object.entries(EQPRE)){try{pre.push({id:pk,name:String(pv[0]),v:{},bands:pv[1]().map(b=>[String(b[0]),+b[1],+b[2],+b[3]])})}catch(e){}}
  if(R&&Array.isArray(R.pre))for(const q of R.pre)if(q&&q.name)pre.push({id:String(q.id||q.name),name:String(q.name),v:plain(q.values)||{}});
  fx.push({type:k,kind:'fx',name:String(d.name||k),group:g[0],color:g[1],desc:String((typeof FXDESC!=='undefined'&&FXDESC[k])||d.desc||''),
   p:ps,tabs:tabsOf(R)||tabsOf(d),sec:secOf(R),sel:selOf((R&&R.sel)||(typeof FXSEL!=='undefined'&&FXSEL[k])),presets:pre,viz:!!d.viz,midi:g[0]==='MIDI'||!!d.midi})}
 const inst=[];
 for(const [k,d] of Object.entries(PRESETS)){if(!d)continue;const g=grp(typeof IBG!=='undefined'?IBG:[],k);
  const ps=[];const src=Object.assign({},typeof IPAR!=='undefined'?IPAR:{},d.par||{});
  for(const [pk,pd] of Object.entries(src)){const s=spec(pd);if(s)ps.push({k:pk,s,l:(typeof ILAB!=='undefined'&&ILAB[pk])||(typeof PLAB!=='undefined'&&PLAB[pk])||pk,dial:true})}
  const R=PR[k];
  // the instrument's own panel (instDevHtml): its knobs are registered in CT with their specs; read them back
  let probed=false,selP=[];try{const t=mkTrack('inst',k);CT.clear();const h=instDevHtml(t,()=>'');const got=[];
   for(const [id,c] of CT){if(!c.spec||!c.spec.v||/^fx:d:/.test(id))continue;const lo=+c.spec.v(0),hi=+c.spec.v(1),mid=+c.spec.v(.5),df=+c.spec.d;
    if(![lo,hi].every(isFinite))continue;const key=id.split(':').pop();if(got.some(g=>g.k===key))continue;
    const f=String(c.spec.f(isFinite(df)?df:lo)).replace(/\s+/g,' ').trim(),u=(f.match(/[^0-9.\-−+ ]+.*$/)||[''])[0].trim();
    got.push({k:key,s:[lo,hi,isFinite(df)?df:lo,u,Math.abs(mid-(lo+hi)/2)>Math.abs(hi-lo)*0.1?1:0],l:String(c.label||key),dial:true})}
   if(got.length>=3&&!(R&&R.p)){ps.length=0;ps.push(...got);probed=true}
   const dp=new DOMParser().parseFromString(h,'text/html');selP=[...dp.querySelectorAll('select')].map(s=>({k:String(s.dataset.s||s.dataset.x||s.getAttribute('aria-label')||''),l:String(s.getAttribute('aria-label')||s.dataset.s||''),chk:false,
     o:[...s.options].map(o=>[String(o.value),String(o.textContent)])})).filter(x=>x.k&&x.o.length>1&&x.k!=='browse')}catch(e){}
  if(!probed&&R&&R.p){ps.length=0;for(const [pk,pd] of Object.entries(R.p)){const s=spec(pd);if(s)ps.push({k:pk,s,l:(R.lab&&R.lab[pk])||pk,dial:true})}}
  const ipre=R&&Array.isArray(R.pre)?R.pre.filter(q=>q&&q.name).map(q=>({id:String(q.id||q.name),name:String(q.name),v:plain(q.values)||{}})):[];
  inst.push({type:k,kind:'inst',name:String(d.name||k),group:g[0],color:g[1],desc:String(d.desc||''),engine:String(d.type||d.syn||d.kind||''),
   p:ps,tabs:probed?null:tabsOf(R),sec:probed?null:secOf(R),sel:R&&R.sel&&!probed?selOf(R.sel):(probed?selP:[]),presets:ipre,viz:false,midi:false})}
 const tables={};for(const n of ['PRESETS_L','PHYPRESETS','MLTPRESETS','LATPRESETS','TPGPRESETS']){try{const v=eval(n);tables[n]=Array.isArray(v)?v.map(x=>String(x&&(x.name||x[0])||'')):Object.keys(v)}catch(e){}}
 return JSON.stringify({version:VERSION,fx,inst,tables})})()"""


def main():
    sys.path.insert(0, os.path.join(ROOT, 'tools/test-songs'))
    from playwright.sync_api import sync_playwright
    args = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
    init = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
    with sync_playwright() as p:
        b = p.chromium.launch(args=args, executable_path=os.environ.get('AL_CHROME') or None)
        pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
        pg.route('https://app.test/**', lambda r: r.fulfill(status=200, content_type='text/html', body=S) if r.request.url.endswith('.html') else r.fulfill(status=404, body=''))
        pg.add_init_script(init)
        pg.goto('https://app.test/index.html')
        pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=180000)
        pg.wait_for_timeout(3000)
        o = json.loads(pg.evaluate("c=>AudioLab.run(c)", JS))
        b.close()
    # instrument knobs read from their panels carry the shown unit; turn it back into the stored value's unit
    for d in o['inst']:
        for q in d['p']:
            u, hi = q['s'][3], q['s'][1]
            if 'Hz' in u and u != 'Hz':
                q['s'][3] = 'Hz'
            elif u == 'ms' and hi <= 30:
                q['s'][3] = 's'
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        json.dump(o, f, ensure_ascii=False, separators=(',', ':'), sort_keys=True)
    print(f"{OUT}: {len(o['fx'])} effects, {len(o['inst'])} instruments, page {o['version']}")


if __name__ == '__main__':
    main()
