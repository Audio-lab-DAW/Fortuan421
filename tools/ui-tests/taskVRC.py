#!/usr/bin/env python3
# for: task GEM-95
# target: task VRC (16–17 Dec 2026: stage 1 & VRC2 VST3 parameter panel — control kinds tg/ch/vb/kn, bipolar detection, prefix/word grouping, All-mode compact names, presets, search, pagination, wheel page-turn, plugparams/plugset/plugpreset/plugvals IPC, rail window button; stage 2 Remote Controls — 8-knob pages, rail button, pass-through set & ct2pa, Map mode with cross-device rejection / Esc cancel / VST3 toolbar passthrough / off-page rcTarget, page add/rename/remove, knob clear & Undo; stage 3 & 4 per-device Modulators — rail button & count badge, legacy modColHtml removal, mdIn 3-row auto-expanding columns, mdDevOf/mdTag ownership migration, multi-panel scope painting, UI.mdInOff stage 3 fallback; kill switches UI.vrcRcOff / UI.vrcModOff / UI.vrcOff)
"""Task VRC (VST3 Parameter Panel, Remote Controls, and Per-Device Modulators):
   - Run 1 — Default VRC enabled (UI.vrcOff / vrcRcOff / vrcModOff / mdInOff unset/false, scale=100, xlt=false, pm=3):
     * API & Stylesheets:
       - All stage 1/VRC2, stage 2 (RC), and stage 3/4 (MD/MDI) globals & helpers defined.
       - vrcOn()===true, rcOn()===true, mdOn()===true.
       - #vrcCss, #rcCss, #mdCss, #mdiCss mounted in document.head.
     * Stage 1 & VRC2 — Pure unit logic:
       - vrcKind(): s=1 -> 'tg', 2<=s<=12 -> 'ch', VRC_SLD or unit dB -> 'vb', else -> 'kn'.
       - vrcSpec()/vrcTxt()/vrcUnitTxt(): step quantization, cached text override, On/Off,
         percentage fallback, unit suffixing without duplication; vrcCtl sets sp.bi=true for
         centered bipolar names (Pan/Detune) and false for non-bipolar (Cutoff).
       - vrcSplit()/vrcGroups()/vrcAllName()/vrcPgOf(): separator prefixes (P1:O1:Octave,
         Env - Decay), short token prefixes (S1 Mute), >=3 shared first-word groups
         (Filter Cutoff/Resonance/Drive), singleton grouping into Main/Other, compact
         vrcAllName ('O1 Octave'), and vrcPgOf big (>36) vs small (<=36) initial group.
       - vrcInner() fallback messages: no nbApi(), NBE.on=false, VRC.old=true, empty ps=[].
     * Stage 1 & VRC2 — Live VST3 parameter panel & mocked 421Thalamus IPC:
       - Keyed VST3 instrument renders .vrchb > button.vrcw[data-vrcwk] and .vrcs[data-vrck],
         removing legacy [data-nbvw] and .fxsl.
       - vrcFetch() calls plugparams, filters bypass (byp:true) params, renders presets,
         groups, search (.vrcq), pagination (.vrcpn), count (.vrcn), and controls.
       - Switching group [data-vrcg] filters params with short labels; 'All' shows full
         paginated set; Next/Prev [data-vrcpg] buttons and wheel on .vrcg turn pages.
       - Search (.vrcq) filters by substring, disables [data-vrcg], updates .vrcn, shows
         empty message on miss, keeps focus, and blocks keydown shortcut propagation.
       - Toggle (.vrctg) pointerdown flips 0<->1, updates .on/aria-pressed/output, and
         flushes plugset IPC.
       - Chooser (.vrcch) ›/‹ buttons wrap across 0..s, wheel steps, and .ro ignores step.
       - Preset select ([data-vrcpre]) sends plugpreset, sets sp.vrcPre, and applies vals.
       - vrcPoll() applies changed vals on same:false and skips on same:true.
       - vrcWinPaint() reflects NBF.m open state (.on, aria-pressed) and NBE.on disabled.
       - vrcFetch() sets VRC.old=true on unknown-command error (then restored).
     * Stage 2 — Remote Controls (instrument, audio effect, and VST3 targets):
       - Built-in instrument and audio effect both show rail button.vrcr inside .devh>.vrchb.
       - Clicking [data-vrcr] initializes Page 1 from rcCids, mounts .dev.rcon .devb > .rcp,
         and hides sibling .dfv > :not(.rcp).
       - Changing fx:rc:<fid>:0 updates the underlying real parameter and repaints its DOM;
         ct2pa('fx:rc:<fid>:0', t) matches ct2pa(realCid, t) on both instrument and effect.
       - Clicking [data-rcpg="add"] pushes Undo and appends Page 2 with 8 .rcfree slots.
       - Right-click tab context menu: Rename page… (Enter commits, Escape cancels) and
         Remove page (only shown when >1 page; pushes Undo, undo() restores).
       - Map mode: clicking .rcfree enters RC.map / body.rcmap; cross-device pointerdown is
         rejected; Escape cancels; same-device pointerdown maps slot & pushes Undo; clicking
         .vrcs .vrct on a VST3 device does NOT cancel RC.map.
       - Right-click knob context menu: Map to another control… and Clear (undo() restores).
       - rcEnsure(..., vst) prefills first 8 non-ro VST3 params; rcTarget() reads/writes
         off-page VST3 params from VRC.k and queues plugset.
       - Clicking [data-vrcr] again closes .rcp and removes .rcon.
     * Stage 3 & 4 — Per-Device Modulators:
       - modColHtml(t) returns '' when mdOn() is true (legacy top-of-chain column removed).
       - Non-master devices show button.vrcm2 in .vrchb; master track omits it.
       - Clicking [data-vrcm] opens .modcol.vrcmod.mdin inside .dev with 3 ＋ slots;
         adding 3 modulators expands to 2 columns (6 cells: 3 tiles + 3 ＋) and sets
         .vrcm2.has with badge <i>3</i>.
       - Clicking a tile toggles .mded editor; [data-mdx] closes it.
       - mdDevOf/mdTag migrate unowned modulators by first route (f:<tid>:<fid> vs i:<tid>).
       - Opening modulators on both instrument and effect partitions slots per device and
         modPaint() draws live waveform pixels on canvases in BOTH panels.
       - UI.mdInOff=true renders stage 3 .modcol.vrcmod sibling outside .dev.
     * Zero console/page errors.
   - Run 2 — Kill switches (UI.vrcRcOff, UI.vrcModOff, UI.vrcOff):
     * UI.vrcRcOff=true disables Remote Controls (.vrcr/.rcp absent) while keeping VRC & MD.
     * UI.vrcModOff=true disables per-device Modulators (.vrcm2 absent) and restores legacy
       modColHtml(t) column.
     * UI.vrcOff=true disables all stages (vrcOn/rcOn/mdOn all false; VST3 renders legacy
       data-nbvw Open window button and no .vrcs/.vrchb).
     * Zero console/page errors.
   python3 tools/ui-tests/taskVRC.py [index.html] [out dir]"""
import sys
import os
import json

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const VRC=' not in SRC
    or 'function vrcKind(' not in SRC
    or 'const RC=' not in SRC
    or 'function rcPanel(' not in SRC
    or 'function mdOn(' not in SRC
    or 'function mdIn(' not in SRC
):
    print('task VRC is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAMES = (
    "()=>new Promise(res=>{setTimeout(()=>{let n=4;"
    "const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)},30)})"
)
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def make_ui_init(flag_key, extra_ui=None):
    ui = {
        "order": ["arr", "fx", "tr", "map"],
        "splash": False,
        "lat3": 1,
        "glassChecked": 1,
        "wsShow": False,
        "p1pAuto": False,
        "scale": 100,
        "scaleAuto": False,
        "fxHide": False,
        "xlt": False,
        "pm": 3,
    }
    if extra_ui:
        ui.update(extra_ui)
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        "}"
        "})();"
    )


def attach_routes(pg, root):
    def app(r):
        u = r.request.url.split('?')[0].replace('https://app.test/', '')
        if u == 'index.html':
            return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
        f = os.path.join(root, u)
        if os.path.isfile(f):
            ct = 'image/png' if f.endswith('.png') else 'application/octet-stream'
            return r.fulfill(status=200, content_type=ct, body=open(f, 'rb').read())
        return r.fulfill(status=404, body=b'')

    pg.route('https://app.test/**', alsong(app))


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run("
        "'typeof vrcOn===\"function\"&&typeof vrcKind===\"function\"&&typeof rcPanel===\"function\"&&typeof mdIn===\"function\"&&typeof renderFx===\"function\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts):
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and 'Failed to load resource' not in m.text
        ):
            logs.append('console: ' + m.text)

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)))
    for sc in init_scripts:
        pg.add_init_script(sc)
    attach_routes(pg, root)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)

    def R(code):
        return pg.evaluate("(c)=>AudioLab.run(c)", code)

    return ctx, pg, R, logs


def elem_center(pg, selector):
    return pg.evaluate(
        """(sel)=>{
          const el=document.querySelector(sel);
          if(!el)return null;
          el.scrollIntoView({block:'nearest',inline:'nearest'});
          const r=el.getBoundingClientRect();
          if(r.width<=0||r.height<=0)return null;
          return{x:r.left+r.width/2,y:r.top+r.height/2,w:r.width,h:r.height};
        }""",
        selector,
    )


