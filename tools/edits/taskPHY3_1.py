import json,re
H=open('index.html',encoding='utf-8').read()
B=open('tools/edits/taskPHY3_1_block.js',encoding='utf-8').read()
P=json.load(open('docs/physical-presets.json'))
pre='const PHYPRESETS='+json.dumps({'prism':P['prism']},separators=(',',':'))+';\n'
B=B.replace('const PHY={reg',pre+'const PHY={reg',1)
if 'task PHY3 P1' in H: raise SystemExit('already')
M='/* ===== end task BH4 P5 ===== */\n'
assert H.count(M)==1
H=H.replace(M,M+B,1)
H=H.replace("const VERSION='0.939'","const VERSION='0.940'",1)
open('index.html','w',encoding='utf-8').write(H)
ids=open('docs/ids-devices.txt',encoding='utf-8').read().splitlines()
new=['device.prism.'+k for k in 'amt pitch spread fb tone sdepth xlo xhi trans mix dir sync band'.split()]
hdr=[l for l in ids if l.startswith('#')];body=sorted(set([l for l in ids if l and not l.startswith('#')]+new))
open('docs/ids-devices.txt','w',encoding='utf-8').write('\n'.join(hdr+body)+'\n')
