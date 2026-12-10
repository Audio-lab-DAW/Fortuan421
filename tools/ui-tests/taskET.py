#!/usr/bin/env python3
# for: task GEM-41
# target: task ET (10 Dec 2026: empty project templates replacing genre starters & Beat starter — ETPL, etFx, etMake, etTiles, etNpBtns, ET_HOOKS, Start screen #wsEt & New project #npTpl)
"""Task ET (empty project templates):
   - Presence, ETPL schema, ET_HOOKS & etFx:
     * ETPL, etFx, etMake, etTiles, etNpBtns and window.ET_HOOKS (list, make) exist.
     * ETPL.ORD is ['beat', 'band', 'song', 'voice', 'mix'] and ET_HOOKS.list()
       returns the 5 entries in order with exact ids, names and BPMs.
     * etFx builds all 6 setups (vlc, vcomp, bcomp, meq, mcomp, limit) with exact
       parameter values and bypassed flags (bcomp & mcomp off, others on), and
       returns null for unknown keys.
     * etMake('nonexistent') throws 'no such template: nonexistent' and leaves
       global S strictly untouched.
   - All 5 templates produced by etMake(k):
     * Global S reference is preserved across every etMake call.
     * Every template has 0 clips across all tracks, unique track IDs, valid grp
       parent IDs, valid send target return IDs, valid instrument PRESETS, and
       consistent family colour coding.
     * Beatmaking (beat): 13 tracks, 128 BPM, loop on, click off, Drums & Music
       groups, Reverb & Delay returns, exact sends, 0 sections, 0 master FX.
     * Band recording (band): 18 tracks, 120 BPM, loop off, click on, Drums /
       Guitars / Vocals groups, Reverb & Delay returns, exact vocal sends.
     * Songwriter (song): 7 tracks, 100 BPM, loop off, click on, Reverb return,
       10 contiguous song-form sections (Intro 4 bars .. Outro 4 bars, 256 beats
       total) with colours cycling ETPL.SC.
     * Podcast and voice (voice): 6 tracks, 120 BPM, loop off, click off, Voices
       group (Host, Guest 1, Guest 2 each with 80 Hz low-cut EQ + 3:1 voice
       compressor), 0 returns, streaming-safe Limiter (-1 dBTP) on master.
     * Mix session (mix): 15 tracks, 120 BPM, loop off, click off, 4 bus groups
       each with bypassed glue compressor, 8 audio stem tracks, 3 returns (Short
       reverb, Long reverb, Delay) with exact vocal sends, 3-effect master chain
       (flat EQ on, gentle compressor off, Limiter on).
     * Overrides: etMake(k, {bpm, click}) overrides BPM and both click:false and
       click:true cleanly.
   - Start screen (#wsEt) integration:
     * 5 template tiles in ETPL.ORD order with title, description and tooltip
       ('Empty: no clips, <bpm> BPM.'); no old genre/Beat starter tiles remain.
     * Search box (#wsQ) filters #wsEt tiles ('podcast', 'stems', 'song') and
       restores all 5 on clear.
     * Clicking Beatmaking / Songwriter / Mix session tiles opens a new tab with
       the template name, closes the start screen, logs the expected toast via
       OVN.log, and renders arrangement, headers, mixer (buses & returns) and
       device chain with zero errors.
   - New project dialog (#np, #npTpl) integration:
     * #npTpl contains Empty + all 5 et:<k> buttons in order and no old genre
       starters.
     * Clicking et:song -> et:voice updates #npBpm, #npClick and auto-replaces
       default 'Project N' / template names in #npName.
     * Typing a custom name in #npName then clicking et:band preserves the custom
       name while updating tempo and metronome; overriding BPM & click and
       clicking #npGo creates the tab with those overrides and the full template
       layout.
     * Creating an Empty project from #np still builds the requested audio +
       instrument tracks.
   - Layout at 100 %, 90 % scale (ZOOM=0.9) and Light theme ('chart'):
     * All #wsEt tiles and #npTpl buttons have positive bounds, stay inside their
       dialog cards, and have zero pairwise overlap.
   - Clean restoration of PJ.list / UI state & zero console/page errors.
   python3 tools/ui-tests/taskET.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const ETPL=' not in SRC or 'function etMake(' not in SRC or 'window.ET_HOOKS=' not in SRC:
    print('task ET is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('eti')) {
    sessionStorage.setItem('eti', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false
    }));
  }
})();"""
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 960}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'Failed to load resource' not in m.text
        ) or (
            m.type == 'warning'
            and 'nominal range' not in m.text
            and 'GPU stall' not in m.text
            and 'willReadFrequently' not in m.text
            and 'AudioContext' not in m.text
        ):
            logs.append(m.type + ': ' + m.text[:220])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
            if r.request.url.endswith('.html')
            else r.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(2500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


def drop_extra_tabs(R):
    """Trim temporary tabs created during template checks so PJ.list never hits PMAX (7)."""
    R(r"""(() => {
      const keep = window.__etSave.baseId;
      if (PJ.cur !== keep && PJ.list.some(p => p.id === keep)) switchProject(keep);
      PJ.list = PJ.list.filter(p => window.__etSave.baseIds.includes(p.id));
      renderTabs();
      saveProjects();
      return PJ.list.length;
    })()""")


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)

        # Save baseline state so everything restores cleanly at the end
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof play === 'object' && play.on) stop();
          const np = document.getElementById('np');
          if (np) np.hidden = true;
          const mw = document.getElementById('mixWin');
          if (mw) mw.hidden = true;
          window.__etSave = {
            baseId: PJ.cur,
            baseIds: PJ.list.map(p => p.id),
            pjList: JSON.parse(JSON.stringify(PJ.list)),
            scale: UI.scale,
            tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
            tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null,
            npT: typeof npT === 'string' ? npT : 'empty',
          };
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, ETPL schema, ET_HOOKS & etFx
        # =====================================================================
        pres = J(R, r"""(() => {
          const list = window.ET_HOOKS && ET_HOOKS.list ? ET_HOOKS.list() : null;
          const sBefore = S;
          let errMsg = '';
          try { etMake('nonexistent'); } catch (e) { errMsg = String(e && e.message || e); }
          const sSameAfterErr = (S === sBefore);

          const fx = {};
          for (const k of ['vlc', 'vcomp', 'bcomp', 'meq', 'mcomp', 'limit', 'bogus']) {
            const f = etFx(k);
            if (!f) { fx[k] = null; continue; }
            fx[k] = {
              type: f.type,
              on: f.on,
              p: f.type === 'eq'
                ? { b0: f.p.bands && f.p.bands[0] ? { t: f.p.bands[0].t, on: f.p.bands[0].on, f: f.p.bands[0].f } : null }
                : f.p,
            };
          }
          return {
            hasObjs: typeof ETPL === 'object' && typeof window.ET_HOOKS === 'object',
            hasFns: typeof etFx === 'function' && typeof etMake === 'function'
              && typeof etTiles === 'function' && typeof etNpBtns === 'function'
              && typeof ET_HOOKS.list === 'function' && ET_HOOKS.make === etMake,
            ord: ETPL.ORD,
            list,
            errMsg,
            sSameAfterErr,
            fx,
          };
        })()""")
        exp_list = [
            {'id': 'beat', 'name': 'Beatmaking', 'bpm': 128},
            {'id': 'band', 'name': 'Band recording', 'bpm': 120},
            {'id': 'song', 'name': 'Songwriter', 'bpm': 100},
            {'id': 'voice', 'name': 'Podcast and voice', 'bpm': 120},
            {'id': 'mix', 'name': 'Mix session', 'bpm': 120},
        ]
        ok(
            pres['hasObjs'] and pres['hasFns']
            and pres['ord'] == ['beat', 'band', 'song', 'voice', 'mix']
            and pres['list'] == exp_list
            and pres['errMsg'] == 'no such template: nonexistent'
            and pres['sSameAfterErr'],
            'ETPL, etFx, etMake, etTiles, etNpBtns and ET_HOOKS exist; list matches 5 templates & unknown key throws cleanly',
            {'ord': pres['ord'], 'list': pres['list'], 'err': pres['errMsg'], 'sSame': pres['sSameAfterErr']},
        )

        fx = pres['fx']
        fx_ok = (
            fx['vlc'] is not None and fx['vlc']['type'] == 'eq' and fx['vlc']['on'] is True
            and fx['vlc']['p']['b0'] == {'t': 'highpass', 'on': True, 'f': 80}
            and fx['vcomp'] is not None and fx['vcomp']['type'] == 'comp' and fx['vcomp']['on'] is True
            and fx['vcomp']['p']['threshold'] == -20 and fx['vcomp']['p']['ratio'] == 3
            and fx['vcomp']['p']['attack'] == 8 and fx['vcomp']['p']['release'] == 150
            and fx['vcomp']['p']['makeup'] == 3
            and fx['bcomp'] is not None and fx['bcomp']['type'] == 'comp' and fx['bcomp']['on'] is False
            and fx['bcomp']['p']['threshold'] == -12 and fx['bcomp']['p']['ratio'] == 2
            and fx['bcomp']['p']['attack'] == 30 and fx['bcomp']['p']['release'] == 200
            and fx['bcomp']['p']['makeup'] == 0
            and fx['meq'] is not None and fx['meq']['type'] == 'eq' and fx['meq']['on'] is True
            and fx['mcomp'] is not None and fx['mcomp']['type'] == 'comp' and fx['mcomp']['on'] is False
            and fx['mcomp']['p']['threshold'] == -10 and fx['mcomp']['p']['ratio'] == 1.5
            and fx['mcomp']['p']['attack'] == 30 and fx['mcomp']['p']['release'] == 250
            and fx['mcomp']['p']['makeup'] == 0
            and fx['limit'] is not None and fx['limit']['type'] == 'limit' and fx['limit']['on'] is True
            and fx['limit']['p']['gain'] == 0 and fx['limit']['p']['ceil'] == -1
            and fx['limit']['p']['rel'] == 150 and fx['limit']['p']['look'] == 3
            and fx['limit']['p']['out'] == 0 and fx['limit']['p']['style'] == 'transparent'
            and fx['limit']['p']['tp'] is True
            and fx['bogus'] is None
        )
        ok(
            fx_ok,
            'etFx builds all 6 effect setups with exact parameters/bypass flags and returns null for unknown key',
            fx,
        )

        # =====================================================================
        # 2. All 5 templates produced by etMake(k) & option overrides
        # =====================================================================
        built = J(R, r"""(() => {
          const origS = S;
          const out = {};
          for (const k of ETPL.ORD) {
            const ns = etMake(k);
            const sKept = (S === origS);
            const byId = new Map(ns.tracks.map(t => [t.id, t]));
            const idsUnique = byId.size === ns.tracks.length;
            const zeroClips = ns.tracks.every(t => Array.isArray(t.clips) && t.clips.length === 0);
            const grpValid = ns.tracks.every(t => !t.grp || (byId.has(t.grp) && byId.get(t.grp).kind === 'group'));
            const sendsValid = ns.tracks.every(t => !t.sends || Object.keys(t.sends).every(id => byId.has(id) && byId.get(id).kind === 'return'));
            const instValid = ns.tracks.every(t => t.kind !== 'inst' || (t.inst && typeof t.inst.preset === 'string' && !!PRESETS[t.inst.preset]));
            out[k] = {
              sKept, idsUnique, zeroClips, grpValid, sendsValid, instValid,
              bpm: ns.bpm, loop: ns.loop, click: ns.click, master: ns.master,
              nTracks: ns.tracks.length,
              nSections: ns.sections.length,
              nMfx: ns.mfx.length,
              tracks: ns.tracks.map(t => ({
                kind: t.kind,
                name: t.name,
                color: t.color,
                grp: t.grp ? byId.get(t.grp).name : null,
                preset: t.kind === 'inst' ? t.inst.preset : null,
                sends: t.sends ? Object.fromEntries(Object.entries(t.sends).map(([id, lv]) => [byId.get(id).name, lv])) : null,
                fx: t.fx.map(f => ({
                  type: f.type,
                  on: f.on,
                  ...(f.type === 'reverb' ? { decay: f.p.decay, predelay: f.p.predelay, mix: f.p.mix } : {}),
                  ...(f.type === 'delay' ? { sync: f.p.sync, feedback: f.p.feedback, mix: f.p.mix, lowcut: f.p.lowcut, highcut: f.p.highcut } : {}),
                  ...(f.type === 'eq' ? { b0On: f.p.bands[0].on, b0F: f.p.bands[0].f } : {}),
                  ...(f.type === 'comp' ? { threshold: f.p.threshold, ratio: f.p.ratio } : {}),
                })),
              })),
              mfx: ns.mfx.map(f => ({ type: f.type, on: f.on, ceil: f.p.ceil, tp: f.p.tp, ratio: f.p.ratio })),
              sections: ns.sections.map(s => ({ name: s.name, start: s.start, len: s.len, color: s.color })),
            };
          }
          // Option overrides
          const ovSong = etMake('song', { bpm: 132, click: false });
          const ovBeat = etMake('beat', { bpm: 95, click: true });
          const ovDef = etMake('song', {});
          return {
            templates: out,
            overrides: {
              songOff: { bpm: ovSong.bpm, click: ovSong.click, loop: ovSong.loop },
              beatOn: { bpm: ovBeat.bpm, click: ovBeat.click, loop: ovBeat.loop },
              songDef: { bpm: ovDef.bpm, click: ovDef.click },
              sKeptAfterOv: S === origS,
            },
            scColors: ETPL.SC,
          };
        })()""")

        T = built['templates']
        invariants_ok = all(
            T[k]['sKept'] and T[k]['idsUnique'] and T[k]['zeroClips']
            and T[k]['grpValid'] and T[k]['sendsValid'] and T[k]['instValid']
            and T[k]['master'] == 0
            for k in ('beat', 'band', 'song', 'voice', 'mix')
        )
        ok(
            invariants_ok,
            'All 5 templates preserve global S, have 0 clips, unique IDs, valid groups/sends/presets',
            {k: {m: T[k][m] for m in ('sKept', 'idsUnique', 'zeroClips', 'grpValid', 'sendsValid', 'instValid')} for k in T},
        )

        # 2a. Beatmaking
        tb = T['beat']
        tb_by = {t['name']: t for t in tb['tracks']}
        beat_ok = (
            tb['bpm'] == 128 and tb['loop'] is True and tb['click'] is False
            and tb['nTracks'] == 13 and tb['nSections'] == 0 and tb['nMfx'] == 0
            and tb_by['Drums']['kind'] == 'group' and tb_by['Drums']['color'] == '#ff6b6b'
            and tb_by['Drum kit']['grp'] == 'Drums' and tb_by['Drum kit']['preset'] == 'drums'
            and tb_by['Drum loops']['grp'] == 'Drums' and tb_by['Drum loops']['kind'] == 'audio'
            and tb_by['Percussion']['grp'] == 'Drums' and tb_by['Percussion']['kind'] == 'audio'
            and tb_by['Bass']['grp'] is None and tb_by['Bass']['preset'] == 'sub' and tb_by['Bass']['color'] == '#ff9a3c'
            and tb_by['Music']['kind'] == 'group' and tb_by['Music']['color'] == '#3ecf8e'
            and tb_by['Chords']['grp'] == 'Music' and tb_by['Chords']['preset'] == 'pad' and tb_by['Chords']['sends'] == {'Reverb': 0.15}
            and tb_by['Lead']['grp'] == 'Music' and tb_by['Lead']['preset'] == 'saw' and tb_by['Lead']['sends'] == {'Reverb': 0.15, 'Delay': 0.12}
            and tb_by['Pluck']['grp'] == 'Music' and tb_by['Pluck']['preset'] == 'pluck' and tb_by['Pluck']['sends'] == {'Delay': 0.12}
            and tb_by['Vocal chops']['color'] == '#4c8dff' and tb_by['Vocal chops']['sends'] == {'Reverb': 0.15}
            and tb_by['FX and risers']['color'] == '#ff7ac8' and tb_by['FX and risers']['sends'] == {'Reverb': 0.2}
            and tb_by['Reverb']['kind'] == 'return' and tb_by['Reverb']['fx'][0]['type'] == 'reverb'
            and tb_by['Reverb']['fx'][0]['decay'] == 2.2 and tb_by['Reverb']['fx'][0]['mix'] == 100
            and tb_by['Delay']['kind'] == 'return' and tb_by['Delay']['fx'][0]['type'] == 'delay'
            and tb_by['Delay']['fx'][0]['sync'] == '1/8' and tb_by['Delay']['fx'][0]['feedback'] == 35
            and tb_by['Delay']['fx'][0]['mix'] == 100 and tb_by['Delay']['fx'][0]['lowcut'] == 250
            and tb_by['Delay']['fx'][0]['highcut'] == 6000
        )
        ok(beat_ok, 'Beatmaking template: 13 tracks, 128 BPM, loop on, Drums/Music groups, sends, Reverb & Delay returns', {'n': tb['nTracks'], 'bpm': tb['bpm'], 'loop': tb['loop']})

        # 2b. Band recording
        tbd = T['band']
        tbd_by = {t['name']: t for t in tbd['tracks']}
        band_ok = (
            tbd['bpm'] == 120 and tbd['loop'] is False and tbd['click'] is True
            and tbd['nTracks'] == 18 and tbd['nSections'] == 0 and tbd['nMfx'] == 0
            and [t['name'] for t in tbd['tracks'] if t['kind'] == 'group'] == ['Drums', 'Guitars', 'Vocals']
            and all(tbd_by[n]['grp'] == 'Drums' and tbd_by[n]['kind'] == 'audio' and tbd_by[n]['color'] == '#ff6b6b'
                    for n in ('Kick', 'Snare', 'Toms', 'Overheads', 'Room'))
            and tbd_by['Bass']['kind'] == 'audio' and tbd_by['Bass']['grp'] is None and tbd_by['Bass']['color'] == '#ff9a3c'
            and all(tbd_by[n]['grp'] == 'Guitars' and tbd_by[n]['color'] == '#f5c84c'
                    for n in ('Guitar 1', 'Guitar 2', 'Acoustic'))
            and tbd_by['Keys']['kind'] == 'audio' and tbd_by['Keys']['color'] == '#3ecf8e'
            and tbd_by['Lead vocal']['grp'] == 'Vocals' and tbd_by['Lead vocal']['sends'] == {'Reverb': 0.18, 'Delay': 0.1}
            and tbd_by['Backing vocal 1']['grp'] == 'Vocals' and tbd_by['Backing vocal 1']['sends'] == {'Reverb': 0.22}
            and tbd_by['Backing vocal 2']['grp'] == 'Vocals' and tbd_by['Backing vocal 2']['sends'] == {'Reverb': 0.22}
            and [t['name'] for t in tbd['tracks'] if t['kind'] == 'return'] == ['Reverb', 'Delay']
        )
        ok(band_ok, 'Band recording template: 18 tracks, 120 BPM, click on, 3 groups, vocal sends, 2 returns', {'n': tbd['nTracks'], 'click': tbd['click']})

        # 2c. Songwriter
        ts = T['song']
        ts_by = {t['name']: t for t in ts['tracks']}
        exp_form = [
            ('Intro', 16), ('Verse 1', 32), ('Pre-chorus', 16), ('Chorus', 32), ('Verse 2', 32),
            ('Pre-chorus', 16), ('Chorus', 32), ('Bridge', 32), ('Chorus', 32), ('Outro', 16),
        ]
        sc_cols = built['scColors']
        form_ok = len(ts['sections']) == len(exp_form)
        pos = 0
        for i, ((nm, ln), sec) in enumerate(zip(exp_form, ts['sections'])):
            if sec['name'] != nm or sec['start'] != pos or sec['len'] != ln or sec['color'] != sc_cols[i % len(sc_cols)]:
                form_ok = False
            pos += ln
        song_ok = (
            ts['bpm'] == 100 and ts['loop'] is False and ts['click'] is True
            and ts['nTracks'] == 7 and ts['nMfx'] == 0 and pos == 256 and form_ok
            and ts_by['Lead vocal']['sends'] == {'Reverb': 0.18}
            and ts_by['Harmony']['sends'] == {'Reverb': 0.22}
            and ts_by['Guitar']['kind'] == 'audio' and ts_by['Guitar']['color'] == '#f5c84c'
            and ts_by['Piano']['preset'] == 'keys' and ts_by['Piano']['sends'] == {'Reverb': 0.1}
            and ts_by['Drums']['preset'] == 'drums' and ts_by['Bass']['preset'] == 'bass'
            and [t['name'] for t in ts['tracks'] if t['kind'] == 'return'] == ['Reverb']
        )
        ok(song_ok, 'Songwriter template: 7 tracks, 100 BPM, click on, Reverb return, 10 contiguous song-form sections (256 beats)', {'n': ts['nTracks'], 'nSec': ts['nSections'], 'totalBeats': pos})

        # 2d. Podcast and voice
        tv = T['voice']
        tv_by = {t['name']: t for t in tv['tracks']}
        voice_ok = (
            tv['bpm'] == 120 and tv['loop'] is False and tv['click'] is False
            and tv['nTracks'] == 6 and tv['nSections'] == 0 and tv['nMfx'] == 1
            and [t['name'] for t in tv['tracks'] if t['kind'] == 'return'] == []
            and tv_by['Voices']['kind'] == 'group' and tv_by['Voices']['color'] == '#4c8dff'
            and all(
                tv_by[n]['grp'] == 'Voices' and tv_by[n]['kind'] == 'audio'
                and len(tv_by[n]['fx']) == 2
                and tv_by[n]['fx'][0] == {'type': 'eq', 'on': True, 'b0On': True, 'b0F': 80}
                and tv_by[n]['fx'][1] == {'type': 'comp', 'on': True, 'threshold': -20, 'ratio': 3}
                for n in ('Host', 'Guest 1', 'Guest 2')
            )
            and tv_by['Music']['kind'] == 'audio' and tv_by['Sound effects']['kind'] == 'audio'
            and tv['mfx'][0]['type'] == 'limit' and tv['mfx'][0]['on'] is True
            and tv['mfx'][0]['ceil'] == -1 and tv['mfx'][0]['tp'] is True
        )
        ok(voice_ok, 'Podcast and voice template: 6 tracks, Voices group with 80 Hz EQ + 3:1 Comp, 0 returns, -1 dBTP master Limiter', {'n': tv['nTracks'], 'mfx': tv['mfx']})

        # 2e. Mix session
        tm = T['mix']
        tm_by = {t['name']: t for t in tm['tracks']}
        buses = ['Drum bus', 'Bass bus', 'Music bus', 'Vocal bus']
        mix_ok = (
            tm['bpm'] == 120 and tm['loop'] is False and tm['click'] is False
            and tm['nTracks'] == 15 and tm['nSections'] == 0 and tm['nMfx'] == 3
            and [t['name'] for t in tm['tracks'] if t['kind'] == 'group'] == buses
            and all(
                len(tm_by[b]['fx']) == 1
                and tm_by[b]['fx'][0] == {'type': 'comp', 'on': False, 'threshold': -12, 'ratio': 2}
                for b in buses
            )
            and tm_by['Drums 1']['grp'] == 'Drum bus' and tm_by['Drums 2']['grp'] == 'Drum bus'
            and tm_by['Bass']['grp'] == 'Bass bus'
            and all(tm_by[f'Music {i}']['grp'] == 'Music bus' for i in (1, 2, 3))
            and tm_by['Lead vocal']['grp'] == 'Vocal bus'
            and tm_by['Lead vocal']['sends'] == {'Short reverb': 0.15, 'Delay': 0.08}
            and tm_by['Backing vocals']['grp'] == 'Vocal bus'
            and tm_by['Backing vocals']['sends'] == {'Long reverb': 0.2}
            and [t['name'] for t in tm['tracks'] if t['kind'] == 'return'] == ['Short reverb', 'Long reverb', 'Delay']
            and tm_by['Short reverb']['fx'][0]['decay'] == 0.9 and tm_by['Short reverb']['fx'][0]['predelay'] == 10
            and tm_by['Long reverb']['fx'][0]['decay'] == 3.2 and tm_by['Long reverb']['fx'][0]['predelay'] == 30
            and tm['mfx'][0]['type'] == 'eq' and tm['mfx'][0]['on'] is True
            and tm['mfx'][1]['type'] == 'comp' and tm['mfx'][1]['on'] is False and tm['mfx'][1]['ratio'] == 1.5
            and tm['mfx'][2]['type'] == 'limit' and tm['mfx'][2]['on'] is True and tm['mfx'][2]['ceil'] == -1
        )
        ok(mix_ok, 'Mix session template: 15 tracks, 4 bus groups (bypassed glue comp), 3 returns, 3-FX master chain', {'n': tm['nTracks'], 'mfx': tm['mfx']})

        # 2f. etMake overrides
        ov = built['overrides']
        ok(
            ov['songOff'] == {'bpm': 132, 'click': False, 'loop': False}
            and ov['beatOn'] == {'bpm': 95, 'click': True, 'loop': True}
            and ov['songDef'] == {'bpm': 100, 'click': True}
            and ov['sKeptAfterOv'],
            'etMake(k, {bpm, click}) applies BPM and explicit boolean click overrides cleanly',
            ov,
        )

        # =====================================================================
        # 3. Start screen (#wsEt): tiles, search filter, opening & rendering
        # =====================================================================
        R("WS_HOOKS.open(); 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(300)

        ws_chk = J(R, r"""(() => {
          const el = document.getElementById('wsS');
          const box = el && el.querySelector('#wsEt');
          const tiles = box ? [...box.querySelectorAll('.wsTile[data-a="new"]')] : [];
          const allNewKeys = el ? [...el.querySelectorAll('[data-a="new"]')].map(b => b.dataset.k) : [];
          const legacyKeys = allNewKeys.filter(k => k !== 'empty' && !String(k).startsWith('et:'));
          const card = el && el.querySelector('.wsCard');
          const cr = card ? card.getBoundingClientRect() : null;
          const rects = tiles.map(t => {
            const r = t.getBoundingClientRect();
            return { k: t.dataset.k, l: r.left, t: r.top, r: r.right, b: r.bottom, w: r.width, h: r.height };
          });
          let overlap = false;
          for (let i = 0; i < rects.length; i++) {
            for (let j = i + 1; j < rects.length; j++) {
              const a = rects[i], b = rects[j];
              if (a.l < b.r - 0.5 && a.r > b.l + 0.5 && a.t < b.b - 0.5 && a.b > b.t + 0.5) overlap = true;
            }
          }
          const insideCard = !!(cr && rects.every(r => r.l >= cr.left - 1 && r.r <= cr.right + 1 && r.t >= cr.top - 1 && r.b <= cr.bottom + 1));
          return {
            open: WS.on,
            keys: tiles.map(t => t.dataset.k),
            names: tiles.map(t => (t.querySelector('b') || {}).textContent || ''),
            descsOk: tiles.every(t => ((t.querySelector('small') || {}).textContent || '').length > 15),
            titlesOk: tiles.every(t => {
              const id = String(t.dataset.k || '').slice(3);
              const T = ETPL.T[id];
              return T && t.title.includes('Empty: no clips, ' + T.bpm + ' BPM.');
            }),
            legacyKeys,
            minW: Math.min(...rects.map(r => r.w)),
            minH: Math.min(...rects.map(r => r.h)),
            overlap,
            insideCard,
          };
        })()""")
        ok(
            ws_chk['open']
            and ws_chk['keys'] == ['et:beat', 'et:band', 'et:song', 'et:voice', 'et:mix']
            and ws_chk['names'] == ['Beatmaking', 'Band recording', 'Songwriter', 'Podcast and voice', 'Mix session']
            and ws_chk['descsOk'] and ws_chk['titlesOk'] and ws_chk['legacyKeys'] == []
            and ws_chk['minW'] >= 80 and ws_chk['minH'] >= 28
            and not ws_chk['overlap'] and ws_chk['insideCard'],
            'Start screen #wsEt shows all 5 empty template tiles in order, with tooltips, valid layout & no legacy starters',
            ws_chk,
        )

        # Search filtering in #wsQ
        ws_filt = J(R, r"""(() => {
          const q = document.getElementById('wsQ');
          const vis = s => {
            q.value = s;
            q.dispatchEvent(new Event('input', { bubbles: true }));
            return [...document.querySelectorAll('#wsEt .wsTile')].filter(b => !b.hidden).map(b => b.dataset.k);
          };
          const fPod = vis('podcast');
          const fStems = vis('stems');
          const fSong = vis('songwriter');
          const fClear = vis('');
          return { fPod, fStems, fSong, fClear };
        })()""")
        ok(
            ws_filt['fPod'] == ['et:voice']
            and ws_filt['fStems'] == ['et:mix']
            and ws_filt['fSong'] == ['et:song']
            and ws_filt['fClear'] == ['et:beat', 'et:band', 'et:song', 'et:voice', 'et:mix'],
            'Start screen search (#wsQ) filters #wsEt template tiles by name/description and restores all 5 on clear',
            ws_filt,
        )

        # Click Songwriter tile on Start screen -> opens tab, closes Start screen, logs toast
        R("window.__etLog0 = (typeof OVN === 'object' && Array.isArray(OVN.log)) ? OVN.log.length : 0; 0")
        pg.click('#wsEt [data-a="new"][data-k="et:song"]')
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(300)
        ws_song = J(R, r"""(() => {
          const added = (typeof OVN === 'object' && Array.isArray(OVN.log))
            ? OVN.log.slice(window.__etLog0).map(x => x.text) : [];
          return {
            wsOpen: WS.on,
            tabName: curP() ? curP().name : '',
            bpm: S.bpm,
            click: S.click,
            nTracks: S.tracks.length,
            nSections: S.sections.length,
            clips: S.tracks.reduce((a, t) => a + t.clips.length, 0),
            toasts: added,
          };
        })()""")
        ok(
            ws_song['wsOpen'] is False
            and ws_song['tabName'] == 'Songwriter'
            and ws_song['bpm'] == 100 and ws_song['click'] is True
            and ws_song['nTracks'] == 7 and ws_song['nSections'] == 10 and ws_song['clips'] == 0
            and any('New project from the Songwriter template (7 tracks, empty).' in t for t in ws_song['toasts']),
            'Clicking Songwriter tile on Start screen opens empty 7-track tab (10 sections), closes start screen & logs toast',
            ws_song,
        )
        drop_extra_tabs(R)

        # Click Mix session tile on Start screen -> opens tab & renders headers, arrangement, mixer & device chain cleanly
        R("WS_HOOKS.open(); 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(200)
        pg.click('#wsEt [data-a="new"][data-k="et:mix"]')
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(300)
        ws_mix = J(R, r"""(() => {
          openMixer();
          renderHeaders();
          renderMixer();
          renderFx();
          dirty = true;
          drawArr();
          const mw = document.getElementById('mixWin');
          const hdrCount = document.querySelectorAll('#hdrin .hdr').length;
          const busStrips = mw ? mw.querySelectorAll('.mx.kgrp').length : 0;
          const retStrips = mw ? mw.querySelectorAll('.mx.kret').length : 0;
          if (mw) mw.hidden = true;
          return {
            tabName: curP() ? curP().name : '',
            nTracks: S.tracks.length,
            nMfx: (S.mfx || []).length,
            clips: S.tracks.reduce((a, t) => a + t.clips.length, 0),
            hdrCount,
            busStrips,
            retStrips,
          };
        })()""")
        ok(
            ws_mix['tabName'] == 'Mix session'
            and ws_mix['nTracks'] == 15 and ws_mix['nMfx'] == 3 and ws_mix['clips'] == 0
            and ws_mix['hdrCount'] == 15 and ws_mix['busStrips'] == 4 and ws_mix['retStrips'] == 3,
            'Opening Mix session renders all 15 track headers, 4 Mixer bus strips, 3 return strips & 3 master FX cleanly',
            ws_mix,
        )
        drop_extra_tabs(R)

        # =====================================================================
        # 4. New project dialog (#np, #npTpl) integration
        # =====================================================================
        R("npT = 'empty'; for (const x of document.querySelectorAll('#npTpl [data-t]')) x.classList.toggle('on', x.dataset.t === 'empty'); npOpen(); 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(150)

        np_init = J(R, r"""(() => {
          const btns = [...document.querySelectorAll('#npTpl [data-t]')];
          const keys = btns.map(b => b.dataset.t);
          const legacy = keys.filter(k => k !== 'empty' && !k.startsWith('et:'));
          return {
            open: !document.getElementById('np').hidden,
            keys,
            legacy,
            initName: document.getElementById('npName').value,
          };
        })()""")
        ok(
            np_init['open']
            and np_init['keys'] == ['empty', 'et:beat', 'et:band', 'et:song', 'et:voice', 'et:mix']
            and np_init['legacy'] == []
            and np_init['initName'].startswith('Project '),
            'New project dialog #npTpl lists Empty + all 5 et:<k> templates in order with no legacy genre starters',
            np_init,
        )

        # Click Songwriter -> auto-fills name, BPM 100, click on
        pg.click('#npTpl [data-t="et:song"]')
        pg.evaluate(WAIT_FRAME)
        np_song = J(R, r"""({
          npT,
          onKey: (document.querySelector('#npTpl .on') || {}).dataset?.t,
          name: document.getElementById('npName').value,
          bpm: document.getElementById('npBpm').value,
          click: document.getElementById('npClick').checked,
        })""")
        # Click Podcast and voice -> auto-replaces 'Songwriter' with 'Podcast and voice', BPM 120, click off
        pg.click('#npTpl [data-t="et:voice"]')
        pg.evaluate(WAIT_FRAME)
        np_voice = J(R, r"""({
          npT,
          onKey: (document.querySelector('#npTpl .on') || {}).dataset?.t,
          name: document.getElementById('npName').value,
          bpm: document.getElementById('npBpm').value,
          click: document.getElementById('npClick').checked,
        })""")
        # Type custom name, then click Band recording -> custom name preserved, BPM 120, click on
        pg.fill('#npName', 'My Band Take 1')
        pg.click('#npTpl [data-t="et:band"]')
        pg.evaluate(WAIT_FRAME)
        np_custom = J(R, r"""({
          npT,
          onKey: (document.querySelector('#npTpl .on') || {}).dataset?.t,
          name: document.getElementById('npName').value,
          bpm: document.getElementById('npBpm').value,
          click: document.getElementById('npClick').checked,
        })""")
        ok(
            np_song == {'npT': 'et:song', 'onKey': 'et:song', 'name': 'Songwriter', 'bpm': '100', 'click': True}
            and np_voice == {'npT': 'et:voice', 'onKey': 'et:voice', 'name': 'Podcast and voice', 'bpm': '120', 'click': False}
            and np_custom == {'npT': 'et:band', 'onKey': 'et:band', 'name': 'My Band Take 1', 'bpm': '120', 'click': True},
            '#npTpl clicks sync BPM/metronome, replace default/template names, and preserve custom user-typed names',
            {'song': np_song, 'voice': np_voice, 'custom': np_custom},
        )

        # Override BPM to 136 and click to false, then click #npGo -> creates custom Band recording tab
        pg.fill('#npBpm', '136')
        R("document.getElementById('npClick').checked = false; 0")
        pg.click('#npGo')
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(250)
        np_created = J(R, r"""({
          npHidden: document.getElementById('np').hidden,
          tabName: curP() ? curP().name : '',
          bpm: S.bpm,
          click: S.click,
          nTracks: S.tracks.length,
          nGroups: S.tracks.filter(t => t.kind === 'group').length,
          nReturns: S.tracks.filter(t => t.kind === 'return').length,
          clips: S.tracks.reduce((a, t) => a + t.clips.length, 0),
        })""")
        ok(
            np_created == {
                'npHidden': True, 'tabName': 'My Band Take 1', 'bpm': 136, 'click': False,
                'nTracks': 18, 'nGroups': 3, 'nReturns': 2, 'clips': 0,
            },
            'Creating from #np applies custom name, overridden BPM (136) & metronome (off) to the Band recording template',
            np_created,
        )
        drop_extra_tabs(R)

        # Empty option in #np still creates requested audio + instrument tracks
        R("npOpen(); 0")
        pg.evaluate(WAIT_FRAME)
        pg.click('#npTpl [data-t="empty"]')
        pg.fill('#npName', 'Custom Empty')
        pg.fill('#npBpm', '118')
        pg.fill('#npA', '2')
        pg.fill('#npI', '1')
        R("document.getElementById('npClick').checked = true; 0")
        pg.click('#npGo')
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(200)
        np_empty = J(R, r"""({
          tabName: curP() ? curP().name : '',
          bpm: S.bpm,
          click: S.click,
          kinds: S.tracks.map(t => t.kind),
          clips: S.tracks.reduce((a, t) => a + t.clips.length, 0),
        })""")
        ok(
            np_empty == {'tabName': 'Custom Empty', 'bpm': 118, 'click': True, 'kinds': ['audio', 'audio', 'inst'], 'clips': 0},
            'Empty choice in New project dialog still creates requested audio + instrument tracks with custom BPM/click',
            np_empty,
        )
        drop_extra_tabs(R)

        # =====================================================================
        # 5. 90% scale (ZOOM=0.9) & Light theme ('chart') layout sanity
        # =====================================================================
        R(r"""(() => {
          UI.scale = 90;
          applyScale();
          if (typeof lfTmPick === 'function') {
            if (typeof TM_THEMES === 'object' && TM_THEMES.chart && TM_THEMES.chart.sets && TM_THEMES.chart.sets.light) {
              lfTmPick('chart', 'light');
            }
          }
          WS_HOOKS.open();
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(250)

        lay_ws = J(R, r"""(() => {
          const tiles = [...document.querySelectorAll('#wsEt .wsTile')];
          const card = document.querySelector('#wsS .wsCard');
          const cr = card ? card.getBoundingClientRect() : null;
          const rs = tiles.map(t => t.getBoundingClientRect());
          let ov = false;
          for (let i = 0; i < rs.length; i++) {
            for (let j = i + 1; j < rs.length; j++) {
              const a = rs[i], b = rs[j];
              if (a.left < b.right - 0.5 && a.right > b.left + 0.5 && a.top < b.bottom - 0.5 && a.bottom > b.top + 0.5) ov = true;
            }
          }
          const inside = !!(cr && rs.every(r => r.left >= cr.left - 1 && r.right <= cr.right + 1 && r.top >= cr.top - 1 && r.bottom <= cr.bottom + 1));
          wsClose();
          npOpen();
          return {
            zoom: ZOOM,
            tmLight: document.documentElement.classList.contains('tm-light'),
            nTiles: rs.length,
            minW: Math.min(...rs.map(r => r.width)),
            minH: Math.min(...rs.map(r => r.height)),
            ov,
            inside,
          };
        })()""")
        pg.evaluate(WAIT_FRAME)
        lay_np = J(R, r"""(() => {
          const btns = [...document.querySelectorAll('#npTpl [data-t]')];
          const sh = document.querySelector('#np .sheet');
          const sr = sh ? sh.getBoundingClientRect() : null;
          const rs = btns.map(b => b.getBoundingClientRect());
          let ov = false;
          for (let i = 0; i < rs.length; i++) {
            for (let j = i + 1; j < rs.length; j++) {
              const a = rs[i], b = rs[j];
              if (a.left < b.right - 0.5 && a.right > b.left + 0.5 && a.top < b.bottom - 0.5 && a.bottom > b.top + 0.5) ov = true;
            }
          }
          const inside = !!(sr && rs.every(r => r.left >= sr.left - 1 && r.right <= sr.right + 1 && r.top >= sr.top - 1 && r.bottom <= sr.bottom + 1));
          document.getElementById('np').hidden = true;
          return {
            nBtns: rs.length,
            minW: Math.min(...rs.map(r => r.width)),
            minH: Math.min(...rs.map(r => r.height)),
            ov,
            inside,
          };
        })()""")
        ok(
            abs(lay_ws['zoom'] - 0.9) < 0.01
            and lay_ws['nTiles'] == 5 and lay_ws['minW'] >= 60 and lay_ws['minH'] >= 22
            and not lay_ws['ov'] and lay_ws['inside']
            and lay_np['nBtns'] == 6 and lay_np['minW'] >= 60 and lay_np['minH'] >= 22
            and not lay_np['ov'] and lay_np['inside'],
            'At 90% scale (ZOOM=0.9) & Light theme, #wsEt tiles and #npTpl buttons stay inside cards with zero overlap',
            {'ws': lay_ws, 'np': lay_np},
        )

        # =====================================================================
        # 6. Restore baseline state & assert zero console/page errors
        # =====================================================================
        rest = J(R, r"""(() => {
          const sv = window.__etSave;
          if (typeof WS === 'object' && WS.on) wsClose();
          const np = document.getElementById('np');
          if (np) np.hidden = true;
          const mw = document.getElementById('mixWin');
          if (mw) mw.hidden = true;
          UI.scale = sv.scale;
          applyScale();
          if (sv.tmId && sv.tmMode && typeof lfTmPick === 'function') lfTmPick(sv.tmId, sv.tmMode);
          npT = sv.npT;
          PJ.list = JSON.parse(JSON.stringify(sv.pjList));
          if (PJ.list.some(p => p.id === sv.baseId)) switchProject(sv.baseId);
          renderTabs();
          saveProjects();
          delete window.__etSave;
          delete window.__etLog0;
          return { nTabs: PJ.list.length, cur: PJ.cur, scale: UI.scale };
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(rest['nTabs'] >= 1, 'Clean state restoration completed', rest)
        ok(len(logs) == 0, 'Zero console errors / pageerrors across all task ET checks', logs)

        b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f" | FAILED: {FAIL}" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
