#!/usr/bin/env python3
# for: task GEM-87
# target: task MDB (19 Dec 2026, v1.751 / v1.754 / v1.755 / v1.757: bin on each modulator tile & no ✕ remove in open modulator; dot-and-arrow MAP button on slots & open editor + ＋ target menu; click-then-line to link with knob snap & label; line stops at end dot rim at every interface size 75%/100%/125%/150%/175%; right-click, Esc, outside-click & toggle-off cancel without linking or opening context menu; undo restores binned modulator; UI.mdInOff fallback)
"""Task MDB (Modulators bin, MAP button, click-then-line linking & multi-scale geometry):
   - Run 1 — Default boot (UI.mdInOff unset/false, scale=100, xlt=false, pm=3, web mode):
     * API, constants & stylesheet:
       - MDI_ARR, MDI_BIN, MDL, mdlPaint, mdlKick, mdlStop, mdIn, mdiAdd, mdiKey, mdiSel,
         mdOn() are all defined; mdOn() is true.
       - #mdiCss is mounted and styles #mdLine i as width:1000px / height:2px (zoom-safe
         scaleX geometry), #mdLine b as 10x10px end dot, .mslot .mbin, and .mmap .mml.
     * Opening built-in modulators & adding modulators:
       - Clicking the device rail Modulators button [data-vrcm][data-vrcf=inst] opens
         .modcol.vrcmod.mdin inside the device frame with empty .mslot.madd2 (＋) slots.
       - Clicking .madd2 opens #ctxm with 'Add a modulator' choices (then closed).
       - Adding LFO and Envelope modulators populates .mcard.mslot tiles and opens .mded.
     * v1.751 — Bin on each modulator tile, no ✕ remove in the open modulator:
       - Every .mcard.mslot has <button data-mo=del class=mbin> with SVG bin icon (no ✕)
         and <button data-mo=map class=mmap> with SVG arrow + <em class=mml>MAP</em>.
       - Open editor (.mded) has <button data-mdx>‹</button> close button and ZERO
         [data-mo=del] remove buttons (verified on both LFO and Envelope editors).
       - .mded .mct .mmap has dot-and-arrow SVG + MAP label; zero 🎯 emoji anywhere in
         .mdin (empty-target hint uses <span class=mdia><svg>).
       - Clicking [data-mdx] closes .mded without removing the modulator.
       - Clicking .mslot .mbin removes only that modulator; undo() restores it cleanly.
       - Clicking ＋ ([data-mlo=tgt]) in .mded opens #ctxm where 'Click a knob instead'
         has its leading 🎯 stripped and replaced with the MDI_ARR SVG icon.
     * v1.754 & v1.755 — Click-then-line linking from slot & open editor:
       - Clicking .mslot .mmap sets MOD.map, body.modmap, MDL.from='.mslot', and mounts
         visible #mdLine (fixed, pointer-events:none, z-index:99990) with i, b, span.
       - Moving to empty space clears MDL.tg/.snap and shows
         'Click a knob · right-click or Esc cancels'.
       - Moving over a modulatable #fxin [data-c] knob snaps MDL.tg, sets #mdLine.snap,
         changes label to 'Click to link', and centers #mdLine b on the knob.
       - Left-clicking that knob links a route, clears MOD.map/body.modmap, hides #mdLine,
         and displays target count badge .mslot .msk = '1'.
       - Starting map from .mded .mct .mmap sets MDL.from='.mded', anchors line origin to
         the editor's .mmap.on button, and clicking it again toggles mapping off cleanly.
     * v1.755 — Cancelling mapping without linking or opening a menu:
       - Right-clicking directly on a snapped [data-c] knob cancels mapping, hides #mdLine,
         adds no route, leaves #ctxm hidden, and clears MDL.cx.
       - Pressing Escape cancels mapping and hides #mdLine.
       - Left-clicking outside #fx/#devWin cancels mapping and hides #mdLine.
     * v1.757 — Map line ends at its dot rim at every interface size:
       - Across scales 75%, 100%, 125%, 150%, and 175%:
         * Computed #mdLine i transform uses scaleX((L-5)/1000) with 1000px base width.
         * Actual rendered getBoundingClientRect() line tip stops at the end dot's rim
           (distance from rendered tip to rendered dot center equals dot radius 5*z within
           <= 2.5 px — catching the pre-v1.757 1px-under-zoom overshoot).
         * Snapping onto a visible [data-c] knob aligns #mdLine b center to the knob center.
   - Run 2 — Kill switch UI.mdInOff = true (stage 3 outside panel):
     * Modulator panel renders without .mdin/.mslot/.mbin and retains legacy [data-mo=del]
       ✕ on the card, while MDL click-then-line still starts and cancels on right-click.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskMDB.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const MDI_BIN=' not in SRC
    or 'const MDL=' not in SRC
    or 'function mdlPaint(' not in SRC
    or 'function mdlStop(' not in SRC
):
    print('task MDB is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAMES = (
    "()=>new Promise(res=>{setTimeout(()=>{let n=3;"
    "const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)},25)})"
)
SCALES = [75, 100, 125, 150, 175]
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
        "'typeof MDL===\"object\"&&typeof mdlPaint===\"function\"&&typeof mdIn===\"function\"&&typeof renderFx===\"function\"'"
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


def prepare_inst_track(pg, R):
    """Ensure a non-master track with an instrument and modulatable [data-c] knob is selected and #fx is visible."""
    info = J(
        R,
        "(()=>{"
        "const t=S.tracks.find(x=>x&&x.kind!=='master'&&x.inst)||S.tracks.find(x=>x&&x.kind!=='master');"
        "if(!t)return{ok:false,why:'no track'};"
        "if(typeof devHide==='function')devHide(false);"
        "if(typeof selectTrack==='function')selectTrack(t.id);"
        "t.mods=t.mods||[];"
        "t.inst.modOpen=false;"
        "renderFx();"
        "try{paScan(performance.now())}catch(e){}"
        "return{ok:true,tid:String(t.id),name:t.name||'',instType:t.inst?t.inst.type:''};"
        "})()",
    )
    pg.evaluate(WAIT_FRAMES)
    return info


