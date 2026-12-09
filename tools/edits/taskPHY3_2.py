import json,re
H=open('index.html',encoding='utf-8').read()
B=open('tools/edits/taskPHY3_2_block.js',encoding='utf-8').read()
P=json.load(open('docs/physical-presets.json'))
if 'task PHY3 P2' in H: raise SystemExit('already')
H=re.sub(r'const PHYPRESETS=\{.*?\};\n','const PHYPRESETS='+json.dumps({k:P[k] for k in('prism','rmat','fila')},separators=(',',':')).replace('\\','\\\\')+';\n',H,count=1,flags=re.S)
M='/* ===== end task PHY3 P1 ===== */\n'
assert H.count(M)==1
H=H.replace(M,M+B,1)
H=re.sub(r"const VERSION='0\.\d+'","const VERSION='0.941'",H,count=1)
open('index.html','w',encoding='utf-8').write(H)
ids=open('docs/ids-devices.txt',encoding='utf-8').read().splitlines()
ks='shape modes size mat damp inh bloom mute bright free1 free2 free3 free4 free5 free6 free7 free8 exc hard bpres bspd noise strike pick pwid voices glide tune fine mode ksrc knote mix'.split()
new=['device.rmat.'+k for k in ks]+[]
body=sorted(set([l for l in ids if l and not l.startswith('#')]+new));hdr=[l for l in ids if l.startswith('#')]
open('docs/ids-devices.txt','w',encoding='utf-8').write('\n'.join(hdr+body)+'\n')
