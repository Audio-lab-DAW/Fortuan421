#!/usr/bin/env python3
"""Task NUI stage 0: inventory of everything the Electron app does, for the native C++ app's parity list.

   python3 tools/native-ui/parity_scan.py [--runtime] [--out docs/native-ui/scan.json]

Static part (always): index.html, desktop/, native/ are read as text:
  switches (UI.x checked against false), windows/pop-ups (ids), menus (labels per openMenu caller), controller profiles,
  preset tables, feature list (AHF), desktop shell (ipc channels, native menu bar, modules), 421Thalamus commands,
  device control ids (docs/ids-devices.txt), commands (docs/commands.md).
Runtime part (--runtime, needs python playwright + Chrome, AL_CHROME=/usr/bin/google-chrome): boots the page headless and
  reads the commands registry with keys (xtCommands), FXDEF devices, PRESETS instruments and groups, preset table sizes,
  every Settings tab / sub-page with its rows, and which UI keys each Settings switch flips.
The result is input for tools/native-ui/parity_build.py, which writes docs/native-ui/parity.md and parity.json."""
# for: task NUI0
import sys, os, re, json, glob
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
A = sys.argv[1:]
OUT = A[A.index('--out') + 1] if '--out' in A else os.path.join(ROOT, 'docs/native-ui/scan.json')
RUNTIME = '--runtime' in A
S = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()


def rd(p):
    return open(os.path.join(ROOT, p), encoding='utf-8', errors='ignore').read()


def one_line(t, n=220):
    t = re.sub(r'\s+', ' ', t).strip()
    return t if len(t) <= n else t[:n - 1].rstrip() + '…'


# ---------- task blocks: the nearest "task XYZ" before a position names the owner ----------
TASKS = [(m.start(), m.group(1)) for m in re.finditer(r'\btask ([A-Z][A-Z0-9]{1,5}(?:-[A-Z0-9]{1,6})?)\b', S)]


def task_at(pos):
    lo, hi, r = 0, len(TASKS) - 1, ''
    while lo <= hi:
        mid = (lo + hi) // 2
        if TASKS[mid][0] <= pos:
            r = TASKS[mid][1]; lo = mid + 1
        else:
            hi = mid - 1
    return r


FN_RE = re.compile(r'\bfunction\s+([A-Za-z_$][\w$]*)\s*\(|\b(?:const|let)\s+([A-Za-z_$][\w$]*)\s*=\s*(?:\([^)]*\)|[A-Za-z_$][\w$]*)\s*=>')
FN_POS = [(m.start(), m.group(1) or m.group(2)) for m in FN_RE.finditer(S)]


def fn_at(pos):
    lo, hi, r = 0, len(FN_POS) - 1, ('', 0)
    while lo <= hi:
        mid = (lo + hi) // 2
        if FN_POS[mid][0] <= pos:
            r = FN_POS[mid]; lo = mid + 1
        else:
            hi = mid - 1
    return r


