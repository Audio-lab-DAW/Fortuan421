#!/usr/bin/env python3
"""Task KRD (Ilja 16 Dec 2026): dial screens polish. Idempotent. python3 tools/edits/krd/krd_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
def rep(a, b, n=1):
    global s
    if b in s: return
    if s.count(a) != n: sys.exit('anchor count %d (want %d): %s' % (s.count(a), n, a[:90]))
    s = s.replace(a, b)
# 1. measure each dial's ink width + centre and its value text width (read in the loop that already reads the rings)
rep("if(t<u){const y0=k._krwY||0,m=(Y(t)+Y(u))/2-y0;ih=Math.max(ih,(Y(u)-Y(t))/s0);C.push([o,c0+(m-c0)/s0,c0])}}",
    "if(t<u){const y0=k._krwY||0,m=(Y(t)+Y(u))/2-y0;ih=Math.max(ih,(Y(u)-Y(t))/s0);C.push([o,c0+(m-c0)/s0,c0])}"
    "/* task KRD: ink width and centre (container pixels) and the figures' width, for a screen sized by its content */"
    "{let l=1e9,r=-1e9;for(const c of v.children){const q=c.getBoundingClientRect();if(q.width+q.height>0){l=Math.min(l,q.left);r=Math.max(r,q.right)}}"
    "const kl=k.getBoundingClientRect().left,rg=document.createRange();rg.selectNodeContents(op);const tr=rg.getBoundingClientRect();"
    "o.kw=l<r?{w:(r-l)/ks/s0,c:o.x+((l+r)/2-kl)/ks}:null;o.tw=tr.width/ks}}")
# 2. bigger dial (cap 1.3, less shrink)
rep("Math.min(one?1.17:1.1,(dh-pt-pb)/ih*(one?.9:1))", "Math.min(one?1.3:1.1,(dh-pt-pb)/ih*(one?.98:1))")
# 3. number and ticks 1.5 px higher (ticks ride on the number)
rep("vc-(f-gh/2)-1/* Ilja 02:27: a pixel higher, room for the ticks */", "vc-(f-gh/2)-2.5/* Ilja 02:27: a pixel higher, room for the ticks; Ilja 16 Dec: 1.5 px more (task KRD) */")
# 4. one screen per dial, as wide as its content, dial centred
rep("      return g});\n    plan.push({p,geo});",
    "      /* task KRD (Ilja 16 Dec): a screen per dial, as wide as what it shows (ring, figures, 52 px ticks) + 7 px each side, centred on the ring */\n"
    "      if(g.d&&R.m.every(o=>o.kw)){return R.m.map(o=>{const hw=Math.min(Math.max(o.kw.w*g.sc,o.tw,52)/2+7,o.kw.c,cw-o.kw.c,...R.m.filter(q=>q!==o).map(q=>Math.abs(q.kw.c-o.kw.c)/2-1)),w=Math.round(hw*2),x=Math.round(o.kw.c-w/2);return{...g,m:[o],x,w,dl:0}})}\n"
    "      return [g]}).flat();\n    plan.push({p,geo});")
rep("const geo=rows.map((R,ri)=>{", "const geo=rows.map((R,ri)=>{")
# sc must be visible at the return: expose it from the block
rep("if(C.length===R.m.length){g.d={y:+dt.toFixed(2)", "g.sc=sc;if(C.length===R.m.length){g.d={y:+dt.toFixed(2)")
# 5. light: value lamp always on a little, grows with the value; off device gives no light; dial lamp sits higher (more top, less bottom light)
rep("function krwMk(k,cls,row){let l=k.querySelector(':scope>i.'+cls);if(!l){l=document.createElement('i');l.className='krwLp '+cls;l.setAttribute('aria-hidden','true');k.append(l)}l._krwR=row;return l}",
    "function krwMk(k,cls,row){let l=k.querySelector(':scope>i.'+cls);if(!l){l=document.createElement('i');l.className='krwLp '+cls;l.setAttribute('aria-hidden','true');k.append(l)}l._krwR=row;if(cls==='krwLo'&&!l.dataset.lspLive)l.dataset.lspLive='krw'+(++KRW.n)/* task KRD: the figures' light follows the value */;return l}")
rep("krwBox(a,(W-d)/2,(t0+t1-d)/2,d,d)}", "krwBox(a,(W-d)/2,(t0+t1-d)/2-3,d,d)}/* task KRD: the dial sits high in its screen, its light favours the top wall */")
rep("krwBox(a,(W-q)/2,(t0+t1-q)/2,q,q)}", "krwBox(a,(W-q)/2,(t0+t1-q)/2-3,q,q)}")
rep("const s=k._krw==null?0:k._krw;if(k._krwS===s)return;k._krwS=s;",
    "const off=!!(k.closest&&k.closest('.dev.off')),s=off?0:(k._krw==null?0:k._krw);if(k._krwS===s&&k._krwOf===off)return;k._krwS=s;k._krwOf=off;")
rep("lay.style.setProperty('--lv-'+l.dataset.lspLive+'C','color-mix(in srgb,'+k._krwC+' '+Math.round(96*v*v)+'%,transparent)')}",
    "lay.style.setProperty('--lv-'+l.dataset.lspLive+'C','color-mix(in srgb,'+k._krwC+' '+Math.round(96*v*v)+'%,transparent)');\n"
    "  /* task KRD: the figures give a little light already (35 %), more as the value grows (100 % at full); none when the device is off */\n"
    "  const o=k.querySelector(':scope>i.krwLo');if(o&&o.dataset.lspLive)lay.style.setProperty('--lv-'+o.dataset.lspLive+'C',off?'transparent':'color-mix(in srgb,'+(o.style.background||'#fff')+' '+Math.round(35+65*v)+'%,transparent)')}\n"
    "function krwOffSync(d){try{for(const k of d.querySelectorAll('.kn'))if(k._krwC){k._krwS=-1;krwLv(k)}}catch(e){}}")
rep("d.classList.toggle('off',!f.on);try{cabSoon()}catch(e){}dirty=true}", "{d.classList.toggle('off',!f.on);if(window.krwOffSync)krwOffSync(d)}try{cabSoon()}catch(e){}dirty=true}")
open(P, 'w', encoding='utf8').write(s)
print('ok')
