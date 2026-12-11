import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,(s.count(a),a[:70]);s=s.replace(a,b)
rep("function asmXTile(o,len){","""/* the shape grid of the Automation editor (Ilja, 11 Dec): small square buttons with a label at the bottom, 7 more shapes (the Extra ones, drawn from their own points) */
const ASMLB={ramp_up:'Rise',ramp_down:'Fall',swell:'Swell',sine:'Sine',tri:'Triangle',square:'Gate',saw:'Saw',steps:'Steps',flat:'Flat',rand:'Random',pump:'Pump',bounce:'Bounce',pluck:'Pluck',heart:'Heartbeat',easeIn:'Ease in',easeOut:'Ease out',stairsU:'Stairs'};
const ASMGRID=[...ASMSH,...['pump','bounce','pluck','heart','easeIn','easeOut','stairsU'].map(q=>[q,ASMXD[q][0]])];
const asmGIcon=q=>ASMXD[q]?'M'+ASMXD[q][1].map(([t,v])=>(1+14*t).toFixed(1)+' '+(14.5-13*v).toFixed(1)).join('L'):q==='rand'?'M1 11C3 11 3 4 5 4s2 8 4 8 2-9 4-9 1 5 2 5':ESHG[q];
function asmXTile(o,len){""")
rep("${ASMSH.map(([q,n])=>{const on=W.ga&&o.shape===q;","${ASMGRID.map(([q,n])=>{const on=W.ga&&o.shape===q;")
rep("""<path d="${q==='rand'?'M1 11C3 11 3 4 5 4s2 8 4 8 2-9 4-9 1 5 2 5':ESHG[q]}" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg>${on&&W.gundo""","""<path d="${asmGIcon(q)}" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg><em>${ASMLB[q]||n}</em>${on&&W.gundo""")
rep("asmsh{display:grid!important;grid-template-columns:repeat(5,minmax(0,1fr))!important;gap:4px!important;width:100%}","asmsh{display:grid!important;grid-template-columns:repeat(9,minmax(0,1fr))!important;gap:3px!important;width:100%}")
rep("asmsh button{height:26px!important;min-height:0!important;padding:0!important;min-width:0}","asmsh button{height:auto!important;aspect-ratio:1/1;min-height:0!important;padding:0!important;min-width:0;display:block}")
rep("asmsh svg{width:18px;height:18px}","asmsh svg{width:16px;height:16px;position:absolute;left:50%;top:3px;margin-left:-8px}#asmWin .asmsh em{position:absolute;left:0;right:0;bottom:1px;font-size:6.5px;line-height:8px;font-style:normal;text-align:center;opacity:.75;overflow:hidden;white-space:nowrap;text-overflow:clip}")
rep("#asmWin .asmcv{touch-action:none;width:100%;height:58px","#asmWin .asmcv{touch-action:none;width:100%;height:96px")
open(p,'w').write(s)
