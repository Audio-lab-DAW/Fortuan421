"""task PHYUI 2 (9 Dec 2026, Ilja 17:46): Resonant Matter and Filament parameters as titled boxes in a grid, split over
two tabs (Sound, Playing), small boxes stacked (Filament: Body under Sympathetic). Re-runnable on a fresh index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
if 'task PHYUI 2' in s: print('already');sys.exit()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:90]; s=s.replace(a,b)
i=s.index('function phiPanel(r,t,I){');j=s.index("\nconst PHYI={",i)
old=s[i:j]
ret=old[old.index("  return instShell("):]
ret=ret.replace('<div class="phibody spside">${body}${glob}</div>','<div class="phibody spside">${tabs}${pages}</div>')
new=r'''function phiPanel(r,t,I){/* task PHYUI 2: titled boxes in columns (a column can stack boxes), split over tabs */
  const vis=r.visI?r.visI(I):{},S=new Map(r.sec.map(x=>[x[0],x])),cur=Math.min((PHYI.tab.get(String(t.id))|0),r.tabs.length-1);
  const box=(n,ks,ss,one,title,extra)=>{const c=one||ks.length<=3?Math.max(1,ks.length):Math.ceil(ks.length/2);
    return`<section class="phis" data-ps="${esc(n)}"><span class="phih">${esc(title||n)}</span><div class="phir">${ks.length?`<div class="phik" style="--pc:${c}">${ks.map(k=>phiKn(r,I,k)).join('')}</div>`:''}${ss.length||extra?`<div class="phisw${one&&ss.length>1?' phiswh':''}">${ss.map(k=>phiSel(r,I,k)).join('')}${extra||''}</div>`:''}</div></section>`};
  const rb=`<button class="smtg" data-phb="render" title="${esc('Render: 421Thalamus plays middle C once and puts the sound on a new audio track right under this one. Needs 421Thalamus.')}">Render</button>`;
  const one=(n,st)=>{if(n==='glob')return box('glob',['mix'],['mode'],st,'Output',rb);const x=S.get(n);if(!x||vis[n])return'';return box(x[0],x[1],x[2],st)};
  const tabs=`<div class="phitabs" role="tablist">${r.tabs.map((tb,k)=>`<button role="tab" data-phtab="${k}" class="${k===cur?'on':''}" aria-selected="${k===cur}" title="${esc(tb[2]||'')}">${esc(tb[0])}</button>`).join('')}</div>`;
  const pages=`<div class="phipgs">${r.tabs.map((tb,k)=>`<div class="phipg${k===cur?' on':''}" data-phpg="${k}">${tb[1].map(col=>{const ok=col.filter(n=>n==='glob'||(S.has(n)&&!vis[n]));if(!ok.length)return'';return`<div class="phicol">${ok.map(n=>one(n,ok.length>1)).join('')}</div>`}).join('')}</div>`).join('')}</div>`;
'''+ret
s=s[:i]+new+s[j:]
rep("const PHYI={st:new Map(),","const PHYI={tab:new Map(),st:new Map(),")
# tab switching: only classes change (every page shares one grid cell, so the device keeps its width)
HOOK="/* ---------- Resonant Matter ---------- */"
rep(HOOK,"""/* task PHYUI 2: tab clicks on the physical panels */
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.phid [data-phtab]');if(!b)return;const t=curT();if(!t)return;const k=+b.dataset.phtab;PHYI.tab.set(String(t.id),k);
  const D=b.closest('.phid');for(const x of D.querySelectorAll('[data-phtab]')){const on=+x.dataset.phtab===k;x.classList.toggle('on',on);x.setAttribute('aria-selected',on)}for(const x of D.querySelectorAll('[data-phpg]'))x.classList.toggle('on',+x.dataset.phpg===k)});
"""+HOOK)
# the tabs of each device
rep("fold0:['Ratios','Voice','Effect pitch'],tip:Object.assign({},PHYK.tip,PHYMT)",
    "tabs:[['Sound',[['Body'],['Ring','Touch'],['Ratios']],'What it is and how it rings'],['Playing',[['Exciter','Where'],['Voice','glob'],['Effect pitch']],'How it is played, the voices and the output']],fold0:['Ratios','Voice','Effect pitch'],tip:Object.assign({},PHYK.tip,PHYMT)")
rep("fold0:['Twang','Voice','Effect pitch'],tip:Object.assign({},PHYK.tip,PHYFT",
    "tabs:[['Sound',[['String','Twang'],['Sympathetic','Body']],'The string or tube, its twang, the sympathetic strings and the body'],['Playing',[['Exciter','Where'],['Voice','glob'],['Effect pitch']],'How it is played, the voices and the output']],fold0:['Twang','Voice','Effect pitch'],tip:Object.assign({},PHYK.tip,PHYFT")
CSS="""
/* task PHYUI 2: boxes, columns, tabs */
#fxin .dfs .phid .phibody.spside,#fxin .phid .phibody.spside{flex-direction:column;gap:4px;align-items:stretch}
.phid .phitabs{display:flex;gap:2px;flex:none}
.phid .phitabs>button{height:20px;min-height:20px;padding:0 12px;margin:0;font-size:10.5px;font-weight:600;letter-spacing:.04em;border-radius:6px;background:transparent;border:1px solid color-mix(in srgb,currentColor 16%,transparent);color:color-mix(in srgb,currentColor 66%,transparent)}
.phid .phitabs>button.on{background:color-mix(in srgb,#c9b27c 18%,transparent);border-color:color-mix(in srgb,#c9b27c 60%,transparent);color:#e6d3a3}
.phid .phipgs{display:grid;flex:1;min-height:0}
.phid .phipg{grid-area:1/1;display:flex;flex-direction:row;gap:6px;align-items:flex-start;visibility:hidden;pointer-events:none}
.phid .phipg.on{visibility:visible;pointer-events:auto}
.phid .phicol{display:flex;flex-direction:column;gap:6px}
.phid .phibody .phis{flex:none;display:flex;flex-direction:column;padding:3px 8px 4px;border-radius:7px;box-shadow:none!important;border:1px solid color-mix(in srgb,currentColor 13%,transparent);background:color-mix(in srgb,currentColor 3%,transparent)}
.phid .phibody .phis:first-child{padding-left:8px}
.phid .phibody .phih{height:15px;font-size:9.5px}
.phid .phir{display:flex;flex-direction:row;gap:10px;align-items:flex-start}
#fxin .phid .phik{display:grid;grid-template-columns:repeat(var(--pc,3),max-content);grid-template-rows:none;grid-auto-flow:row;gap:2px 12px}
.phid .phisw{grid-row:auto;display:flex;flex-direction:column;gap:3px;width:108px;padding-top:1px}
.phid .phisw.phiswh{flex-direction:row;width:auto;gap:8px}.phid .phisw.phiswh>.phisel{width:100px}"""
anchor=".phid .phisw>button{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}"
rep(anchor,anchor+CSS)
open(p,'w',encoding='utf-8').write(s);print('ok')