# ---------- switches ----------
def switches():
    chk = {}
    for m in re.finditer(r'UI\.([A-Za-z0-9_]+)\s*(===|!==|==|!=)\s*false', S):
        chk.setdefault(m.group(1), []).append(m.start())
    dflt = {}
    for m in re.finditer(r'(?<![=!<>])\bUI\.([A-Za-z0-9_]+)\s*=\s*false\b', S):
        dflt.setdefault(m.group(1), []).append(m.start())
    asg = {}
    for m in re.finditer(r'\bUI\.([A-Za-z0-9_]+)\s*=(?!=)', S):
        asg.setdefault(m.group(1), []).append(m.start())
    res = []
    for n in sorted(set(chk) | set(dflt), key=str.lower):
        pos = (chk.get(n) or dflt.get(n))[0]
        # the comment that explains the switch: text around "UI.n=false" (or "UI.n===false") inside a comment
        why = ''
        for m in re.finditer(r'UI\.' + re.escape(n) + r'\s*={1,3}\s*false', S):
            a = S.rfind('/*', 0, m.start()); z = S.rfind('*/', 0, m.start())
            line_a = S.rfind('\n', 0, m.start())
            if (a > z and m.start() - a < 6000) or S.rfind('//', line_a, m.start()) > line_a:
                st = max(S.rfind('. ', m.start() - 400, m.start()), S.rfind('\n', m.start() - 400, m.start()), S.rfind('/*', m.start() - 400, m.start()), S.rfind(';', m.start() - 400, m.start()))
                en = [x for x in (S.find('. ', m.end()), S.find('\n', m.end()), S.find('*/', m.end())) if x > 0]
                why = one_line(S[st + 1 if st >= 0 else m.start():min(en) + 1 if en else m.end() + 200].lstrip('*/ ;'), 260)
                pos = m.start()
                break
        kind = 'only-read'
        if n in asg:
            ctxs = ' '.join(S[max(0, p - 30):p + 120] for p in asg[n][:20])
            kind = 'flipped-in-app' if re.search(r'saveUI|toggle|Toggle|\.checked|=!|===false;|toast\(', ctxs) else 'set-in-code'
        res.append({'name': n, 'checks': len(chk.get(n, [])), 'task': task_at(pos), 'fn': fn_at((chk.get(n) or dflt.get(n))[0])[1], 'why': why, 'kind': kind,
                    'off_by_default': n in dflt and not chk.get(n)})
    return res


# ---------- windows / pop-ups ----------
WIN_RE = re.compile(r'(Pop|Win|Sheet|Dlg|Dialog|Modal|Drawer|Panel|Window|Wiz|Card|Menu|Overlay|Ovl)$')


def windows():
    """floating windows (fwin engine), dialogs / sheets / modals, named pop-ups, and fixed-position overlays from the CSS"""
    W = {}

    def add(i, p, src, title=''):
        r = W.setdefault(i, {'id': i, 'task': task_at(p), 'src': [], 'title': ''})
        if src not in r['src']:
            r['src'].append(src)
        if title and not r['title']:
            r['title'] = one_line(title, 60)
    for m in re.finditer(r"\bfwin\(\s*'([\w-]+)'\s*,\s*(?:'((?:[^'\\]|\\.)*)'|`([^`]*)`)", S):
        add(m.group(1), m.start(), 'window', (m.group(2) or m.group(3) or '').replace('${', '').strip(' ·'))
    for m in re.finditer(r'''\bid\s*=\s*["']([A-Za-z][\w-]{1,40})["']|\.id\s*=\s*['"]([A-Za-z][\w-]{1,40})['"]''', S):
        i = next(g for g in m.groups() if g)
        if m.group(1):
            lt = S.rfind('<', max(0, m.start() - 300), m.start()); gt = S.find('>', m.start(), m.start() + 600)
            near = S[lt:gt] if lt >= 0 and gt > 0 else ''
        else:
            near = S[m.start():m.start() + 250]
        dlg = re.search(r'''class=["'][^"']*\b(modal|sheet)\b|role=["']dialog|setAttribute\('role','dialog'\)''', near)
        if dlg or WIN_RE.search(i):
            al = re.search(r'''aria-label["'],?\s*=?\s*["']([^"']{2,60})["']''', near)
            add(i, m.start(), 'dialog' if dlg else 'named', al.group(1) if al else '')
    for m in re.finditer(r'#([A-Za-z][\w-]+)\s*\{[^}]{0,200}position:\s*fixed', S):
        add(m.group(1), m.start(), 'fixed overlay')
    return sorted(W.values(), key=lambda r: r['id'].lower())


