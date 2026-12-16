# for: task WGM - insert tools/edits/wgm/wgm_block.js before task DCR (after every warp block, so its wrappers are the outermost)
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
b=open(os.path.join(os.path.dirname(__file__),'wgm_block.js'),encoding='utf-8').read()
if '===== task WGM' in s:
  a=s.index('/* ===== task WGM');z=s.index('/* ===== end task WGM ===== */')+len('/* ===== end task WGM ===== */\n');s=s[:a]+s[z:]
k='/* task DCR (13 Dec 2026, Ilja)';assert s.count(k)==1;s=s.replace(k,b+k,1);open(p,'w',encoding='utf-8').write(s);print('ok')
