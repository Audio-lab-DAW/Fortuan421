import json,sys
p='index.html';s=open(p).read()
if 'P1M (9 Dec 2026)' in s: print('already');sys.exit()
data=json.load(open('tools/edits/taskP1M_data.json'))
blk=open('tools/edits/taskP1M_block.js').read().replace('__P1M_DATA__',json.dumps(data,separators=(',',':')))
a='/* the Push 1 block on the page: the brightness sliders, grouped */'
assert s.count(a)==1
s=s.replace(a,blk+'\n'+a);open(p,'w').write(s);print('ok')
