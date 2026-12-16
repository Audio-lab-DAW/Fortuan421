"""task ABA: insert the new About window (CSS after #spwCss, JS block right after AB1's showSplash/hideSplash wrappers). Re-runnable: replaces its own earlier copy."""
import re,sys,os
P=sys.argv[1] if len(sys.argv)>1 else 'index.html'
D=os.path.dirname(os.path.abspath(__file__))
t=open(P,encoding='utf-8').read()
css='<style id="abaCss">'+''.join(l.strip() for l in open(os.path.join(D,'aba.css'),encoding='utf-8'))+'</style>'
js=open(os.path.join(D,'aba_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
t=re.sub(r'<style id="abaCss">.*?</style>','',t,flags=re.S)
t=re.sub(r'/\* ===== task ABA \(Ilja.*?/\* ===== end task ABA ===== \*/\n','',t,flags=re.S)
i=t.index('<style id="spwCss">');j=t.index('</style>',i)+8;t=t[:j]+css+t[j:]
# inside the same block scope as AB1's showSplash wrapper (showAbout and the menu call that inner binding, not window.showSplash)
a='{const _hs=hideSplash;hideSplash=function(){const a=AB1.state(),r=_hs.apply(this,arguments);if(a&&(!SPL||SPL.el!==a.el))AB1.stop();return r}}\n'
assert t.count(a)==1;t=t.replace(a,a+js)
open(P,'w',encoding='utf-8').write(t);print('ok')