# ---------- menus: labels per function that calls openMenu ----------
def menus():
    M = {}
    for m in re.finditer(r'\bopenMenu\(', S):
        if S[m.start() - 9:m.start()] == 'function ':
            continue
        p0, fn = fn_at(m.start())
        if not fn:
            continue
        rec = M.setdefault(fn, {'fn': fn, 'task': task_at(m.start()), 'labels': []})
        body = S[p0:min(m.start() + 3000, len(S))]
        for lm in re.finditer(r'''\b(?:label|head):\s*(?:'((?:[^'\\]|\\.){1,70})'|"((?:[^"\\]|\\.){1,70})"|`([^`$]{1,70})`)''', body):
            t = next(g for g in lm.groups() if g is not None)
            if t not in rec['labels']:
                rec['labels'].append(t)
    return sorted(M.values(), key=lambda r: r['fn'].lower())


# ---------- controller profiles, preset tables, feature list ----------
def controllers():
    return [{'id': a, 'name': b} for a, b in re.findall(r"ctlProf\(\{id:'([^']+)',name:'([^']+)'", S)]


def features():
    i = S.find('const AHF=[')
    if i < 0:
        return []
    z, d, q = S.index('[', i), 0, ''
    while True:  # balanced brackets, strings skipped
        ch = S[z]
        if q:
            if ch == '\\':
                z += 1
            elif ch == q:
                q = ''
        elif ch in '\'"`':
            q = ch
        elif ch == '[':
            d += 1
        elif ch == ']':
            d -= 1
            if d == 0:
                break
        z += 1
    body = S[i:z]
    out, grp = [], ''
    for m in re.finditer(r"\[\s*'([^']+)','(#[0-9a-fA-F]{3,6})',\[|\[\s*'(\w+)','((?:[^'\\]|\\.)+)','((?:[^'\\]|\\.)*)'", body):
        if m.group(1):
            grp = m.group(1)
        else:
            out.append({'group': grp, 'name': m.group(4).replace("\\'", "'"), 'desc': one_line(m.group(5).replace("\\'", "'"), 240)})
    return out


# ---------- desktop shell ----------
def desktop():
    files = sorted(glob.glob(os.path.join(ROOT, 'desktop/*.js')))
    mods = []
    for f in files:
        t = open(f, encoding='utf-8', errors='ignore').read()
        m = re.search(r'/\*+\s*(.*?)\*/|^\s*//\s*(.*)$', t, re.S | re.M)
        mods.append({'file': 'desktop/' + os.path.basename(f), 'lines': t.count('\n'), 'about': one_line((m.group(1) or m.group(2)) if m else '', 200)})
    allt = '\n'.join(open(f, encoding='utf-8', errors='ignore').read() for f in files)
    ipc = sorted(set(re.findall(r"ipcMain\.(?:handle|on|once)\(\s*'([^']+)'", allt)))
    main = rd('desktop/main.js')
    menu = []
    for m in re.finditer(r"label:\s*'([^']+)'", main):
        if m.group(1) not in menu:
            menu.append(m.group(1))
    return {'modules': mods, 'ipc': ipc, 'menu_bar': menu}


def engine():
    cmds = {}
    for f in sorted(glob.glob(os.path.join(ROOT, 'native/engine/**/*.*'), recursive=True)):
        if not f.endswith(('.cpp', '.h', '.mm')):
            continue
        t = open(f, encoding='utf-8', errors='ignore').read()
        for m in re.finditer(r'\b(?:cmd|c)\s*==\s*"([a-z][a-z0-9_]{1,20})"', t):
            cmds.setdefault(m.group(1), os.path.relpath(f, ROOT))
    src = []
    for f in sorted(glob.glob(os.path.join(ROOT, 'native/**/*.*'), recursive=True)):
        if f.endswith(('.cpp', '.h', '.mm', '.c')) and '/third_party/' not in f:
            src.append({'file': os.path.relpath(f, ROOT), 'lines': open(f, encoding='utf-8', errors='ignore').read().count('\n')})
    return {'commands': [{'cmd': k, 'file': v} for k, v in sorted(cmds.items())], 'sources': src}


