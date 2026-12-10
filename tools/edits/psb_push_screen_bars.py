#!/usr/bin/env python3
# for: task PSB (10 Dec 2026) - Push 1 screen: real bar glyphs instead of '#', everything inside its box,
# no doubled names, the exact parameter name right under each knob.
# Screen contract (Ableton's): line 1 = what each knob changes, line 2 = its value, line 3 = its bar,
# line 4 = where you are (track, device, bank / mode, tracks, lower row).
# Usage: python3 tools/edits/psb_push_screen_bars.py index.html
import sys

p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
if 'task PSB' in s:
    print('already applied'); sys.exit(0)

def rep(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        sys.exit('anchor found %d times (want %d): %s' % (n, count, old[:90]))
    s = s.replace(old, new)

# 1. the screen accepts the Push's own glyphs (codes 0-31 and 127); anything else still becomes '?'
rep(r"""function p1Line(d,i,txt){const s=String(txt||'').replace(/[^\x20-\x7E]/g,'?')""",
    r"""function p1Line(d,i,txt){const s=String(txt||'').replace(/[^\x00-\x7F]/g,'?')""")

# 2. 8 cells of 8 characters with a space between the two cells of a box (columns 0, 9, 17, 26, 34, 43, 51, 60),
#    plus glyphs, the value bar and a name shortener
rep(r"""p1Cell8=a=>a.map((x,i)=>String(x).slice(0,8).padEnd(i%2?9:8)).join('');""",
    r"""p1Cell8=a=>a.map((x,i)=>(i%2?' ':'')+String(x).slice(0,8).padEnd(8)).join('');
/* task PSB (10 Dec 2026): the Push 1's own glyphs (Ableton's codes: 5 full bar, 3 half bar, 6 empty bar, 127 the selection arrow),
   an 8-character value bar for one knob (16 steps; a bipolar value such as pan grows from the middle) and a name shortener */
const P1GL={sel:'\x7F',full:'\x05',half:'\x03',empty:'\x06'};
function p1Bar(n,bi){if(n==null||!isFinite(n))return'';n=clamp(n,0,1);const F=P1GL.full,E=P1GL.empty;
  if(!bi){const h=Math.round(n*16),f=h>>1;return(F.repeat(f)+(h&1?P1GL.half:'')).padEnd(8,E)}
  const k=Math.round(Math.abs(n-.5)*8);if(!k)return E.repeat(3)+P1GL.half+P1GL.half+E.repeat(3);
  const a=Array(8).fill(E);for(let j=0;j<k;j++)a[n>.5?4+j:3-j]=F;return a.join('')}
const p1BarOf=id=>{const C=CT.get(id);if(!C||!C.spec||!C.spec.n)return'';try{return p1Bar(C.spec.n(C.get()),!!C.spec.bi)}catch(e){return''}};
function p1Short(x,w){let t=String(x||'').trim();if(t.length<=w)return t;t=t.replace(/\s+(\S)/g,(m,c)=>c.toUpperCase());if(t.length<=w)return t;
  const a=[...t];for(let j=a.length-1;j>0&&a.length>w;j--)if(/[aeiou]/.test(a[j])&&/[a-zA-Z]/.test(a[j-1]))a.splice(j,1);return a.length<=w?a.join(''):t.slice(0,w)}
const p1Nm=(x,sel)=>sel?P1GL.sel+p1Short(x,7):p1Short(x,8);""")

# 3. device mode: names / values / bars / where you are (track, device, bank, key); no track-name row repeated
rep(r"""const row=p1bRow(d),t=curT(),nm=(x,m)=>(m&&x.id===selT?'>':'')+p1bA(x.name),o=p1S(),dt=p1bDT();""",
    r"""const row=p1bRow(d),t=curT(),nm=(x,m)=>p1Nm(p1bA(x.name),m&&x.id===selT),o=p1S(),dt=p1bDT();""")
rep(r"""p1Line(d,1,p1Cell(['Show the devices','panel in Fortuan 4:2:1','','']))}""",
    r"""p1Line(d,1,p1Cell(['Show the devices','panel in Fortuan 4:2:1','','']));p1Line(d,2,'')}""")
rep(r"""else{p1Line(d,0,p1Cell8(p1b8(P.ids.map(id=>p1bA(CT.get(id).label)))));p1Line(d,1,p1Cell8(p1b8(P.ids.map(id=>{const C=CT.get(id);return p1bA(C.spec.f(C.get()))}))))}""",
    r"""else{p1Line(d,0,p1Cell8(p1b8(P.ids.map(id=>p1Short(p1bA(CT.get(id).label),8)))));p1Line(d,1,p1Cell8(p1b8(P.ids.map(id=>{const C=CT.get(id);return p1bA(C.spec.f(C.get()))}))));p1Line(d,2,p1Cell8(p1b8(P.ids.map(p1BarOf))))}""")
rep(r"""    p1Line(d,2,p1Cell([t?p1bA(t.name):'No track',dv?""",
    r"""    p1Line(d,3,p1Cell([t?p1bA(t.name):'No track',dv?""")
rep("""
    p1Line(d,3,p1Cell8(p1b8(row.map(x=>nm(x,1)))));return}""", """return}""")

# 4. volume / pan: track names (the selected one marked) / values / bars / mode, tracks, lower row
rep(r"""  p1Line(d,0,p1Cell8(p1b8(row.map(x=>nm(x,0)))));
  p1Line(d,1,p1Cell8(p1b8(row.map(x=>{const C=CT.get((b.em==='vol'?'hd:':'hp:')+x.id);return C?p1bA(C.spec.f(C.get())):''}))));
  p1Line(d,2,p1Cell([b.em==='vol'?'Volume':'Pan','Tracks '+(b.tb+1)+'-'+(b.tb+row.length)+' of '+T.length,'Lower row: '+({arm:'Arm',mute:'Mute',solo:'Solo'})[b.lr],'Device: back']));
  p1Line(d,3,p1Cell8(p1b8(row.map(x=>nm(x,1)))))}""",
    r"""  p1Line(d,0,p1Cell8(p1b8(row.map(x=>nm(x,1)))));
  p1Line(d,1,p1Cell8(p1b8(row.map(x=>{const C=CT.get((b.em==='vol'?'hd:':'hp:')+x.id);return C?p1bA(C.spec.f(C.get())):''}))));
  p1Line(d,2,p1Cell8(p1b8(row.map(x=>p1BarOf((b.em==='vol'?'hd:':'hp:')+x.id)))));
  p1Line(d,3,p1Cell([b.em==='vol'?'Volume':'Pan','Tracks '+(b.tb+1)+'-'+(b.tb+row.length)+' of '+T.length,'Lower row: '+({arm:'Arm',mute:'Mute',solo:'Solo'})[b.lr],'Device: back']))}""")

# 5. Session: track names / values / bars / now, next, launch
rep(r"""  p1Line(d,0,p1Cell8(p1b8(row.map(x=>(x.id===selT?'>':'')+p1bA(x.name)))));""",
    r"""  p1Line(d,0,p1Cell8(p1b8(row.map(x=>p1Nm(p1bA(x.name),x.id===selT)))));""")
rep(r"""  p1Line(d,2,p1Cell([cur?'Now: '+p1bA(cur.name)""",
    r"""  p1Line(d,2,p1Cell8(p1b8(row.map(x=>p1BarOf(k+x.id)))));
  p1Line(d,3,p1Cell([cur?'Now: '+p1bA(cur.name)""")
rep(r"""
  p1Line(d,3,ss.length?p1Cell8(p1b8(ss.slice(so,so+8).map(s=>p1bA(s.name)))):p1Cell(['Add sections in','the ruler to','launch them here','']))}""",
    r"""}""")

# 6. touch read-out: only the touched knob's own cell changes (arrow + name, value, bar); tempo, position and master
#    stay inside one box (left box for tempo and position, right box for master)
rep(r"""return{name:nm,short:sh,val:p1bA(C.spec.f(C.get())),n}};""",
    r"""return{name:nm,short:sh,val:p1bA(C.spec.f(C.get())),n,bi:!!(C.spec&&C.spec.bi)}};""")
a = s.index('P1G.O=[0,8,17,25,34,42,51,59];')
b = s.index('{const _l=p1Line;p1Line=function(d,i,txt)', a)
s = s[:a] + r"""P1G.O=[0,9,17,26,34,43,51,60];P1G.W=[8,8,8,8,8,8,8,8];
function p1gTxt(d,k,i,txt){txt=String(txt||'').padEnd(68).slice(0,68);const put=(s,a,t)=>s.slice(0,a)+t+s.slice(a+t.length),box=(n,x)=>i>2?txt:put(txt,n*17,String(x).slice(0,16).padEnd(17));
  if(k==='tempo')return box(0,i===0?P1GL.sel+'Tempo':i===1?(+S.bpm).toFixed(2)+' BPM':'Turn: 1 BPM');
  if(k==='master'){const C=CT.get('ms');return box(3,i===0?P1GL.sel+'Master':i===1?(C?p1bA(C.spec.f(C.get())):''):C?p1BarOf('ms'):'')}
  if(k==='pos'){const G=d.p1g,q=G&&G.q;return box(0,i===0?P1GL.sel+'Position':i===1?p1gBB(play.on?curBeat():pos):q?'Jump to '+p1gBB(q.to):'Shift: bars')}
  const e=+k.slice(1),K=p1gKnob(d,e),o=P1G.O[e],c=x=>put(txt,o,String(x).slice(0,8).padEnd(8));
  if(i===0)return c(p1Short(K.short||K.name,8).toUpperCase());/* the touched knob's name in capitals */
  if(i===1)return c(K.val);
  if(i===2)return K.n==null?txt:c(p1Bar(K.n,K.bi));
  return txt}
""" + s[b:]

open(p, 'w', encoding='utf-8').write(s)
print('ok')