def find_modulatable_knobs(R):
    """Return visible modulatable #fxin [data-c] controls outside .modcol, with screen centers."""
    return J(
        R,
        "(()=>{"
        "const t=curT();if(!t)return[];"
        "try{paScan(performance.now())}catch(e){}"
        "const out=[],seen=new Set();"
        "for(const el of document.querySelectorAll('#fxin [data-c]')){"
        "if(el.closest('.modcol'))continue;"
        "const r=el.getBoundingClientRect();"
        "if(r.width<10||r.height<10||r.right<10||r.left>window.innerWidth-10||r.bottom<10||r.top>window.innerHeight-10)continue;"
        "const pid=ct2pa(el.dataset.c,t);"
        "if(!pid||!PAREG.has(pid)||seen.has(pid))continue;"
        "seen.add(pid);"
        "out.push({c:el.dataset.c,pid,x:r.left+r.width/2,y:r.top+r.height/2,w:r.width,h:r.height});"
        "if(out.length>=6)break;"
        "}"
        "return out;"
        "})()",
    )


def elem_center(pg, selector):
    return pg.evaluate(
        """(sel)=>{
          const el=document.querySelector(sel);
          if(!el)return null;
          const r=el.getBoundingClientRect();
          if(r.width<=0||r.height<=0)return null;
          return{x:r.left+r.width/2,y:r.top+r.height/2,left:r.left,top:r.top,w:r.width,h:r.height};
        }""",
        selector,
    )


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (UI.mdInOff false/unset, scale=100)
            # ================================================================
            ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('mdb_run1')])
            try:
                # 1. API, constants & stylesheet
                api = J(
                    R,
                    "(()=>({"
                    "mdOn:typeof mdOn==='function'&&mdOn()===true,"
                    "arrSvg:typeof MDI_ARR==='string'&&MDI_ARR.includes('<circle')&&MDI_ARR.includes('<path'),"
                    "binSvg:typeof MDI_BIN==='string'&&MDI_BIN.includes('<svg')&&MDI_BIN.includes('<path'),"
                    "mdlObj:typeof MDL==='object'&&MDL!==null,"
                    "fns:typeof mdlPaint==='function'&&typeof mdlKick==='function'&&typeof mdlStop==='function'"
                    "&&typeof mdIn==='function'&&typeof mdiAdd==='function'&&typeof mdiKey==='function'&&typeof mdiSel==='function',"
                    "css:(()=>{const s=document.getElementById('mdiCss');return s?{"
                    "has:true,w1000:s.textContent.includes('#mdLine i')&&s.textContent.includes('width:1000px'),"
                    "dot10:s.textContent.includes('#mdLine b')&&s.textContent.includes('width:10px;height:10px'),"
                    "mbin:s.textContent.includes('.mslot .mbin'),"
                    "mml:s.textContent.includes('.mmap .mml')}:null})()"
                    "}))()",
                )
                ok(api['mdOn'], 'API: mdOn() is true on default boot', api)
                ok(api['arrSvg'] and api['binSvg'], 'API: MDI_ARR and MDI_BIN SVG icons defined', api)
                ok(api['mdlObj'] and api['fns'], 'API: MDL state and MDB/MDI helper functions present', api)
                ok(
                    api['css'] and api['css']['w1000'] and api['css']['dot10'] and api['css']['mbin'] and api['css']['mml'],
                    'CSS: #mdiCss defines 1000px #mdLine i, 10px #mdLine b, .mbin and .mml rules',
                    api['css'],
                )

                # 2. Select an instrument track & open its built-in modulators via rail button
                trk = prepare_inst_track(pg, R)
                ok(trk.get('ok'), 'setup: instrument track selected and #fx open', trk)

                rail_sel = f'#fxin [data-vrcm="{trk["tid"]}"][data-vrcf="inst"]'
                rail_pt = elem_center(pg, rail_sel)
                ok(rail_pt is not None, 'rail: Modulators button visible on instrument device', rail_pt)
                if rail_pt:
                    pg.mouse.click(rail_pt['x'], rail_pt['y'])
                    pg.evaluate(WAIT_FRAMES)

                empty_state = J(
                    R,
                    "(()=>{"
                    "const col=document.querySelector('#fxin .modcol.vrcmod.mdin[data-mdf=\"inst\"]');"
                    "const adds=col?[...col.querySelectorAll('.mslot.madd2[data-mdadd=\"inst\"]')]:[];"
                    "return{open:!!col,addCount:adds.length,inDev:!!(col&&col.closest('.dev'))};"
                    "})()",
                )
                ok(
                    empty_state['open'] and empty_state['inDev'] and empty_state['addCount'] >= 3,
                    'open: clicking rail button mounts .modcol.mdin inside device with >=3 ＋ slots',
                    empty_state,
                )

                # Clicking a ＋ slot opens the Add a modulator menu
                add_pt = elem_center(pg, '#fxin .mdin[data-mdf="inst"] .madd2')
                if add_pt:
                    pg.mouse.click(add_pt['x'], add_pt['y'])
                    pg.evaluate(WAIT_FRAMES)
                add_menu = J(
                    R,
                    "(()=>{"
                    "const m=document.getElementById('ctxm');"
                    "const txt=m&&!m.hidden?m.textContent:'';"
                    "if(typeof closeMenu==='function')closeMenu();"
                    "return{opened:txt.includes('Add a modulator')&&txt.includes('LFO')&&txt.includes('Envelope')};"
                    "})()",
                )
                ok(add_menu['opened'], 'add menu: clicking ＋ slot opens Add a modulator menu', add_menu)

                # Add LFO + Envelope modulators on the instrument
                added = J(
                    R,
                    "(()=>{"
                    "const t=curT();"
                    "const before=(t.mods||[]).length;"
                    "mdiAdd(t,'inst','lfo');"
                    "const id1=t.mods[t.mods.length-1].id;"
                    "mdiAdd(t,'inst','env');"
                    "const id2=t.mods[t.mods.length-1].id;"
                    "return{before,after:t.mods.length,id1,id2};"
                    "})()",
                )
                pg.evaluate(WAIT_FRAMES)
                ok(
                    added['after'] == added['before'] + 2,
                    'mdiAdd: adds LFO and Envelope to instrument device',
                    added,
                )
                lfo_id, env_id = added['id1'], added['id2']

                # 3. v1.751 & v1.754: Bin on every tile, no ✕ remove in open editor, MAP button & zero 🎯
                dom_env = J(
                    R,
                    f"(()=>{{const col=document.querySelector('#fxin .modcol.mdin[data-mdf=\"inst\"]');"
                    f"const slots=[...col.querySelectorAll('.mcard.mslot')];"
                    f"const slotInfo=slots.map(s=>({{"
                    f"mid:s.dataset.mid,"
                    f"hasBin:!!s.querySelector('button.mbin[data-mo=\"del\"] svg'),"
                    f"binHasX:(s.querySelector('button.mbin[data-mo=\"del\"]')?.textContent||'').includes('✕'),"
                    f"binTitle:s.querySelector('button.mbin[data-mo=\"del\"]')?.title||'',"
                    f"hasMapSvg:!!s.querySelector('button.mmap[data-mo=\"map\"] svg'),"
                    f"mapLabel:s.querySelector('button.mmap[data-mo=\"map\"] .mml')?.textContent||'',"
                    f"hasTargetEmoji:s.textContent.includes('🎯')"
                    f"}}));"
                    f"const ed=col.querySelector('.mded');"
                    f"return{{"
                    f"slotCount:slots.length,slotInfo,"
                    f"edOpen:!!ed,edMid:ed?.querySelector('.mcard')?.dataset.mid||'',"
                    f"edDelCount:ed?ed.querySelectorAll('[data-mo=\"del\"]').length:-1,"
                    f"edHasClose:!!(ed&&ed.querySelector('.mct button.mdx[data-mdx]')),"
                    f"edHasPow:!!(ed&&ed.querySelector('.mct button[data-mo=\"pow\"]')),"
                    f"edMapSvg:!!(ed&&ed.querySelector('.mct button.mmap[data-mo=\"map\"] svg')),"
                    f"edMapLabel:ed?.querySelector('.mct button.mmap[data-mo=\"map\"] .mml')?.textContent||'',"
                    f"edHasMdia:!!(ed&&ed.querySelector('.mroutes .mdia svg')),"
                    f"colHasTargetEmoji:col.textContent.includes('🎯')"
                    f"}};}})()",
                )
                ok(
                    dom_env['slotCount'] >= 2
                    and all(s['hasBin'] and not s['binHasX'] and 'undo' in s['binTitle'].lower() for s in dom_env['slotInfo']),
                    'v1.751 slots: every modulator tile has SVG .mbin remove button with undo tooltip',
                    dom_env['slotInfo'],
                )
                ok(
                    all(s['hasMapSvg'] and s['mapLabel'] == 'MAP' and not s['hasTargetEmoji'] for s in dom_env['slotInfo']),
                    'v1.754 slots: every modulator tile MAP button has dot-and-arrow SVG + MAP text (no 🎯)',
                    dom_env['slotInfo'],
                )
                ok(
                    dom_env['edOpen']
                    and dom_env['edMid'] == env_id
                    and dom_env['edDelCount'] == 0
                    and dom_env['edHasClose']
                    and dom_env['edHasPow'],
                    'v1.751 open editor (Envelope): no [data-mo=del] remove button; ‹ close and power kept',
                    dom_env,
                )
                ok(
                    dom_env['edMapSvg']
                    and dom_env['edMapLabel'] == 'MAP'
                    and dom_env['edHasMdia']
                    and not dom_env['colHasTargetEmoji'],
                    'v1.754 open editor (Envelope): dot-and-arrow MAP button, .mdia hint icon, zero 🎯 in .mdin',
                    dom_env,
                )

                # Switch open editor to LFO by clicking the LFO tile (away from buttons)
                lfo_slot_pt = pg.evaluate(
                    """(mid)=>{
                      const s=document.querySelector('#fxin .mdin .mcard.mslot[data-mid="'+mid+'"]');
                      if(!s)return null;
                      const r=s.getBoundingClientRect();
                      return{x:r.left+r.width*0.5,y:r.top+10};
                    }""",
                    lfo_id,
                )
                ok(lfo_slot_pt is not None, 'slot click: LFO tile coordinates found', lfo_slot_pt)
                if lfo_slot_pt:
                    pg.mouse.click(lfo_slot_pt['x'], lfo_slot_pt['y'])
                    pg.evaluate(WAIT_FRAMES)

                dom_lfo = J(
                    R,
                    f"(()=>{{const ed=document.querySelector('#fxin .mdin[data-mdf=\"inst\"] .mded');"
                    f"return{{"
                    f"edMid:ed?.querySelector('.mcard')?.dataset.mid||'',"
                    f"edDelCount:ed?ed.querySelectorAll('[data-mo=\"del\"]').length:-1,"
                    f"edHasClose:!!(ed&&ed.querySelector('.mct button.mdx[data-mdx]')),"
                    f"edMapSvg:!!(ed&&ed.querySelector('.mct button.mmap[data-mo=\"map\"] svg')),"
                    f"edMapLabel:ed?.querySelector('.mct button.mmap[data-mo=\"map\"] .mml')?.textContent||'',"
                    f"edHasTargetEmoji:!!(ed&&ed.textContent.includes('🎯'))"
                    f"}};}})()",
                )
                ok(
                    dom_lfo['edMid'] == lfo_id
                    and dom_lfo['edDelCount'] == 0
                    and dom_lfo['edHasClose']
                    and dom_lfo['edMapSvg']
                    and dom_lfo['edMapLabel'] == 'MAP'
                    and not dom_lfo['edHasTargetEmoji'],
                    'v1.751/v1.754 open editor (LFO): no [data-mo=del], ‹ close, SVG+MAP button, zero 🎯',
                    dom_lfo,
                )

                # ＋ target menu in open editor replaces leading 🎯 with MDI_ARR SVG
                tgt_pt = elem_center(pg, '#fxin .mdin[data-mdf="inst"] .mded [data-mlo="tgt"]')
                ok(tgt_pt is not None, 'target menu: ＋ target button present in open editor', tgt_pt)
                if tgt_pt:
                    pg.mouse.click(tgt_pt['x'], tgt_pt['y'])
                    pg.evaluate(WAIT_FRAMES)
                tgt_menu = J(
                    R,
                    "(()=>{"
                    "const m=document.getElementById('ctxm');"
                    "const btns=m&&!m.hidden?[...m.querySelectorAll('button')]:[];"
                    "const aim=btns.find(b=>b.textContent.includes('Click a knob instead'));"
                    "const res={found:!!aim,hasEmoji:!!(aim&&aim.textContent.includes('🎯')),"
                    "hasSvg:!!(aim&&aim.querySelector('svg circle')&&aim.querySelector('svg path'))};"
                    "if(typeof closeMenu==='function')closeMenu();"
                    "return res;"
                    "})()",
                )
                ok(
                    tgt_menu['found'] and not tgt_menu['hasEmoji'] and tgt_menu['hasSvg'],
                    'v1.754 target menu: "Click a knob instead" replaces 🎯 with dot-and-arrow SVG',
                    tgt_menu,
                )

                # Clicking ‹ closes open editor without deleting the modulator
                close_pt = elem_center(pg, '#fxin .mdin[data-mdf="inst"] .mded [data-mdx]')
                if close_pt:
                    pg.mouse.click(close_pt['x'], close_pt['y'])
                    pg.evaluate(WAIT_FRAMES)
                after_close = J(
                    R,
                    f"(()=>({{edOpen:!!document.querySelector('#fxin .mdin[data-mdf=\"inst\"] .mded'),"
                    f"stillHasLfo:(curT().mods||[]).some(m=>m.id==={json.dumps(lfo_id)})}}))()",
                )
                ok(
                    not after_close['edOpen'] and after_close['stillHasLfo'],
                    'v1.751 close: clicking ‹ closes .mded without removing the modulator',
                    after_close,
                )

                # Clicking .mbin on Envelope removes it; undo() brings it back
                bin_sel = f'#fxin .mdin .mcard.mslot[data-mid="{env_id}"] button.mbin[data-mo="del"]'
                bin_pt = elem_center(pg, bin_sel)
                ok(bin_pt is not None, 'v1.751 bin: Envelope tile .mbin button clickable', bin_pt)
                if bin_pt:
                    pg.mouse.click(bin_pt['x'], bin_pt['y'])
                    pg.evaluate(WAIT_FRAMES)
                after_bin = J(
                    R,
                    f"(()=>({{count:(curT().mods||[]).length,"
                    f"hasEnv:(curT().mods||[]).some(m=>m.id==={json.dumps(env_id)}),"
                    f"hasLfo:(curT().mods||[]).some(m=>m.id==={json.dumps(lfo_id)}),"
                    f"edOpen:!!document.querySelector('#fxin .mdin[data-mdf=\"inst\"] .mded')}}))()",
                )
                ok(
                    not after_bin['hasEnv'] and after_bin['hasLfo'] and not after_bin['edOpen'],
                    'v1.751 bin: clicking .mbin removes only that modulator and does not open .mded',
                    after_bin,
                )

                R("undo()")
                pg.evaluate(WAIT_FRAMES)
                after_undo = J(
                    R,
                    f"(()=>({{hasEnv:(curT().mods||[]).some(m=>m.id==={json.dumps(env_id)}),"
                    f"slotBack:!!document.querySelector('#fxin .mdin .mcard.mslot[data-mid=\"{env_id}\"]')}}))()",
                )
                ok(
                    after_undo['hasEnv'] and after_undo['slotBack'],
                    'v1.751 undo: undo() brings back the binned modulator tile',
                    after_undo,
                )

                # 4. v1.754 & v1.755: Click-then-line linking from slot MAP button
                knobs = find_modulatable_knobs(R)
                ok(len(knobs) >= 1, 'knobs: found modulatable [data-c] knob(s) on device chain', {'count': len(knobs), 'first': knobs[0] if knobs else None})
                k0 = knobs[0] if knobs else None
                k1 = knobs[1] if len(knobs) >= 2 else k0

                slot_map_sel = f'#fxin .mdin .mcard.mslot[data-mid="{lfo_id}"] button.mmap[data-mo="map"]'
                slot_map_pt = elem_center(pg, slot_map_sel)
                ok(slot_map_pt is not None, 'map start: LFO slot MAP button visible', slot_map_pt)
                if slot_map_pt:
                    pg.mouse.click(slot_map_pt['x'], slot_map_pt['y'])
                    pg.evaluate(WAIT_FRAMES)

                map_started = J(
                    R,
                    f"(()=>{{const el=document.getElementById('mdLine');"
                    f"const cs=el?getComputedStyle(el):null;"
                    f"return{{modMap:MOD.map==={json.dumps(lfo_id)},bodyCls:document.body.classList.contains('modmap'),"
                    f"mdlFrom:MDL.from,btnOn:!!document.querySelector('{slot_map_sel}.on'),"
                    f"el:!!el,display:el?el.style.display:'',pos:cs?cs.position:'',pe:cs?cs.pointerEvents:'',z:cs?cs.zIndex:'',"
                    f"kids:el?[el.children[0]?.tagName,el.children[1]?.tagName,el.children[2]?.tagName]:[]}};}})()",
                )
                ok(
                    map_started['modMap']
                    and map_started['bodyCls']
                    and map_started['mdlFrom'] == '.mslot'
                    and map_started['btnOn']
                    and map_started['display'] == 'block'
                    and map_started['pos'] == 'fixed'
                    and map_started['pe'] == 'none'
                    and map_started['z'] == '99990'
                    and map_started['kids'] == ['I', 'B', 'SPAN'],
                    'v1.754 map start: clicking slot MAP enters mapping mode and shows #mdLine overlay',
                    map_started,
                )

                # Move mouse to empty neutral area (no [data-c])
                pg.mouse.move(120, 120)
                pg.evaluate(WAIT_FRAMES)
                free_state = J(
                    R,
                    "(()=>{"
                    "const el=document.getElementById('mdLine');"
                    "return{tg:!!MDL.tg,snap:!!(el&&el.classList.contains('snap')),"
                    "label:el?.lastChild?.textContent||'',display:el?.style.display||''};"
                    "})()",
                )
                ok(
                    not free_state['tg']
                    and not free_state['snap']
                    and free_state['display'] == 'block'
                    and free_state['label'] == 'Click a knob · right-click or Esc cancels',
                    'v1.755 free pointer: #mdLine unsnapped with right-click/Esc cancel hint',
                    free_state,
                )

                # Hover a modulatable knob -> snap + 'Click to link' + end dot centered on knob
                if k0:
                    pg.mouse.move(k0['x'], k0['y'])
                    pg.evaluate(WAIT_FRAMES)
                    snap_state = J(
                        R,
                        "(()=>{"
                        "const el=document.getElementById('mdLine');"
                        "const br=el.children[1].getBoundingClientRect();"
                        "const tr=MDL.tg?MDL.tg.getBoundingClientRect():null;"
                        "return{snapped:!!MDL.tg&&el.classList.contains('snap'),"
                        "tgC:MDL.tg?MDL.tg.dataset.c:'',"
                        "label:el.lastChild.textContent,"
                        "bx:br.left+br.width/2,by:br.top+br.height/2,"
                        "tx:tr?tr.left+tr.width/2:-1,ty:tr?tr.top+tr.height/2:-1};"
                        "})()",
                    )
                    dot_err = math.hypot(snap_state['bx'] - snap_state['tx'], snap_state['by'] - snap_state['ty'])
                    ok(
                        snap_state['snapped']
                        and snap_state['label'] == 'Click to link'
                        and dot_err <= 2.0,
                        'v1.754 knob snap: hovering [data-c] sets .snap, "Click to link", and centers dot on knob',
                        {**snap_state, 'dotErr': round(dot_err, 2)},
                    )

                    # Left-click the knob to link
                    pg.mouse.click(k0['x'], k0['y'])
                    pg.evaluate(WAIT_FRAMES)
                    linked = J(
                        R,
                        f"(()=>{{const m=(curT().mods||[]).find(x=>x.id==={json.dumps(lfo_id)});"
                        f"const el=document.getElementById('mdLine');"
                        f"const msk=document.querySelector('#fxin .mdin .mcard.mslot[data-mid=\"{lfo_id}\"] .msk');"
                        f"return{{routes:m?m.routes.length:-1,modMap:MOD.map,"
                        f"bodyCls:document.body.classList.contains('modmap'),"
                        f"lineDisp:el?el.style.display:'',msk:msk?msk.textContent:''}};}})()",
                    )
                    ok(
                        linked['routes'] == 1
                        and linked['modMap'] is None
                        and not linked['bodyCls']
                        and linked['lineDisp'] == 'none'
                        and linked['msk'] == '1',
                        'v1.754 link: clicking knob links route, exits mapping, hides #mdLine, shows badge 1',
                        linked,
                    )

                # Open editor MAP button anchors line to .mded and second click toggles off
                lfo_slot_pt2 = pg.evaluate(
                    """(mid)=>{
                      const s=document.querySelector('#fxin .mdin .mcard.mslot[data-mid="'+mid+'"]');
                      if(!s)return null;
                      const r=s.getBoundingClientRect();
                      return{x:r.left+r.width*0.5,y:r.top+10};
                    }""",
                    lfo_id,
                )
                if lfo_slot_pt2:
                    pg.mouse.click(lfo_slot_pt2['x'], lfo_slot_pt2['y'])
                    pg.evaluate(WAIT_FRAMES)
                ed_map_sel = '#fxin .mdin[data-mdf="inst"] .mded .mct button.mmap[data-mo="map"]'
                ed_map_pt = elem_center(pg, ed_map_sel)
                ok(ed_map_pt is not None, 'v1.754 editor map: open editor MAP button clickable', ed_map_pt)
                if ed_map_pt:
                    pg.mouse.click(ed_map_pt['x'], ed_map_pt['y'])
                    pg.mouse.move(ed_map_pt['x'] + 180, max(80, ed_map_pt['y'] - 120))
                    pg.evaluate(WAIT_FRAMES)
                    ed_origin = J(
                        R,
                        "(()=>{"
                        "const el=document.getElementById('mdLine');"
                        "const o=document.querySelector('#fxin .mded .mmap.on');"
                        "const or=o?o.getBoundingClientRect():null;"
                        "const m=el.firstChild.style.transform.match(/translate\\(([-0-9.]+)px,([-0-9.]+)px\\)/);"
                        "return{from:MDL.from,disp:el.style.display,"
                        "ox:or?or.left+or.width/2:-1,oy:or?or.top+or.height/2:-1,"
                        "lx:m?parseFloat(m[1]):-999,ly:m?parseFloat(m[2])+1:-999};"
                        "})()",
                    )
                    orig_err = math.hypot(ed_origin['lx'] - ed_origin['ox'], ed_origin['ly'] - ed_origin['oy'])
                    ok(
                        ed_origin['from'] == '.mded'
                        and ed_origin['disp'] == 'block'
                        and orig_err <= 2.0,
                        'v1.754 editor map: line anchors at .mded .mmap.on button center',
                        {**ed_origin, 'origErr': round(orig_err, 2)},
                    )
                    # Clicking editor MAP button again toggles off
                    ed_map_pt2 = elem_center(pg, ed_map_sel)
                    if ed_map_pt2:
                        pg.mouse.click(ed_map_pt2['x'], ed_map_pt2['y'])
                        pg.evaluate(WAIT_FRAMES)
                    toggled_off = J(
                        R,
                        "(()=>({modMap:MOD.map,bodyCls:document.body.classList.contains('modmap'),"
                        "disp:document.getElementById('mdLine')?.style.display||''}))()",
                    )
                    ok(
                        toggled_off['modMap'] is None
                        and not toggled_off['bodyCls']
                        and toggled_off['disp'] == 'none',
                        'v1.754 toggle off: clicking active MAP button cancels mapping and hides #mdLine',
                        toggled_off,
                    )
                    # Close editor so slot map tests have unobstructed chain
                    close_pt2 = elem_center(pg, '#fxin .mdin[data-mdf="inst"] .mded [data-mdx]')
                    if close_pt2:
                        pg.mouse.click(close_pt2['x'], close_pt2['y'])
                        pg.evaluate(WAIT_FRAMES)

                # 5. v1.755 — Cancel paths: right-click on knob, Escape, outside left-click
                # 5a. Right-click directly over a snapped knob
                slot_map_pt = elem_center(pg, slot_map_sel)
                if slot_map_pt and k1:
                    pg.mouse.click(slot_map_pt['x'], slot_map_pt['y'])
                    pg.mouse.move(k1['x'], k1['y'])
                    pg.evaluate(WAIT_FRAMES)
                    routes_before = R(f"(curT().mods||[]).find(x=>x.id==={json.dumps(lfo_id)}).routes.length")
                    pg.mouse.click(k1['x'], k1['y'], button='right')
                    pg.evaluate(WAIT_FRAMES)
                    rc_state = J(
                        R,
                        f"(()=>{{const m=(curT().mods||[]).find(x=>x.id==={json.dumps(lfo_id)});"
                        f"const cm=document.getElementById('ctxm');"
                        f"return{{modMap:MOD.map,bodyCls:document.body.classList.contains('modmap'),"
                        f"disp:document.getElementById('mdLine')?.style.display||'',"
                        f"routes:m?m.routes.length:-1,menuHidden:!cm||cm.hidden,cx:MDL.cx||0}};}})()",
                    )
                    ok(
                        rc_state['modMap'] is None
                        and not rc_state['bodyCls']
                        and rc_state['disp'] == 'none'
                        and rc_state['routes'] == routes_before
                        and rc_state['menuHidden']
                        and rc_state['cx'] == 0,
                        'v1.755 right-click cancel: stops mapping on knob, hides #mdLine, no route added, no context menu',
                        rc_state,
                    )

                # 5b. Escape cancel
                slot_map_pt = elem_center(pg, slot_map_sel)
                if slot_map_pt:
                    pg.mouse.click(slot_map_pt['x'], slot_map_pt['y'])
                    pg.mouse.move(160, 140)
                    pg.evaluate(WAIT_FRAMES)
                    pg.keyboard.press('Escape')
                    pg.evaluate(WAIT_FRAMES)
                    esc_state = J(
                        R,
                        "(()=>({modMap:MOD.map,bodyCls:document.body.classList.contains('modmap'),"
                        "disp:document.getElementById('mdLine')?.style.display||''}))()",
                    )
                    ok(
                        esc_state['modMap'] is None
                        and not esc_state['bodyCls']
                        and esc_state['disp'] == 'none',
                        'v1.755 Escape cancel: stops mapping and hides #mdLine',
                        esc_state,
                    )

                # 5c. Outside left-click cancel
                slot_map_pt = elem_center(pg, slot_map_sel)
                if slot_map_pt:
                    pg.mouse.click(slot_map_pt['x'], slot_map_pt['y'])
                    pg.mouse.move(30, 30)
                    pg.evaluate(WAIT_FRAMES)
                    pg.mouse.click(30, 30)
                    pg.evaluate(WAIT_FRAMES)
                    out_state = J(
                        R,
                        "(()=>({modMap:MOD.map,bodyCls:document.body.classList.contains('modmap'),"
                        "disp:document.getElementById('mdLine')?.style.display||''}))()",
                    )
                    ok(
                        out_state['modMap'] is None
                        and not out_state['bodyCls']
                        and out_state['disp'] == 'none',
                        'v1.754 outside click cancel: clicking outside #fx stops mapping and hides #mdLine',
                        out_state,
                    )

                # 6. v1.757 — Map line stops at end dot rim at EVERY interface size (75%..175%)
                for sc in SCALES:
                    R(f"UI.scale={sc};UI.scaleAuto=false;applyScale();renderFx()")
                    pg.evaluate(WAIT_FRAMES)
                    pg.wait_for_timeout(80)

                    # Scroll slot MAP button into view and start mapping
                    pg.evaluate(
                        """(sel)=>{const e=document.querySelector(sel);if(e)e.scrollIntoView({block:'nearest',inline:'nearest'})}""",
                        slot_map_sel,
                    )
                    pg.evaluate(WAIT_FRAMES)
                    mp = elem_center(pg, slot_map_sel)
                    if not mp:
                        ok(False, f'v1.757 scale {sc}%: slot MAP button visible')
                        continue
                    pg.mouse.click(mp['x'], mp['y'])
                    pg.evaluate(WAIT_FRAMES)

                    # Pick a free-pointer target strictly up-and-right (dx>0, dy<0) avoiding [data-c]
                    pt = pg.evaluate(
                        """(sel)=>{
                          const o=document.querySelector(sel);
                          const r=o.getBoundingClientRect();
                          const ox=r.left+r.width/2, oy=r.top+r.height/2;
                          let tx=Math.min(window.innerWidth-140, Math.round(ox+220));
                          let ty=Math.max(80, Math.round(oy-160));
                          for(let k=0;k<8;k++){
                            const hit=document.elementFromPoint(tx,ty);
                            if(!hit||!hit.closest('#fxin [data-c],#devWin [data-c],.macdev [data-mi]'))break;
                            ty=Math.max(40,ty-24);
                          }
                          return{ox,oy,tx,ty};
                        }""",
                        slot_map_sel + '.on',
                    )
                    pg.mouse.move(pt['tx'], pt['ty'])
                    pg.evaluate(WAIT_FRAMES)

                    geo = J(
                        R,
                        f"(()=>{{const el=document.getElementById('mdLine');"
                        f"const o=document.querySelector({json.dumps(slot_map_sel + '.on')});"
                        f"if(!el||!o)return null;"
                        f"const z=parseFloat(getComputedStyle(document.documentElement).zoom)||1;"
                        f"const or=o.getBoundingClientRect();"
                        f"const ir=el.firstChild.getBoundingClientRect();"
                        f"const br=el.children[1].getBoundingClientRect();"
                        f"const ox=or.left+or.width/2,oy=or.top+or.height/2;"
                        f"const bx=br.left+br.width/2,by=br.top+br.height/2;"
                        f"const bRad=br.width/2;"
                        f"const dx=bx-ox,dy=by-oy,distScr=Math.hypot(dx,dy);"
                        f"const ang=Math.atan2(dy,dx);"
                        f"const tipX=dx>=0?ir.right-z*Math.abs(Math.sin(ang)):ir.left+z*Math.abs(Math.sin(ang));"
                        f"const tipY=dy<=0?ir.top+z*Math.abs(Math.cos(ang)):ir.bottom-z*Math.abs(Math.cos(ang));"
                        f"const tipToDotCenter=Math.hypot(bx-tipX,by-tipY);"
                        f"const trStr=el.firstChild.style.transform;"
                        f"const scM=trStr.match(/scaleX\\(([-0-9.eE]+)\\)/);"
                        f"const scVal=scM?parseFloat(scM[1]):-1;"
                        f"const expectedSc=Math.max(0,distScr/z-5)/1000;"
                        f"const iBaseW=getComputedStyle(el.firstChild).width;"
                        f"return{{z,iBaseW,distScr,bRad,tipToDotCenter,"
                        f"rimErr:Math.abs(tipToDotCenter-bRad),"
                        f"dotToMouseErr:Math.hypot(bx-MDL.x,by-MDL.y),"
                        f"scVal,expectedSc,scErr:Math.abs(scVal-expectedSc),"
                        f"disp:el.style.display}};}})()",
                    )
                    ok(
                        geo is not None
                        and geo['disp'] == 'block'
                        and geo['iBaseW'] == '1000px'
                        and abs(geo['z'] - sc / 100.0) < 0.02
                        and geo['dotToMouseErr'] <= 2.0
                        and geo['scErr'] <= 0.002
                        and geo['rimErr'] <= 2.5,
                        f'v1.757 scale {sc}%: rendered line tip stops at end dot rim (1000px scaleX, no zoom overshoot)',
                        {
                            'z': geo['z'],
                            'bRad': round(geo['bRad'], 2),
                            'tipToCenter': round(geo['tipToDotCenter'], 2),
                            'rimErr': round(geo['rimErr'], 2),
                            'scErr': round(geo['scErr'], 5),
                        }
                        if geo
                        else geo,
                    )

                    # Also check snapped knob alignment at this scale
                    sk = find_modulatable_knobs(R)
                    if sk:
                        pg.mouse.move(sk[0]['x'], sk[0]['y'])
                        pg.evaluate(WAIT_FRAMES)
                        sn = J(
                            R,
                            "(()=>{"
                            "const el=document.getElementById('mdLine');"
                            "const br=el.children[1].getBoundingClientRect();"
                            "const tr=MDL.tg?MDL.tg.getBoundingClientRect():null;"
                            "return{"
                            "snap:el.classList.contains('snap'),"
                            "err:tr?Math.hypot((br.left+br.width/2)-(tr.left+tr.width/2),(br.top+br.height/2)-(tr.top+tr.height/2)):999"
                            "};"
                            "})()",
                        )
                        ok(
                            sn['snap'] and sn['err'] <= 2.5,
                            f'v1.757 scale {sc}%: snapped dot centers on [data-c] knob',
                            {'snap': sn['snap'], 'err': round(sn['err'], 2)},
                        )

                    pg.keyboard.press('Escape')
                    pg.evaluate(WAIT_FRAMES)

                # Restore 100% scale cleanly
                R("UI.scale=100;UI.scaleAuto=false;applyScale();renderFx()")
                pg.evaluate(WAIT_FRAMES)

                ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
            finally:
                ctx.close()

            # ================================================================
            # RUN 2: Kill switch UI.mdInOff = true (stage 3 outside panel)
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(
                b,
                root,
                [make_ui_init('mdb_run2', {'mdInOff': True})],
            )
            try:
                trk2 = prepare_inst_track(pg2, R2)
                ok(trk2.get('ok'), 'Run 2 setup: instrument track ready with UI.mdInOff=true', trk2)

                # Open modulator panel via rail button and add an LFO
                rail2 = elem_center(pg2, f'#fxin [data-vrcm="{trk2["tid"]}"][data-vrcf="inst"]')
                if rail2:
                    pg2.mouse.click(rail2['x'], rail2['y'])
                    pg2.evaluate(WAIT_FRAMES)
                R2(
                    "(()=>{const t=curT();const m=modNew('lfo');m.dev='inst';t.mods=t.mods||[];t.mods.push(m);renderFx()})()"
                )
                pg2.evaluate(WAIT_FRAMES)

                st2 = J(
                    R2,
                    "(()=>({"
                    "mdInCount:document.querySelectorAll('#fxin .modcol.mdin').length,"
                    "vrcModCount:document.querySelectorAll('#fxin .modcol.vrcmod').length,"
                    "legacyDel:!!document.querySelector('#fxin .modcol.vrcmod .mcard [data-mo=\"del\"]'),"
                    "legacyMap:!!document.querySelector('#fxin .modcol.vrcmod .mcard [data-mo=\"map\"]')"
                    "}))()",
                )
                ok(
                    st2['mdInCount'] == 0
                    and st2['vrcModCount'] >= 1
                    and st2['legacyDel']
                    and st2['legacyMap'],
                    'Run 2 (UI.mdInOff=true): uses stage-3 outside panel without .mdin/.mbin, keeping legacy ✕ and map button',
                    st2,
                )

                # MDL click-then-line still works and cancels on right-click in stage-3 panel
                mp2 = elem_center(pg2, '#fxin .modcol.vrcmod .mcard [data-mo="map"]')
                if mp2:
                    pg2.mouse.click(mp2['x'], mp2['y'])
                    pg2.mouse.move(mp2['x'] + 160, max(80, mp2['y'] - 100))
                    pg2.evaluate(WAIT_FRAMES)
                line2_on = J(
                    R2,
                    "(()=>({modMap:!!MOD.map,mdlFrom:MDL.from,disp:document.getElementById('mdLine')?.style.display||''}))()",
                )
                ok(
                    line2_on['modMap'] and line2_on['mdlFrom'] is None and line2_on['disp'] == 'block',
                    'Run 2 (UI.mdInOff=true): MDL click-then-line works from stage-3 panel',
                    line2_on,
                )
                pg2.mouse.click(200, 150, button='right')
                pg2.evaluate(WAIT_FRAMES)
                line2_off = J(
                    R2,
                    "(()=>({modMap:MOD.map,disp:document.getElementById('mdLine')?.style.display||''}))()",
                )
                ok(
                    line2_off['modMap'] is None and line2_off['disp'] == 'none',
                    'Run 2 (UI.mdInOff=true): right-click cancels mapping cleanly',
                    line2_off,
                )

                ok(len(logs2) == 0, 'Run 2: zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f", {len(FAIL)} FAILED" if FAIL else ""))
    if FAIL:
        for f in FAIL:
            print('  FAIL:', f)
        sys.exit(1)


if __name__ == '__main__':
    main()