def run_default(b, root):
    print('\n=== Run 1: Default task VRC enabled ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('vrc_r1')])
    try:
        # ---- 1. API & stylesheets ----
        api = J(
            R,
            "(()=>{"
            "const fns=['vrcOn','vrcEsc','vrcSpOf','vrcTxt','vrcSpec','vrcInner','vrcKind',"
            "'vrcSplit','vrcGroups','vrcPgOf','vrcAllName','vrcUnitTxt','vrcCtl','vrcStep',"
            "'vrcFit','vrcSide','vrcFill','vrcFetch','vrcApply','vrcQueue','vrcFlush','vrcPoll',"
            "'vrcWinOpen','vrcHead','vrcWinPaint','vrcDev',"
            "'rcOn','rcObj','rcCids','rcEnsure','rcTarget','rcLabel','rcPanel','rcBtn','rcDev','rcFind','rcEdit',"
            "'mdOn','mdDevOf','mdTag','mdObj','mdBtn','mdPanel','mdDev','mdIn','mdiAdd','mdiKey','mdiSel'];"
            "const missing=fns.filter(k=>typeof eval(k)!=='function');"
            "const css=['vrcCss','rcCss','mdCss','mdiCss'].map(id=>{const s=document.getElementById(id);return{id,has:!!s,len:s?s.textContent.length:0};});"
            "return{"
            "missing,"
            "objs:typeof VRC==='object'&&typeof RC==='object'&&MDI_ROWS===3,"
            "on:{vrc:vrcOn(),rc:rcOn(),md:mdOn()},"
            "css"
            "};"
            "})()",
        )
        ok(len(api['missing']) == 0 and api['objs'], 'API: all VRC/RC/MD/MDI globals & helpers defined', api['missing'])
        ok(
            api['on']['vrc'] is True and api['on']['rc'] is True and api['on']['md'] is True,
            'API: vrcOn(), rcOn(), and mdOn() are all true by default',
            api['on'],
        )
        ok(
            all(c['has'] and c['len'] > 100 for c in api['css']),
            'CSS: #vrcCss, #rcCss, #mdCss, and #mdiCss mounted in document.head',
            api['css'],
        )

        # ---- 2. Stage 1 & VRC2 pure unit logic ----
        u1 = J(
            R,
            "(()=>{"
            "const kinds={"
            "  tg:vrcKind({n:'Bypass Mode',s:1,u:''}),"
            "  ch2:vrcKind({n:'Filter Type',s:2,u:''}),"
            "  ch12:vrcKind({n:'Wave Shape',s:12,u:''}),"
            "  kn13:vrcKind({n:'Step Count',s:13,u:''}),"
            "  vbVol:vrcKind({n:'Master Volume',s:0,u:''}),"
            "  vbGain:vrcKind({n:'Output Gain',s:0,u:''}),"
            "  vbMix:vrcKind({n:'Dry Mix',s:0,u:''}),"
            "  vbDb:vrcKind({n:'Threshold',s:0,u:'dB'}),"
            "  kn:vrcKind({n:'Filter Cutoff',s:0,u:'Hz'})"
            "};"
            "const pStep={id:10,n:'Mode',s:4,d:0,v:0,u:''};"
            "const pTg={id:11,n:'Power',s:1,d:0,v:0,u:''};"
            "const pHz={id:12,n:'Freq',s:0,d:0.5,v:0.5,u:'Hz'};"
            "const pPct={id:13,n:'Drive',s:0,d:0,v:0.25,u:'%'};"
            "const pBi={id:14,n:'Stereo Pan',s:0,d:0.5,v:0.5,u:''};"
            "const pMono={id:15,n:'Cutoff',s:0,d:0.5,v:0.5,u:'Hz'};"
            "const d={ps:[pStep,pTg,pHz,pPct,pBi,pMono],pr:[],"
            "  by:new Map([[10,pStep],[11,pTg],[12,pHz],[13,pPct],[14,pBi],[15,pMono]]),"
            "  v:new Map([[10,0],[11,0],[12,0.5],[13,0.25],[14,0.5],[15,0.5]]),"
            "  t:new Map([[12,[0.5,'440']],[13,[0.25,'25%']]])};"
            "const sp4=vrcSpec(d,pStep);"
            "const prevVsp=UI.vspX;UI.vspX=true;"
            "const txts={"
            "  tgOff:vrcTxt(d,11,0),tgOn:vrcTxt(d,11,1),"
            "  pctFallback:vrcTxt(d,14,0.33),"
            "  unitHz:vrcUnitTxt(d,pHz,0.5),"
            "  unitPctNoDup:vrcUnitTxt(d,pPct,0.25)"
            "};"
            "UI.vspX=prevVsp;"
            "vrcCtl('u_bi',d,pBi,'Stereo Pan');"
            "vrcCtl('u_bi',d,pMono,'Cutoff');"
            "const biPan=CT.get('fx:vrc:u_bi:14')?.spec?.bi;"
            "const biCut=CT.get('fx:vrc:u_bi:15')?.spec?.bi;"
            "CT.delete('fx:vrc:u_bi:14');CT.delete('fx:vrc:u_bi:15');"
            "const splits={"
            "  colon:vrcSplit('P1:O1:Octave'),"
            "  dash:vrcSplit('Env - Decay'),"
            "  slash:vrcSplit('Osc1 / Wave'),"
            "  tok:vrcSplit('S1 Mute'),"
            "  none:vrcSplit('Cutoff')"
            "};"
            "const gps=["
            "  {id:1,n:'P1:O1:Octave'},{id:2,n:'P1:O1:Fine'},"
            "  {id:3,n:'Env - Attack'},{id:4,n:'Env - Decay'},"
            "  {id:5,n:'S1 Mute'},{id:6,n:'S1 Solo'},"
            "  {id:7,n:'Filter Cutoff'},{id:8,n:'Filter Resonance'},{id:9,n:'Filter Drive'},"
            "  {id:10,n:'Solo:Lonely'},{id:11,n:'Master Gain'},{id:12,n:'Pitch Bend'},{id:13,n:'Glide'},{id:14,n:'Voices'}"
            "];"
            "const gd={ps:gps};const G=vrcGroups(gd);"
            "const gNames=G.L.map(g=>g.k+':'+g.ps.length);"
            "const allName=vrcAllName(gps[0]);"
            "const snFilter=gps[6].sn;"
            "const bigPs=[];for(let i=0;i<20;i++){bigPs.push({id:i*2,n:'Osc1:P'+i});bigPs.push({id:i*2+1,n:'Osc2:P'+i});}"
            "const bigG=vrcGroups({ps:bigPs});"
            "const pgSmall=vrcPgOf('u_small_k',G);"
            "const pgBig=vrcPgOf('u_big_k',bigG);"
            "delete UI.vrcPg['u_small_k'];delete UI.vrcPg['u_big_k'];"
            "return{kinds,q4:sp4.v(0.38),txts,biPan,biCut,splits,gNames,allName,snFilter,pgSmall,pgBig};"
            "})()",
        )
        ok(
            u1['kinds'] == {
                'tg': 'tg',
                'ch2': 'ch',
                'ch12': 'ch',
                'kn13': 'kn',
                'vbVol': 'vb',
                'vbGain': 'vb',
                'vbMix': 'vb',
                'vbDb': 'vb',
                'kn': 'kn',
            },
            'VRC2 vrcKind classifies tg (1), ch (2..12), vb (VRC_SLD / dB), and kn',
            u1['kinds'],
        )
        ok(
            abs(u1['q4'] - 0.5) < 1e-6
            and u1['txts'] == {
                'tgOff': 'Off',
                'tgOn': 'On',
                'pctFallback': '33%',
                'unitHz': '440 Hz',
                'unitPctNoDup': '25%',
            },
            'vrcSpec quantizes steps and vrcTxt/vrcUnitTxt format On/Off, %, and units cleanly',
            {'q4': u1['q4'], 'txts': u1['txts']},
        )
        ok(
            u1['biPan'] is True and u1['biCut'] is False,
            'vrcCtl sets spec.bi=true for centered bipolar names and false for non-bipolar',
            {'biPan': u1['biPan'], 'biCut': u1['biCut']},
        )
        ok(
            u1['splits']['colon'] == ['P1:O1', 'Octave']
            and u1['splits']['dash'] == ['Env', 'Decay']
            and u1['splits']['slash'] == ['Osc1', 'Wave']
            and u1['splits']['tok'] == ['S1', 'Mute']
            and u1['splits']['none'] is None,
            'vrcSplit splits separator and short-token prefixes cleanly',
            u1['splits'],
        )
        ok(
            u1['gNames'][0] == 'Main:5'
            and 'P1:O1:2' in u1['gNames']
            and 'Env:2' in u1['gNames']
            and 'S1:2' in u1['gNames']
            and 'Filter:3' in u1['gNames']
            and u1['allName'] == 'O1 Octave'
            and u1['snFilter'] == 'Cutoff',
            'vrcGroups builds separator/token/3-word groups + Main first (>=4) and vrcAllName compacts prefix',
            {'gNames': u1['gNames'], 'allName': u1['allName'], 'snFilter': u1['snFilter']},
        )
        ok(
            u1['pgSmall']['g'] == '' and u1['pgBig']['g'] == 'Osc1',
            'vrcPgOf starts small plug-ins on All and >36-param plug-ins on first group',
            {'small': u1['pgSmall'], 'big': u1['pgBig']},
        )

        # Fallback messages of vrcInner()
        fb = J(
            R,
            "(()=>{"
            "const origDesk=window.audiolabDesktop;"
            "const origNbe={on:NBE.on,ready:NBE.ready,a:NBEP.a,w:NBEP.w};"
            "const origOld=VRC.old;"
            "window.audiolabDesktop=null;NBEP.a=null;NBEP.w=null;"
            "const mNoApi=vrcInner('fb_k');"
            "window.audiolabDesktop={nativeEngine:{on:()=>()=>{},cmd:async()=>({ok:true})}};"
            "NBEP.a=null;NBEP.w=null;NBE.on=false;VRC.old=false;"
            "const mNbeOff=vrcInner('fb_k');"
            "NBE.on=true;VRC.old=true;"
            "const mOld=vrcInner('fb_k');"
            "VRC.old=false;"
            "VRC.k.set('fb_empty',{ps:[],pr:[],by:new Map(),v:new Map(),t:new Map()});"
            "const mEmpty=vrcInner('fb_empty');"
            "VRC.k.delete('fb_empty');"
            "VRC.old=origOld;window.audiolabDesktop=origDesk;NBE.on=origNbe.on;NBE.ready=origNbe.ready;NBEP.a=origNbe.a;NBEP.w=origNbe.w;"
            "return{mNoApi,mNbeOff,mOld,mEmpty};"
            "})()",
        )
        ok(
            'desktop app with 421Thalamus' in fb['mNoApi']
            and 'Play Through 421Thalamus' in fb['mNbeOff']
            and '1.55' in fb['mOld']
            and 'no parameters' in fb['mEmpty'],
            'vrcInner returns clear fallback messages for web, 421Thalamus off, old engine, and empty params',
            fb,
        )

        # ---- 3. Stage 1 & VRC2 live VST3 parameter panel & mocked IPC ----
        vst_setup = J(
            R,
            "(()=>{"
            "window.__vrcOrigDesk=window.audiolabDesktop;"
            "window.__vrcOrigNbe={on:NBE.on,ready:NBE.ready,a:NBEP.a,w:NBEP.w};"
            "window.__vrcLog=[];"
            "window.__vrcPollResp={ok:true,same:false,vals:[[3,0.85,'850 Hz']]};"
            "const ps=["
            "  {id:1,n:'Bypass',u:'',v:0,d:0,s:1,byp:true,t:'Off'},"
            "  {id:2,n:'P1:O1:Sync',u:'',v:0,d:0,s:1,t:'Off'},"
            "  {id:3,n:'Filter Cutoff',u:'Hz',v:0.5,d:0.5,s:0,t:'500'},"
            "  {id:4,n:'Filter Mode',u:'',v:0,d:0,s:3,t:'LP'},"
            "  {id:5,n:'Filter Status',u:'',v:0,d:0,s:2,ro:true,t:'Locked'},"
            "  {id:6,n:'Master Gain',u:'dB',v:0.5,d:0.5,s:0,t:'0.0 dB'},"
            "  {id:7,n:'Stereo Pan',u:'',v:0.5,d:0.5,s:0,t:'C'},"
            "  {id:8,n:'Env - Attack',u:'ms',v:0.2,d:0.2,s:0,t:'20'},"
            "  {id:9,n:'Env - Decay',u:'ms',v:0.4,d:0.4,s:0,t:'40'},"
            "  {id:10,n:'Env - Release',u:'ms',v:0.3,d:0.3,s:0,t:'30'},"
            "  {id:11,n:'Filter Resonance',u:'',v:0.2,d:0,s:0,t:'20%'},"
            "  {id:12,n:'Filter Drive',u:'',v:0.1,d:0,s:0,t:'10%'},"
            "  {id:13,n:'P1:O1:Octave',u:'',v:0.5,d:0.5,s:4,t:'0'}"
            "];"
            "for(let i=14;i<=42;i++)ps.push({id:i,n:'Mod - Param '+i,u:'',v:0.25,d:0.25,s:0,t:'25%'});"
            "window.__vrcMockPs=ps;"
            "const MODE_LBL=['LP','HP','BP','Notch'];"
            "window.audiolabDesktop={nativeEngine:{"
            "  on:()=>()=>{},"
            "  start:async()=>({ok:true}),"
            "  stop:async()=>({ok:true}),"
            "  cmd:async(c,a)=>{"
            "    window.__vrcLog.push({c,a});"
            "    if(c==='plugparams'){"
            "      if(a&&a.key==='vrc_old_k')return{ok:false,error:'unknown command plugparams'};"
            "      return{ok:true,params:window.__vrcMockPs,presets:[{i:0,n:'Init'},{i:1,n:'Warm'}]};"
            "    }"
            "    if(c==='plugset'){"
            "      const list=JSON.parse(a.list||'[]');"
            "      const vals=list.map(([id,v])=>{"
            "        if(id===2)return[id,v,v>=0.5?'On':'Off'];"
            "        if(id===4)return[id,v,MODE_LBL[Math.round(v*3)]||'LP'];"
            "        return[id,v,Math.round(v*100)+'%'];"
            "      });"
            "      return{ok:true,vals};"
            "    }"
            "    if(c==='plugpreset')return{ok:true,vals:[[3,0.75,'750 Hz'],[6,0.8,'+3.0 dB']]};"
            "    if(c==='plugvals')return window.__vrcPollResp;"
            "    return{ok:true};"
            "  }"
            "}};"
            "NBEP.a=null;NBEP.w=null;NBE.on=true;NBE.ready=true;"
            "const t=S.tracks[0];"
            "window.__vrcOrigInst=JSON.parse(JSON.stringify(t.inst));"
            "selT=t.id;"
            "const key='vrc_test_k1';"
            "VRC.k.delete(key);VRC.find.delete(key);VRC.qp.delete(key);"
            "if(UI.vrcPg)delete UI.vrcPg[key];"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.vst3)),{preset:'vst3',gain:0,vst3:{name:'VrcTestSynth',vendor:'Lab',path:'/Library/Audio/Plug-Ins/VST3/VrcTestSynth.vst3',key}});"
            "renderFx();"
            "return{tid:t.id,key};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        # Ensure vrcFetch completed and panel rendered
        pg.wait_for_function(
            "()=>AudioLab.run('VRC.k.has(\"vrc_test_k1\")&&!!document.querySelector(\"#fxin .vrcs[data-vrck=vrc_test_k1] .vrcg\")')",
            timeout=10000,
        )
        pg.evaluate(WAIT_FRAMES)

        vst_dom = J(
            R,
            "(()=>{"
            "const dev=document.querySelector('#fxin .dev.nbvdev');"
            "const vrcs=dev&&dev.querySelector('.vrcs[data-vrck=\"vrc_test_k1\"]');"
            "const d=VRC.k.get('vrc_test_k1');"
            "const pre=vrcs&&vrcs.querySelector('[data-vrcpre=\"vrc_test_k1\"]');"
            "const grp=vrcs&&vrcs.querySelector('[data-vrcg=\"vrc_test_k1\"]');"
            "const q=vrcs&&vrcs.querySelector('.vrcq');"
            "const wBtn=dev&&dev.querySelector('.devh .vrchb button.vrcw[data-vrcwk=\"vrc_test_k1\"]');"
            "const oldBtn=dev&&dev.querySelector('[data-nbvw]');"
            "const fxsl=dev&&dev.querySelector('.fxsl');"
            "return{"
            "  psLen:d?d.ps.length:0,"
            "  hasBypass:d?d.ps.some(p=>p.id===1):true,"
            "  preOpts:pre?pre.options.length:0,"
            "  grpVal:grp?grp.value:null,"
            "  grpOpts:grp?grp.options.length:0,"
            "  hasSearch:!!q,"
            "  hasWBtn:!!wBtn,wDisabled:wBtn?wBtn.disabled:null,"
            "  hasOldBtn:!!oldBtn,hasFxsl:!!fxsl"
            "};"
            "})()",
        )
        ok(
            vst_dom['psLen'] == 41 and not vst_dom['hasBypass'],
            'vrcFetch loads 41 parameters from plugparams and filters bypass (byp:true)',
            vst_dom,
        )
        ok(
            vst_dom['hasWBtn'] and vst_dom['wDisabled'] is False and not vst_dom['hasOldBtn'] and not vst_dom['hasFxsl'],
            'vrcDev mounts rail button.vrcw and removes legacy data-nbvw and .fxsl',
            vst_dom,
        )
        ok(
            vst_dom['preOpts'] == 3 and vst_dom['grpOpts'] >= 5 and vst_dom['grpVal'] != '' and vst_dom['hasSearch'],
            'VST3 panel renders preset dropdown, group dropdown (auto-selected on >36 params), and search',
            vst_dom,
        )

        # Switch group to '' (All parameters) -> test pagination, next/prev buttons, and wheel page turn
        pg.select_option('#fxin .vrcs[data-vrck="vrc_test_k1"] [data-vrcg]', '')
        pg.evaluate(WAIT_FRAMES)
        pag1 = J(
            R,
            "(()=>{"
            "const v=document.querySelector('#fxin .vrcs[data-vrck=\"vrc_test_k1\"]');"
            "const pn=v.querySelector('.vrcpn');"
            "const b=pn&&pn.querySelector('b');"
            "const btns=pn?[...pn.querySelectorAll('button')]:[];"
            "const cnt=v.querySelector('.vrcn')?.textContent||'';"
            "const tg=v.querySelector('.vrcc.vrctg[data-vrck2=\"tg\"][data-c=\"fx:vrc:vrc_test_k1:2\"]');"
            "const ch=v.querySelector('.vrcc.vrcch[data-vrck2=\"ch\"][data-c=\"fx:vrc:vrc_test_k1:4\"]');"
            "const ro=v.querySelector('.vrcc.vrcch.ro[data-c=\"fx:vrc:vrc_test_k1:5\"]');"
            "const vb=v.querySelector('.vb[data-c=\"fx:vrc:vrc_test_k1:6\"]');"
            "const kn=v.querySelector('.kn[data-c=\"fx:vrc:vrc_test_k1:7\"]');"
            "return{"
            "  pgTxt:b?b.textContent:'',"
            "  prevDis:btns[0]?btns[0].disabled:null,"
            "  nextDis:btns[1]?btns[1].disabled:null,"
            "  cnt,"
            "  hasTg:!!tg,hasCh:!!ch,hasRo:!!ro,hasVb:!!vb,hasKn:!!kn"
            "};"
            "})()",
        )
        ok(
            pag1['pgTxt'].startswith('1 / ')
            and pag1['prevDis'] is True
            and pag1['nextDis'] is False
            and pag1['cnt'] == '41',
            'All-parameters view shows page 1 / N with Prev disabled, Next enabled, and count 41',
            pag1,
        )
        ok(
            pag1['hasTg'] and pag1['hasCh'] and pag1['hasRo'] and pag1['hasVb'] and pag1['hasKn'],
            'Page 1 renders toggle (.vrctg), chooser (.vrcch), read-only (.ro), slider (.vb), and dial (.kn)',
            pag1,
        )

        # Click Toggle switch (.vrctg) -> toggles 0 -> 1, flushes plugset
        tg_pt = elem_center(pg, '#fxin .vrcs [data-c="fx:vrc:vrc_test_k1:2"]')
        ok(tg_pt is not None, 'Toggle switch control is visible on page 1', tg_pt)
        if tg_pt:
            pg.mouse.click(tg_pt['x'], tg_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        tg_res = J(
            R,
            "(()=>{"
            "const el=document.querySelector('#fxin .vrcs [data-c=\"fx:vrc:vrc_test_k1:2\"]');"
            "const btn=el&&el.querySelector('button');"
            "const out=el&&el.querySelector('output');"
            "const sets=window.__vrcLog.filter(x=>x.c==='plugset');"
            "return{"
            "  v:VRC.k.get('vrc_test_k1').v.get(2),"
            "  on:el?el.classList.contains('on'):false,"
            "  ap:btn?btn.getAttribute('aria-pressed'):null,"
            "  txt:out?out.textContent:'',"
            "  sent:sets.length?sets[sets.length-1].a.list:''"
            "};"
            "})()",
        )
        ok(
            tg_res['v'] == 1
            and tg_res['on'] is True
            and tg_res['ap'] == 'true'
            and tg_res['txt'] == 'On'
            and '[2,1]' in tg_res['sent'],
            'Toggle pointerdown flips 0->1, updates .on/aria-pressed/output, and flushes plugset',
            tg_res,
        )

        # Chooser: click › (0 -> 1/3), click ‹ twice (1/3 -> 0 -> wrap to 1), wheel step, and verify .ro ignores step
        ch_next = elem_center(pg, '#fxin .vrcs [data-c="fx:vrc:vrc_test_k1:4"] [data-vrcst="1"]')
        ch_prev = elem_center(pg, '#fxin .vrcs [data-c="fx:vrc:vrc_test_k1:4"] [data-vrcst="-1"]')
        if ch_next:
            pg.mouse.click(ch_next['x'], ch_next['y'])
            pg.evaluate(WAIT_FRAMES)
        ch_after_next = J(
            R,
            "(()=>({v:VRC.k.get('vrc_test_k1').v.get(4),txt:document.querySelector('#fxin .vrcs [data-c=\"fx:vrc:vrc_test_k1:4\"] output')?.textContent||''}))()",
        )
        if ch_prev:
            pg.mouse.click(ch_prev['x'], ch_prev['y'])
            pg.mouse.click(ch_prev['x'], ch_prev['y'])
            pg.evaluate(WAIT_FRAMES)
        ch_after_wrap = J(
            R,
            "(()=>{"
            "const ro=document.querySelector('#fxin .vrcs [data-c=\"fx:vrc:vrc_test_k1:5\"]');"
            "vrcStep(ro,1);"
            "const ch=document.querySelector('#fxin .vrcs [data-c=\"fx:vrc:vrc_test_k1:4\"]');"
            "ch._vw=0;"
            "ch.dispatchEvent(new WheelEvent('wheel',{deltaY:100,bubbles:true,cancelable:true}));"
            "return{"
            "  roV:VRC.k.get('vrc_test_k1').v.get(5),"
            "  chV:VRC.k.get('vrc_test_k1').v.get(4),"
            "  chTxt:ch.querySelector('output')?.textContent||''"
            "};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        ch_after_wheel = J(
            R,
            "(()=>({v:VRC.k.get('vrc_test_k1').v.get(4),txt:document.querySelector('#fxin .vrcs [data-c=\"fx:vrc:vrc_test_k1:4\"] output')?.textContent||''}))()",
        )
        ok(
            abs(ch_after_next['v'] - 1 / 3) < 1e-3 and ch_after_next['txt'] == 'HP',
            'Chooser › advances step 0->1/3 and applies plugset text (HP)',
            ch_after_next,
        )
        ok(
            ch_after_wrap['roV'] == 0
            and abs(ch_after_wheel['v'] - 2 / 3) < 1e-3
            and ch_after_wheel['txt'] == 'BP',
            'Chooser ‹ wraps to last step, wheel steps down (3/3->2/3 BP), and .ro refuses stepping',
            {'wrap': ch_after_wrap, 'wheel': ch_after_wheel},
        )

        # Pagination: Next button, Prev button, and wheel on .vrcg background
        pg_next = elem_center(pg, '#fxin .vrcs[data-vrck="vrc_test_k1"] .vrcpn button:last-of-type')
        if pg_next:
            pg.mouse.click(pg_next['x'], pg_next['y'])
            pg.evaluate(WAIT_FRAMES)
        pg2_txt = R("document.querySelector('#fxin .vrcs[data-vrck=vrc_test_k1] .vrcpn b')?.textContent||''")
        pg_prev = elem_center(pg, '#fxin .vrcs[data-vrck="vrc_test_k1"] .vrcpn button:first-of-type')
        if pg_prev:
            pg.mouse.click(pg_prev['x'], pg_prev['y'])
            pg.evaluate(WAIT_FRAMES)
        pg1_back = R("document.querySelector('#fxin .vrcs[data-vrck=vrc_test_k1] .vrcpn b')?.textContent||''")
        wheel_pg = J(
            R,
            "(()=>{"
            "const g=document.querySelector('#fxin .vrcs[data-vrck=\"vrc_test_k1\"]');"
            "const grid=g.querySelector('.vrcg');"
            "g._vw=0;"
            "grid.dispatchEvent(new WheelEvent('wheel',{deltaY:120,bubbles:true,cancelable:true}));"
            "return g.querySelector('.vrcpn b')?.textContent||'';"
            "})()",
        )
        ok(
            pg2_txt.startswith('2 / ') and pg1_back.startswith('1 / ') and wheel_pg.startswith('2 / '),
            'Pagination flips pages via ›/‹ buttons and background wheel event',
            {'pg2': pg2_txt, 'pg1': pg1_back, 'wheel': wheel_pg},
        )

        # Group filter -> 'Env' uses short names (Attack/Decay/Release), then back to ''
        pg.select_option('#fxin .vrcs[data-vrck="vrc_test_k1"] [data-vrcg]', 'Env')
        pg.evaluate(WAIT_FRAMES)
        env_grp = J(
            R,
            "(()=>{"
            "const v=document.querySelector('#fxin .vrcs[data-vrck=\"vrc_test_k1\"]');"
            "const labels=[...v.querySelectorAll('.vrcg > * > span')].map(s=>s.textContent);"
            "return{labels,cnt:v.querySelector('.vrcn')?.textContent||''};"
            "})()",
        )
        ok(
            env_grp['labels'] == ['Attack', 'Decay', 'Release'] and env_grp['cnt'] == '3 / 41',
            'Group selector filters to Env group with short names and updates count (3 / 41)',
            env_grp,
        )
        pg.select_option('#fxin .vrcs[data-vrck="vrc_test_k1"] [data-vrcg]', '')
        pg.evaluate(WAIT_FRAMES)

        # Search (.vrcq): filter, disabled group dropdown, keydown capture, empty miss, clear
        q_sel = '#fxin .vrcs[data-vrck="vrc_test_k1"] .vrcq'
        pg.click(q_sel)
        pg.fill(q_sel, 'Cutoff')
        pg.evaluate(WAIT_FRAMES)
        q_hit = J(
            R,
            "(()=>{"
            "const v=document.querySelector('#fxin .vrcs[data-vrck=\"vrc_test_k1\"]');"
            "const q=v.querySelector('.vrcq');"
            "let bubbled=false;const fn=()=>{bubbled=true};document.addEventListener('keydown',fn);"
            "q.dispatchEvent(new KeyboardEvent('keydown',{key:' ',bubbles:true,cancelable:true}));"
            "document.removeEventListener('keydown',fn);"
            "return{"
            "  focused:document.activeElement===q,"
            "  grpDis:v.querySelector('[data-vrcg]')?.disabled,"
            "  cnt:v.querySelector('.vrcn')?.textContent||'',"
            "  items:v.querySelectorAll('.vrcg [data-c]').length,"
            "  bubbled"
            "};"
            "})()",
        )
        pg.fill(q_sel, 'zzz_no_such_param')
        pg.evaluate(WAIT_FRAMES)
        q_miss = R("document.querySelector('#fxin .vrcs[data-vrck=vrc_test_k1] .vrcg')?.textContent||''")
        pg.fill(q_sel, '')
        pg.evaluate(WAIT_FRAMES)
        q_clr = J(
            R,
            "(()=>({"
            "grpDis:document.querySelector('#fxin .vrcs[data-vrck=vrc_test_k1] [data-vrcg]')?.disabled,"
            "cnt:document.querySelector('#fxin .vrcs[data-vrck=vrc_test_k1] .vrcn')?.textContent||''"
            "}))()",
        )
        ok(
            q_hit['focused']
            and q_hit['grpDis'] is True
            and q_hit['cnt'] == '1 / 41'
            and q_hit['items'] == 1
            and q_hit['bubbled'] is False,
            'Search filters controls, disables group select, keeps focus, and blocks keydown shortcuts',
            q_hit,
        )
        ok(
            'No parameter has that name.' in q_miss and q_clr['grpDis'] is False and q_clr['cnt'] == '41',
            'Search shows empty message on miss and restores all 41 controls when cleared',
            {'miss': q_miss, 'clr': q_clr},
        )

        # Preset select -> plugpreset IPC + vrcApply + sp.vrcPre
        pg.select_option('#fxin .vrcs[data-vrck="vrc_test_k1"] [data-vrcpre]', '1')
        pg.evaluate(WAIT_FRAMES)
        pre_res = J(
            R,
            "(()=>({"
            "vrcPre:S.tracks[0].inst.vst3.vrcPre,"
            "cutV:VRC.k.get('vrc_test_k1').v.get(3),"
            "cutTxt:document.querySelector('#fxin .vrcs [data-c=\"fx:vrc:vrc_test_k1:3\"] output')?.textContent||'',"
            "called:window.__vrcLog.some(x=>x.c==='plugpreset'&&x.a&&x.a.i===1)"
            "}))()",
        )
        ok(
            pre_res['called']
            and pre_res['vrcPre'] == 1
            and abs(pre_res['cutV'] - 0.75) < 1e-6
            and '750 Hz' in pre_res['cutTxt'],
            'Preset select calls plugpreset, records sp.vrcPre, and applies returned vals to DOM',
            pre_res,
        )

        # vrcPoll (same:false updates, same:true skips) + vrcWinPaint + VRC.old error handling
        poll_win = pg.evaluate(
            """async ()=>{
              return await AudioLab.run(`(async()=>{
                await vrcPoll('vrc_test_k1');
                const afterDiff=VRC.k.get('vrc_test_k1').v.get(3);
                const afterDiffTxt=document.querySelector('#fxin .vrcs [data-c="fx:vrc:vrc_test_k1:3"] output')?.textContent||'';
                window.__vrcPollResp={ok:true,same:true,vals:[[3,0.11,'110 Hz']]};
                await vrcPoll('vrc_test_k1');
                const afterSame=VRC.k.get('vrc_test_k1').v.get(3);
                NBF.m.set('vrc_test_k1',{key:'vrc_test_k1'});
                vrcWinPaint();
                const b=document.querySelector('#fxin [data-vrcwk="vrc_test_k1"]');
                const openSt={on:b.classList.contains('on'),ap:b.getAttribute('aria-pressed'),dis:b.disabled};
                NBF.m.delete('vrc_test_k1');
                NBE.on=false;vrcWinPaint();
                const closedSt={on:b.classList.contains('on'),ap:b.getAttribute('aria-pressed'),dis:b.disabled};
                NBE.on=true;vrcWinPaint();
                await vrcFetch('vrc_old_k');
                const oldFlag=VRC.old;
                VRC.old=false;
                return JSON.stringify({afterDiff,afterDiffTxt,afterSame,openSt,closedSt,oldFlag});
              })()`);
            }"""
        )
        pw = json.loads(poll_win)
        ok(
            abs(pw['afterDiff'] - 0.85) < 1e-6
            and '850 Hz' in pw['afterDiffTxt']
            and abs(pw['afterSame'] - 0.85) < 1e-6,
            'vrcPoll applies updated vals on same:false and skips overwrite on same:true',
            pw,
        )
        ok(
            pw['openSt'] == {'on': True, 'ap': 'true', 'dis': False}
            and pw['closedSt'] == {'on': False, 'ap': 'false', 'dis': True}
            and pw['oldFlag'] is True,
            'vrcWinPaint syncs .on/aria-pressed/disabled with NBF.m & NBE.on; unknown plugparams sets VRC.old',
            pw,
        )

        # Test rcEnsure(..., vst) prefill + rcTarget off-page VST3 param + VST3 .vrct Map-mode passthrough
        vst_rc = J(
            R,
            "(()=>{"
            "const dummy={};"
            "const R=rcEnsure(dummy,'','inst',{key:'vrc_test_k1'});"
            "const s0=R.pages[0].s;"
            "const offCid='fx:vrc:vrc_test_k1:42';"
            "const inCt=CT.has(offCid);"
            "const tgt=rcTarget(offCid);"
            "const beforeV=tgt?tgt.get():null;"
            "if(tgt)tgt.set(0.9);"
            "const afterV=VRC.k.get('vrc_test_k1').v.get(42);"
            "const queued=VRC.q.get('vrc_test_k1')?.get(42);"
            "RC.map={t:S.tracks[0].id,f:'inst',i:0};document.body.classList.add('rcmap');"
            "const vrct=document.querySelector('#fxin .vrcs[data-vrck=\"vrc_test_k1\"] .vrct');"
            "vrct.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,cancelable:true,button:0}));"
            "const mapKept=!!RC.map;"
            "RC.map=null;document.body.classList.remove('rcmap');"
            "return{s0,inCt,beforeV,afterV,queued,mapKept};"
            "})()",
        )
        ok(
            len(vst_rc['s0']) == 8
            and vst_rc['s0'][0] == 'fx:vrc:vrc_test_k1:2'
            and 'fx:vrc:vrc_test_k1:5' not in vst_rc['s0'],
            'rcEnsure(D,h,fid,vst) prefills first 8 non-read-only VST3 parameters',
            vst_rc['s0'],
        )
        ok(
            vst_rc['inCt'] is False
            and abs(vst_rc['beforeV'] - 0.25) < 1e-6
            and abs(vst_rc['afterV'] - 0.9) < 1e-6
            and abs(vst_rc['queued'] - 0.9) < 1e-6
            and vst_rc['mapKept'] is True,
            'rcTarget drives off-page VST3 params via VRC.k/vrcQueue and .vrcs .vrct preserves RC.map',
            vst_rc,
        )

        # Clean up mocked VST3 engine & restore built-in instrument + add built-in delay effect
        fx_info = J(
            R,
            "(()=>{"
            "VRC.q.clear();VRC.k.delete('vrc_test_k1');"
            "window.audiolabDesktop=window.__vrcOrigDesk;"
            "NBE.on=window.__vrcOrigNbe.on;NBE.ready=window.__vrcOrigNbe.ready;"
            "NBEP.a=window.__vrcOrigNbe.a;NBEP.w=window.__vrcOrigNbe.w;"
            "const t=S.tracks[0];"
            "t.inst=window.__vrcOrigInst;"
            "delete t.inst.rc;delete t.inst.modOpen;"
            "t.mods=[];"
            "const fx=mkFx('delay');"
            "t.fx=[fx];"
            "selT=t.id;renderFx();"
            "return{tid:String(t.id),fxId:String(fx.id)};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        tid, fx_id = fx_info['tid'], fx_info['fxId']

        # ---- 4. Stage 2 — Remote Controls (built-in instrument & effect) ----
        rc_init = J(
            R,
            f"(()=>({{"
            f"instBtn:!!document.querySelector('#fxin .devh .vrchb button.vrcr[data-vrcr=\"{tid}\"][data-vrcf=\"inst\"]'),"
            f"fxBtn:!!document.querySelector('#fxin .devh .vrchb button.vrcr[data-vrcr=\"{tid}\"][data-vrcf=\"{fx_id}\"]')"
            f"}}))()",
        )
        ok(
            rc_init['instBtn'] and rc_init['fxBtn'],
            'Stage 2: both built-in instrument and effect render rail button.vrcr in .devh > .vrchb',
            rc_init,
        )

        # Open Remote Controls on instrument via rail button
        rc_btn_pt = elem_center(pg, f'#fxin button.vrcr[data-vrcr="{tid}"][data-vrcf="inst"]')
        if rc_btn_pt:
            pg.mouse.click(rc_btn_pt['x'], rc_btn_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        rc_open = J(
            R,
            f"(()=>{{const t=S.tracks[0];const R=t.inst.rc;"
            f"const p=document.querySelector('#fxin .dev.rcon .devb > .rcp[data-rct=\"{tid}\"][data-rcf=\"inst\"]');"
            f"const b=document.querySelector('#fxin button.vrcr[data-vrcr=\"{tid}\"][data-vrcf=\"inst\"]');"
            f"const dfvChild=p&&p.closest('.dev')?.querySelector('.dfv > :not(.rcp)');"
            f"const filled=(R&&R.pages[0].s||[]).filter(Boolean);"
            f"return{{"
            f"  hasPanel:!!p,open:!!(R&&R.open),title:p?.querySelector('.rcph b')?.textContent||'',"
            f"  btnOn:b?.classList.contains('on'),ap:b?.getAttribute('aria-pressed'),"
            f"  filledLen:filled.length,firstCid:filled[0]||null,"
            f"  dfvHidden:!dfvChild||getComputedStyle(dfvChild).display==='none'"
            f"}};}})()",
        )
        ok(
            rc_open['hasPanel']
            and rc_open['open']
            and rc_open['title'] == 'Page 1'
            and rc_open['btnOn'] is True
            and rc_open['ap'] == 'true'
            and rc_open['filledLen'] >= 2
            and rc_open['dfvHidden'],
            'Clicking [data-vrcr] opens .dev.rcon .rcp with Page 1 pre-filled from rcCids and hides .dfv',
            rc_open,
        )

        # Pass-through: turning fx:rc:inst:0 writes real control & repaints it; ct2pa matches
        # Also open RC on delay effect and check effect ct2pa pass-through
        fx_rc_pt = elem_center(pg, f'#fxin button.vrcr[data-vrcr="{tid}"][data-vrcf="{fx_id}"]')
        if fx_rc_pt:
            pg.mouse.click(fx_rc_pt['x'], fx_rc_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        rc_pass = J(
            R,
            f"(()=>{{const t=S.tracks[0];"
            f"const cid=t.inst.rc.pages[0].s[0];"
            f"const rcC=CT.get('fx:rc:inst:0'),realC=CT.get(cid);"
            f"const before=realC.get();"
            f"const n0=realC.spec.n(before);"
            f"const target=realC.spec.v(n0>0.5?0.2:0.8);"
            f"rcC.set(target);"
            f"const after=realC.get();"
            f"const realEl=document.querySelector('[data-c=\"'+vrcEsc(cid)+'\"]');"
            f"const domTxt=realEl?.querySelector('output')?.textContent||'';"
            f"const expTxt=realC.spec.f(after)+(realC.kind==='cs'&&realC.spec===SPEC_VOL?' dB':'');"
            f"const paRc=ct2pa('fx:rc:inst:0',t),paReal=ct2pa(cid,t);"
            f"const fObj=t.fx[0];const fxCid=fObj.rc.pages[0].s[0];"
            f"const fxPaRc=ct2pa('fx:rc:{fx_id}:0',t),fxPaReal=ct2pa(fxCid,t);"
            f"return{{cid,before,target,after,domTxt,expTxt,paRc,paReal,fxCid,fxPaRc,fxPaReal}};}})()",
        )
        ok(
            abs(rc_pass['after'] - rc_pass['target']) < 1e-4
            and rc_pass['after'] != rc_pass['before']
            and rc_pass['domTxt'] == rc_pass['expTxt'],
            'Remote Control knob writes through to real control and repaints its DOM output',
            rc_pass,
        )
        ok(
            rc_pass['paRc'] is not None
            and rc_pass['paRc'] == rc_pass['paReal']
            and rc_pass['fxPaRc'] is not None
            and rc_pass['fxPaRc'] == rc_pass['fxPaReal']
            and rc_pass['fxPaRc'].startswith(f'f:{tid}:{fx_id}:'),
            'ct2pa resolves fx:rc:<fid>:<i> to the real parameter on both instrument and effect',
            {'inst': [rc_pass['paRc'], rc_pass['paReal']], 'fx': [rc_pass['fxPaRc'], rc_pass['fxPaReal']]},
        )

        # Single-page tab context menu on delay effect: Rename page… present, Remove page absent
        fx_tab_pt = elem_center(pg, f'#fxin .rcp[data-rcf="{fx_id}"] [data-rcpg="0"]')
        if fx_tab_pt:
            pg.mouse.click(fx_tab_pt['x'], fx_tab_pt['y'], button='right')
            pg.evaluate(WAIT_FRAMES)
        single_menu = J(
            R,
            "(()=>{"
            "const m=document.getElementById('ctxm');"
            "const txt=m&&!m.hidden?m.textContent:'';"
            "if(typeof closeMenu==='function')closeMenu();"
            "return{hasRename:txt.includes('Rename page'),hasRemove:txt.includes('Remove page')};"
            "})()",
        )
        ok(
            single_menu['hasRename'] and not single_menu['hasRemove'],
            'Single-page tab context menu offers Rename page… and omits Remove page',
            single_menu,
        )

        # Add Page 2 on instrument via [data-rcpg="add"]
        add_pg_pt = elem_center(pg, '#fxin .rcp[data-rcf="inst"] [data-rcpg="add"]')
        if add_pg_pt:
            pg.mouse.click(add_pg_pt['x'], add_pg_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        pg2_st = J(
            R,
            "(()=>{"
            "const R=S.tracks[0].inst.rc;"
            "const p=document.querySelector('#fxin .rcp[data-rcf=\"inst\"]');"
            "return{pages:R.pages.length,pg:R.pg,name:R.pages[1]?.n,free:p.querySelectorAll('.rcfree').length};"
            "})()",
        )
        ok(
            pg2_st == {'pages': 2, 'pg': 1, 'name': 'Page 2', 'free': 8},
            'Clicking ＋ adds Page 2 with 8 free slots and switches to it',
            pg2_st,
        )

        # Rename Page 1 via context menu + Enter, then test Escape cancel
        tab0_pt = elem_center(pg, '#fxin .rcp[data-rcf="inst"] [data-rcpg="0"]')
        if tab0_pt:
            pg.mouse.click(tab0_pt['x'], tab0_pt['y'], button='right')
            pg.evaluate(WAIT_FRAMES)
        ren_click = J(
            R,
            "(()=>{"
            "const btns=[...document.querySelectorAll('#ctxm button[data-i]')];"
            "const labels=btns.map(b=>b.textContent.trim());"
            "const ren=btns.find(b=>b.textContent.includes('Rename page'));"
            "if(ren)ren.click();"
            "return{labels,clicked:!!ren};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        pg.keyboard.type('Macro Bass')
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAMES)
        renamed_n = R("S.tracks[0].inst.rc.pages[0].n")

        # Cancel rename with Escape
        tab0_pt2 = elem_center(pg, '#fxin .rcp[data-rcf="inst"] [data-rcpg="0"]')
        if tab0_pt2:
            pg.mouse.click(tab0_pt2['x'], tab0_pt2['y'], button='right')
            pg.evaluate(WAIT_FRAMES)
        R("[...document.querySelectorAll('#ctxm button[data-i]')].find(b=>b.textContent.includes('Rename page'))?.click()")
        pg.evaluate(WAIT_FRAMES)
        pg.keyboard.type('Cancelled')
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAMES)
        after_esc_n = R("S.tracks[0].inst.rc.pages[0].n")
        ok(
            any('Remove page' in l for l in ren_click['labels'])
            and renamed_n == 'Macro Bass'
            and after_esc_n == 'Macro Bass',
            'Multi-page tab menu shows Rename/Remove; Rename commits on Enter and cancels on Escape',
            {'labels': ren_click['labels'], 'renamed': renamed_n, 'afterEsc': after_esc_n},
        )

        # Remove Page 2 via context menu, then Undo restores it
        tab1_pt = elem_center(pg, '#fxin .rcp[data-rcf="inst"] [data-rcpg="1"]')
        if tab1_pt:
            pg.mouse.click(tab1_pt['x'], tab1_pt['y'], button='right')
            pg.evaluate(WAIT_FRAMES)
        R("[...document.querySelectorAll('#ctxm button[data-i]')].find(b=>b.textContent.includes('Remove page'))?.click()")
        pg.evaluate(WAIT_FRAMES)
        after_rm = R("S.tracks[0].inst.rc.pages.length")
        R("undo()")
        pg.evaluate(WAIT_FRAMES)
        after_undo_rm = R("S.tracks[0].inst.rc.pages.length")
        ok(
            after_rm == 1 and after_undo_rm == 2,
            'Remove page deletes the tab and undo() restores it',
            {'afterRm': after_rm, 'afterUndo': after_undo_rm},
        )

        # Switch to Page 2 and test Map mode (enter, cross-device reject, Esc cancel, same-device map, Clear + Undo)
        tab1_pt2 = elem_center(pg, '#fxin .rcp[data-rcf="inst"] [data-rcpg="1"]')
        if tab1_pt2:
            pg.mouse.click(tab1_pt2['x'], tab1_pt2['y'])
            pg.evaluate(WAIT_FRAMES)
        free0_pt = elem_center(pg, '#fxin .rcp[data-rcf="inst"] .rcfree[data-rcslot="0"]')
        if free0_pt:
            pg.mouse.click(free0_pt['x'], free0_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        map_enter = J(
            R,
            "(()=>{"
            "const b=document.querySelector('#fxin .rcp[data-rcf=\"inst\"] .rcfree[data-rcslot=\"0\"]');"
            "return{hasMap:!!RC.map,bodyCls:document.body.classList.contains('rcmap'),txt:b?.textContent||'',on:b?.classList.contains('on')};"
            "})()",
        )
        ok(
            map_enter['hasMap']
            and map_enter['bodyCls']
            and 'Click a control' in map_enter['txt']
            and map_enter['on'],
            'Clicking free slot enters RC.map, sets body.rcmap, and shows "Click a control…"',
            map_enter,
        )

        # Cross-device click on delay effect control is rejected (RC.map remains active, slot stays null)
        cross_res = J(
            R,
            f"(()=>{{const fxDev=document.querySelector('#fxin [data-vrcr=\"{tid}\"][data-vrcf=\"{fx_id}\"]').closest('.dev');"
            f"const fxCtl=[...fxDev.querySelectorAll('[data-c]')].find(el=>!el.closest('.rcp')&&!/^fx:rc:/.test(el.dataset.c));"
            f"fxCtl.dispatchEvent(new PointerEvent('pointerdown',{{bubbles:true,cancelable:true,button:0}}));"
            f"return{{stillMap:!!RC.map,slot0:S.tracks[0].inst.rc.pages[1].s[0],fxCtlCid:fxCtl.dataset.c}};}})()",
        )
        ok(
            cross_res['stillMap'] is True and cross_res['slot0'] is None,
            'Map mode rejects a control on a different device without mapping or cancelling',
            cross_res,
        )

        # Escape cancels Map mode
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAMES)
        esc_res = J(R, "(()=>({map:RC.map,bodyCls:document.body.classList.contains('rcmap')}))()")
        ok(esc_res['map'] is None and esc_res['bodyCls'] is False, 'Escape cancels RC.map and removes body.rcmap', esc_res)

        # Re-enter Map mode on slot 0 and map a control of the SAME device (instrument)
        free0_pt2 = elem_center(pg, '#fxin .rcp[data-rcf="inst"] .rcfree[data-rcslot="0"]')
        if free0_pt2:
            pg.mouse.click(free0_pt2['x'], free0_pt2['y'])
            pg.evaluate(WAIT_FRAMES)
        same_res = J(
            R,
            f"(()=>{{const instDev=document.querySelector('#fxin [data-vrcr=\"{tid}\"][data-vrcf=\"inst\"]').closest('.dev');"
            f"const k=[...instDev.querySelectorAll('[data-c]')].find(el=>!el.closest('.rcp')&&!/^fx:rc:/.test(el.dataset.c));"
            f"const cid=k.dataset.c;"
            f"k.dispatchEvent(new PointerEvent('pointerdown',{{bubbles:true,cancelable:true,button:0}}));"
            f"return{{cid,mapped:S.tracks[0].inst.rc.pages[1].s[0],map:RC.map,"
            f"  hasRck:!!document.querySelector('#fxin .rcp[data-rcf=\"inst\"] .rck[data-rcslot=\"0\"]')}};}})()",
        )
        ok(
            same_res['mapped'] == same_res['cid'] and same_res['map'] is None and same_res['hasRck'],
            'Map mode binds same-device control to slot 0, exits RC.map, and renders .rck knob',
            same_res,
        )

        # Right-click mapped slot -> Map to another control… & Clear; Clear + Undo
        rck0_pt = elem_center(pg, '#fxin .rcp[data-rcf="inst"] .rck[data-rcslot="0"]')
        if rck0_pt:
            pg.mouse.click(rck0_pt['x'], rck0_pt['y'], button='right')
            pg.evaluate(WAIT_FRAMES)
        clr_res = J(
            R,
            "(()=>{"
            "const btns=[...document.querySelectorAll('#ctxm button[data-i]')];"
            "const labels=btns.map(b=>b.textContent.trim());"
            "const clr=btns.find(b=>b.textContent.trim()==='Clear');"
            "if(clr)clr.click();"
            "return{labels,afterClear:S.tracks[0].inst.rc.pages[1].s[0],"
            "  isFree:!!document.querySelector('#fxin .rcp[data-rcf=\"inst\"] .rcfree[data-rcslot=\"0\"]')};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        R("undo()")
        pg.evaluate(WAIT_FRAMES)
        after_undo_clr = R("S.tracks[0].inst.rc.pages[1].s[0]")
        ok(
            any('Map to another control' in l for l in clr_res['labels'])
            and 'Clear' in clr_res['labels']
            and clr_res['afterClear'] is None
            and clr_res['isFree']
            and after_undo_clr == same_res['cid'],
            'Knob right-click Clear resets slot to free ＋ and undo() restores the mapping',
            {'clr': clr_res, 'afterUndo': after_undo_clr},
        )

        # Close Remote Controls on instrument via rail button
        rc_close_pt = elem_center(pg, f'#fxin button.vrcr[data-vrcr="{tid}"][data-vrcf="inst"]')
        if rc_close_pt:
            pg.mouse.click(rc_close_pt['x'], rc_close_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        rc_closed = J(
            R,
            "(()=>({open:S.tracks[0].inst.rc.open,panel:!!document.querySelector('#fxin .rcp[data-rcf=\"inst\"]')}))()",
        )
        ok(rc_closed == {'open': False, 'panel': False}, 'Clicking [data-vrcr] again closes Remote Controls', rc_closed)

        # ---- 5. Stage 3 & 4 — Per-Device Modulators ----
        md_base = J(
            R,
            f"(()=>{{const t=S.tracks[0];"
            f"const legacyCol=modColHtml(t);"
            f"const masterT={{id:'m',kind:'master',fx:[{{id:'mf1',type:'delay',p:{{}}}}]}};"
            f"const masterH=mdDev('<div class=\"dev\"><div class=\"devh\"></div><div class=\"devb\"></div></div>',masterT,'mf1');"
            f"return{{"
            f"  legacyEmpty:legacyCol==='',"
            f"  masterUntouched:!masterH.includes('vrcm2'),"
            f"  instBtn:!!document.querySelector('#fxin .devh .vrchb button.vrcm2[data-vrcm=\"{tid}\"][data-vrcf=\"inst\"]'),"
            f"  fxBtn:!!document.querySelector('#fxin .devh .vrchb button.vrcm2[data-vrcm=\"{tid}\"][data-vrcf=\"{fx_id}\"]')"
            f"}};}})()",
        )
        ok(
            md_base['legacyEmpty'] and md_base['masterUntouched'] and md_base['instBtn'] and md_base['fxBtn'],
            'Stage 3/4: modColHtml(t) suppressed when mdOn(), master skipped, non-master devices get .vrcm2',
            md_base,
        )

        # Open modulators on instrument via rail button; add 3 modulators to verify column auto-expansion
        md_btn_pt = elem_center(pg, f'#fxin button.vrcm2[data-vrcm="{tid}"][data-vrcf="inst"]')
        if md_btn_pt:
            pg.mouse.click(md_btn_pt['x'], md_btn_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        md_col_expand = J(
            R,
            f"(()=>{{const t=S.tracks[0];"
            f"const initAdds=document.querySelectorAll('#fxin .mdin[data-mdf=\"inst\"] .madd2').length;"
            f"mdiAdd(t,'inst','lfo');mdiAdd(t,'inst','rnd');mdiAdd(t,'inst','env');"
            f"const col=document.querySelector('#fxin .dev > .modcol.vrcmod.mdin[data-mdf=\"inst\"]');"
            f"const grid=col&&col.querySelector('.mdgrid');"
            f"const slots=col?col.querySelectorAll('.mcard.mslot').length:0;"
            f"const adds=col?col.querySelectorAll('.madd2').length:0;"
            f"const btn=document.querySelector('#fxin button.vrcm2[data-vrcm=\"{tid}\"][data-vrcf=\"inst\"]');"
            f"const edOpen=!!col?.querySelector('.mded');"
            f"return{{"
            f"  initAdds,inDev:!!col,mdc:grid?.style.getPropertyValue('--mdc'),"
            f"  slots,adds,btnHas:btn?.classList.contains('has'),"
            f"  badge:btn?.querySelector('i')?.textContent||'',edOpen"
            f"}};}})()",
        )
        pg.evaluate(WAIT_FRAMES)
        ok(
            md_col_expand['initAdds'] == 3
            and md_col_expand['inDev']
            and md_col_expand['mdc'] == '2'
            and md_col_expand['slots'] == 3
            and md_col_expand['adds'] == 3
            and md_col_expand['btnHas']
            and md_col_expand['badge'] == '3'
            and md_col_expand['edOpen'],
            'Stage 4: 3 modulators expand mdgrid from 1 to 2 columns (3 tiles + 3 ＋), badge shows 3, editor opens',
            md_col_expand,
        )

        # Toggle editor closed via [data-mdx], then click a slot to re-open
        mdx_pt = elem_center(pg, '#fxin .mdin[data-mdf="inst"] [data-mdx]')
        if mdx_pt:
            pg.mouse.click(mdx_pt['x'], mdx_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        ed_closed = R("!!document.querySelector('#fxin .mdin[data-mdf=\"inst\"] .mded')")
        slot0_pt = elem_center(pg, '#fxin .mdin[data-mdf="inst"] .mcard.mslot .msn')
        if slot0_pt:
            pg.mouse.click(slot0_pt['x'], slot0_pt['y'])
            pg.evaluate(WAIT_FRAMES)
        ed_reopened = R("!!document.querySelector('#fxin .mdin[data-mdf=\"inst\"] .mded')")
        ok(ed_closed is False and ed_reopened is True, 'Clicking [data-mdx] closes .mded and clicking a slot reopens it', {'closed': ed_closed, 'reopened': ed_reopened})

        # Legacy modulator ownership migration (mdDevOf / mdTag) & dual-panel rendering + modPaint scopes
        md_dual = J(
            R,
            f"(()=>{{const t=S.tracks[0];"
            f"const mFx=modNew('lfo');delete mFx.dev;mFx.routes=[{{pid:'f:{tid}:{fx_id}:mix',d:0.4}}];"
            f"const mInst=modNew('env');delete mInst.dev;mInst.routes=[{{pid:'i:{tid}:gain',d:0.2}}];"
            f"const dFx=mdDevOf(t,mFx),dInst=mdDevOf(t,mInst);"
            f"t.mods.push(mFx);"
            f"t.fx[0].modOpen=true;"
            f"renderFx();"
            f"const taggedDev=mFx.dev;"
            f"const instCount=document.querySelectorAll('#fxin .mdin[data-mdf=\"inst\"] .mcard.mslot').length;"
            f"const fxCount=document.querySelectorAll('#fxin .mdin[data-mdf=\"{fx_id}\"] .mcard.mslot').length;"
            f"for(const m of t.mods)MOD.hist.set(m.id,Array.from({{length:120}},(_,i)=>Math.sin(i/10)));"
            f"return{{dFx,dInst,taggedDev,instCount,fxCount}};}})()",
        )
        pg.evaluate(WAIT_FRAMES)
        md_ink = J(
            R,
            f"(()=>{{modPaint();"
            f"const inkOf=sel=>{{"
            f"  const cv=document.querySelector(sel);"
            f"  if(!cv||!cv.width||!cv.height)return 0;"
            f"  const d=cv.getContext('2d').getImageData(0,0,cv.width,cv.height).data;"
            f"  let n=0;for(let i=3;i<d.length;i+=4)if(d[i]>40)n++;return n;"
            f"}};"
            f"return{{"
            f"  inkInst:inkOf('#fxin .mdin[data-mdf=\"inst\"] canvas.mscope'),"
            f"  inkFx:inkOf('#fxin .mdin[data-mdf=\"{fx_id}\"] canvas.mscope')"
            f"}};}})()",
        )
        ok(
            md_dual['dFx'] == fx_id
            and md_dual['dInst'] == 'inst'
            and md_dual['taggedDev'] == fx_id
            and md_dual['instCount'] == 3
            and md_dual['fxCount'] == 1,
            'mdDevOf/mdTag migrate legacy modulators by route and partition slots per device',
            md_dual,
        )
        ok(
            md_ink['inkInst'] > 10 and md_ink['inkFx'] > 10,
            'modPaint draws live scope waveforms on BOTH open device modulator panels',
            md_ink,
        )

        # Stage 3 fallback: UI.mdInOff=true puts .modcol.vrcmod outside .dev (before it)
        md_s3 = J(
            R,
            "(()=>{"
            "UI.mdInOff=true;renderFx();"
            "const col=document.querySelector('#fxin > .modcol.vrcmod[data-mdf=\"inst\"]');"
            "const inDev=!!document.querySelector('#fxin .dev > .modcol.mdin');"
            "const colBtn=col&&col.querySelector('[data-mo=\"col\"]');"
            "const colBtnHidden=!colBtn||getComputedStyle(colBtn).display==='none';"
            "UI.mdInOff=false;renderFx();"
            "return{outside:!!col,isMdin:col?col.classList.contains('mdin'):null,inDev,colBtnHidden};"
            "})()",
        )
        ok(
            md_s3['outside'] and md_s3['isMdin'] is False and md_s3['inDev'] is False and md_s3['colBtnHidden'],
            'UI.mdInOff=true renders stage 3 .modcol.vrcmod outside .dev and hides [data-mo="col"]',
            md_s3,
        )

        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_kill_switches(b, root):
    print('\n=== Run 2: Kill switches (UI.vrcRcOff / UI.vrcModOff / UI.vrcOff) ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('vrc_r2')])
    try:
        # 1. UI.vrcRcOff = true
        k_rc = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];selT=t.id;"
            "t.inst.rc={pg:0,open:true,pages:[{n:'Page 1',s:Array(8).fill(null)}]};"
            "UI.vrcRcOff=true;UI.vrcModOff=false;UI.vrcOff=false;renderFx();"
            "const res={"
            "  vrcOn:vrcOn(),rcOn:rcOn(),mdOn:mdOn(),"
            "  hasVrcr:!!document.querySelector('#fxin .vrcr'),"
            "  hasRcp:!!document.querySelector('#fxin .rcp'),"
            "  hasVrcm:!!document.querySelector('#fxin .vrcm2')"
            "};"
            "UI.vrcRcOff=false;"
            "return res;"
            "})()",
        )
        ok(
            k_rc == {'vrcOn': True, 'rcOn': False, 'mdOn': True, 'hasVrcr': False, 'hasRcp': False, 'hasVrcm': True},
            'UI.vrcRcOff=true disables Remote Controls (.vrcr/.rcp) while keeping VRC & Modulators',
            k_rc,
        )

        # 2. UI.vrcModOff = true -> restores legacy top-of-chain modColHtml(t)
        k_md = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];t.mods=[modNew('lfo')];"
            "UI.vrcModOff=true;UI.vrcOff=false;UI.modC=false;renderFx();"
            "const res={"
            "  vrcOn:vrcOn(),rcOn:rcOn(),mdOn:mdOn(),"
            "  hasVrcm:!!document.querySelector('#fxin .vrcm2'),"
            "  hasVrcr:!!document.querySelector('#fxin .vrcr'),"
            "  hasLegacyMod:!!document.querySelector('#fxin > .dev.modcol:not(.vrcmod)'),"
            "  legacyHtmlLen:modColHtml(t).length"
            "};"
            "UI.vrcModOff=false;"
            "return res;"
            "})()",
        )
        ok(
            k_md['vrcOn'] is True
            and k_md['rcOn'] is True
            and k_md['mdOn'] is False
            and k_md['hasVrcm'] is False
            and k_md['hasVrcr'] is True
            and k_md['hasLegacyMod'] is True
            and k_md['legacyHtmlLen'] > 50,
            'UI.vrcModOff=true disables per-device .vrcm2 and restores legacy modColHtml column',
            k_md,
        )

        # 3. UI.vrcOff = true -> disables all VRC stages and restores legacy VST3 Open window button
        k_all = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.vst3)),{preset:'vst3',gain:0,vst3:{name:'OffPlug',vendor:'Lab',path:'/tmp/OffPlug.vst3',key:'vrc_off_k'}});"
            "UI.vrcOff=true;renderFx();"
            "const res={"
            "  vrcOn:vrcOn(),rcOn:rcOn(),mdOn:mdOn(),"
            "  hasVrcs:!!document.querySelector('#fxin .vrcs'),"
            "  hasVrchb:!!document.querySelector('#fxin .vrchb'),"
            "  hasVrcr:!!document.querySelector('#fxin .vrcr'),"
            "  hasVrcm:!!document.querySelector('#fxin .vrcm2'),"
            "  hasLegacyOpen:!!document.querySelector('#fxin [data-nbvw]'),"
            "  hasLegacyMod:!!document.querySelector('#fxin > .dev.modcol:not(.vrcmod)')"
            "};"
            "UI.vrcOff=false;"
            "return res;"
            "})()",
        )
        ok(
            k_all == {
                'vrcOn': False,
                'rcOn': False,
                'mdOn': False,
                'hasVrcs': False,
                'hasVrchb': False,
                'hasVrcr': False,
                'hasVrcm': False,
                'hasLegacyOpen': True,
                'hasLegacyMod': True,
            },
            'UI.vrcOff=true disables all VRC stages and restores legacy VST3 Open window button & Modulators column',
            k_all,
        )

        ok(len(logs) == 0, 'Run 2: zero console/page errors', logs)
    finally:
        ctx.close()


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            run_default(b, root)
            run_kill_switches(b, root)
        finally:
            b.close()
    print(f'\nSummary: {N[0] - len(FAIL)}/{N[0]} passed', flush=True)
    if FAIL:
        print('Failed:\n  ' + '\n  '.join(FAIL), flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