def device_ids():
    D = {}
    for ln in rd('docs/ids-devices.txt').splitlines():
        m = re.match(r'device\.([\w-]+)\.([\w-]+)$', ln.strip())
        if m:
            D.setdefault(m.group(1), []).append(m.group(2))
    return [{'type': k, 'controls': v} for k, v in sorted(D.items())]


def doc_commands():
    out = []
    sec = ''
    for ln in rd('docs/commands.md').splitlines():
        if ln.startswith('## '):
            sec = ln[3:].strip()
        m = re.match(r'\|\s*`([\w.]+)`\s*\|\s*([^|]*)\|\s*([^|]*)\|', ln)
        if m:
            out.append({'id': m.group(1), 'name': m.group(2).strip(), 'key': m.group(3).strip().strip('`'), 'section': sec})
    return out


# ---------- runtime ----------
RT_JS = r"""(()=>{const o={};
 o.version=VERSION;
 try{o.commands=[...xtCommands().values()].map(c=>({id:c.id,name:c.name,group:c.group,key:c.defaultKey||'',gesture:!!c.gesture}))}catch(e){o.commands=[];o.cmdErr=String(e)}
 try{o.cmdExtra=(typeof XT_CMD_EXTRA!=='undefined'?XT_CMD_EXTRA:[]).map(c=>Array.isArray(c)?{id:c[0],name:c[1]}:{id:c.id,name:c.l||c.name||''})}catch(e){o.cmdExtra=[]}
 o.devices=Object.entries(FXDEF).map(([k,d])=>({type:k,name:d.name||k,params:Object.keys(d.p||{}),group:((typeof FBG!=='undefined'?FBG:[]).find(g=>g[2]&&g[2].includes(k))||[''])[0]}));
 o.instruments=Object.entries(PRESETS).map(([k,d])=>({key:k,name:d.name||k,group:((typeof IBG!=='undefined'?IBG:[]).find(g=>g[2]&&g[2].includes(k))||[''])[0]}));
 o.presetTables={};for(const n of ['PRESETS','PRESETS_L','PHYPRESETS','MLTPRESETS','LATPRESETS','TPGPRESETS']){try{const v=eval(n);o.presetTables[n]=Array.isArray(v)?v.length:Object.keys(v).length}catch(e){}}
 o.uiKeys=Object.keys(UI);return JSON.stringify(o)})()"""

SET_WALK = r"""async()=>{const out=[];const vis=e=>!!(e&&e.offsetParent);const txt=e=>(e.textContent||'').replace(/\s+/g,' ').trim();
 const wait=ms=>new Promise(r=>setTimeout(r,ms));
 const tabs=[...document.querySelectorAll('#set .sfbN')];
 for(const t of tabs){t.click();await wait(250);const subs=[...document.querySelectorAll('#set .sfbS')].filter(vis);const subL=subs.length?subs:[null];
  for(const s of subL){if(s){s.click();await wait(250)}
   const rows=[];const seen=new Set();
   for(const c of document.querySelectorAll('#set input, #set select, #set button[aria-pressed], #set [role=switch], #set .tg, #set .seg button')){
     if(!vis(c)||c.closest('#setNav')||c.closest('#st5Strip')||c.id==='setQ')continue;
     let r=c.closest('.row,.srow,.setrow,.sfbRow,label,li')||c.parentElement;const cl=r.cloneNode(true);cl.querySelectorAll('select,option,button,output,.seg,small,svg').forEach(x=>x.remove());let l=txt(cl).slice(0,120);
     const opts=c.tagName==='SELECT'?[...c.options].map(x=>txt(x)).slice(0,12):[...r.querySelectorAll('.seg button, button')].map(txt).filter(Boolean).slice(0,12);
     if(!l){const p=r.previousElementSibling;l=p?txt(p).slice(0,120):''}
     if(!l||seen.has(l))continue;seen.add(l);rows.push({label:l,opts,kind:c.tagName==='SELECT'?'choice':c.type==='range'?'slider':c.type==='checkbox'||c.getAttribute('role')==='switch'||c.hasAttribute('aria-pressed')?'switch':c.tagName==='INPUT'?'field':'button'});}
   const heads=[...document.querySelectorAll('#set h3, #set h4, #set .sfbH, #set summary')].filter(vis).map(txt).filter(Boolean);
   out.push({tab:txt(t),sub:s?txt(s):'',heads,rows})}}
 return out}"""

