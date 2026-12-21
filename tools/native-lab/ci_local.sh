#!/usr/bin/env bash
# task NB RL2 (2 Dec): the checks of native-app.yml's linux-packaged job, in ONE place. The workflow runs this script, and
# task NB runs the same script on its Linux build before every build request, so the two can never drift.
#
#   bash tools/native-lab/ci_local.sh            build the engine (Release, as the workflow) and run every check
#   bash tools/native-lab/ci_local.sh --no-build  run the checks on an existing build/
#   bash tools/native-lab/ci_local.sh --app       task NB RL3: ALSO package the test app for Linux (as the workflow) and
#        run the packaged-app check (tools/native-lab/app_check.sh) 3 times in a row, like GitHub's runner or stricter
#        (AL_LIKE_RUNNER=1: pinned to 2 cores, the runner has 4). Task NB runs THIS before every build request. The workflow runs
#        the engine part here and app_check.sh after its own packaging step. desktop/package.json and app-version-dev.json
#        are put back afterwards (outside GitHub).
#
# Prints one result line at the end: "ci_local: PASS 9/9 checks" or "ci_local: FAIL 8/9: nb_meters_check ...".
# On GitHub (GITHUB_STEP_SUMMARY set) every failing check also becomes an ::error:: annotation and a table row on the
# run's summary page that names the check and its FAIL line, so a screenshot of the summary shows the cause.
set -u
cd "$(dirname "$0")/../.."
NOBUILD=0; APP=0; for a in "$@"; do case $a in --no-build) NOBUILD=1;; --app) APP=1;; esac; done
if [ $NOBUILD = 0 ]; then
  J=${CI_JOBS:-4}
  cmake -S native -B build -DCMAKE_BUILD_TYPE=Release > cmake.txt 2>&1 || { tail -40 cmake.txt; echo "ci_local: FAIL cmake"; exit 1; }
  cmake --build build --target alengine thaltest albus quasar_check acen_check inst_check alauxcheck as_ref_dump as_field_level as_consonant_check api_fx_idle_cost phy_check cortex_check synapse_check alstftcheck alvoccheck alajob alpvstress -j "$J" || { echo "ci_local: FAIL build"; exit 1; }
