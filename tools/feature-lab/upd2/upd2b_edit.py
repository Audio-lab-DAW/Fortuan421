# task UPD2 b: inserts upd2b_block.js after the Newest-tile wrapper; sizes from the shell are optional (nu-check appSize).
s=open('index.html',encoding='utf-8').read()
a="try{const _upN=updPaint;updPaint=function(){const ret=_upN.apply(this,arguments);try{upnNewest()}catch(e){}return ret}}catch(e){console.error('Newest tile',e)}\n"
assert s.count(a)==1
s=s.replace(a,a+open('tools/feature-lab/upd2/upd2b_block.js',encoding='utf-8').read())
open('index.html','w',encoding='utf-8').write(s)
