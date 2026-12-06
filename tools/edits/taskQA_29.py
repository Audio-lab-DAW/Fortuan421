# task QA 29: PW 4b's paTick wrapper keeps the wrapped function reachable (__ltp), so the PM1 check 'paTick reads through pmScan' holds
import sys; p=sys.argv[1] if len(sys.argv)>1 else 'index.html'; s=open(p).read()
a="{const _pt=paTick;paTick=function(){const r=_pt.apply(this,arguments);if(PWAU.stale&&!pwauOn())pwauFlush();return r}}"
if 'task QA 29 (lane PW)' not in s:
    assert s.count(a)==1; s=s.replace(a,a[:-1]+";/* task QA 29 (lane PW): the wrapped paTick stays reachable, like ltpW's __ltp */paTick.__ltp=_pt.__ltp||_pt}"); open(p,'w').write(s)
# NP 21's display wrappers (xtuDraw, xsiDraw) keep the wrapped drawer reachable too (XT_EX6, XT_EX10 read it)
a="  try{for(const k in VIZX)if(VIZX[k]===_d)VIZX[k]=nd}catch(e){}xtuDraw=nd}"
b="return _d.apply(this,arguments)}}\n"
if 'task QA 29 (lane V)' not in s:
    assert s.count(a)==1; s=s.replace(a,a[:-1]+";/* task QA 29 (lane V): the wrapped drawer stays reachable */nd.__ltp=_d.__ltp||_d}")
    i=s.index("{const _d=xsiDraw;xsiDraw=function(g,w,h,I){"); j=s.index(b,i)+len(b)-2
    s=s[:j]+";/* task QA 29 (lane V) */xsiDraw.__ltp=_d.__ltp||_d"+s[j:]; open(p,'w').write(s)