fi
# every check gets an ABSOLUTE out dir (songs name their audio clips by path; a relative one doubled, runs #12 to #14)
CHECKS=(
  "nb_params_check:out-params"    # live knobs reach the playing project in one callback, no reload, no click
  "nb_auto_check:out-auto"        # automation read every quantum, a step within half a quantum, no click
  "nb_export_check:out-export"    # offline render equals the reference, byte-identical twice, cancel
  "nb_record_check:out-record"    # takes through the null device's loop-back input, within 1 ms, no stop at loop end
  "nb_seamless_check:out-seamless"   # task SM: tracks added while playing: the untouched song, sample for sample
  "nb_live_check:out-live"        # live notes with the transport standing and playing, no reload, no answer flood
  "nb_stop_hush_check:out-hush"   # task VKS: no song tail after Stop, Stop again ends every sound at once
  "nb_standing_check:out-standing"   # task OVS: a key while stopped renders only its track (not the whole song), ping answers at once
  "nb_meters_check:out-meters"    # ~60 lines a second, post-fader meters, the master's samples exactly as played
  "nb_twobuf_check:out-twobuf"    # two buffers (H26) and the workgroup lines
  "nb_nudge_check:out-nudge"      # timing nudge (H29): late, early, 44.1 kHz, byte-identical exports
  "nb_played_check:out-played"    # played-track rule: skips the hold and the early shift, no click, exports unchanged
  "nb_tap_check:out-tap"          # task NB FX run 47: the analysis devices' readings and frames on the meter lines, Reset, reloads
  "nb_midi_check:out-midi"        # task NB FX run 48: the Chord in the engine (clips and keys, bit for bit), the other MIDI devices pass
  "nb_output_check:out-output"  # task NB N0: the chosen output exactly (strict uid), follows a change, never the default
  "nb_startout_check:out-startout"  # task NB 1.03: a chosen output that is not there at start is waited for (250 ms for 10 s, then device changes), a changed uid by name, never a guess
  "np_zones_check:out-npzones"  # task NP 2: the Sampler's key and velocity zones, round robin (FT-F24)
  "np_slides_check:out-npslides"  # task NP 3: per-note slides and pressure (FT-F14a) on expression lanes
  "nb_costs_check:out-costs"    # task NB costs: per-track and per-device render times in status (UF, FT-F37)
  "np_stems_check:out-npstems"  # task NP 5: stems cut to one track (the page's npStemCut), sum to the mix, Ducker key gone
  "np_bounce_check:out-npbounce"  # task NP 6: Bounce's tap points and Freeze (the page's npBxTrack), clip moved to beat 0 bit for bit
  "np_tempo_check:out-nptempo"  # task NP 7: a tempo map on the engine's beat line (the page's npTmScene), kicks at their seconds
  "np_album_check:out-npalbum"  # task NP 8: the Mastering page album (the page's ftF28Layout and npAlScene): crossfade, gains, fades, play from a second
  "nb_defaults_check:out-defaults"  # task NB defaults: missing knobs take the page's defaults; the export lead includes the instruments' latency
  "nb_launch_check:out-launch"  # task NB launch: the clip launcher's clips swapped in on the frame, no reload (FT-F8b)
  "np_racks_check:out-npracks"  # task NP 9: racks (the page's ftF33NbSplit) with the Rack's Output lane on the chain nodes (npRkOutLanes)
  "np_vxin_check:out-npvxin"  # task NP 13: the Sing Synth hears the monitored input in 421Brain (its own tracker), plays the sung pitch
  "nb_tempo_check:out-tempo"    # task NB tempo: tempo-synced devices follow the song's tempo map (the page's nbTmTable)
  "np_refab_check:out-nprefab"  # task NP 15: Reference A/B in 421Brain: the master at 0 while the reference is heard, by params, no click
  "np_userdev_check:out-npuserdev"  # task NP 16: user devices (.audiolabdevice) as the engine's "xu" behind the safety stage: echo, filter, lfo, reverb, safety
  "np_vxk_check:out-npvxk"  # task NP 13b: the Mouth Kit hears the monitored input in 421Brain: teaches, sorts boom/ts/tsss, plays on time
  "np_listen_check:out-nplisten"  # task NP 15b: the listening stage (Mono, Side, Swap, Dim, balance, Sub, Small speaker) on what the project plays, plain = bit for bit
  "nb_slicepad_check:out-nbslicepad"  # task NB slice pads (alengine 0.63): the Drum kit's 'smp' pads play s to e of their own file, Decay, Tune, Pan, Level, no click
  "np_ceil_check:out-npceil"  # task NP 18: the safety limiter's ceiling on what the project plays: under the ceiling, untouched below its knee, off = bit for bit, no click
  "np_script_check:out-npscript"  # task NP 19: script devices (XT-EX6) as the engine's "xs": follows the page's own kernel, NaN, safety, a refused program
  "np_scriptinst_check:out-npscriptinst"  # task NP 20: script instruments (XT-EX10) as the engine's "xsi": follows the page's own worklet, voices, NaN, safety, refused programs
  "np_devread_check:out-npdevread"  # task NP 21: user and script devices' read-outs (safety, cost, voices, snapshots) reach the page; never from an export
  "pw_devgr_check:out-pwdevgr"     # task PW 3: comp, limit, gate, OTT and Multiband displays from the engine ("dr" in the meter line); never from an export
  "pw_click_check:out-pwclick"   # task PW 5: the metronome's click in the engine, on its beats' frames, past the meters, off = bit for bit
  "nb_quasar_check:out-quasar"  # task NB (6 Dec): Quasar's own checks + inst_check quasar wtab (they share wt_tables.h)
  "nb_instdr_check:out-instdr"  # task NB 0.79: instruments' display reports ("di" under the track id; Quasar's), never from an export
  "np_where_check:out-npwhere"  # task NP 22: 'where' says which second of the song is heard now (MIDI clock and time code in step); slope 1, jitter, head start, loop, no click
  "np_mpe_check:out-npmpe"  # task NP 23: live MPE (alengine 0.77): a finger's own bend and pressure on live lanes, the others untouched, no lanes = own instrument, idle lanes bit for bit
  "eqs_spec_check:out-eqspec"  # task EQS S1: the Pro EQ's live spectrum (alengine 0.80): only shown EQs, ~30 a second, the 1 kHz peak, pre vs post, none when stopped or hidden, exports bit for bit
  "nb_aux_check:out-aux"  # task NB 0.84: a device's second output to another track (BH2 E3's Hawking 'hout'): bits as a plain connection, sends, loops, two buffers
  "np_voicein_check:out-npvoicein"  # task NP 25: the Voice's Live in the engine ('vxin', mode "add"): the input added before the chain, gain, the Voice changes it, the Sing Synth unaffected, no click
  "np_retro_check:out-npretro"  # task NP 26: Capture's sound buffer in the engine ('retro'): peaks, the last seconds bit for bit as played, before Dim, refusals
  "np_cin_check:out-npcin"  # task NP 29: the count-in's clicks in the engine ('cin'): on their frames before the first sound, missed counted, used once, off = bit for bit
  "np_fastmidi_check:out-npfastmidi"  # task NP 28: the shell's listening window sends a MIDI keyboard's keys straight to the engine ('al:native-live'), pedal, learned notes; played on the engine
  "as3_acen_check:out-acen"  # task AS3 R1 (alengine 0.88): Proxima Centauri's own checks (acen_check) + inst_check acen
  "nb_devlat_check:out-devlat"  # task NB 0.92 (BH2 E3c's 'NB needs'): a device's latency that follows a knob (Black Hole White's Horizon) re-runs the delay compensation once the knob stops, no reload
  "nb_asfield_check:out-asfield"  # task NB (task API-2's need): Proxima Centauri's Field level (wet against dry, Space 10 to 100) within 2 dB of the lab
  "nb_aslattice_check:out-aslattice"  # task NB (7 Dec, task API-31's offer): Proxima Centauri's 12 crystal mode ratios equal the lab's exact numbers
  "nb_asconsonant_check:out-asconsonant"  # task NB (7 Dec, task API's offer): Proxima Centauri's consonants (s t k p z sh, Language 0 and 100) within 5 dB of the lab
  "nb_knob_census_check:out-knobcensus"  # task NB (7 Dec, alengine 1.18): every effect knob of FXDEF is read by its 421Thalamus device by name (found the Bitcrusher's "aa")
  "nb_tp4_check:out-tp4"  # task NB (7 Dec, alengine 1.19): the Limiter's True peak 4x = SQTP from index.html run in node (same samples), at or under -1 dBTP, quiet passes untouched
  "nb_tailsleep_check:out-tailsleep"  # task NB (7 Dec, alengine 1.21, perf row 34): Reverb, Convolution, Echo Tape, Vector delay, Blur and Fractal stop costing once their tail is over
  "nb_keygone_check:out-keygone"  # task NB (7 Dec, alengine 1.23, task API-94's NB needs): a sidechain key that is gone or would close a loop plays as no key, the song loads; a routing loop is still refused
  "nb_sendpre_check:out-sendpre"  # task NB (8 Dec, alengine 1.24, task API-110's NB needs): a pre-fader send ignores the fader and the pan, is after the utility; post sends bit for bit as before
  "nb_clipenv_check:out-clipenv"  # task NB (8 Dec, alengine 1.25, task API's NB needs of 7 Dec): clip envelopes (vol, pan, cut, res) on audio and MIDI clips, MIDI clip fades; no env = bit for bit
  "nb_sincread_check:out-sincread"  # task NB (8 Dec, alengine 1.26, lane N's SQRD): Sampler, Emit, Vector Grain read band-limited when pitched up: no fold-back, levels kept
  "nb_gatehold_check:out-gatehold"  # task NB (8 Dec, alengine 1.27, task GEM's note): the Gate's Hold at 0 ms holds 0 ms, no knob = 40 ms bit for bit
  "nb_chosync_check:out-chosync"  # task NB (8 Dec, alengine 1.28, task GEM's notes): the Chorus' Rate sync follows the tempo; the Bitcrusher's Anti-alias before the hold
  "ct_deess_check:out-ctdeess"  # task CT (8 Dec): the De-Esser's knobs and its 19 presets work on a voice (34 checks); added by task NB
  "nb_effmode_check:out-effmode"  # task NB (9 Dec, alengine 1.33, task PHY2's NB needs): Effect mode on an audio track: a listening instrument hears the track's clips or buffer
  "nb_phy_check:out-phy"  # task PHY2 (9 Dec): Prism, the physical kit and Resonant Matter against PHY1's numbers (phy_check; inst_check rmat for information); added by task NB
  "nb_tstop_check:out-tstop"  # task NB (9 Dec, alengine 1.34, task GEM's note): the Tape Stop's 16-step pattern from the page's own params, on the song's beats; translated fields as before
  "nb_pitchdr_check:out-pitchdr"  # task NB (9 Dec, alengine 1.35, task GEM's notes): Pitch & Formant and Pitch Correction report f0 / target note / ratio for their displays
  "nb_voc_check:out-voc"  # task NB (9 Dec, alengine 1.36, task GEM's Vocoder notes): Chord menu decides the notes, band levels for the display, Band width widens
  "nb_sidedry_check:out-sidedry"  # task NB (10 Dec, alengine 1.37, task GEM's Sidechain note): Punch and Sustain -100% = dry at 0, never phase flipped
  "nb_slf_check:out-slf"  # task SLF (10 Dec, alengine 1.38, Ilja: smooth LFOs): LFO, Random and Steps modulators run in the engine, the page's formulas, no zipper, plain lanes unchanged
  "ve_same_check:out-vesame"  # task VE0 (14 Dec, value engine): old parameter paths (project, auto lane, params) against the values written in the project: the baseline VE3 and VE7 must null; fails only for harness faults
  "ve_latency_probe:out-velat"  # task VE0 (14 Dec, value engine): command to value in the sound, engine side, per target; the baseline the 'pv' path (VE3) must beat; informational
  "nb_pv_check:out-pv"  # task VE3 (14 Dec, alengine 1.42, the value engine): values by handle through the parameter table: every kind reaches the sound, 'pv' = 'params' sample for sample; the table under two threads (alpvstress)
  "nb_graph_check:out-graph"  # task VE7 (14 Dec, alengine 1.45, the value engine): the modulation graph: 'pgraph' = 'auto' sample for sample, base + modulation, hold, macros, px, exports, two buffers
  "nb_pvreport_check:out-pvreport"  # task VE8 (14 Dec, alengine 1.46, the value engine): the engine reports the sounding values ("pv" on the meter line, 30/s, changed only, in time with render-ahead tracks); 200 modulated knobs under 3 KB
  "gdb_check:out-gdb"  # task GDB (14 Dec): the Glue Compressor and the Drum Bus against the page's own processors run in node (same samples), plus their knobs act as named
  "cx_cortex_check:out-cortex"  # task CX-E1 (15 Dec, alengine 1.50): Cortex against the lab's reference bundles (decoder, harmonics, noise), the instrument, a project's own model file, CPU per voice printed
  "fwe_check:out-fwe"  # task FWE (15 Dec): Filament in the web engine (fweCore in node) = 421Thalamus's fila.cpp sample for sample, every preset, model, exciter and the effect
  "sng3_sing_check:out-sng3"  # task SNG3 (16 Dec, alengine 1.54): the Sing device plays the track's instrument from the monitored input (A3 sung = A3 played, Octave, off = silent, monitoring off ends the note)
  "sng8_sing_harmony_check:out-sng8"  # task SNG5/SNG6 (19 Dec, alengine 1.62): Sing harmony voices (A minor third + fifth, Chord lane) and Drums mode silent in the engine
  "cxr_mic_rate_check:out-cxr"  # task CXR (17 Dec, alengine 1.57): a 48 kHz microphone with a 44.1 kHz output is converted, not refused: heard at its real pitch, no gaps, Cortex plays from it
  "rv_synapse_check:out-synapse"  # task RV-E1 (19 Dec, alengine 1.60): Synapse against the lab's PyTorch output, the effect in an audio track's chain (delay = fxLat, Mix 0 = dry), byte-identical renders, CPU printed
  "mlt_check:out-mlt"  # task MLT (19 Dec, alengine 1.58): Monolith in the web engine (mltCore in node) = 421Thalamus's mlth.cpp sample for sample, every preset, template, object, routing, noise type and voice mode
  "kst_check:out-kst"  # task KST (19 Dec): Keystone in the web engine (kstCore in node) = 421Thalamus's dev_kstone.h sample for sample; key mask, chord timeline, Listen, Freeze, Shimmer, sleep
  "tpg_check:out-tpg"  # task TPG (19 Dec, alengine 1.61): Topograph in the web engine (tpgCore in node) = 421Thalamus's topo.cpp sample for sample, every preset, terrain, orbit, the ripples, Hi-Fi and the voice modes
  "lat_check:out-lat"  # task LTC (19 Dec, alengine 1.63): Lattice in the web engine (latCore in node) = 421Thalamus's latt_core.h sample for sample: every preset, shape x grid x edge, rattle type, exciter, voices, 44.1 kHz and the effect
  "ajob_check:out-ajob"  # task CPP (20 Dec, alengine 1.65, Ilja: move the page's maths into 421Thalamus): the job threads; waveform analysis = the page's functions to the bit, answered off the command thread
  "thal_lib_check:out-thal"  # task NUI1 (21 Dec, alengine 1.69, C++ stage 1): 421Thalamus as a library: thaltest plays the song in-process (typed calls), its export = alengine's, byte for byte
)
n=0; ok=0; failed=(); retried=()
RETRY_TIMING="nb_stop_hush_check nb_standing_check nb_slf_check nb_pvreport_check nb_twobuf_check nb_live_check nb_meters_check nb_quasar_check as3_acen_check nb_record_check"   # (nb_record: a second play's take 6 ms off once under load, 3 of 3 alone, 6 Dec 14:00) (nb_quasar: inst_check's CPU and silent-tail timing, 6 Dec) timing checks on the null device: one more try each (nb_meters: its render-time comparison, 5 Dec)
for c in "${CHECKS[@]}"; do
  name=${c%%:*}; dir=${c#*:}; n=$((n + 1))
  python3 "tools/native-lab/$name.py" build/alengine build/albus "$PWD/$dir" 2>&1 | tee "chk-$name.txt"; r=${PIPESTATUS[0]}
  # a check may print FAIL lines and still exit 0 (older scripts): a FAIL line counts as a failure too
  if [ "$r" = 0 ] && ! grep -qE '^FAIL' "chk-$name.txt"; then ok=$((ok + 1)); continue; fi
  # task NB (5 Dec): the real-time checks on the null device (nb_twobuf_check's workgroup pass) can miss a block when the
  # machine is busy (2 cores); such a check gets ONE more try, and passing on it is said out loud (a warning), never silently
  case " $RETRY_TIMING " in *" $name "*)
    echo "ci_local: $name failed once ($(grep -E '^FAIL' "chk-$name.txt" | head -1 | cut -c1-160)); trying it once more (timing check)"
    python3 "tools/native-lab/$name.py" build/alengine build/albus "$PWD/$dir" 2>&1 | tee "chk-$name.txt"; r=${PIPESTATUS[0]}
    if [ "$r" = 0 ] && ! grep -qE '^FAIL' "chk-$name.txt"; then ok=$((ok + 1)); retried+=("$name")
      [ -n "${GITHUB_STEP_SUMMARY:-}" ] && echo "::warning title=$name::failed once, passed on its second try (a timing check on a busy machine)"
      continue; fi;;
  esac
  first=$(grep -E '^FAIL|Error|Traceback|failed' "chk-$name.txt" | head -1); [ -n "$first" ] || first="exit code $r (see the log)"
  failed+=("$name")
  if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    grep -E '^FAIL|Error|failed' "chk-$name.txt" | head -8 | while IFS= read -r l; do echo "::error title=$name::${l:0:300}"; done
    grep -qE '^FAIL|Error|failed' "chk-$name.txt" || echo "::error title=$name::exit code $r (see the log)"
    echo "$name|${first:0:300}" >> failed-checks.txt
  fi
