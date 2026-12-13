# for: task WSE. Builds a copy of the page in /tmp/wset/site that exposes __E (eval) for the headless checks.
set -e; rm -rf /tmp/wset/site; mkdir -p /tmp/wset/site; cd "$(dirname "$0")/../../.."
cp -r index.html coi-serviceworker.js manifest.webmanifest themes /tmp/wset/site/ 2>/dev/null || true
python3 - <<'P'
p='/tmp/wset/site/index.html';s=open(p,encoding='utf-8').read()
assert 'window.UPD_HOOKS={' in s
s=s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(p,'w',encoding='utf-8').write(s)
P
