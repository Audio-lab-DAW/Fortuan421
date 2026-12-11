# task MSQ 9 (Ilja, 11 Dec 2026, 17:13): the Mixer's scrolling waves lost more than half their rows (dotted) while moving around and
# sometimes when still: the rows were taken once per drawing frame, so any late or skipped frame lost that moment. Now one shared recorder
# takes every meter line of 421Thalamus (about 60 a second, already arriving for the meters) into a small ring per channel (two lines = one
# row, about 30 rows a second, each the louder of the two). The drawing only appends what was recorded since it last drew, so a late frame
# draws several rows at once and nothing is lost. No new timer or loop: it rides on nbMIn. Without the native engine the old per-frame rows
# (with MSQ 7's dotted gaps) stay, now only after a really late frame (2.5x the usual).
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 9' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("let pcuO=0;if(pcuT){","let pcuO=0,msqK=-1;if(pcuT){")
rep("}else{const n3=performance.now();let k=1;if(H0.pt){",
    "}else if((msqK=msqWvTake(H0,isM?'master':id))>=0){/* task MSQ 9: rows recorded from the engine's meter lines */if(msqK===0&&H0.pt)pcuO=Math.min(1,(performance.now()-H0.pt)/(H0.pd||33))*H/Math.min(200,Math.floor(H/1.5))}else{const n3=performance.now();let k=1;if(H0.pt){")
rep("k=UI.msqWv===false||d3<pd*1.8?1:","k=UI.msqWv===false||d3<pd*2.5?1:")
A="/* ===== end of task MSQ ===== */"
rep(A,r"""/* ===== task MSQ 9: one shared recorder of wave rows from 421Thalamus' meter lines ===== */
const MSQW={m:new Map(),div:2};
function msqWvRec(){const now=performance.now(),add=(id,v)=>{if(!v)return;let R=MSQW.m.get(id);if(!R){R={l:new Float32Array(256),r:new Float32Array(256),w:0,al:0,ar:0,c:0,at:0};MSQW.m.set(id,R)}
    const a=+v[0]||0,b=+v[1]||0;if(a>R.al)R.al=a;if(b>R.ar)R.ar=b;R.at=now;if(++R.c>=MSQW.div){const q=R.w&255;R.l[q]=R.al;R.r[q]=R.ar;R.w++;R.al=R.ar=R.c=0}};
  const ids=NBM.ids;for(let i=0;i<ids.length;i++)add(ids[i],NBM.t.get(ids[i]));add('master',NBM.m)}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.t&&NBM.playing&&UI.msqNw!==false)msqWvRec()}catch(x){}return r}}
/* append the rows recorded since this picture last drew: -1 = no fresh engine rows (old per-frame way), else how many were added */
function msqWvTake(H0,id){if(UI.msqNw===false||typeof nbMLive!=='function'||!nbMLive())return -1;const R=MSQW.m.get(id),now=performance.now();if(!R||now-R.at>400)return -1;
  if(H0.rc==null||R.w-H0.rc>200||R.w<H0.rc)H0.rc=Math.max(0,R.w-1);const k=R.w-H0.rc;if(k<=0)return 0;
  for(let q=0;q<k;q++){const s0=(H0.rc+q)&255,i0=H0.i;H0.i=(H0.i+1)%200;H0.l[H0.i]=R.l[s0];H0.r[H0.i]=R.r[s0];if(H0.m)H0.m[H0.i]=0;if(q<k-1){if(H0.h)H0.h[H0.i]=0;if(H0.bc){H0.bc[H0.i*3]=H0.bc[i0*3];H0.bc[H0.i*3+1]=H0.bc[i0*3+1];H0.bc[H0.i*3+2]=H0.bc[i0*3+2]}}}
  H0.rc=R.w;if(H0.pt){const d=(now-H0.pt)/k;if(d<120)H0.pd=(H0.pd||d)*.9+d*.1}H0.pt=now;return k}
/* ===== end of task MSQ 9 ===== */
"""+A)
open(p,'w',encoding='utf-8').write(s);print('ok')