done
if [ -n "${GITHUB_STEP_SUMMARY:-}" ] && [ -s failed-checks.txt ]; then
  { echo "### linux-packaged failed on a check: a code problem for task NB (not GitHub capacity)"; echo
    echo "| Check | Its FAIL line |"; echo "|---|---|"
    while IFS='|' read -r a b; do echo "| \`$a\` | ${b//|/\\|} |"; done < failed-checks.txt; echo
    echo "The mac job is skipped because it needs this job. Task NB runs the same checks locally (tools/native-lab/ci_local.sh)."; } >> "$GITHUB_STEP_SUMMARY"
fi
if [ ${#failed[@]} != 0 ]; then echo "ci_local: FAIL $ok/$n: ${failed[*]}"; exit 1; fi
[ ${#retried[@]} = 0 ] || echo "ci_local: note: passed on a second try: ${retried[*]}"
# task NB (6 Dec, AGC's need): Proxima Centauri's 20 presets against the lab's reference numbers (rms, length, centroid,
# low share, on the note, left/right, click). For information only (streamline N1: devices must sound good, not match the
# lab): its result line is printed, it never fails the run. Needs numpy and scipy; says 'skipped' without them.
if [ -x build/instruments/as_ref_dump ] && python3 -c 'import numpy, scipy' 2>/dev/null; then
  build/instruments/as_ref_dump "$PWD/out-asref" > chk-as_ref_more.txt 2>&1 && python3 tools/native-lab/as_ref_more.py "$PWD/out-asref" >> chk-as_ref_more.txt 2>&1
  echo "ci_local: info (not counted): $(grep -E '^as_ref_more' chk-as_ref_more.txt | tail -1 || true) $(grep -E '^FAIL' chk-as_ref_more.txt | tr -s ' ' | cut -c1-80 | tr '\n' ';')"
else echo "ci_local: info (not counted): as_ref_more skipped (no as_ref_dump build or no numpy/scipy)"; fi
if [ $APP = 0 ]; then echo "ci_local: PASS $ok/$n checks"; exit 0; fi
# --app: package as native-app.yml's linux-packaged job does, then the packaged-app check 3 times on 2 cores
mkdir -p desktop/bin && cp build/alengine desktop/bin/alengine
if [ -z "${GITHUB_ACTIONS:-}" ]; then cp desktop/package.json pj.bak; cp desktop/app-version-dev.json avd.bak; fi
( [ -d desktop/node_modules ] || (cd desktop && npm ci > ../npm-ci.txt 2>&1) ) &&
  node tools/native-lab/make_native_test_pkg.js > pkg.txt 2>&1 && (cd desktop && node scripts/sync-app.js && npx electron-builder --linux --x64 --publish never) >> pkg.txt 2>&1
pk=$?
if [ -z "${GITHUB_ACTIONS:-}" ]; then mv pj.bak desktop/package.json; mv avd.bak desktop/app-version-dev.json; fi
[ $pk = 0 ] || { tail -20 pkg.txt; echo "ci_local: FAIL $ok/$n checks pass, the Linux packaging failed"; exit 1; }
[ -d "${NODE_PATH:-/tmp/pw/node_modules}/playwright" ] || npm i --prefix /tmp/pw --no-save playwright@1.56.1 > /dev/null 2>&1
AL_LIKE_RUNNER=1 bash tools/native-lab/app_check.sh desktop/dist/linux-unpacked/audiolab-native-test 3 > app-check.txt 2>&1; ar=$?
grep -E '^(FAIL|app_check:)' app-check.txt
if [ $ar = 0 ]; then echo "ci_local: PASS $ok/$n checks + the packaged app 3/3 runs on 2 cores"; exit 0; fi
echo "ci_local: FAIL $ok/$n checks pass, the packaged app: $(tail -1 app-check.txt)"; exit 1
