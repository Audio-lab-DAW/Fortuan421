# Task OPX: headless check (Heavy B1): graph syncs while the web engine rests beside a faked 421Thalamus, flush on wake, minimised syncs on a timer, hex badge lookup cost.
# python3 tools/perf/opx/opx_rest.py index.html
import sys,json
import os;sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','pfz'))
from pfz_h import *
from playwright.sync_api import sync_playwright
M="""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));const out={};
let n=0;const _g=syncGraph;syncGraph=function(){n++;return _g.apply(this,arguments)};
BGR_HOOKS.play(true,true);await w(3000);n=0;await w(5000);out.webPlay={sync:n,opx:OPX_HOOKS.n()};
/* fake 421Thalamus on */
pwOn=()=>true;NBE.on=NBE.ready=true;{const f=document.getElementById('fx');if(f)f.hidden=true}await w(2500);out.pwz={on:PWZ.on,why:pwcWhy()};n=0;await w(5000);out.rest={sync:n,opx:OPX_HOOKS.n(),pwz:PWZ.on};
n=0;pwWake('test');await w(300);out.wake={sync:n,opx:OPX_HOOKS.n()};
pwOn=()=>false;NBE.on=NBE.ready=false;await w(800);
/* minimised */
AOS.left=true;AOS.host={visible:false,minimized:true,focused:false};AOG.db=50;aoEval('host');await w(1500);n=0;const p0=JSON.stringify(PFZ_HOOKS.pumped());await w(5000);out.min={sync:n,opx:OPX_HOOKS.n(),pumpedBefore:p0,pumped:PFZ_HOOKS.pumped()};
AOS.host=null;AOS.left=false;aoEval('host');await w(500);
/* hx */
const T=(f)=>{const t=performance.now();for(let i=0;i<200;i++){LTHX.t=-1e9;f()}return (performance.now()-t)/200};
out.hxNew=T(ltHxCvs);UI.opxHx=false;out.hxOld=T(ltHxCvs);UI.opxHx=true;out.hxCount=[ltHxCvs().length,!!ltHxBub()];UI.opxHx=false;out.hxCountOld=[ltHxCvs().length,!!ltHxBub()];UI.opxHx=true;
out.els=document.getElementsByTagName('*').length;
BGR_HOOKS.play(false);__R(out)})().catch(e=>__R('ERR '+e+e.stack))"""
with sync_playwright() as pw:
    b,pg,errs=open_app(pw,sys.argv[1],size='heavy')
    r=run(pg,M)
    print(json.dumps(r,indent=1) if not isinstance(r,str) else r); print('errs',errs[:3]); b.close()
