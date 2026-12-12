# build a patched copy of the repo page in /tmp/wpt/site exposing __E
set -e
rm -rf /tmp/wpt/site; mkdir -p /tmp/wpt/site
cd /home/user/fortuan421
cp -r index.html coi-serviceworker.js manifest.webmanifest themes /tmp/wpt/site/ 2>/dev/null || true
python3 - <<'P'
p='/tmp/wpt/site/index.html';s=open(p,encoding='utf-8').read()
assert 'window.UPD_HOOKS={' in s
s=s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(p,'w',encoding='utf-8').write(s)
P