SW_FLIP = r"""async()=>{const vis=e=>!!(e&&e.offsetParent);const wait=ms=>new Promise(r=>setTimeout(r,ms));
 const U=()=>AudioLab.run('UI');const keysOf=()=>{const o={},X=U();for(const k in X){const v=X[k];o[k]=typeof v==='object'?JSON.stringify(v):v}return o};
 const res=[];for(const t of document.querySelectorAll('#set .sfbN')){t.click();await wait(200);
  const subs=[...document.querySelectorAll('#set .sfbS')].filter(vis);for(const s of (subs.length?subs:[null])){if(s){s.click();await wait(200)}
   for(const c of [...document.querySelectorAll('#set input[type=checkbox]')].filter(vis)){const a=keysOf();try{c.click()}catch(e){continue}await wait(30);const b=keysOf();
     const ch=Object.keys(Object.assign({},a,b)).filter(k=>a[k]!==b[k]);try{c.click()}catch(e){}await wait(30);
     const r=c.closest('.row,.srow,.setrow,label,li')||c.parentElement;const cl=r.cloneNode(true);cl.querySelectorAll('select,option,button,output,.seg,small,svg').forEach(x=>x.remove());res.push({tab:t.textContent.trim(),label:(cl.textContent||'').replace(/\s+/g,' ').trim().slice(0,100),keys:ch})}}}
 return res}"""


def runtime():
    sys.path.insert(0, os.path.join(ROOT, 'tools/test-songs'))
    from playwright.sync_api import sync_playwright
    args = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
    init = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
    with sync_playwright() as p:
        b = p.chromium.launch(args=args, executable_path=os.environ.get('AL_CHROME') or None)
        pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
        pg.route('https://app.test/**', lambda r: r.fulfill(status=200, content_type='text/html', body=S) if r.request.url.endswith('.html') else r.fulfill(status=404, body=''))
        pg.add_init_script(init)
        pg.goto('https://app.test/index.html')
        pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=180000)
        pg.wait_for_timeout(4000)
        o = json.loads(pg.evaluate("c=>AudioLab.run(c)", RT_JS))
        o['dom_dialogs'] = pg.evaluate("()=>[...document.querySelectorAll('[role=dialog],.modal,.sheet')].map(e=>e.id||(e.closest('[id]')||{}).id||'').filter(Boolean)")
        pg.evaluate("()=>AudioLab.run('openSettings()')"); pg.wait_for_timeout(600)
        o['settings'] = pg.evaluate(SET_WALK)
        o['settings_switch_keys'] = pg.evaluate(SW_FLIP)
        b.close()
    return o


R = {'version': re.search(r"VERSION\s*=\s*'([\d.]+)'", S).group(1) if re.search(r"VERSION\s*=\s*'([\d.]+)'", S) else '',
     'index_bytes': len(S.encode('utf-8')), 'switches': switches(), 'windows': windows(), 'menus': menus(),
     'controllers': controllers(), 'features': features(), 'desktop': desktop(), 'engine': engine(),
     'device_ids': device_ids(), 'doc_commands': doc_commands()}
if RUNTIME:
    R['runtime'] = runtime()
os.makedirs(os.path.dirname(OUT), exist_ok=True)
json.dump(R, open(OUT, 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
print('switches', len(R['switches']), 'windows', len(R['windows']), 'menus', len(R['menus']), 'features', len(R['features']),
      'ipc', len(R['desktop']['ipc']), 'engine cmds', len(R['engine']['commands']), 'device types', len(R['device_ids']),
      'runtime' if RUNTIME else 'static only')
