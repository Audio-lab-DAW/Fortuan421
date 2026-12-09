import re
H=open('index.html',encoding='utf-8').read()
B=open('tools/edits/taskPHY3_3_block.js',encoding='utf-8').read()
if 'task PHY3 P3' in H: raise SystemExit('already')
M='/* ===== end task PHY3 P2 ===== */\n'
assert H.count(M)==1
# the instrument report length is per device (Resonant Matter 72, Filament 38)
old="const a=e.di[id];if(a&&typeof a.length==='number'&&a.length>=72){const o=a.length-72,s=PHYI.st.get(id)||{v:new Float32Array(72),seq:0,at:0};\n  for(let i=0;i<72;i++){"
assert old in H
new="const a=e.di[id],tt=S.tracks.find(x=>String(x.id)===id),rr=tt&&tt.inst&&PHY.reg[tt.inst.preset],N=rr&&rr.rep||72;if(a&&typeof a.length==='number'&&a.length>=N){const o=a.length-N,s=PHYI.st.get(id)||{v:new Float32Array(N),seq:0,at:0};\n  for(let i=0;i<N;i++){"
H=H.replace(old,new,1)
H=H.replace(M,M+B,1)
H=re.sub(r"const VERSION='0\.\d+'","const VERSION='0.942'",H,count=1)
open('index.html','w',encoding='utf-8').write(H)
ids=open('docs/ids-devices.txt',encoding='utf-8').read().splitlines()
ks='loss bright stiff nonlin symp strike pick hard bpres bspd noise pwid voices glide tune fine mix'.split()
body=sorted(set([l for l in ids if l and not l.startswith('#')]+['device.fila.'+k for k in ks]));hdr=[l for l in ids if l.startswith('#')]
open('docs/ids-devices.txt','w',encoding='utf-8').write('\n'.join(hdr+body)+'\n')
