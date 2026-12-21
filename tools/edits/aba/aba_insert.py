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
# pictures (Ilja 16 Dec: the About picture was blurry): About gets the 1920 x 1200 splash picture as WebP in its own text/plain script,
# the splash card's 960 px JPEG becomes a 1344 x 840 WebP (2x its 672 px width) at about the same size
import base64,io
from PIL import Image
src=Image.open(os.path.join(D,'../../../desktop/spl/splash.jpg')).convert('RGB')
def wb(size,q):
    b=io.BytesIO();src.resize((size[0],round(size[0]*src.size[1]/src.size[0])),Image.LANCZOS).save(b,'WEBP',quality=q,method=6);return base64.b64encode(b.getvalue()).decode()
t=re.sub(r'<script type="text/plain" id="abaImgData">.*?</script>\n','',t,flags=re.S)
a2='<script type="text/plain" id="ab2dData">'
assert t.count(a2)==1;t=t.replace(a2,'<script type="text/plain" id="abaImgData">'+wb((2400,0),82)+'</script>\n'+a2)
i=t.index('<style id="spwCss">');j=t.index('</style>',i)
seg=re.sub(r'url\(data:image/(jpeg|webp);base64,[^)]+\)','url(data:image/webp;base64,'+wb((1600,0),84)+')',t[i:j],count=1)
t=t[:i]+seg+t[j:]
open(P,'w',encoding='utf-8').write(t);print('ok')
