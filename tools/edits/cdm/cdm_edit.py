# for: task CDM
"""Inserts tools/edits/cdm/cdm_block.js into index.html (before function normalize) and adds the items to the audio clip menu. Run from the repo root."""
import re,sys
s=open('index.html',encoding='utf-8').read()
if 'task CDM (13 Dec 2026)' in s: sys.exit('already applied')
blk=open('tools/edits/cdm/cdm_block.js',encoding='utf-8').read()
a="function normalize(c){const B=srcView(c)"
assert s.count(a)==1
s=s.replace(a,blk+a,1)
b="{label:'Slice…',sub:'to drum pads or the Sampler',dis:!BUFS.has(c.buf),act:()=>ftSlOpen(t,c)},"
assert s.count(b)==1
s=s.replace(b,b+"...cdmItems(t,c),",1)
css=".bnst{font-size:var(--fs2);color:#cfd3db}"
assert s.count(css)==1
s=s.replace(css,".cdmw{display:grid;gap:8px;padding:10px}.cdmw canvas{width:100%;height:78px;background:rgba(0,0,0,.25);border-radius:6px}.cdmi{font-size:var(--fs2);color:#cfd3db}.cdmb{display:flex;gap:8px;justify-content:flex-end}\n"+css,1)
open('index.html','w',encoding='utf-8').write(s)
