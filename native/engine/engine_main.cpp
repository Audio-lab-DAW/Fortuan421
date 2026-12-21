// alengine: the AudioLab Engine, first part (task NB-N1). A native program that owns the audio output.
// It is driven by one JSON object per line on its standard input and answers the same way, so the desktop
// app (or a test) can run it as a helper:
//   {"cmd":"devices"}                                    every device with rates, buffer range, volume, formats
//   {"cmd":"open","uid":"...","rate":96000,"buffer":64,"exclusive":true,"bits":24,"integer":false}
//      "bits":"deepest": the deepest integer format the device offers at its rate, kept after rate changes (task NB-N1c)
//   {"cmd":"source","type":"tone"|"file"|"socket"|"silence","path":"...","prefillMs":40,"highMs":120,"clock":"exact"|"follow",
//    "pageRate":48000}   (task NB-R2: a socket source must say its rate; refused unless it equals the device's)
//   {"cmd":"clock","mode":"exact"|"follow"}   (task NB-N2b: follow the sender's clock smoothly, see follow.h)
//   {"cmd":"volume","value":0.5,"confirm":false}   {"cmd":"mute","on":true}   {"cmd":"status"}   {"cmd":"close"}   {"cmd":"quit"}
// Protocol 1 (task NB-R4): "ready" says "protocol":1; a command may carry "req":<number>, its answer carries the same.
// The device volume moves in a ramp, and above the loudest level the device has had it needs "confirm":true.
// Things that change outside the program arrive as {"ev":"volume","value":0.4}, {"ev":"devices"}, ...
// alengine 0.6 (task NB-R4b): everything it says goes out through one writer thread, so no thread waits on a shell
// that stops reading; a format change is restarted by a worker, never on the system's listener thread; a file source at
// another rate than the device is refused unless "anyRate":true.
// alengine 0.7 (task NB, the bridge N2c): the engine plays the project itself. The shell writes the page's project as a
// mixer scene (engine/mix/scene_load.h: tracks, instruments, MIDI and audio clips, devices, groups, sends, the master)
// and the engine plays it on the device:
//   {"cmd":"project","path":"/.../scene.json"}   load (off the device's thread), then swap in; answers what it left out
//   {"cmd":"play","beat":8,"inMs":200}   from beat 8, the first sound in 200 ms (the page's head start)
//   {"cmd":"stop"}   a 5 ms fade, then silence      {"cmd":"loop","on":true,"a":0,"b":16}   in beats
// alengine 0.8 (task NB, N4: VST3 in the app), when built with the VST 3 SDK (AL_WITH_VST3):
//   {"cmd":"plugins","folders":"/a|/b"}   scan (each bundle in a child process); answered when done, other commands go on
//   {"cmd":"plugstate","key":"..."}   the plug-ins' states as base64 for the project file (every instance without key)
//   {"cmd":"plugparams"|"plugvals","key":K} {"cmd":"plugset","key":K,"id":N,"v":0..1|"list":"[[id,v],..]"} {"cmd":"plugpreset","key":K,"i":N}: task VRC (1.55)
//   {"cmd":"pluglist"}   the loaded instances.  In the scene: "inst":{"preset":"vst3","vst3":{...}}, {"type":"vst3","p":{...}}
//   (engine/plug/plug_hooks.h). The answer to "project" also carries "plugins" (what was loaded, states not taken).
// task ARA stage 2 (docs/ara-plan.md): an effect spec with "ara":true (the page sends it for an ARA plug-in that is the first
//   effect on an audio track) is bound to an ARA document and plays the track's clips itself (engine/plug/ara_link.cpp);
//   pluglist shows "ara"; the 'clips' command is refused on such a track.
// alengine 0.9 (task NB, VST3 part 3): the plug-in's own window. On the Mac the main thread runs the window loop and
// the commands run on a thread (engine/plug/plug_ui.h); plug-ins are made, set and let go on the main thread.
//   {"cmd":"editor","key":"...","action":"open"|"close"|"list"}   closed by the user: {"ev":"editor","key":"...","open":false}
//   A plug-in that says its latency changed: the project is loaded again (same position, the instances kept) so delay
//   compensation follows, and {"ev":"pluglatency","changed":[{key,latency}],"latencyFrames":n} is said.
// alengine 0.10 (task NB, automation in the engine): {"cmd":"auto","list":"[...]"} the project's automation lanes (see setAuto),
//   evaluated by the device's thread at every quantum while playing; a reloaded project keeps them.
// alengine 0.11 (task NB, export): {"cmd":"bounce","scene":"/.../bounce.json","out":"/.../x.wav","from":0,"to":64,"tail":2,
//   "rate":48000,"auto":"[...]"} renders a fresh copy of the project offline (its own graph, its own thread, as fast as
//   the machine goes) from beat 'from' to 'to' plus 'tail' seconds into a 32-bit float stereo WAV; the delay
//   compensation's lead is cut off, so the file starts on the beat. Playback stops first; 'play' and 'project' are
//   refused while it runs ("exporting"); status and the knobs go on. Progress: {"ev":"bounce","done":0.4}. Answered when
//   the file is written. {"cmd":"bouncecancel"} stops it (the answer then says "cancelled").
// alengine 0.12 (task NB, recording): {"cmd":"input","on":true,"uid":"..."} opens an input (the default input without uid; it
//   must run at the output's rate); {"cmd":"record","dir":"/...","tracks":"[{\"id\":\"t3\",\"ch\":[0,1]}]"} arms tracks (ch: one
//   input channel for mono, two for stereo, from 0). While armed and playing every armed track records into its own
//   32-bit float stereo WAV in dir, one take per play (a stop ends it); a take starts at the beat that was heard when its
//   first sample came in (output and input latency and the delay compensation's lead taken off). {"cmd":"record",
//   "off":true} ends recording and answers the takes: [{"id","path","beat","frames","rate"}]. {"cmd":"input","on":false}.
// alengine 0.13 (task NB, live notes): {"cmd":"live","n":"<track id>","t":"on"|"off"|"cc"|"bend"|"press"|"panic","p":60,"v":0.8}
//   a key or controller played live, applied at the device's next callback (no reload); while stopped the engine renders
//   for live keys only. No answer unless the command carries "req". status: "live":{in,applied,waitMaxUs,...}.
// alengine 0.15 (task NB, build #21's red line): a take starts only after the device has taken the play's seek; an
//   export that stopped a playing song left a stale published frame and the next take landed 30 beats late.
// alengine 0.16 (task NB, recording picks R1 R6 R7 R8, the user's H22 picks 30 Nov 21:35): a take's WAV is a valid file
//   while it records (its sizes are written every second, the data flushed), with a sidecar <take>.json {"id","name",
//   "project","beat","rate","open":true} that says "open":false when the take closed, so the shell can put back the takes
//   of a crash. While recording, {"ev":"rec","takes":[{"id","n","beat","rate","b0","pk":"<hex>"}],"drop","disk","stall",
//   "input","frames"} about 25 times a second: each take's new peak blocks (one byte per 256 frames, from block b0) and
//   what went wrong so far (output dropouts, input lost to a slow disk, no input for a second, the input device gone);
//   nothing of it stops the take. A gap in the input (a stall) is filled with silence so what follows stays in place.
//   record's "tracks" may give each a "name"; "project" names the project in the sidecars. Recording goes on past the
//   song's end (the engine never stops by itself).
// alengine 0.17 (task NB, picks R3 and R4): {"cmd":"monitor","tracks":"[{\"id\",\"ch\":[0,1],\"mode\":\"in\"|\"auto\",\"armed\"}]"}
//   input monitoring per track through its own chain ('in' always, 'auto' when armed and stopped or recording; while
//   stopped the engine keeps rendering for it); status "monitor":{live,drop,under,skip}. play's inMs (the count-in's head
//   start) goes up to 30 s (it stopped at 2 s, so a count-in of more than 2 s at a slow tempo started the song early).
// alengine 0.18 (task NB, lane L's H20 list): the native instruments glide their knobs on sounding notes (native/instruments).
// alengine 0.19 (task NB): Analog, Acid and Psy Bass take live pitch bend (+-2 st), the mod wheel and pressure (vibrato).
// alengine 0.20 (task NB): audio clips play their fades (in and out, with the page's curve), live and in exports.
// alengine 0.21 (task NB RL1): a project holding a VST3 plug-in keeps rendering (muted, live-only) while the transport
//   stands, so every plug-in is switched on and called as hosts do (Serum 2 said "Audio processing disabled" when added
//   into a stopped song); status lists per plug-in its instance, active, processing, blocks, idleMs; {"cmd":"plugrenew",
//   "key":K} switches one off and sets it up again (the page's Try again); restartComponent(kReloadComponent) does the same.
// alengine 0.23 (task NB H26 step 3): while the song plays, a live node quiet for 4 s (no key, not armed, not listening, not
//   one of the page's live tracks, its inputs on the playback path) goes back to the playback path: the device's thread
//   renders it ahead two extra quanta per quantum up to the queue's frontier, where the playback thread takes it over.
//   Sample-exact (same render, made earlier). status twoBuf: returns, returnStops, returning.
// alengine 0.25 (task NB H29, lane J's played-track rule): {"cmd":"played","ids":"[ids]"} names the tracks the page plays
//   (armed, or the computer keyboard's track). While named, a track's delay drops to its own late nudge alone (no
//   compensation hold, no early shift), crossfaded over 20 ms; renders and exports never see it.
// alengine 0.26 (task NB H30 step 1): the effect 'etape' (Echo Tape, core/dev_echotape.h), native only.
// alengine 0.27 (task NB H30 step 2): Echo Tape's Swing, Pulse, Pattern's tap swing and pan shapes (patpan).
//   Also Acid v2 (lane L's SND-7): a diode-style ladder with the drive in the loop, the accent capacitor, Accent decay,
//   Tracking, Soft attack, Sub (instruments/acid.cpp).
// alengine 0.28 (task NB H30 step 3): Echo Tape reads Sync in either case ('free' as the page's Time knob writes it).
// alengine 0.30 (task NB, Next 3): Psy Bass v2, lane L's SND-6a ported (Ladder drive, Blip, Blip time, Snap attack).
// alengine 0.32 (task NB run 36): the Kick designer's hit v2 (lane L's SND-8a and 8b: 4x, ADAA drive, the zap click, drawn curves;
// instruments/kick_hit.h).
// alengine 0.31 (task NB run 34): the Pro EQ on lane L's SND-4 matched filters and true Butterworth cuts (dev_eq.h, written fresh).
// alengine 0.29 (task NB, Next 2): the playback thread joins the device's audio workgroup while it plays (macOS: real-time policy
// and os_workgroup of kAudioDevicePropertyIOThreadOSWorkgroup); status twoBuf.workgroup {joined,device,realtime,joins,leaves,rejoins,fails,why}.
// alengine 0.72 (task BH2 E1): the new device Black Hole ("bhole", core/dev_blackhole.h), built only in 421Thalamus. No message changed.
// alengine 0.77 (task NP 23): live MPE. {"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press","c":channel 0..15,
//   "p":pitch,"v":velocity, semitones (bend, +-48) or pressure 0..1}: fire and forget like 'live' (answered only with "req"), through
//   the same queue; a channel's note plays on one of the track's live lanes (scene node "npmpe": N) so its bend and pressure move
//   that note alone; no free lane: the track's own instrument plays it without bend. 'caps' answers "mpe":true. No message changed.
// alengine 0.78 (task BH2 E2): Black Hole's Redshift, Tidal smear and tear, Spin, Dilate (core/dev_blackhole.h). No message changed.
// alengine 0.79 (task NB, QS2's 'NB needs'): instruments report for their displays too (Instrument::drRead): the meter line
//   carries "di":{"<track id>":[n, v...]} (n = new reports since the last line, at most 16), never from an export; 'caps'
//   answers instDr:true. Quasar's report (2048-frame windows): [voices sounding, the window's output peak, linear] (QS2 G4 may add more).
// alengine 0.80 (task EQS S1): the Pro EQ's live spectrum. New command {"cmd":"eqspec","ids":"<fx id>,<fx id>","pre":"<fx id>,..."}:
//   the Pro EQs whose display the page shows (their page entries carry p._nbid; "pre": the ones drawn Pre+Post; asked again at least
//   every 2 s, a list older than 6 s is dropped). The meter line then carries "eqs":{"<fx id>":["<post>"(,"<pre>")]} about 30 times a
//   second while that EQ plays: 200 log-spaced points 10 Hz..22 kHz, one byte each, dB = 12 - b / 2, base64 (core/eqs_spec.h:
//   Blackman window, 4096 points, |X| / N as the web analyser). Live path only (never an export); the EQ's sound is untouched.
//   The answer: {"ok":true,"shown":n,"reports":n,"usPerReport":x}. 'caps' also answers "eqSpec":true. No message changed.
// alengine 0.81 (task NB, BH2 E3's 'NB needs'): display reports ("dr" for devices, "di" for instruments) carry up to 64 numbers
//   (Processor::DR_MAX, was 8), for Black Hole's 56-number display; 'caps' answers drMax:64. No message changed.
// alengine 0.82 (task QS2 G4): Quasar's Events (Merge, Tidal disruption, Flare, Jet, Evaporation), Real scale and Solar
//   masses, Morph and State B of its own ids, its display report of 14 numbers (native/instruments/quasar.cpp). No message changed.
// alengine 0.83 (task QS2, QS1's run 1 tuning): Quasar's Binary on the exact law (the merge at kappa x the note at exactly Spiral time,
//   Curve, Peters' eccentricity, the real extra tones), one carrier from the spiral into the ring (no cross-fade), the real mode levels. No message changed.
// alengine 0.84 (task NB, BH2 E3's 'NB needs': Hawking's 'hout'): a device's SECOND OUTPUT to another track. A scene "inputs" entry
//   may name a device on its source track: {"from":"<track>","dev":"<fx id>"} (with "send" as usual) takes that device's second
//   output instead of the track's pan (Processor::auxOutL/R, zeroed per quantum; no buffer unless a track takes it). A device id
//   the track does not have fails a strict load with a sentence and is left out (skipped list) in the app's lenient load; a loop
//   through it is refused; two buffers keep the source and its taker on one path. 'caps' answers devOut2:true. No message changed.
// alengine 0.86 (task BH2 E3b): Black Hole's Photon ring and Glow, Hawking (with 'To output 2' on NB 0.84's second output), Orbit
//   and Inspiral (dsp 3.7 to 3.9). No message changed.
// alengine 0.89 (task NP 25, the Voice device's Live in 421Thalamus): {"cmd":"vxin",...} = 'monitor' (same list, same answer) that
//   also takes mode "add" with "gain" (0..4): the input (ch: one channel, or two averaged) times gain is ADDED to the track's own
//   sound before its chain, on audio and instrument tracks alike (an instrument that listens does not get it), crossfaded over
//   64 frames. The page sends the whole list through 'vxin' only while a Voice is Live. 'caps' answers voiceIn:true. 'monitor'
//   is unchanged (it skips "add").
// alengine 0.87 (task QS2 T2): Quasar's Drone and Disk on QS1's run 2 numbers (docs/quasar-dsp.md 5 to 7). No message changed.
// alengine 0.88 (task AS3 R1): the new instrument Proxima Centauri ('acen', native/instruments/acen.cpp): the Reactor, modes Hover and Pulse. No message changed.
// alengine 0.90 (task BH2 E3c): Black Hole's Freeze (Hang, Linger: a looped grain per band, dsp 2.3) and White hole (Polarity White:
//   the mirrored fall with a look-ahead of up to 500 ms, reported as the device's added latency, dsp 2.4). No message changed.
// alengine 0.91 (task BH2 E4): Black Hole's Space, the reverb (16 lines, Curve forward and inverse, Expanse, Light delay, Low,
//   High, Resonance, Drift, Loop with a limiter, Hold, Mute; Place Before, After, Hawking; dsp 4). No message changed.
// alengine 0.97 (task BH2 E5b): Black Hole's Quality Deep (an STFT of 1024 / hop 256 at 44.1 and 48 kHz, 2048 at 88.2 and 96,
//   4096 above, with Grain 8 to 256 bin groups after the Live path at half strength); its latency (N frames) is the device's added
//   latency while Quality is Deep and Polarity Black. No message changed.
// alengine 0.96 (task BH2 E5a): Black Hole's tuned defaults (Redshift 12, Bend 1.0, Fade 13.6 dB), Morph and State B as BH1 read
//   them, switches (Place, Blueshift, Direction, To output 2) change under a 10 ms dip, and its display report: 56 numbers in the
//   meter line's "dr" about 48 times a second, none while p.dshow is 0. fx_defaults.h now holds Black Hole's knobs. No message changed.
// alengine 1.02 (task BH2, AGC review 1, 5, 8, 9): Black Hole's Grid ticks read the beat where the call sits in its 128-frame
//   window; Horizon jumps when Mass leaves 0; the second output (Hawking) goes through the dip and the finite guard; a NaN at the
//   input becomes 0 and the emergency reset runs at most once a block (Deep groups included). No message changed.
// alengine 1.01 (task BH2 tuning): Black Hole in line with BH1's six reference settings: the gain, the head's ratio, the Smear
//   lag and the Orbit feed move in straight lines between control steps (no zipper above 4 kHz), and a splice is weighed where the
//   head really reads (Smear included) by a whole-sample jump. No message changed.
// alengine 1.09 (task BH2, AGC review 10b): Black Hole's Space crossfades its swell tap bank (Curve below 0) and its diffusers
//   (Expanse) over 30 ms when they change, a newer change waits for the fade. No message changed.
// alengine 1.26 (task NB, 8 Dec, lane N's 'NB still needs SQRD'): BAND-LIMITED PITCHED READS. The Sampler (all modes),
//   Emit and Vector Grain read their sample through dsp/al_sincread.h (Kaiser sinc, 32 taps, cut-off lowered in quarter-octave
//   bands) when a note plays it faster than recorded, so high notes do not fold back (a 20 kHz file an octave up: 0.6 dB ->
//   -83 dB against a 3 kHz one); at speed 1 or slower the 4-point cubic as before. Grains: up to 64 at once (Sampler), 32
//   (Emit, Vector Grain), then the cubic. Check nb_sincread_check.
// alengine 1.27 (task NB, 8 Dec, task GEM's Gate note): the Gate's Hold at exactly 0 ms holds 0 ms (it fell back to 40 ms). No message
//   changed.
// alengine 1.28 (task NB, 8 Dec, task GEM's Chorus and Bitcrusher notes): the Chorus' Rate sync follows the song's tempo
//   (it read Rate only); the Bitcrusher's Anti-alias low pass runs on every input frame before the sample-and-hold (its cutoff
//   was divided by Downsample). No message changed. Check nb_chosync_check.
// alengine 1.29 (task SM, 8 Dec, the user: adding a track while playing must be seamless): a project sent again hands every
//   track built from the same settings its playing instrument, devices, delay line and fader glide (the knobs that differ go
//   as live values), the master chain too; the playback path plays out what it rendered ahead first; the rest of the playing
//   quantum is kept; a callback that falls in the swap waits for it instead of playing silence. The answer to "project" says
//   "kept", "swapUs", "drains", "swapWaits", "swapGaps". Check nb_seamless_check.
// alengine 1.57 (task CXR, 17 Dec, Ilja: Cortex heard nothing from his USB microphone): input monitoring no longer refuses an input
//   whose rate differs from the output's (his USB mic runs at 48 kHz, his Bluetooth speaker at 44.1 kHz: 'monitor' answered "the
//   input runs at 48000 Hz and the output at 44100 Hz" and nothing was heard). The input's thread converts it to the output's rate
//   (16-tap windowed sinc, 256 phases, cut-off below the lower Nyquist; about 8 input frames of delay) before the monitoring ring.
//   'monitor' says "resampled":true and the input's rate; status "monitor" adds "rs" (frames converted). Recording still needs
//   the same rate. Check cxr_mic_rate_check.
// alengine 1.69 (task CPP stage 4, 21 Dec): job kinds "a2m" (a2mCore: pitch line, level, flux, salience, bands; "sr" exact rate) and
//   "cpe" (the Pitch Editor's render: cv, notes, tm as number lists). engine/jobs/aj_pitch.h, ports to the bit.
// alengine 1.68 (task CPP stage 3b, 21 Dec): job kind "cx", the Complex warp renders (q 0 Normal, 1 Light, 2 High; st/fm/fk pitch
//   and formants; guard) with Signalsmith Stretch built in (third_party/signalsmith, MIT), driven as the page's wseCx. engine/jobs/aj_cx.h.
// alengine 1.67 (task CPP stage 3a, 21 Dec): job kind "warp" (mode "" Smooth/Tones/Texture, "beats", "pitch"; "pts" = "s,t,..."
//   seconds, "ons" = hits or computed and answered as "res":{"ons"}): the warp worker's renders, parts O0, O1. engine/jobs/aj_warp.h.
// alengine 1.66 (task CPP stage 2, 20 Dec): job kinds "hits" (wrpOnsets + wrpDrum, answer "res":{"ons","dr"}), "listen" (sbxFeat,
//   sbxChroma, ftsbChroma for the sample browser; "len" = the whole buffer's frames, only its first 30 s are sent) and "map" (the
//   loudness map's cells with the K-weighting filter; parts mn mx lo md hi ms pk cn). engine/jobs/aj_listen.h, ports to the bit.
// alengine 1.65 (task CPP stage 1, 20 Dec, Ilja: "translate it to C++ and implement it seamlessly"): jobs. {"cmd":"ajob","kind":"wave",
//   "in":<wav>,"out":<file>,...} runs the page's waveform analysis (peaks, bands + loudness body) on two low-priority job threads
//   (engine/jobs/ajob.h, aj_wave.h, ports to the bit); answered when done (with "req"). caps "ajob": the kinds it knows.
// alengine 1.64 (task SNG5/SNG6, 19 Dec, Ilja: "make the later stages for the same device", the Sing device): Sing plays harmony
// voices itself (harm 3 / 35 / 3dn / 8dn / chord, hlev; km / kr key, hc the chord at the playhead, hcl the chord lane at the song
// position; the page's sg5Harm rule, Sing::harmony in dev_midi.h; the notes go through nOn / nOff with the sung note, so Chord and
// followers act on them too), 'caps' says singh; in mode Drums (the page plays beatbox hits) the front stays silent.
// alengine 1.63 (task LTC, 19 Dec, Ilja: "start all 3 of them and also make the later stages", the heavy devices list): Lattice
//   ('latt'), a grid of masses on springs (square, 2:1, round or one row; fixed, free or clamped edge) with rattling collisions,
//   as an instrument (native/instruments/latt.cpp) and as a track effect (native/engine/core/dev_latt.h); one core for both,
//   native/engine/core/latt_core.h, with its own exp and cos so the web engine plays the same bits. Display report on "di" (64
//   numbers). Hi-Fi (hifi On: the grid at twice the rate, a half-band filter back). The effect's Pitch from "MIDI track" (ksrc,
//   ksrcT) follows that track's newest note (scene_load.h noteNames, as Comb). No message changed. Check lat_check.
// alengine 1.62 (task KST, 19 Dec, Ilja: "start all 3 of them and also make the later stages"): the new effect Keystone ('kstone',
//   native/engine/core/dev_kstone.h, docs/keystone.md): a key-aware spectral reverb (8-line FDN tail through an FFT 4096 key mask,
//   Freeze, octave Shimmer fed back, Duck); reads the song's beat (beat0, currentFrame) and rolling() for the chord timeline the page
//   sends in its settings ('tl'), the key bits in 'kp'. Display report on "dr" (64 numbers per hop). No message changed. Check kst_check.
// alengine 1.61 (task TPG, 19 Dec, Ilja: "start all 3 of them", the heavy devices list): the new instrument Topograph ('topo',
//   native/instruments/topo.cpp): wave terrain + scanned synthesis, an orbit over two morphed landscapes that ripple like water;
//   display report on "di". No message changed. Check tpg_check (the web engine plays the same samples).
// alengine 1.60 (task RV-E1, 19 Dec, Ilja: "Start building synapse"): the effect 'snps' Synapse (native/engine/core/dev_synapse.h,
//   native/instruments/synapse_*.h, docs/synapse-engine.md): a causal RAVE-style autoencoder of our own (16-band PQMF, encoder
//   to an 8-number latent at 187.5 frames a second, decoder), models compiled in from tools/synapse-lab/models, all of them loaded
//   at prepare so a model switch only swaps a pointer; delay 367 samples at 48 kHz (fxLat on the page matches); sleeps after 1 s
//   of silence; display report in "di" at most 30 a second. "caps" says "synapse":true. Checks synapse_check (against the lab's
//   reference outputs) and rv_synapse_check.py.
// alengine 1.59 (task VSB, 19 Dec, Ilja 17 Dec: "I just clicked inside of the VST and it became black"): an in-app plug-in panel that
//   has the keyboard (a click made it key, task VPW) no longer hides when the shell's 'app' line says the app is not in front: that
//   line came from the app window's blur that the click itself caused. The panel stays, and keys keep reaching the page. No message changed.
// alengine 1.58 (task MLT, 19 Dec, Ilja: a modeling synth like an exciter-into-resonators instrument): the new instrument Monolith
//   ('mlth', native/instruments/mlth.cpp): Impact and Noise excite 8 tuned bands and a waveguide object; display report on "di".
//   No message changed. Check mlt_check (the web engine plays the same samples).
// alengine 1.56 (task PXH, 17 Dec, Ilja: a short key press held Proxima Centauri for its whole Length): in mode Pulse with One-shot
//   off, letting go of the key ends the note over the Release time (never past Length); One-shot on plays the whole Length. No
//   message changed. Check acen_check.
// alengine 1.55 (task VRC, 16 Dec, Bitwig-style VST devices): plugparams / plugset / plugvals / plugpreset (the device panel shows
//   every parameter of a VST3 plug-in and its presets) and {"ev":"plug","key","k":"begin"|"end"|"restart"|"preset"|"state","id"}.
// alengine 1.54 (task SNG3, 16 Dec, the Sing device's stage 3): the Sing device ('sing', dev_midi.h + sing_front.h) plays the
//   track's instrument from the monitored input: the Cortex Live tracker and the page's note finder (sngCore) in C++, notes at
//   the input sample where they are found, Glide as a slide. The page asks for mode In while Sing listens. "caps" says
//   "sing":true. Check native/instruments/tests/sing_check.cpp (the page's own events for the same voices).
// alengine 1.53 (task CX-E4, 15 Dec, Cortex's fourth engine stage): the Body insert per voice (btype String / Bar / Bell /
//   Glass / Plate, body, bdec, bbright; phy_kit.h part 4) and the learned room of v2 models (room, rsize; a zero-delay
//   partitioned convolution once per device, cortex_room.h). "caps" says "cortexBody":true. Check cortex_check.
// alengine 1.52 (task CX-E3, 15 Dec, Cortex's third engine stage): v2 models (wavetable + shaper layers, 150 outputs), the
//   performer for MIDI voices (built-in "<name>.perf", a file's "<name>.perf.cortex" next to it), Layers lw ls wpos sdrive, the
//   4-model map (mc md mapx mapy; scenes may give "mcfile"/"mdfile"). Report [44..50]: flags, wavetable and shaper dB, map
//   weights (docs/cortex-engine.md). "caps" says "cortexV2":true. Check native/instruments/tests/cortex_check.cpp.
// alengine 1.51 (task CX-E2, 15 Dec, Cortex's second engine stage): audio in. With "src" Audio (or Sidechain: the track's own
//   input until instruments get a key input) Cortex listens to the track (Effect mode: its clips or buffer; or the monitored
//   input): resampled to 16 kHz, the Live tracker (two periods + one frame; "low" Off: 150 Hz and up) or the Studio tracker
//   (10 frames of look-ahead), loudness and brightness (docs/cortex-dsp.md 2), Sensitivity, Snap (to semitones), Glide,
//   Dynamics, Loudness shift, Mix against the delayed dry sound. latency() reports the fixed delay (4.4 ms Live, 44.4 ms Studio
//   at 48 kHz) to delay compensation; the report's [5] adds Live's two periods. "caps" says "cortexIn":true. Check
//   cx_cortex_check.py (the tracker against tools/cortex-lab/refs/tracker.cxref, Effect mode on an audio track).
// alengine 1.50 (task CX-E1, 15 Dec, Cortex's first engine stage): the instrument 'cortex' (native/instruments/cortex.cpp, the
//   neural instrument of docs/cortex-device.md): MIDI voices up to 8, a trained decoder (crx_nn.h, its own SIMD kernel) at 250
//   control frames a second steering a 64-harmonic bank and filtered noise, models compiled in from tools/cortex-lab/models or
//   a project's own file ("mapath"/"mbpath" from the scene's "mafile"/"mbfile", next to the scene), its display report in "di"
//   at most 30 a second. "caps" says "cortex":true. Check cx_cortex_check.py (cortex_check against the lab's reference bundles).
// alengine 1.49 (task OVS, 14 Dec, bench B1 on Ilja's Intel MacBook: +308 overloads after Stop, then the shell gave up on the engine):
//   while the transport stands only the nodes that can sound are rendered (a key in the last 10 s, a held key, a ringing MPE lane, a
//   monitored track, a plug-in's track while plug-ins are kept called, and what they feed); before, one pad hit while stopped rendered
//   every track and device for 10 s on the device's thread. New command {"cmd":"ping"}, answered by the line reader at once (never
//   behind a project load or a lock): callbacks, cbAgeMs, inCbMs, "stuck" (a callback running over 3 s), cmd, cmdMs; "ready" says
//   "ping":1 and the shell's watchdog kills only a stuck or silent engine. status "standing":{quanta,nodesAvg,full,off}. AL_OVS_OFF=1
//   renders every node as before. Check nb_standing_check.py.
// alengine 1.48 (task VKS part 2, 14 Dec, Ilja: a long tail after Stop; Stop again must end everything): a key played while
//   the song ran no longer keeps the whole graph (the song's delay and reverb tails) sounding for 10 s after Stop, only a key
//   still held does; {"cmd":"stop","hush":true} (the page's Stop pressed again) fades the song out if it plays, then ends every
//   note, held key and pedal and empties the delay lines; a live tail that ends fades out over 64 samples instead of a cut.
//   status "hushes". Check nb_stop_hush_check.
// alengine 1.47 (task VKS, 14 Dec, Ilja: the sound skipped whenever the Mac's volume went up or down): Core Audio repeats its
//   notifications (a volume step once per channel element; rate, buffer and format again with nothing changed when another
//   program, such as the volume key's feedback click, starts its own sound on the device). A repeat is now let go: no volume
//   event unless the level or mute changed, no rate or buffer event (and no "deepest" format set again, which made the device
//   start over) unless the value changed, no format event for the same format; setIntegerFormat never sets the format that is
//   already on the wire. status "watchRepeatsIgnored". Check volume_keys_check.py.
// alengine 1.46 (task VE8, 14 Dec, the value engine, docs/perf/value-engine-design.md): THE ENGINE REPORTS THE VALUES. After
// {"cmd":"pvsub","on":true} the meter line carries "pv":[G, h,q, h,q, ...] and "pvf" about 30 times a second: every target of the
// modulation graph whose sounding value (base + modulation, the lane, a macro's drive) moved by more than 1/2048, q = value x 4095.
// A value made ahead of the sound (the two buffers' playback path, the catch-up) is kept with its slot in a small ring per handle
// (core/param_table.h, one 64-bit atomic a cell) and reported when the slot plays, so a ring on screen moves with the sound. No
// lock, allocation or text on an audio thread; the meter thread holds the table by a hazard pointer. "ready" says "pvr":1, status
// has "pvr" (lines, values, bytes, maxBytes, ahead, us). Check nb_pvreport_check.
// alengine 1.45 (task VE7, 14 Dec, the value engine, docs/perf/value-engine-design.md): THE MODULATION GRAPH (core/mod_graph.h), the
// successor of the automation set. 'pgraph' gives lanes, sources (LFO, Random, Steps, external), routes and macros by handle; 'px'
// sends the external sources' numbers; 'pmap' knows "control" handles (macros). One value law per quantum on the thread that owns
// the node, the same in an export: base = the hand's value when it holds the knob, there is no lane or the song stands, else the
// lane; a macro drives; modulation adds; clamp; the knob's scale. So 'ph' now counts (a held knob is not pulled back by its lane)
// and a modulated knob moved with 'pv' keeps its modulation. 'auto' is converted into the same graph on the command thread and
// plays bit for bit as before (nb_auto_check, nb_slf_check). 'bounce' takes "pmap", "pv" and "pgraph". "ready" says "pgraph":1,
// status has "pg". Check nb_graph_check; ve_same_check's pv and pgraph rows null.
// alengine 1.44 (task GDB, 14 Dec): two new devices, the Glue Compressor ('glue', core/dev_gdb.h) and the Drum Bus ('dbus'),
// the same DSP as the page's processors (tools/native-lab/gdb_check.py); no existing device changed.
// alengine 1.43 (task ASG2, 14 Dec): the Transient Shaper and the Resonance Suppressor take lane K's sidechain key (f.p.sc);
// without a key both are exactly as before.
// alengine 1.42 (task VE3, 14 Dec, the value engine, docs/perf/value-engine-design.md): THE PARAMETER TABLE. 'pmap' gives every
// parameter a handle for one structure generation; 'pv' then sends values by handle into a mailbox table (core/param_table.h) that
// the audio thread owning the node reads at its next quantum: no lock, no allocation and no text on an audio thread, the last value
// wins. 'ph' says the hand holds a parameter (stored for task VE7). Effect numbers go in by their place in the device's settings
// (Processor::setNum), optionally in four steps inside the quantum ("ramp"). 'params' and 'auto' work as before; nothing changes
// until a 'pmap' arrives. "ready" says "pv":1.
// alengine 1.41 (task HVO, 14 Dec, bench B1 Heavy: overloads from 'Add a track and delete it' until Stop): after a reload while
//   playing, the playback path renders ahead again from the next callback (tbRearm, hvoArm; no seek, nothing cut), instead of the
//   device's thread rendering every track alone until the next Play. status twoBuf gets rearms, rearmGaps. Check nb_seamless_check.
// alengine 1.38 (task SLF, 10 Dec, Ilja: "let's have smooth LFOs"): an 'auto' lane can carry "mods" (the page's LFO, Random and
//   Steps modulators that target this knob, see autoMod): the engine adds them to the lane's value at every quantum from its own
//   play position (Song), seconds since Play (Free, and Hz rates) or the track's last note (Note), so modulation moves with the
//   audio instead of in the page's 30-60 steps a second; volume, pan and sends glide over each quantum as before. A lane without
//   "mods" plays bit for bit as before. Check nb_slf_check.
// alengine 1.37 (task NB, 10 Dec, task GEM's Sidechain note): the Sidechain's dry stops at 0 when Punch and Sustain are both
//   near -100% (it went to -0.1, a phase flip). No message changed. Check nb_sidedry_check.
// alengine 1.36 (task NB, 9 Dec, task GEM's Vocoder notes): the Vocoder's Chord menu (chordName, the page's CHD) decides the
//   carrier's notes (the stale 'chord' array only without a chordName); its band levels report for the display ("dr": one number
//   per band, about every 1024 frames, as the worklet posts {b}); a wider Band width widens the bands (Q = bands x 0.24 / width,
//   the default 1.2 unchanged); one note is not detuned. No message changed. Check nb_voc_check.
// alengine 1.35 (task NB, 9 Dec, task GEM's Pitch & Formant / Pitch Correction notes): both pitch devices report for their
//   displays ("dr": f0 in Hz, target note, ratio; one report every 3 hops as the web worklet posts); the Pitch Shifter finds the
//   input's pitch every 3rd hop for its keyboard; silence has no pitch (YIN read 1000 Hz). No message changed. Check nb_pitchdr_check.
// alengine 1.34 (task NB, 9 Dec, task GEM's Tape Stop / Stutter note): the Tape Stop's 16-step pattern plays in 421Thalamus (the
//   page's own params: steps on the song's beats, Step size and Stutter size as note lengths); its display report ("dr": engaged,
//   speed) moves the platter. No message changed.
// alengine 1.33 (task NB, 9 Dec, task PHY2's NB needs): Effect mode on an audio track: a listening instrument (Resonant Matter
//   in mode 'Effect') on a track with audio clips or an input buffer hears the track's own sound (mono) through input(); before,
//   only a monitored input reached it (mix/bus_graph.h nbClips, nbTrackAudio). 'caps' answers effIn:true. Check nb_effmode_check.
// alengine 1.32 (task NB, 9 Dec): the Resonance Suppressor's reduction meters read both channels (GEM note).
// alengine 1.31 (task NB, 9 Dec, ci_local after task SM's 1.29): the analysis taps (Meter, Loudness, Spectrum, Tuner) hold
//   their devices' rings weakly: a device built for a reload while playing and then dropped by the hand-over kept the id, so
//   the readings stopped after every reload (nb_tap_check). No message changed.
// alengine 1.30 (task SM fix, 8 Dec): the hand-over only while the song plays; a project sent while stopped starts clean as
//   before (1.29 kept the old tails into the next Play: nb_params_check and nb_record_check failed in native-app 146 and 147).
// alengine 1.25 (task NB, task API's 'NB needs' of 7 Dec): CLIP ENVELOPES. A clip of "clips" or "aclips" may carry
//   "env":{"vol"|"pan"|"cut"|"res":[[beat in the clip, value 0..1, curve],...]} (the page's c.env without the lanes that are
//   off); MIDI clips also "fi"/"fo" (beats), "gain" (dB), "ki"/"ko" (fade curve exponents). Played as the web engine's clipChain
//   (mix/clip_env.h). 'caps' answers clipEnv:true. No message changed.
// alengine 1.24 (task NB, task API-110's 'NB needs'): PRE-FADER SENDS. A send in the scene's "inputs" may say "pre":true
//   ({"from":"<track>","send":level,"pre":true}): it takes the track's sound after its devices, delay compensation and its
//   utility (trim, width, phase), before the fader and the pan (the mixer's pre/post ring, t.sendPre). Its level is the same
//   live value as before ('params'/'auto' k:"send"); a muted track's pre send is silenced by the page (send level 0, as the
//   web engine's). Two buffers keep the source and the return on one path. 'caps' answers sendPre:true. No message changed.
// alengine 1.21 (task NB, perf row 34, API-39's 'NB needs'): Reverb, Convolution reverb, Echo Tape, Vector delay, Blur and Fractal
//   are no longer called once their output has stayed under -140 dB with silent input for 3 s past their longest delay
//   (Processor::tailSleepSec, WorkletShell): their idle cost goes from 0.5-3 % of a core each to ~0. Hiss, a loop that sings or
//   Freeze keep them awake; Fractal's pattern restarts in time when it wakes. No message changed.
// alengine 1.20 (task NB, API-43/44's and API-38b's 'NB needs', the user's native 'no clicks' rule): knob glides (core/kglide.h). Level,
//   Out, Mix, Gain, Ceiling, Feedback and width knobs glide ~10 ms per sample (Limiter incl. True peak 4x, De-esser, Transient, Bitcrusher,
//   Chorus, Imager, Frequency shifter, Pro EQ Out, Reverb, Timeless delay, Vector delay, Sidechain, Sing Synth); filter and crossover
//   frequencies, the old shaper's Drive and the Sidechain's Depth/Shape per block or 16 frames; Reverb Decay/Damp crossfade the
//   impulse over 120 ms; Timeless delay's Tape stage fades in and out. Black Hole: Orbit's loop cleared under -160 dB, Space quiet
//   under -120 dB, so Inspiral Riser stops ~7 s sooner. No message changed.
// alengine 1.19 (task NB, lane N's SQ4 'Native (NB) still needs SQTP'): the Limiter's style "True peak 4x" ('tp4') is SQTP, ported
//   line by line (core/dev_dynamics.h SqTp: BS.1770 4x detection, the 4x clip as an error signal; latency look-ahead + 18 as fxLat). No message changed.
// alengine 1.18 (task NB, a census of every knob the page sends against what 421Thalamus reads): the Bitcrusher ('crush') reads its
//   Anti-alias knob as the page sends it ("aa"; the page's worklet maps aa to pre, so 421Thalamus never filtered). No message changed.
// alengine 1.17 (task NB, GEM's Compressor manual note): the Compressor ('comp') is Compressor v2 like the page's (core/dev_comp.h):
//   Knee, Detector (rms), Sidechain high-pass (hpf) and Mix now act; the automatic make-up and the 6 ms look-ahead as before. No message changed.
// alengine 1.16 (task AS3 R4e): Proxima Centauri reads AS1's proposals: Pitch snap and Snap time (penv, ptime), Accent, the random
//   syllables' Loop (tloop, 8 by default: the random stream repeats after 8), the Waves' Restart (w1retrig, w2retrig). No message changed.
// alengine 1.15 (task AS3 R4d): Proxima Centauri's sample isotope: with Isotope 'sample', the project's "sfile" (read like the
//   Sampler's) is the reactor's isotope: the slice Start..Size made into a band-limited 8-frame table (Position scans on through
//   the sample), rebuilt by the instrument's own builder thread when Start or Size move. No message changed.
// alengine 1.14 (task NP 29): {"cmd":"cin","hi":b64,"lo":b64,"before":"sec:1|2,...","gain":g} the count-in's clicks for the next
//   'play' (engine/mix/np_cin.h): each sounds sec seconds before the song's first sound, inside play's head start (inMs), where the
//   metronome's click is added; "on":false drops it, {"cmd":"cin"} answers its counts; 'caps' answers "cin":true. No message changed.
// alengine 1.13 (task QS2 T8, BH2 T6's note): Quasar's inner hole no longer makes the display report nobody reads (dshow off).
//   Sound unchanged. No message changed.
// alengine 1.12 (task BH2 T6, QS2 T6's need): Black Hole with Mass 0 and Space off runs an identity path (the input times Level, bit
//   for bit, only the detector ladder runs; any message leaves it). No message changed.
// alengine 1.11 (task AS3 R4c, the API review's two AS3 needs): Proxima Centauri's steal with every slot busy takes the fading
//   voice nearest its end (never a playing one first) and hands what it still plays to a 2-pole fade (same value and slope, gone
//   in a few ms); the Echo's new time (tempo or note value) crossfades two read points over 20 ms; Echo and Field restart in O(1)
//   (no 2 MB clear on the audio thread: reads older than the restart give 0). No message changed.
// alengine 1.10 (task API, Quasar engine review): Quasar's hole sleeps only once its own tail is quiet (Hawking's Delay, Space's
//   Pre-delay and Orbit loops were cut off), a steal with every slot busy takes a fading voice (never a playing one), and the
//   hole's Doppler, Width and Dim glide for the Fates Orbit and Flyby (a step jumped pitch, level and place). No message changed.
// alengine 1.08 (task BH2, AGC review 4): Black Hole's reported latency reads Polarity, Quality, Trigger and Horizon's sync as the
//   sound does (State B's from Morph 50 % on): Morph into White or Deep is compensated. No message changed.
// alengine 1.07 (task AS3 R4b): Proxima Centauri's Morph to State B ("b" in its object: every continuous control moves toward
//   it, Charge, Ring, the Beam's Time, the sweep time and Size on a log scale; switches and lists stay) and mode Warp's
//   morph over Length. No message changed.
// alengine 1.06 (task BH2, AGC review 2, 6, 7, 10): Black Hole's Smear, Turbulence, Doppler and Mass glide over 20 ms; Inspiral
//   moved while a loop rings goes on from the loop's length (no jump to merged); synced times follow a tempo change once (White's
//   tables and Space's design only when their knobs moved); a new Space Light delay waits for the crossfade. No message changed.
// alengine 1.05 (task AS3 R4a): Proxima Centauri speaks (Transmission: text or random syllables, Language, Tongue, Throat,
//   Step, Talk amount; mode Talk), its own isotopes Core (the default), Hollow, Prime and Shard, and its display report in "di"
//   (61 numbers, docs/alpha-centauri-instrument.md and AS4 C3). No message changed.
// alengine 1.04 (task QS2 T7): Quasar's display report has 15 numbers, [14] = the real spiral's seconds with Real scale. No message changed.
// alengine 1.03 (task NB, the user 6 Dec 16:37 and 16:50: "could not open the chosen output" at EVERY start, the same output
//   chosen again worked; "general for everybody"): a strict open whose output is not there yet no longer gives up at once. It
//   matches by name when the uid changed (no device names in the code), and otherwise WAITS: it tries again every 250 ms for
//   10 s and on every device-list change after that, opens the output as soon as it is there and says
//   {"ev":"chosen-output","state":"open"|"waiting"|"missing"}; the answer carries "waiting":true. The system default
//   (no uid) waits the same way when the computer has no output yet. A new open or "close" ends the wait. Null device:
//   "null" change "reuid" gives a device a new uid (as a re-plug on another port can).
// alengine 1.00 (task AS3 R3): Proxima Centauri's modes Tick, Beam and Warp, Abduction (button, mod wheel with abmw), the Field
//   and the Echo, the Waves and the second envelope with their targets (docs/alpha-centauri-dsp.md 2.7, 2.8, 3.5 to 3.8). No
//   message changed.
// alengine 0.99 (task QS2 T5): Quasar's note opens the hole as an attack, the 2 ms fade only on Matter, Drone and Disk, Wave's
//   saw at gain 1.0 (docs/quasar-dsp.md 15, 16). No message changed.
// alengine 0.98 (task NP 26, lane V): the Capture panel's sound buffer on what the project plays. NEW command {"cmd":"retro",
//   "sec":0..600,"peaks":B,"out":path,"n":frames} (mix/np_retro.h): sec sets a ring of the last sec seconds taken at the meters'
//   point (0 = off), peaks answers B peaks oldest to newest with "fill", out writes the last n frames as a 32-bit float stereo
//   WAV (the shell names the file; the page cannot). 'caps' answers "retro":true. No message changed.
// alengine 0.94 (task QS2 T4): Quasar's Real scale on QS1's run 3 (docs/quasar-dsp.md 11). No message changed.
// alengine 0.95 (task AS3 R2): Proxima Centauri's three amplifiers (Bend, Lattice, Beam), Omicron and Delta, Focus, the Emitters and Belly first (docs/alpha-centauri-dsp.md 2). No message changed.
// alengine 0.93 (task QS2 T3): Quasar's Events and the Fates Orbit and Flyby on QS1's run 3 numbers (docs/quasar-dsp.md 8, 9). No message changed.
// alengine 0.92 (task NB, BH2 E3c's 'NB needs'): a built-in device whose latency changes with a knob (Black Hole in White:
//   Horizon, Tilt, Mass) gets the scene's delay compensation again, about a quarter second after the knob stops (live knobs
//   and automation alike; never during an export): {"ev":"devlatency","latencyFrames":N,"nodes":changed}. The other tracks
//   stay in time with the late one; no reload, no notes cut.
// alengine 0.85 (task BH2 E3a): Black Hole in line with BH1's runs 2 and 3 (one falling read head per band with Dilate's limit
//   and in-phase splices, Dim as a gain, r' with Mass, Spin per band with Kepler, Doppler and Haas lags), Disk Heat and Turbulence. No message changed.
// alengine 0.76 (task PW 5): {"cmd":"click","on":true,"hi":b64,"lo":b64,"at":"beat:1|2,...","gain":g} the metronome's click
//   played by the engine while the project plays (engine/mix/pw_click.h), after the meters and the listening stage, never in an
//   export; {"cmd":"click","gain":g} level only, "on":false none, {"cmd":"click"} answers its counts. 'caps' also answers
//   "click":true. No message changed.
// alengine 0.75 (task QS2 G3): Quasar's Drone and Disk generators. No message changed.
// alengine 0.74 (task QS2 G1 and G2): the new instrument Quasar ("quasar", instruments/quasar.cpp), built only in 421Thalamus. No message changed.
// alengine 0.73 (task NP 22, MIDI clock and time code in step with 421Brain's sound): {"cmd":"where"} answers {"ok":true,
//   "playing":true,"heard":<the song's second coming out of the output now>,"frame":<the graph frame next handed to the device>,
//   "ageUs":<since that hand-over>,"latencyFrames":<the output's latency>,"rate":<Hz>} (heard = (frame + age x rate - latency) / rate,
//   the graph frame counts the song's seconds from 0 at the rate, with or without a tempo map); "heard":null while stopped, before the
//   first quantum or when the device has not called for over half a second. 'caps' also answers "where":true. No message changed.
// alengine 0.71 (task PW 3b): "dr" also carries the Ducker's display (duck: k the trigger's peak, linear, g the lowest gain, per
//   512 frames, as its web worklet posts). 'caps' also answers "devDuck":true. No message changed.
// alengine 0.70 (task PW 3, the web engine rests while 421Brain plays): the meter line also carries "dr":{"<fx id>":[n, v...], ...}
//   for the Compressor, Limiter, Gate, OTT and Multiband of every track whose page entry has an id: what each device's web worklet
//   would have posted for its display (comp: reduction dB, input peak; limit: i, o, g; gate: lv, g, open; ott/mband: g1..g3 mean
//   gain dB, lv1..lv3 band peaks), only when the device finished a new window since the last line (n: how many windows, at most 16).
//   Live path only (an export never reports). 'caps' also answers "devGr":true. No message changed.
// alengine 0.69 (task NP 21, the read-outs of user and script devices in 421Brain): a user device ("xu"), script device ("xs")
//   or script instrument ("xsi") whose page entry carries "sid" (its id; "tp" 1 / "_tp" 1 while the page draws its display) sends
//   new event lines {"ev":"xsg","d":"<sid>","gr","nan","trips","muted","held","off","cpu","voices"[,"sr","w":[512 frames]]} at most
//   10 a second when there is something to say, the snapshot about 15 a second while tapped (core/np_sg_out.h; live path only,
//   never an export). 'caps' also answers "devRead":true. No message changed.
// alengine 0.68 (task NP 20, script instruments in 421Brain): the instrument "xsi" (instruments/xs_inst.cpp) plays a script
//   instrument (XT-EX10) from the checked list of numbers the page compiles (the stack machine of 0.66, now core/xs_prog.h, with
//   the note's values; the safety stage, now core/xu_safety.h, always on). 'caps' also answers "scriptInst":true. No message changed.
// alengine 0.67 (task NB grid hold, NP 19's 'NB needs'): a source track's grid devices (xs, xu, the WaveShaper's, delays, reverbs)
//   hold exactly the latency the delay compensation counts for them, on the grid too: such a track no longer comes out 128
//   frames early in an export or against other tracks. No message changed.
// alengine 0.66 (task NP 19, script devices in 421Brain): the device "xs" (core/dev_xs.h) runs a script device (XT-EX6) from a
//   checked list of numbers the page compiles (no user text, no JavaScript in the engine), behind its safety stage. 'caps' also
//   answers "scriptDev":true. No message changed.
// alengine 0.65 (task NP 18, the safety ceiling in 421Brain): 'listen' takes "ceil": dB -24..0 (absent or null = off): the
//   web engine's safety limiter (Settings > Audio) as a soft curve on what the project plays, before the listening stage, unity
//   below 82 % of the ceiling (mix/np_listen.h). 'caps' also answers "listenCeil":true. No message changed.
// alengine 0.64 (task NB slice pads, 5 Dec): the Drum kit's 'smp' pads (FT-F23's Slice > To pads) play their own file pads[i].f; no message changed.
// alengine 0.63 (task NB scopes, task UF3's 'NB needs'): the meter line also carries "ts":[[node index, scale, base64 of 256
//   interleaved L R signed bytes], ...] about 20 times a second, for each sounding node: its last 256 frames after the fader and
//   pan, so the header and mixer scopes draw a cloud of dots. {"cmd":"meters","scopes":false} leaves them out. No message changed.
// alengine 0.62 (task NP 15b, the listening stage in 421Brain): new command {"cmd":"listen","mode":"stereo|mono|side|sub|small",
//   "mono":b,"swap":b,"bal":-100..100,"dim":b,"dc":b} (mix/np_listen.h): the master strip's Mono, Swap, Dim, balance, DC blocker and
//   the Reference panel's listening modes on what the project plays (live only, after the meters' samples; exports untouched;
//   all off = not one sample touched). 'caps' answers "listen":true. No message changed.
// alengine 0.61 (task NP 13b, the Mouth Kit's detector in 421Brain): a monitored Mouth Kit track ('vxkit' with "npvk", its
//   track id, in the scene) hears the input; the native kit finds, measures, sorts and plays each hit (instruments/vx_kit.cpp).
//   New command {"cmd":"vxk","track":"<id>","cfg":"<json>"} (gate thr, window D 12/20/30 ms, teach, velocity lo/hi, play, the
//   examples ex [[class, 21 features], ...]); new event {"ev":"vxk","n":"<id>", "m":level | "h":id,pk,ago,D,cls,conf,v,played
//   or fs (teaching) | "tl":id,"r":ring}; 'caps' answers "vxk":true. No message changed.
// alengine 0.60 (task NP 16, user devices in 421Brain): a new device type "xu" (core/dev_xu.h) plays a user device file's graph
//   (blocks and wires worked out by the page's block 'task NP 16', npXuFx) behind the ported safety stage; 'caps' answers
//   "userDev":true as well. No message changed.
// alengine 0.59 (task VF, the in-app plug-in windows): editor 'frame' and 'open' (inapp) answer "resizable" (IPlugView canResize);
// editor 'size' {key, w, h} (points, DIP on Windows) asks such a plug-in for that size (checkSizeConstraint, onSize) and answers the size taken.
// alengine 0.58 (task NB tempo, NP 7's 'NB needs'): the scene may carry "tmap": [[line beat, song beat, bpm], ...] (the
// page's nbTmTable); each block the rendering thread's devices and instruments get the song's own tempo and beat (RenderContext).
// alengine 0.57 (task NP 13, the Sing Synth's microphone in 421Brain): {"cmd":"caps"} answers {"ok":true,"instIn":true}. An
//   instrument track listed in 'monitor' (mode in or auto) whose instrument listens (wantsInput: the Sing Synth 'vxsyn') gets the
//   input's channel (two averaged) right before its block, and inputEnd() once monitoring stops; nothing else changes (the
//   input never replaces an instrument's sound). The page then stops sending the tracker frames as cc 102/103.
// alengine 0.56 (task NB launch, FT-F8b's 'NB needs': the clip launcher switches on the frame): {"cmd":"clips","n":"<track id>",
//   "node":"{\"clips\":[...],\"aclips\":[...]}","at":<beat>} gives one track new clips (the scene's format; an audio clip may name
//   its sound by "key": <key>.wav next to the scene) while the song plays: read on the command thread, swapped in by the thread that
//   renders the track just before its next quantum (BusGraph::swapClips), no reload. "at": the launch point the page sends it for
//   (only counted: 'late' when it came after it). Refused with "reload":true when it cannot be swapped (a track with slides or
//   pressure lanes, a missing sound): the page then sends the project. status "launch":{in,applied,late,ended,dropped,refused}.
// alengine 0.55 (task NB defaults, NP 5's two 'NB needs', 4 Dec): a knob a scene leaves out gets the page's default (core/fx_defaults.h,
//   made from FXDEF by tools/native-lab/make_fx_defaults.js); the lead (sourceDelay: export cut, recording placement) now
//   includes the sources' own latency, so a song of latent instruments (Acid, Psy Bass) exports on time and a track beside one
//   is no longer cut 20 frames early.
// alengine 0.54 (task NB costs, UF and FT-F37's 'NB needs'): status "costs":[{track,device,us}]: per track the instrument
//   ('instrument'), each device by the page's fx id (scene fx[k].id) and the rest ('track'), average render microseconds per
//   device buffer since the previous status. Only the live graph times; the sound is the same bit for bit.
// alengine 0.24 (task NB H29, lane J's timing nudge): a scene node's "nudgeUs" (the early shift plus its path's nudges,
//   microseconds) is added to its delay where the delay compensation sits; "nudgeLeadUs" (the early shift) joins the lead
//   (latencyFrames), so an export starts on the beat and a track nudged late stays late. Live and every render alike.
// alengine 0.22 (task NB H26, two buffers, step 1): {"cmd":"twobuf","on":true,"aheadMs":40,"live":"[ids]"} splits the render in
//   two: the playback path (tracks nobody plays) rendered ahead on its own thread into a queue of aheadMs, the live path
//   (the page's live tracks, armed or listening ones, tracks keyed in the last 4 s, and all they feed: groups, returns,
//   the master) on the device's thread at the device's buffer. Off by default. Sample for sample the same sound as one
//   path; a played track joins the live path at the queue's frontier (its first key waits for that, at most aheadMs);
//   it goes back at the next Play or jump. status "twoBuf": on, state, live_ms, playback_ms, liveNodes, rendered, late,
//   liveRuns, handovers, keysWaited. Exports never use it.
// alengine 0.14 (task NB, meters): {"ev":"meters",...} about 60 times a second while the project plays (see meterLoop);
//   {"cmd":"meters","on":false} stops them. status: "meters":{lines,usAvg,usMax,handOverNsAvg}.
// The source is then "project" (4); "source" with another type leaves it. status says "playing" and "beat".
// Sound reaches it through a local socket as plain 32-bit float stereo at the device's rate and is handed to
// the device untouched (see ring.h).
// alengine 0.33 (task NB FX run 37): OTT and Multiband Dynamics (core/dev_mb.h, lane L's SND-3 written fresh on the toolkit),
// their sidechain from lane K's row (p.sc.src) through the bus graph's key input.
// alengine 0.34 (task NB FX run 38): the Phaser and the Blur (core/dev_fx2.h, written fresh on the toolkit).
// alengine 0.35 (task NB FX run 39): Filter v2 and the Auto Filter (core/dev_filt.h, written fresh on the toolkit).
// alengine 0.36 (task NB FX run 40): the Hall reverb (core/dev_hall.h); Diffusion and Duck on the Echo delay (lane L's SND-14).
// alengine 0.37 (task NB FX run 41): the Timeless delay's SND-14 knobs (Diffusion, Duck, Tape, Hi-Fi ADAA drive) and the Space
// reverb's SND-15 (Duck, Pre-delay sync, Hi-Fi tail); the page now sends each device's Hi-Fi switch as p._sq.
// alengine 0.39 (task NB FX run 43): Saturate and the Drive on one core (core/dev_sat.h: three bands, ten models, ADAA, Hi-Fi 2x).
// alengine 0.40 (task NB FX run 44): the Convolution reverb with True stereo (core/dev_conv.h on convolver.h, its tails at FFT 32768);
//   the engine's visible name is 421Brain (task NB 421Brain step 1: only what the user reads; this program keeps its file name).
// alengine 0.41 (task NB FX run 45): the Resonance Suppressor, Pitch Shifter and Pitch Correction on one STFT base (core/dev_stft.h).
// alengine 0.43 (task NB FX run 47): the analysis devices Loudness, Spectrum, Tuner and Meter (core/dev_tap.h): the sound passes,
//   the meter lines carry each one's readings and samples ("tap":{id:{k,m,s}}); {"cmd":"tap","id":..,"reset":true}.
// alengine 0.42 (task NB FX run 46): the Voice (core/dev_voice.h: YIN pitch, PSOLA voices, correction, characters, choir, doubler).
// alengine 0.44 (task NB FX run 48): the MIDI devices (core/dev_midi.h): the Chord turns clip notes and played keys into its chord in
//   the engine (BusNode::nOn/nOff, strummed notes wait on the node's own clock); Arpeggiator, MIDI Toolkit, Bouncy Notes pass the sound
//   (the page sends the clips' notes after them, mfxNotes).
// alengine 0.48 (task NB FX run 54): the Pro EQ's linear-phase mode (lane L's SND-5b, f.p.lin): a 3841-tap FIR, 2048 frames late.
// alengine 0.47 (task NB FX run 53): the Pro EQ's dynamic bands (lane L's SND-5a) move in the engine, also from a sidechain key;
//   the Compressor and the Gate listen to lane K's sidechain row (f.p.sc.src) too.
// alengine 0.46 (task NB FX run 51): lane L's Clouds (granular, core/dev_cld.h) plays in the engine.
// alengine 0.45 (task NB, send lanes): a send's level is a live value ({"k":"send","from":..} in "params" and "auto"), gliding over
//   the quantum; the page keeps a send whose lane has points (lane C's FX throws, t:<track>:sd-<return>) even at level 0.
// alengine 0.38 (task NB FX run 42): the Bounce Delay and the Vector Delay (core/dev_dly2.h, written fresh on the toolkit).
#include "../common/json.h"
#include "../common/wav.h"
#include "minijson.h"
#include "ring.h"
#include "sample_convert.h"
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include "mix/scene_load.h"   // task NB: the engine plays the project (the bridge)
#include "mix/meters.h"       // task NB, meters from the engine
#include "core/dev_tap.h"     // task NB FX run 47, the analysis devices
#include "core/eqs_spec.h"    // task EQS S1: the Pro EQ's live spectrum
#include "core/np_sg_out.h"   // task NP 21: the read-outs of user and script devices
#include "core/dev_md.h"   // task MD native: the headroom guard's read-out
#include "../instruments/vx_kit_io.h"   // task NP 13b: the Mouth Kit's settings in, its hits out
#include "mix/np_listen.h"   // task NP 15b: the listening stage (Mono, Side, Swap, Dim...) on what the project plays
static al::np::Listen NPL;
#include "mix/pw_click.h"   // task PW 5: the metronome's click in the engine
static al::pw::Click PWK;
#include "mix/np_retro.h"   // task NP 26 (alengine 0.98): the Capture panel's sound buffer on what the project plays
#include "mix/np_cin.h"   // task NP 29 (alengine 1.14): the count-in's clicks in the head start of a Play
#include "core/jsmath.h"   // task SLF: the modulators' sin and cos as the page's
#include "jobs/ajob.h"   // task CPP: the page's analysis and renders as jobs (waveform first)
#include "core/param_table.h"   // task VE3: the parameter table (values by handle)
#include "core/mod_graph.h"     // task VE7: the modulation graph (lanes, sources, routes, controls, the value law)
static al::np::Retro NPR;
static al::np::CountIn NPC;   // task NP 29
#include "plug/plug_keys.h"   // task NB N1: keys from a plug-in window
#include "plug/plug_frame.h"  // task NB N1 part 2: the in-app panel's place
#include "../host/ctl_params.h"   // task NB P1F: pitch bend and mod wheel by title
#ifdef AL_WITH_VST3
#include "plug/vst3_nodes.h"   // task NB, N4
#include "plug/plug_ui.h"      // task NB, VST3 part 3: the plug-ins' windows
#endif
#include <climits>
#include <cstdlib>
#include "../common/coreaudio.h"   // on the Mac Core Audio; elsewhere the null device (common/nulldevice.cpp, task NB-R2)
#ifndef __APPLE__
#include "../common/nulldevice.h"
#endif
#ifdef _WIN32
#include "plat_win.h"   // task NB W1b: the few POSIX calls the engine uses, on Windows (the sound socket is a named pipe there)
#else
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

using namespace al;

// Task NB-R4b (review C9): what the engine says goes into a queue and one writer thread writes it, so no thread that
// says something (the socket thread on connect, the system's listener, the volume ramp) ever waits on a full output
// pipe: if the shell stops reading, the sound keeps flowing. Order is kept (one queue, one writer). Answers are never
// dropped; events are dropped and counted only beyond OUT_MAX lines waiting. Before run() starts the writer (the
// selftest from the command line) lines are written directly.
namespace out {
std::mutex m; std::condition_variable cv; std::deque<std::string> q; bool run = false, started = false; std::thread t;
std::atomic<uint64_t> dropped{0}; std::atomic<size_t> waiting{0}, waitingMax{0};
const size_t OUT_MAX = 4096;
void writer() {
    std::unique_lock<std::mutex> lk(m);
    for (;;) {
        cv.wait(lk, [] { return !run || !q.empty(); });
        if (q.empty() && !run) break;
        std::deque<std::string> batch; batch.swap(q); waiting = 0;
        lk.unlock();
        for (auto& l : batch) { fputs(l.c_str(), stdout); fputc('\n', stdout); }
        fflush(stdout);   // may block while the shell does not read: only this thread waits
        lk.lock();
    }
}
void start() { std::lock_guard<std::mutex> g(m); if (started) return; run = true; started = true; t = std::thread(writer); }
void stop() { { std::lock_guard<std::mutex> g(m); if (!started) return; run = false; cv.notify_all(); } if (t.joinable()) t.join(); std::lock_guard<std::mutex> g(m); started = false; }
}  // namespace out
static void say(const std::string& line0) {
    std::string line = line0;                       // one answer is one line: text inside strings is escaped, so any line break here is layout only
    for (auto& c : line) if (c == '\n' || c == '\r') c = ' ';
    std::lock_guard<std::mutex> g(out::m);
    if (!out::started) { fputs(line.c_str(), stdout); fputc('\n', stdout); fflush(stdout); return; }
    if (out::q.size() >= out::OUT_MAX && line.compare(0, 6, "{\"ev\":") == 0 && line.compare(0, 13, "{\"ev\":\"key\"") != 0) { out::dropped++; return; }   // task NB N1: a key's up is never dropped
    out::q.push_back(std::move(line));
    size_t n = out::q.size(); out::waiting = n; if (n > out::waitingMax.load()) out::waitingMax = n;
    out::cv.notify_one();
}
static const char* tf(bool b) { return b ? "true" : "false"; }

// ---- checks that need no sound card (also run on Linux) ------------------------------------------------
// task NB N1 part 1: one key from a plug-in window as the page's line
static std::string plugKeyLine(const PlugKey& k) {
    return std::string("{\"ev\":\"key\",\"down\":") + (k.down ? "true" : "false") + ",\"code\":" + jstr(plugKeyCode(k.vk)) + ",\"key\":" +
           jstr(plugKeyName(k.vk, k.chars)) + ",\"mods\":" + std::to_string(k.mods) + ",\"rep\":" + (k.rep ? "true" : "false") + "}";
}
static int selftest() {
    int bad = 0; std::string notes, notesInfo;
    auto check = [&](bool ok, const char* what) { if (!ok) { bad++; notes += std::string(notes.empty() ? "" : "; ") + what; } };
    // 24-bit: every 24-bit value survives float and back
    { SampleFormat f; f.isFloat = false; f.bits = 24; f.bytes = 3; uint8_t out[3]; bool ok = true;
      for (int32_t v = -8388608; v <= 8388607; v += 4099) { float x = (float)v / 8388608.0f; writeChannel(&x, 1, out, 3, f, nullptr); int32_t got = (int32_t)((uint32_t)out[0] | ((uint32_t)out[1] << 8) | ((uint32_t)out[2] << 16)); if (got & 0x800000) got |= ~0xffffff; if (got != v) ok = false; }
      check(ok, "24-bit packed round trip"); }
    // 24 in a 32-bit container, valid bits at the top
    { SampleFormat f; f.isFloat = false; f.bits = 24; f.bytes = 4; f.alignedHigh = true; uint8_t out[4]; float x = 0.5f; writeChannel(&x, 1, out, 4, f, nullptr);
      uint32_t u; memcpy(&u, out, 4); check(u == 0x40000000u, "24 in 32, aligned high"); }
    { SampleFormat f; f.isFloat = false; f.bits = 32; f.bytes = 4; uint8_t out[4]; float x = -1.0f; writeChannel(&x, 1, out, 4, f, nullptr); uint32_t u; memcpy(&u, out, 4); check(u == 0x80000000u, "32-bit full scale negative");
      x = 1.0f; writeChannel(&x, 1, out, 4, f, nullptr); memcpy(&u, out, 4); check(u == 0x7fffffffu, "32-bit clamps at full scale positive"); }
    { SampleFormat f; f.isFloat = false; f.bits = 16; f.bytes = 2; uint8_t out[2]; float x = 0.25f; writeChannel(&x, 1, out, 2, f, nullptr); check(out[0] == 0x00 && out[1] == 0x20, "16-bit without dither");
      Dither d1, d2; uint8_t a[2], b[2]; float y = 0.1234567f; writeChannel(&y, 1, a, 2, f, &d1); writeChannel(&y, 1, b, 2, f, &d2); check(a[0] == b[0] && a[1] == b[1], "16-bit dither is the same twice"); }
    { SampleFormat f; uint8_t out[4]; float x = 0.3f, y; writeChannel(&x, 1, out, 4, f, nullptr); memcpy(&y, out, 4); check(y == x, "float passes untouched"); }
    // the ring: what goes in comes out, in order, untouched; too little gives silence and counts; too much is dropped once
    { Ring r; r.init(48000, 480, 4800); std::vector<float> in(2000 * 2), L(256), R(256); for (size_t i = 0; i < in.size(); i++) in[i] = (float)i;
      r.read(L.data(), R.data(), 256); check(L[0] == 0 && r.silentFrames.load() == 256, "ring is silent until filled");
      r.write(in.data(), 2000); bool ok = true; size_t got = 0;
      for (int k = 0; k < 7; k++) { r.read(L.data(), R.data(), 256); for (int i = 0; i < 256; i++, got++) if (L[i] != in[2 * got] || R[i] != in[2 * got + 1]) ok = false; }
      check(ok, "ring hands samples over in order");
      r.read(L.data(), R.data(), 256); check(r.underruns.load() == 1, "ring counts running empty");
      std::vector<float> big(6000 * 2, 1.f); r.write(big.data(), 6000); r.read(L.data(), R.data(), 256); check(r.skips.load() == 1 && r.fill() == 480 - 256, "ring drops back to its target when too full"); }
    // task NB-N2b, NB-R5 (review C3, C4): the follower. (1) at speed 1 it hands every sample over untouched, -0.0 too;
    // (2) between the samples it is flat and clean to 20 kHz at 44.1 kHz; (3) at the production target (40 ms) against
    // a sender that sends in bursts (pauses of 25 ms about each second, 4 ms of jitter) whose clock is off by up to
    // 1000 parts per million it never runs empty or drops and steers to the sender's clock; (4) what it costs.
    { Ring r; r.init(48000, 480, 24000); r.follow = true; r.rate = 48000; r.steer.fixed = true; r.steer.fixedU = 0;
      std::vector<float> in(4000 * 2), L(256), R(256); for (size_t i = 0; i < in.size(); i++) in[i] = (float)std::sin(0.001 * (double)i * (double)i) * 0.7f;
      in[2 * 700] = -0.0f; in[2 * 701 + 1] = -0.0f;   // the bypass keeps the sign of zero (a sum would make it +0)
      r.write(in.data(), 4000); bool ok = true; size_t got = 0;
      for (int k = 0; k < 10; k++) { r.read(L.data(), R.data(), 256); for (int i = 0; i < 256; i++, got++) if (memcmp(&L[i], &in[2 * got], 4) || memcmp(&R[i], &in[2 * got + 1], 4)) ok = false; }
      check(ok && r.underruns.load() == 0, "follower at speed 1 is bit for bit (-0.0 kept)"); }
    {   // the response at 44.1 kHz, the hardest common rate, read 100 parts per million fast
        const double SR = 44100; std::string tab;
        for (double f : {997.0, 10000.0, 15000.0, 18000.0, 19000.0, 20000.0, 21000.0}) {
            Ring r; r.init(96000, 480, 90000); r.follow = true; r.rate = SR; r.steer.fixed = true; r.steer.fixedU = 100e-6;
            size_t N = 60000; std::vector<float> in(N * 2); for (size_t i = 0; i < N; i++) in[2 * i] = in[2 * i + 1] = (float)(0.5 * std::sin(2 * M_PI * f * (double)i / SR));
            r.write(in.data(), N); std::vector<float> L(44100), R(44100); r.read(L.data(), R.data(), 44100);
            double worst = 0, so = 0, sw = 0;
            for (size_t i = 300; i < 44100; i++) { double want = 0.5 * std::sin(2 * M_PI * f * (double)i * (1 + 100e-6) / SR); double e = std::fabs(L[i] - want); if (e > worst) worst = e; so += (double)L[i] * L[i]; sw += want * want; }
            double lvl = 10 * std::log10(so / sw), err = 20 * std::log10(worst / 0.5 + 1e-30);
            tab += std::string(tab.empty() ? "" : "; ") + jnum(f / 1000) + " kHz " + jnum(std::round(lvl * 1000) / 1000) + " dB (error " + jnum(std::round(err)) + " dB)";
            if (f <= 20000) { char w[96]; snprintf(w, sizeof w, "follower at 44.1 kHz: %g Hz flat (within 0.01 dB) and clean (error below -100 dB)", f); check(std::fabs(lvl) < 0.01 && err < -100, w); }
            else check(std::fabs(lvl) < 0.1, "follower at 44.1 kHz: 21 kHz within 0.1 dB");
        }
        notesInfo += std::string(notesInfo.empty() ? "" : ", ") + "follower response at 44.1 kHz: " + tab;
    }
    for (double d : {50e-6, -250e-6, 1000e-6, -1000e-6}) {
        const double SR = 48000, TG = 0.040; Ring r; r.init((size_t)SR * 2, (size_t)(SR * TG), (size_t)(SR * (TG + 0.09))); r.follow = true; r.rate = SR;
        std::vector<float> blk(128 * 2), L(128), R(128); double tp = 0, tc = 0, ph = 0, hold = 0, nextPause = 1.0; std::vector<double> pend;
        uint32_t rs = 12345; auto rnd = [&rs]() { rs = rs * 1664525u + 1013904223u; return (double)(rs >> 8) / 16777216.0; };
        size_t fmin = (size_t)-1, fmax = 0; double sumPpm = 0; int nPpm = 0; const double total = 240;
        while (tc < total) {
            while (tp <= tc) { pend.push_back(tp + rnd() * 0.004); tp += 128 / (SR * (1 + d)); }   // made on the page's clock, handed over with jitter
            if (tc >= nextPause) { hold = tc + 0.025; nextPause += 0.7 + rnd() * 0.6; }        // the sender stalls 25 ms about once a second
            if (tc >= hold) { size_t k = 0; while (k < pend.size() && pend[k] <= tc) {
                for (int i = 0; i < 128; i++) { float v = (float)(0.3 * std::sin(ph)); ph += 2 * M_PI * 440 / SR; blk[2 * i] = blk[2 * i + 1] = v; }
                r.write(blk.data(), 128); k++; } pend.erase(pend.begin(), pend.begin() + k); }
            r.read(L.data(), R.data(), 128); tc += 128 / SR;
            if (tc > 60) { size_t fl = r.fill(); if (fl < fmin) fmin = fl; if (fl > fmax) fmax = fl; }
            if (tc > total - 60) { sumPpm += r.ppmMilli.load() / 1000.0; nPpm++; }
        }
        double endPpm = nPpm ? sumPpm / nPpm : 0, tgt = SR * TG;
        bool ok = r.underruns.load() == 0 && r.skips.load() == 0 && std::fabs(endPpm - d * 1e6) < 2 + 0.005 * std::fabs(d * 1e6) && fmin > SR * 0.004 && fmax < tgt + SR * 0.008;
        notesInfo += ", bursty sender off by " + jnum(d * 1e6) + " ppm at the 40 ms target: steered to " + jnum(std::round(endPpm * 10) / 10) + " ppm (mean of the last minute), fill " + jnum(std::round(fmin / 4.8) / 10) + " to " + jnum(std::round(fmax / 4.8) / 10) + " ms after the first minute, ran empty " + std::to_string(r.underruns.load()) + ", dropped " + std::to_string(r.skips.load());
        check(ok, "follower keeps up with a bursty sender whose clock is off (40 ms target)");
    }
    {   // the cost: one 128-frame block at 48 kHz while following
        Ring r; r.init(480000, 4800, 400000); r.follow = true; r.rate = 48000; r.steer.fixed = true; r.steer.fixedU = 37e-6;
        std::vector<float> in(240000 * 2, 0.25f), L(128), R(128); r.write(in.data(), 240000);
        auto t0 = std::chrono::steady_clock::now(); int blocks = 0;
        while (r.fill() > 4800) { r.read(L.data(), R.data(), 128); blocks++; }
        double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / blocks;
        notesInfo += ", follower cost " + jnum(std::round(us * 10) / 10) + " us per 128-frame block at 48 kHz (" + jnum(std::round(us / 2666.7 * 1000) / 10) + " % of the block's time)";
    }
    { Msg m; check(parseMsg("{\"cmd\":\"open\",\"rate\":96000,\"exclusive\":true,\"uid\":\"a b\\\"c\"}", m) && m.str("cmd") == "open" && m.num("rate") == 96000 && m.flag("exclusive") && m.str("uid") == "a b\"c", "message reader"); }
    {   // task NB N1 part 1: keys from a plug-in window
        PlugKey z; z.vk = 0x06; z.chars = "z"; PlugKey sh; sh.vk = 0x31; sh.chars = " "; sh.down = false; PlugKey up; up.vk = 0x7E; up.chars = "\xef\x9c\x80";
        PlugKey de; de.vk = 0x06; de.chars = "y"; de.mods = 1; PlugKey f; f.vk = 0x37; f.mods = 8;
        check(plugKeyLine(z) == "{\"ev\":\"key\",\"down\":true,\"code\":\"KeyZ\",\"key\":\"z\",\"mods\":0,\"rep\":false}" && plugKeyLine(sh).find("\"code\":\"Space\",\"key\":\" \"") != std::string::npos &&
              plugKeyName(0x7E, up.chars) == "ArrowUp" && plugKeyName(0x06, de.chars) == "y" && plugKeyCode(0x06) == std::string("KeyZ") && plugKeyName(0x37, "") == "Meta" &&
              plugKeyName(0x24, "\r") == "Enter" && plugKeyName(0x7A, "\xef\x9c\x84") == "F1" && plugKeyName(0x33, "\x7f") == "Backspace" && plugKeyCode(0x12) == std::string("Digit1"),
              "keys from a plug-in window: Mac key numbers to the page's code and key (task NB N1)");
    }
    {   // task NB N3 W4 part 2: Windows keys (scan codes) to the same code names as the Mac's (the key's place, not its letter)
        auto c = [](int sc, bool e) { const int v = plugKeyFromWinScan(sc, e); return std::string(v < 0 ? "" : plugKeyCode(v)); };
        bool all = true;   // every key the table knows has a code name
        for (int sc = 0; sc < 0x59; sc++) if (plugKeyFromWinScan(sc, false) >= 0 && c(sc, false).empty()) all = false;
        check(all && c(0x1E, false) == "KeyA" && c(0x10, false) == "KeyQ" && c(0x2C, false) == "KeyZ" && c(0x02, false) == "Digit1" && c(0x0B, false) == "Digit0" &&
              c(0x39, false) == "Space" && c(0x1C, false) == "Enter" && c(0x1C, true) == "NumpadEnter" && c(0x48, true) == "ArrowUp" && c(0x48, false) == "Numpad8" &&
              c(0x1D, false) == "ControlLeft" && c(0x1D, true) == "ControlRight" && c(0x5B, true) == "MetaLeft" && c(0x56, false) == "IntlBackslash" &&
              c(0x3B, false) == "F1" && c(0x58, false) == "F12" && c(0x53, true) == "Delete" && plugKeyFromWinScan(0x52, true) == -1 && plugKeyFromWinScan(0x200, false) == -1,
              "keys from a plug-in window on Windows: scan codes to the page's code (task NB N3 W4)");
    }
    {   // task NB N1 part 2: the in-app panel's frame
        std::string e1, e2, e3, e4; PlugFrame ok; ok.x = -1440; ok.y = 120.5; ok.w = 800; ok.h = 600; PlugFrame nan = ok; nan.x = NAN;
        PlugFrame tiny = ok; tiny.w = 0; PlugFrame offScr = ok; offScr.y = 2e5;   // not 'far': a Windows header macro (windef.h)
        check(plugFrameOk(ok, e1) && !plugFrameOk(nan, e2) && !plugFrameOk(tiny, e3) && !plugFrameOk(offScr, e4) && !e2.empty() && !e3.empty() && !e4.empty() &&
              plugFrameTopMac(0, 1117) == 1117 && plugFrameTopMac(120.5, 1117) == 996.5 && plugFrameTopMac(-300, 1117) == 1417,
              "the in-app plug-in panel's frame: checked, and Electron's top-left y to the Mac's (task NB N1 part 2)");
    }
    {   // task NB P1F: a plug-in's pitch bend and mod wheel parameters by title when IMidiMapping gives none (Serum 2)
        using al::ctlTitleScore;
        check(ctlTitleScore(129, "MIDI CC 1|129") == 100 && ctlTitleScore(129, "MIDI CC 3|129") == 90 && ctlTitleScore(129, "MIDI CC 1|1") == 0 && ctlTitleScore(1, "MIDI CC 1|1") == 100 &&
              ctlTitleScore(129, "Pitch Bend") == 80 && ctlTitleScore(129, "PitchWheel") == 80 && ctlTitleScore(129, "Pitch Bend Range") == 0 && ctlTitleScore(129, "Bend Up") == 0 &&
              ctlTitleScore(129, "Osc A Pitch") == 0 && ctlTitleScore(1, "Mod Wheel") == 80 && ctlTitleScore(1, "Modulation") == 80 && ctlTitleScore(1, "Mod Wheel Amount") == 0 &&
              ctlTitleScore(1, "LFO 1 Mod Depth") == 0 && ctlTitleScore(128, "Aftertouch") == 80 && ctlTitleScore(129, "") == 0,
              "live pitch bend and mod wheel to a VST3 by the parameter's title when it maps none (task NB P1F)");
    }
    { Msg m; check(parseMsg("{\"uid\":\"caf\\u00e9 \\ud83d\\ude00\\n\"}", m) && m.str("uid") == "caf\xc3\xa9 \xf0\x9f\x98\x80\n", "message reader: \\u escapes to UTF-8 (task NB-R4)"); }
    say(std::string("{\"re\":\"selftest\",\"ok\":") + tf(bad == 0) + ",\"failed\":" + std::to_string(bad) + ",\"notes\":" + jstr(notes) + ",\"measured\":" + jstr(notesInfo) + "}");
    return bad ? 1 : 0;
}

// The engine itself. Runs on the Mac with Core Audio, and anywhere else with the null device (task NB-R2), so the
// same code is tested on every push.
struct Eng {
    OutputStream stream; Watcher watcher;
    std::mutex chLock; std::string chosenUid, chosenName; bool chosenDefault = true; std::atomic<uint64_t> strictRefusals{0};   // task NB N0: the output the page chose ("" = the system default)
    // task NB 1.03: the chosen output not there (yet): the open waits for it (pending), tried every 250 ms for 10 s, then on device changes
    std::mutex pendLock; std::condition_variable pendCv; Msg pendMsg; bool pending = false, pendSaidMissing = false, pendRun = false, pendWake = false;
    uint64_t pendGen = 0; std::chrono::steady_clock::time_point pendFrom, pendUntil; std::thread pendThread; std::atomic<uint64_t> pendOpened{0};
    std::atomic<uint32_t> dev{0}; std::atomic<bool> isOpen{false}; bool hog = false, fallback = true;   // isOpen: the format worker writes it (task NB-R4b, found by TSan)   // dev is read by the listener thread (review C5)
    std::atomic<int> source{0};     // 0 silence, 1 tone, 2 file, 3 socket, 4 the project (task NB)
    std::atomic<double> rate{48000};  // the device's rate; written by the listener thread, read by the device's thread (review C5)
    double tonePhase = 0;
    // task NB-R2, the rate contract (review A1): the page says at which rate it renders; sound plays only while that
    // equals the device's rate. Otherwise the device plays silence and what arrives is thrown away and counted.
    std::atomic<double> pageRate{0}; std::atomic<bool> rateOk{true}; std::atomic<uint64_t> mismatchFrames{0};
    // task NB-R2, the hand-shake that replaces the 30 ms sleep (review C1): the device's thread marks itself inside render
    std::atomic<int> inRender{0};
    // task SM: while a reload swaps the graph (a few hundred microseconds), a callback that finds the project off waits for it
    // (inSpin: it touches no graph meanwhile, so quiesce() need not wait for it) instead of playing a gap of silence
    std::atomic<bool> stSwap{false}; std::atomic<int> inSpin{0}; std::atomic<uint64_t> stWaits{0}, stGaps{0};
    Wav file; std::atomic<size_t> filePos{0};
    Ring ring;
    int listenFd = -1; std::thread sockThread; std::atomic<bool> sockRun{false}; std::atomic<uint64_t> sockFrames{0}; std::atomic<bool> sockClient{false};
    std::mutex clientLock; int clientFd = -1;   // task NB-R3: the connected sender, so stopSocket can end a read that would never return
    std::string sockPath;
    std::atomic<float> peak{0};
    std::atomic<uint64_t> worstGapUs{0};   // task NB-R5: the longest wait between two arrivals on the socket since the last reset
    // task NB-R4: output protection (C6), the stream restarted on a format change (C7), the device volume's ramp and ceiling
    std::atomic<uint64_t> nonFinite{0}, clipped{0}, formatRestarts{0};
    std::mutex devLock;                      // open, close and the format restart
    // task NB-R4b: the system's listener only asks for a restart; this thread does it (the listener never waits on a lock)
    std::thread fmtThread; std::mutex fmtM; std::condition_variable fmtCv; bool fmtReq = false, fmtRun = false; std::atomic<uint64_t> fmtAsked{0};
    // task NB-N1c: "bits":"deepest" keeps the deepest integer format the device offers at whatever rate it runs (again
    // after a rate change from outside); deepBits is that depth at the current rate, for the settings page's warning
    std::atomic<bool> wantDeepest{false}, deepMixable{true}; std::atomic<int> deepBits{0}; bool deepReq = false;
    std::thread rampThread; std::atomic<bool> ramping{false}, rampStop{false};
    // task VKS (Ilja 14 Dec: the sound skipped whenever the Mac's volume went up or down): the system repeats its
    // notifications (one per channel element, and again when another program, such as the volume key's feedback click,
    // starts its own sound on the device). Only a real change is passed on; a repeat touches nothing (no format set, no
    // project resent). watchSame counts the repeats that were let go.
    std::mutex watchM; double volSaid = -2; int muteSaid = -1; uint32_t bufSaid = 0; std::atomic<uint64_t> watchSame{0};
    std::map<uint32_t, double> ceiling;      // per device: the loudest level it has had (command thread only)
    std::mutex ceilLock;
    // task NB, the bridge: the project's graph. Swapped only while the device's thread is off it (quiesce); the
    // transport reaches the device's thread through atomics, read in render in the order play, seek, stop.
    BusGraph* graph = nullptr; std::string projPath; std::map<std::string, SceneOpts::Buf> audioCache;
    std::atomic<bool> hushReq{false}; bool hushPend = false; std::atomic<uint64_t> hushes{0};   // task VKS: Stop pressed again: every sound ends now (see renderProject)
    std::atomic<bool> playing{false}, stopReq{false}; std::atomic<long long> seekReq{-1}, waitFrames{0};
    std::atomic<long long> loopA{-1}, loopB{-1};
    std::atomic<long long> playFrame{0};    // the graph's next frame to render (device's thread)
    std::vector<float> qL, qR; int qRead = 0, qFill = 0, fade = 0;
    std::atomic<uint64_t> projQuanta{0};
    // task NB, live knobs (the 'params' command): changed values for the playing project, applied by the device's
    // thread at the start of its next callback (one quantum: 128 frames, 2.7 ms at 48 kHz), never by reloading it.
    // gen: the project they were resolved against (a reload makes older ones stale). parDone: the last seq applied.
    struct ParMsg { int node = -1; int kind = 0; int slot = -1; double v = 0; JValue p; uint64_t gen = 0; uint64_t seq = 0; };
    std::mutex parM; std::vector<ParMsg> parQ; uint64_t gen = 0;
    // task VE3 (alengine 1.42): the parameter table of the playing graph (core/param_table.h). The command thread builds one per
    // 'pmap' and publishes it here; the audio threads read the pointer at each quantum. A table that was replaced waits in pvOld and
    // is freed, with the current one, only when a project load has both audio threads off the graph (loadProject), so a thread never
    // holds a freed table and a table never outlives its graph. pvEpoch: counts every time the graph was touched with the audio
    // threads off (quiesce); an entry's found place in its device is looked up again then.
    std::atomic<ParamTable*> pvTab{nullptr}; std::vector<std::unique_ptr<ParamTable>> pvOld; std::atomic<uint64_t> pvEpoch{1};
    // task VE8 (alengine 1.46): the value report. 'pvsub' turns it on; the meter thread reads the table under its own hazard pointer
    // (pvMtUse: a project load frees tables only once the meter thread has let go of them)
    std::atomic<bool> pvSub{false}, pvSubAll{false}; std::atomic<ParamTable*> pvMtUse{nullptr};
    std::atomic<uint64_t> pvrLines{0}, pvrVals{0}, pvrBytes{0}, pvrMaxBytes{0}, pvrAhead{0}, pvrFull{0}, pvrUs{0};
    std::atomic<uint64_t> pvMaps{0}, pvIn{0}, pvVals{0}, pvApplied{0}, pvStale{0}, pvUnknown{0}, pvBad{0}, pvSlow{0}, pvRamps{0}, pvHolds{0};
    // task NB launch (alengine 0.56): clips waiting to be swapped in (command thread fills, a render thread swaps under try_lock,
    // the command thread frees what is done: no allocation or freeing on a render thread)
    struct ClipSwap { int node = -1; uint64_t gen = 0; long long at = -1; bool hasNotes = false, hasAc = false; int state = 0;   // 0 waiting, 1 done, 2 dropped
        std::vector<NoteEv> notes; std::vector<AClip> ac; std::vector<ClipEnv> cenv; };   // task NB 1.25: cenv
    std::mutex clipM; std::vector<std::unique_ptr<ClipSwap>> clipQ; std::atomic<int> clipPend{0};
    std::atomic<uint64_t> clipIn{0}, clipApplied{0}, clipLate{0}, clipEnded{0}, clipDropped{0}, clipRefused{0};
    std::atomic<uint64_t> parDone{0}, parApplied{0}, loads{0};
    // task NB, item 6: the last slow blocks (over half the device's buffer time) and what was going on then
    struct Slow { std::atomic<uint32_t> us{0}, budgetUs{0}, why{0}; std::atomic<int64_t> atMs{0}; };
    Slow slow[8]; std::atomic<uint64_t> slowN{0}; std::atomic<bool> loadBusy{false};
    // task NB, automation in the engine (the 'auto' command): the project's automation lanes, resolved against the playing
    // graph and handed to the device's thread through 'autoNext' (it takes it at its next callback; the one it let go
    // waits in 'autoOld' until the command thread frees it). Evaluated at every quantum (128 frames) from the play
    // position, so a lane reaches the sound to the quantum, not at the page's 33 ms tick. autoText: the last list, so a
    // reloaded project resolves it again.
    typedef ModGraph AutoSet;   // task VE7 (alengine 1.45): the automation set became the modulation graph (core/mod_graph.h)
    std::atomic<AutoSet*> autoNext{nullptr}, autoOld{nullptr}; AutoSet* autoCur = nullptr; std::string autoText;
    // task VE7: the command thread's own notes. mgLast: the newest graph it made for the playing project (its state goes on into
    // the next one; 'px' writes into it). pgOn: the project's graph came by 'pgraph' (pgText, against the table of pmapText/pmapGen),
    // not by 'auto' (autoText): a reloaded project or an export resolves the same text again.
    AutoSet* mgLast = nullptr; bool pgOn = false; std::string pgText, pmapText; uint64_t pmapGen = 0;
    std::atomic<uint64_t> pgSets{0}, pxIn{0}, pxVals{0}, pxUnknown{0}, pxStale{0}, mgNoBase{0}, mgHeldQ{0}, mgStandQ{0};
    std::atomic<bool> autoDirty{false}; std::atomic<uint64_t> autoQuanta{0}, autoSets{0}; std::atomic<int> autoLanes{0};
    std::atomic<uint64_t> modQ{0};   // task SLF: quanta played since the last Play (the Free clock of the lanes' modulators)
    std::string selfExe;   // task NB, N4: the scanner child is this program
    std::mutex cmdM;       // task NB, 0.9: one command at a time, and the latency watcher's project reload between them
    std::atomic<bool> latRun{false}; std::thread latThread;
    std::atomic<uint64_t> devLatSeq{0}, devLatDone{0}, devLatRuns{0};   // task NB 0.91: a source's device latency changed (the audio threads count it)
    // task NB, export (the 'bounce' command): one at a time, on its own thread
    std::atomic<bool> bouncing{false}, bounceCancel{false}; std::thread bounceThread; std::atomic<uint64_t> bounces{0};
    // task NB, recording (alengine 0.12): the input's thread writes into inRing (frames of inCh samples, single producer)
    // and says where a take starts or ends through recEv (both read by the writer thread, which writes the WAV files).
    // The device's thread publishes the graph frame of the next sample it hands over and when (outPub*), so the input's
    // thread can tell which beat was heard when a sample came in.
    InputStream input; std::atomic<bool> inOn{false};
    std::vector<float> inRing; size_t inCap = 0; int inCh = 0; std::atomic<uint64_t> inW{0}, inR{0}, inOverruns{0};
    struct RecEv { int kind = 0; uint64_t at = 0; double beat = 0; };
    RecEv recEv[64]; std::atomic<uint64_t> evW{0}, evR{0};
    std::atomic<bool> recArmed{false}, recOn{false}, recRun{false}; std::thread recThread;
    std::atomic<long long> outPub{-1}; std::atomic<int64_t> outPubNs{0}; std::atomic<double> outFpb{24000}, outLat{0}, graphLead{0};
    std::atomic<float> inPeak{0}; std::atomic<uint64_t> recFrames{0}, takesDone{0};
    struct RecTrack { std::string id, name; int c0 = 0, c1 = 0; };
    std::mutex recM; std::vector<RecTrack> recTracks; std::string recDir; std::string takesJson; int takeN = 0;
    // alengine 0.16: what went wrong while recording (R7), the input's last call, a test hold of the input
    std::atomic<uint64_t> recDrop{0}, recDisk{0}, recStall{0}, recInLost{0}, recOver0{0}; std::atomic<int64_t> inLastNs{0}, inHoldNs{0}, inGapFill{0};
    std::string recProject;
    // alengine 0.17 (task NB, input monitoring, the user's H22 pick R3): the input's thread also writes every frame into
    // monRing (MONS floats a frame, the first monCh channels) while any track listens; the device's thread takes one
    // quantum at a time, keeping monMargin frames in hand (a jittery input never clicks), and puts it in the place of
    // each listening track's source. The 'monitor' command fills one of two slot tables and flips monGen; the device's
    // thread maps the slots to the graph's nodes (again after a reload) and says so in monAck.
    static constexpr int MONS = 8; static constexpr size_t MONCAP = 16384;
    std::vector<float> monRing = std::vector<float>(MONCAP * MONS, 0.f), monBuf = std::vector<float>(4096 * MONS, 0.f);
    std::atomic<uint64_t> monW{0}, monR{0}, monDrop{0}, monUnder{0}, monSkip{0}; std::atomic<bool> monWant{false}, monLive{false}; std::atomic<int> monCh{0};
    struct MonSlot { char id[48] = {}; int c0 = 0, c1 = 0, mode = 0; bool armed = false; float gain = 1.f; };   // task NP 25: mode 3 = "add", gain
    MonSlot monCfg[2][64]; int monCnt[2] = {0, 0}; std::atomic<uint32_t> monGen{0}, monAck{0}; std::atomic<int> monMargin{384};
    uint32_t monSeen = 0; const void* monGraph = nullptr; int monMap[64] = {}; int monMapN = 0; bool monPrimed = false;
    // task NB, live notes (alengine 0.13, the 'live' command): keys, pitch bend and controllers played on the keyboard,
    // a MIDI keyboard, Pads or Push, for one track. The command thread writes them into liveQ (one writer: commands run
    // one at a time) and the device's thread applies them at the start of its next callback (lock-free, no allocation).
    // While the transport stands still the graph keeps rendering for live playing for liveIdle frames after the last key
    // (longer while keys are held), so a key sounds without Play.
    struct LiveEv { char id[48]; int kind = 0, a = 0; float v = 0; int64_t ns = 0; };
    static constexpr size_t LIVEN = 1024;
    LiveEv liveQ[LIVEN]; std::atomic<uint64_t> lvW{0}, lvR{0};
    std::atomic<uint64_t> liveIn{0}, liveApplied{0}, liveDropped{0}, liveUnknown{0}, liveWaitMaxUs{0}, liveWaitSumUs{0};
    long long liveIdle = 0; int liveHeldN = 0; bool wasLiveOnly = false, liveStopped = true;
    // task NB RL1 (the user, 1 Dec 13:09: Serum 2 added into an open song said 'Audio processing disabled' and stayed
    // silent): plug-ins expect the host to call them all the time, as every DAW does; before, the engine rendered nothing
    // while the transport stood still and no key was played, so a plug-in added then was never called. Now, while the
    // project holds a VST3 plug-in, the graph keeps rendering with the transport standing (live-only: no clips), its
    // sound muted unless a key, a monitored input or a tail is meant to be heard (liveGain glides 0..1 in 64 frames).
    std::atomic<bool> plugKeep{false}; float liveGain = 0.f; std::atomic<uint64_t> keepQuanta{0};
    // task NB, meters (alengine 0.14): the meter thread raises mtTick about 60 times a second; at its next callback the
    // device's thread copies every node's sums into mt[] (one writer) and starts new sums, so the meter thread reads a
    // whole period without a lock. The master's samples go into mrL/mrR (single producer, mrW counts frames).
    struct MtSlot { std::atomic<float> pkL{0}, pkR{0}, rmsL{0}, rmsR{0}, corr{0}; };
    static constexpr int MTN = 512;
    MtSlot mt[MTN]; std::atomic<uint32_t> mtTick{0}, mtNodes{0}; uint32_t mtSeen = 0; std::atomic<uint64_t> mtPubGen{0};
    static constexpr size_t MRN = 1u << 15;
    float mrL[MRN] = {}, mrR[MRN] = {}; std::atomic<uint64_t> mrW{0};
    std::mutex mtIdM; std::string mtIds = "[]"; uint64_t mtGen = 0;
    std::atomic<bool> mtRun{false}, mtWanted{true}; std::thread mtThread;
    // task NB scopes (alengine 0.63): every third hand-over the device's thread also copies each sounding node's last
    // BusNode::SCN frames here (oldest first; ok 0 = silent) and raises scPub; the meter thread sends them as "ts"
    struct ScSlot { float L[BusNode::SCN], R[BusNode::SCN]; float pk; uint8_t ok; };
    ScSlot sc[MTN]; std::atomic<uint32_t> scPub{0}; uint32_t scSeen = 0; std::atomic<bool> scWanted{true};
    std::atomic<uint64_t> mtMsgs{0}, mtUsSum{0}, mtUsMax{0}, mtPubNs{0}, mtPubs{0};
    // task PW 3 (alengine 0.70): at each hand-over the device's thread copies each chain slot's display report (Processor::drRead)
    // here (no lock, no allocation); the meter thread sends the new ones as "dr" under the page's fx ids (drIds, made at load)
    struct DrSlot { std::atomic<uint32_t> seq{0}; std::atomic<uint16_t> node{0}, slot{0}; std::atomic<uint8_t> n{0}; std::atomic<float> v[Processor::DR_MAX]; };   // 14 Dec 2026: atomics (relaxed): the audio thread writes a slot while the meter thread reads it (ThreadSanitizer, engine_project_test); no lock, same values   // task NB 0.81: 64 numbers (was 8)
    static_assert(Processor::DR_MAX > 0 && Processor::DR_MAX <= 255, "DrSlot::n is one byte");
    static constexpr int DRN = 256;
    DrSlot dr[DRN], dr2[DRN]; std::atomic<uint32_t> drN2{0}; uint32_t drSeen2 = 0;   // 14 Dec 2026: dr2 = the playback thread's own table (two buffers): each thread reads the reports of the tracks IT runs
    std::atomic<uint32_t> drN{0}; std::atomic<uint64_t> drSent{0};
    static constexpr uint16_t DR_INST = 0xFFFF;   // task NB 0.79: slot of a track's instrument report (sent as "di" under the track id)
    std::atomic<uint64_t> diSent{0};
    std::vector<std::vector<std::string>> drIds;   // under mtIdM: node -> chain slot -> the page's fx id ('' = none)
    std::vector<std::string> diIds;                // task NB 0.79, under mtIdM: node -> the track id (its instrument's report)
    // task NB H26, two buffers (the user's yes, 1 Dec 13:00): a LIVE PATH on the device's thread at the device's small buffer
    // (tracks armed, monitored or played, and what they feed) and a PLAYBACK PATH, everything else, rendered ahead on its own
    // thread (tbThread) into a queue of tbD quanta. tbState: 0 off (one path, as before), 1 idle (the device's thread owns
    // every node: stopped, or playing until the next Play or jump), 2 run (the playback thread owns the playback nodes),
    // 3 halting (asked to stop; the playback thread answers by setting 1). A node moves to the live path at the playback
    // thread's frontier: the slot that first marks it live is the first quantum the device's thread renders it, so the hand-over
    // is sample-exact (no rewind, no fade needed). It goes back to the playback path at the next Play or jump.
    static constexpr int TBN = 512;
    std::atomic<int> tbState{0}; std::atomic<bool> tbOn{false}, tbThRun{false}; std::thread tbThread;
    // task SM (seamless reload, 8 Dec 2026): before a new project is swapped in, the playback path stops rendering ahead
    // (tbDrain; it answers tbDrainIdle) and the device's thread plays out what was rendered, then goes on alone (state 1):
    // every node then stands at the same frame, so the playing instruments and devices can be handed to the new graph
    std::atomic<bool> tbDrain{false}, tbDrainIdle{false}; std::atomic<uint64_t> tbDrains{0};
    std::atomic<double> tbAheadMs{40}; std::atomic<int> tbD{8}; int tbK = 0; int tbNodes = 0;
    struct TbSlot { long long frame = 0; int n = 0; std::vector<uint8_t> live; std::vector<float> data; };
    std::vector<TbSlot> tbQ; std::atomic<uint64_t> tbW{0}, tbR{0}; std::atomic<long long> tbStart{0};
    std::atomic<uint8_t> tbDecl[TBN] = {}, tbDyn[TBN] = {};          // the page's live tracks; the device's thread's (keys, monitoring)
    int64_t tbLastNote[TBN] = {};                                    // device's thread: the last key per node (ns)
    std::vector<uint8_t> cbLive; std::vector<const float*> cbSrcL, cbSrcR; bool tbPrime = false;
    LiveEv tbDef[256]; int tbDefN = 0;                               // keys for a node still on the playback path (device's thread)
    std::mutex tbDeclM; std::string tbDeclIds = "[]";
    // task NB H29, lane J's played-track rule (LT-2): the tracks the page says are played (armed, or the computer keyboard's
    // track); their delay drops to their own late nudge (BusGraph::played reads these flags by node index)
    std::atomic<uint8_t> plFlag[TBN] = {}; std::mutex plM; std::string plIds = "[]"; std::atomic<int> plN{0};
    std::atomic<uint64_t> tbLate{0}, tbPrimes{0}, tbPrimeFrames{0}, tbHandovers{0}, tbQuanta{0}, tbDeferred{0}, tbRuns{0};
    std::atomic<int> tbLiveN{0}, tbPlayN{0};
    std::atomic<AutoSet*> autoW{nullptr}, autoWUse{nullptr}; AutoSet* autoDefer = nullptr;   // the playback thread's lanes (hazard pointer)
    // task NB H26 step 3 (alengine 0.23): a live node quiet for 4 s goes back to the playback path while the song plays. The
    // device's thread renders it AHEAD into cuRing, two extra quanta per quantum, from the queue's own inputs, until it reaches
    // the queue's frontier; then it offers the node at that slot (tbRetAt) and the playback thread takes it there (tbRetOk).
    // Sample-exact: the node's sound is the same render, only made earlier; a key for it meanwhile stops the catch-up and the
    // node stays live (the key waits at most the playback buffer, as on the playback path).
    int cuK = -1, cuTick = 0; uint64_t cuA = 0; long long cuFrame = 0; bool cuPend = false, cuStop = false, cuOk = false;
    std::vector<float> cuRing; std::vector<uint8_t> cuMask; std::vector<const float*> cuSrcL, cuSrcR;
    std::atomic<long long> tbRetAt{-1}, tbRetOk{-1}; std::atomic<int> tbRetK{-1};
    std::atomic<uint64_t> tbReturns{0}, tbRetStops{0}, tbRetRenders{0};
    // task HVO (14 Dec 2026, bench B1 Heavy: overloads from 'Add a track and delete it' until Stop): a reload while playing left the
    // device's thread rendering every node alone (state 1) until the next Play or jump. The command thread now asks for the playback
    // path again (tbRearm); the device's thread arms it at the frame it stands on (no seek, so nothing is cut) and waits for the first
    // slots in that one callback (tbPrimeSpin, at most 3 ms) instead of playing a gap.
    std::atomic<bool> tbRearm{false}; bool tbPrimeSpin = false; std::atomic<uint64_t> tbRearms{0}, tbRearmGaps{0};
    // task OVS (14 Dec 2026, bench B1 on Ilja's Intel MacBook: +308 overloads after Stop, then 'gave-up'): while the transport stands,
    // the device's thread renders only the nodes that can sound (ovsWant -> liveClosure -> ovsMask); the rest read silence (ovsZero).
    // ovsOff (AL_OVS_OFF=1): every node as before. status "standing":{quanta,nodesAvg,full,off}
    static constexpr int OVSZ = 1024;
    uint8_t ovsWant[TBN] = {}, ovsMask[TBN] = {}, ovsStale[TBN] = {}; bool ovsCold = true;   // stale: a node not rendered since Stop; cold: nothing rendered since Stop or the last silence
    const float* ovsSrcL[TBN] = {}; const float* ovsSrcR[TBN] = {}; float ovsZero[OVSZ] = {};
    bool ovsOff = false; std::atomic<uint64_t> ovsQuanta{0}, ovsNodes{0}, ovsFull{0};
    // task OVS, the watchdog's view: the device's thread stamps when it enters and leaves render(); 'ping' is answered by the line
    // reader (never behind a command, a lock or a project load) with these, so the shell tells a slow engine from a hung one
    std::atomic<int64_t> cbInNs{0}, cbOutNs{0}; std::atomic<int64_t> cmdSinceNs{0}; std::atomic<uint64_t> pings{0};
    std::mutex cmdNameM; std::string cmdName;
    // task NB: the playback thread on the Mac audio workgroup (status twoBuf.workgroup)
    std::atomic<bool> wgJoined{false}, wgRt{false}; std::atomic<uint32_t> wgDev{0}; std::atomic<uint64_t> wgJoins{0}, wgLeaves{0}, wgCancels{0}, wgFails{0};
    std::mutex wgM; std::string wgWhy;
};
static Eng E;
static int64_t steadyNs();
static void applyAutoSet(Eng::AutoSet* S, BusGraph* g, long long frame, bool force, int own = 0, const uint8_t* live = nullptr, double fsec = -1, bool playing = true);   // task NB H26: own, live; task SLF: fsec; task VE7: playing
// task NB H26: whether the device's thread may touch node i now (every node unless the playback path runs)
static bool cuStep(BusGraph* g, uint64_t r, const Eng::TbSlot& sl);   // task NB H26 step 3
static inline bool cbOwns(int i) { const int st = E.tbState.load(std::memory_order_acquire); return (st != 2 && st != 3) || (i >= 0 && i < (int)E.cbLive.size() && E.cbLive[i]); }

// task NB, live knobs: the queued values into the playing project (on the device's thread; try_lock, so a command
// that is queueing never makes the sound wait: the values then come one callback later)
enum { PK_VOL, PK_PAN, PK_FX, PK_INST, PK_MASTER, PK_SEND, PK_CTL };   // PK_CTL (task VE7): a control (a macro), ParamTable::CTL
// task NB send lanes: the send from node "from" into node t (its place in t's inputs), -1 when the project has none
static int sendSlot(const BusGraph* g, int t, const std::string& from) {
    if (!g || t < 0 || t >= (int)g->nodes.size()) return -1;
    const int f = g->find(from); if (f < 0) return -1;
    const auto& in = g->nodes[t].in; for (size_t i = 0; i < in.size(); i++) if (in[i].send && in[i].from == f) return (int)i;
    return -1;
}
// task NB H26: each path applies the values of its own nodes (owns); the others stay queued for the other path
static void applyParamsOwn(BusGraph* g, bool playbackPath, const uint8_t* live);
static void applyParams(BusGraph* g) { applyParamsOwn(g, false, nullptr); }
// task NB 0.91: after a knob reached a source track's device, does that track's latency still match the delay compensation?
// (the audio thread that just set it: the device's values are read on their own thread)
static inline void devLatCheck(BusGraph* g, int node) {
    if (!g || g != E.graph || node < 0 || node >= (int)g->nodes.size()) return;   // an export's own graph: never
    BusNode& nd = g->nodes[node];
    if (!nd.isSource() || !nd.chain) return;
    if (BusGraph::ownLatOf(nd) != nd.ownLat) E.devLatSeq.fetch_add(1, std::memory_order_relaxed);
}
static void applyParamsOwn(BusGraph* g, bool playbackPath, const uint8_t* live) {
    std::unique_lock<std::mutex> l(E.parM, std::try_to_lock);
    if (!l.owns_lock() || E.parQ.empty()) return;
    uint64_t last = 0, n = 0; size_t keep = 0;
    for (size_t qi = 0; qi < E.parQ.size(); qi++) {
        auto& m = E.parQ[qi];
        if (g && m.gen == E.gen) {
            const bool master = m.kind == PK_MASTER || (m.kind == PK_FX && m.node == -2);
            const bool mine = playbackPath ? (!master && m.node >= 0 && m.node < (int)g->nodes.size() && !live[m.node]) : (master || cbOwns(m.node));
            if (!mine) { if (keep != qi) E.parQ[keep] = std::move(m); keep++; continue; }
        }
        last = std::max(last, m.seq);
        if (!g || m.gen != E.gen) continue;
        if (m.kind == PK_MASTER) { g->master = (float)m.v; n++; continue; }
        if (m.kind == PK_FX && m.node == -2) { Chain* c = g->masterChain.get(); if (c && m.slot >= 0 && m.slot < (int)c->size()) { c->slot(m.slot).dev->proc().set(m.p); n++; } continue; }
        if (m.node < 0 || m.node >= (int)g->nodes.size()) continue;
        BusNode& nd = g->nodes[m.node];
        if (m.kind == PK_VOL) nd.vol = (float)m.v;
        else if (m.kind == PK_PAN) nd.pan = (float)m.v;
        else if (m.kind == PK_SEND) { if (m.slot >= 0 && m.slot < (int)nd.in.size()) nd.in[m.slot].level = (float)m.v; else continue; }
        else if (m.kind == PK_FX) { Chain* c = nd.chain.get(); if (c && m.slot >= 0 && m.slot < (int)c->size()) { c->slot(m.slot).dev->proc().set(m.p); devLatCheck(g, m.node); } else continue; }
        else if (m.kind == PK_INST && nd.inst) {   // numbers and on/off by key: the instruments' own set(), as automation does
            for (auto& kv : m.p.o) { if (kv.second.t == JValue::Number) nd.inst->set(kv.first, kv.second.n); else if (kv.second.t == JValue::Bool) nd.inst->set(kv.first, kv.second.b ? 1 : 0); }
        } else continue;
        n++;
    }
    E.parQ.resize(keep);   // never grows: no allocation
    E.parApplied += n; if (last > E.parDone.load(std::memory_order_relaxed)) E.parDone = last;
    if (n) E.autoDirty = true;   // task NB, automation: an automated value the page set gets the lane's value back at the next quantum
}

// ---- task VE3 (alengine 1.42): the parameter table. Values by handle, read by the audio thread that owns the node ----
// task VE8 (alengine 1.46): the slot a pass renders for, on the thread that renders ahead (see mgOut); 0 = the quantum about to play
static thread_local uint32_t mgTag = 0, mgStep = 1, mgPlayed = 0xFFFFFFFFu;
static inline uint32_t mgTagOf(uint64_t run, uint64_t slot) { return (uint32_t)(run % 255 + 1) << 24 | (uint32_t)(slot & 0xFFFFFFu); }
// one new value into the sound (the audio thread that owns x's node). The same places 'params' writes; an effect's or an
// instrument's number goes in where it is kept (found once per entry, looked up again after the graph was touched)
static void pvSet(BusGraph* g, ParamTable::Ent& x, double v, uint64_t ep) {
    if (x.kind == PK_MASTER) { g->master = (float)v; return; }
    if (x.kind == PK_CTL) return;   // task VE7: a control's value lives in the modulation graph
    const bool mst = x.node == -2;
    if (!mst && (x.node < 0 || x.node >= (int)g->nodes.size())) return;
    if (x.kind == PK_FX) {
        Chain* c = mst ? g->masterChain.get() : g->nodes[x.node].chain.get();
        if (!c || x.slot < 0 || x.slot >= (int)c->size()) return;
        ChainSlot& s = c->slot((size_t)x.slot); Processor& pr = s.dev->proc();
        if (x.epoch != ep || !pr.numAt(x.idx, x.key)) { x.idx = pr.numIdx(x.key); x.epoch = ep; }
        if (x.idx < 0) {   // the device's settings do not hold the key yet: its own merge adds it (the one case that may allocate, counted)
            x.obj.o[0].second.n = v; pr.set(x.obj); E.pvSlow.fetch_add(1, std::memory_order_relaxed);
        } else if (x.ramp && s.rampAdd(x.idx, pr.numGet(x.idx), v)) { E.pvRamps.fetch_add(1, std::memory_order_relaxed); return; }   // Chain::process takes it with the block
        else pr.setNum(x.idx, v);
        if (!mst) devLatCheck(g, x.node);
        return;
    }
    if (mst) return;
    BusNode& nd = g->nodes[x.node];
    if (x.kind == PK_VOL) nd.vol = (float)v;
    else if (x.kind == PK_PAN) nd.pan = (float)std::max(-1.0, std::min(1.0, v));
    else if (x.kind == PK_SEND) { if (x.slot >= 0 && x.slot < (int)nd.in.size()) nd.in[x.slot].level = (float)std::max(0.0, std::min(4.0, v)); }
    else if (x.kind == PK_INST && nd.inst) {
        if (x.epoch != ep || !x.ref) { x.ref = nd.inst->numRef(x.key, x.lo, x.hi); x.epoch = ep; }
        if (x.ref) nd.inst->setRef(x.ref, x.lo, x.hi, x.key, v);
        else { nd.inst->set(x.key, v); E.pvSlow.fetch_add(1, std::memory_order_relaxed); }   // a key outside params(), or its first number
    }
}
// each path takes the new values of its own nodes (as applyParamsOwn); the master is the device's thread's.
// task VE7: a value for a target of the modulation graph is only taken (ParamTable::take keeps it as the entry's `cur`): the
// graph's value law puts base + modulation into the sound at this quantum (applyAutoSet), so the hand never fights a lane or
// an LFO. Every other value goes into the sound here, as before.
static int pvTake(ParamTable* T, BusGraph* g, int s, uint64_t ep, int& direct) {
    return T->take(s, [&](ParamTable::Ent& x, double v, float b) {
        if (x.tgt.load(std::memory_order_relaxed)) return;
        pvSet(g, x, v, ep); x.outNow(b); direct++;
    });
}
static void pvApplyOwn(BusGraph* g, bool playbackPath, const uint8_t* live) {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!T || !g || T->graph != g || T->nodes != (int)g->nodes.size()) return;
    const uint64_t ep = E.pvEpoch.load(std::memory_order_acquire); int n = 0, direct = 0;
    for (int s : T->used) {
        const bool master = s == T->nodes;
        const bool mine = playbackPath ? (!master && !live[s]) : (master || cbOwns(s));
        if (!mine) continue;
        n += pvTake(T, g, s, ep, direct);
    }
    if (n) { E.pvApplied.fetch_add((uint64_t)n, std::memory_order_relaxed); E.parApplied.fetch_add((uint64_t)n, std::memory_order_relaxed); }
    if (direct) E.autoDirty = true;   // as 'params': a value put straight into the sound; a lane without a handle on the same knob takes it back at the next quantum
}
// {"cmd":"pmap","gen":G,"list":"[...]"} (the list as JSON text: commands are flat objects). Each entry: {"h":<handle>,"n":"<node id>"|"@master",
// "k":"vol"|"pan"|"gain"|"fx"|"inst"|"send"|"control","i":<the scene's fx index>,"key":"<knob>","from":"<sending track>","map":[raw at 0 .. raw at 1],
// "ramp":1}. Replaces the table. Handles that do not resolve are listed in "missing" (the editor then uses 'params' for them, or
// sends the project). "control" (task VE7): a macro, on the track "n" whose audio thread computes it; "vst3" handles come with task VE12.
// The table for a list against a graph (command thread; also an export's own table and a reloaded project's). null: err says why.
static std::unique_ptr<ParamTable> pmapBuild(const std::string& list, uint64_t gen, BusGraph* g, std::string& miss, int& okN, std::string& err) {
    JValue a;
    if (!parseJson(list, a, err) || a.t != JValue::Array) { err = "pmap: " + (err.empty() ? std::string("not a list") : err); return nullptr; }
    int top = -1;
    for (auto& e : a.a) { const double h = e["h"].num(-1); if (!(h >= 0) || h > 65535 || h != std::floor(h)) { err = "h must be a whole number, 0 to 65535"; return nullptr; } top = std::max(top, (int)h); }
    std::unique_ptr<ParamTable> T(new ParamTable(top + 1, (int)g->nodes.size()));
    T->gen = gen; T->graph = g; okN = 0;
    for (auto& e : a.a) {
        const int h = (int)e["h"].num(-1); ParamTable::Ent& x = T->e[h];
        auto bad = [&]() { x.kind = ParamTable::NONE; miss += (miss.empty() ? "" : ",") + std::to_string(h); };
        if (x.kind != ParamTable::NONE) { okN--; bad(); continue; }   // a handle given twice names nothing
        const std::string id = e["n"].str(), k = e["k"].str(); const bool mst = id == "@master";
        if (!mst) { x.node = g->find(id); if (x.node < 0) { bad(); continue; } } else x.node = -2;
        x.key = e["key"].str(); x.ramp = e["ramp"].num(0) != 0 || e["ramp"].b;
        const JValue& M = e["map"]; bool fin = true;
        if (M.t == JValue::Array) for (auto& q : M.a) { x.map.push_back(q.num(NAN)); if (!std::isfinite(x.map.back())) fin = false; }
        if (!fin || x.map.size() == 1) { bad(); continue; }
        if (k == "vol" && !mst) x.kind = PK_VOL;
        else if (k == "pan" && !mst) x.kind = PK_PAN;
        else if (k == "gain" && mst) x.kind = PK_MASTER;
        else if (k == "fx" && !x.key.empty()) {
            const std::vector<int>& mp = mst ? g->masterFxMap : g->nodes[x.node].fxMap; const int i = (int)e["i"].num(-1);
            if (i < 0 || i >= (int)mp.size() || mp[i] < 0) { bad(); continue; }
            x.kind = PK_FX; x.slot = mp[i];
            x.obj.t = JValue::Object; JValue num; num.t = JValue::Number; num.n = 0; x.obj.o.push_back({x.key, num});
        }
        else if (k == "inst" && !mst && !x.key.empty() && g->nodes[x.node].inst) x.kind = PK_INST;
        else if (k == "send" && !mst) { const int sl = sendSlot(g, x.node, e["from"].str()); if (sl < 0) { bad(); continue; } x.kind = PK_SEND; x.slot = sl; }
        else if (k == "control") x.kind = PK_CTL;   // task VE7: a macro; its value is in the modulation graph
        else { bad(); continue; }
        okN++;
    }
    T->index();
    return T;
}
static Eng::AutoSet* resolveAuto(const std::string& list, const BusGraph* g, std::string& miss, std::string& err, ParamTable* T = nullptr);
static void mgInstall(Eng::AutoSet* S);
static std::string pmapCmd(const Msg& m) {
    BusGraph* g = E.graph;
    if (!g) return "\"ok\":false,\"error\":\"no project\"";
    if (E.pvOld.size() >= 64) return "\"ok\":false,\"reload\":true,\"error\":\"too many maps since the project was sent\"";
    std::string miss, err; int okN = 0;
    std::unique_ptr<ParamTable> T = pmapBuild(m.str("list"), (uint64_t)std::max(0.0, m.num("gen", 0)), g, miss, okN, err);
    if (!T) return "\"ok\":false,\"error\":" + jstr(err);
    const int n = T->n; const uint64_t gen = T->gen;
    // task VE7: lanes that came by 'auto' find their handles in the new table (the hand's base and hold then count for them). A
    // graph that came by 'pgraph' names handles of its own generation: it plays on against the table it was made for until the
    // editor sends the new generation's 'pgraph'.
    Eng::AutoSet* relink = nullptr;
    if (!E.pgOn && !E.autoText.empty() && E.autoText != "[]") { std::string am, ae; relink = resolveAuto(E.autoText, g, am, ae, T.get()); }
    E.pmapText = m.str("list"); E.pmapGen = gen;
    ParamTable* old = E.pvTab.exchange(T.release(), std::memory_order_acq_rel);
    if (old) E.pvOld.emplace_back(old);   // an audio thread may still be in it: freed at the next project load
    if (relink) mgInstall(relink);
    E.pvMaps++;
    return "\"ok\":true,\"gen\":" + std::to_string(gen) + ",\"handles\":" + std::to_string(n) + ",\"resolved\":" + std::to_string(std::max(0, okN)) + ",\"missing\":[" + miss + "]";
}
// {"cmd":"pv","gen":G,"e":"h base raw h base raw ..."} (numbers with spaces between them: no JSON to read for a knob; raw "-" =
// the value is the handle's map at base). Fire and forget: answered only when it carries "req". Stale or unknown ones are counted.
static void pvPost(ParamTable* T, const std::string& s, int& n, int& unk, int& badN) {
    const char* p = s.c_str();
    auto skip = [&]() { while (*p == ' ' || *p == ',') p++; };
    while (true) {
        skip(); if (!*p) break;
        char* q = nullptr; const double h = std::strtod(p, &q); if (q == p) { badN++; break; } p = q; skip();
        const double b = std::strtod(p, &q); if (q == p) { badN++; break; } p = q; skip();
        double r = 0; bool hr = false;
        if (*p == '-' && (p[1] == ' ' || p[1] == ',' || !p[1])) p++;
        else { r = std::strtod(p, &q); if (q == p) { badN++; break; } p = q; hr = true; }
        if (!std::isfinite(b) || (hr && !std::isfinite(r)) || !(h >= 0) || h != std::floor(h) || h > 65535) { badN++; continue; }
        const int hi = (int)h;
        if (!hr && T->ok(hi) && T->e[hi].map.size() < 2 && T->e[hi].kind != PK_CTL) { badN++; continue; }   // neither a raw value nor a map to read it from (a control is its base)
        if (T->post(hi, (float)std::max(0.0, std::min(1.0, b)), r, hr)) n++; else unk++;
    }
}
static std::string pvCmd(const Msg& m) {
    E.pvIn++;
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!T || T->graph != E.graph || (uint64_t)std::max(0.0, m.num("gen", -1)) != T->gen || !m.has("gen")) { E.pvStale++; return "\"ok\":false,\"stale\":true"; }
    int n = 0, unk = 0, badN = 0;
    pvPost(T, m.str("e"), n, unk, badN);
    E.pvVals += (uint64_t)n; E.pvUnknown += (uint64_t)unk; E.pvBad += (uint64_t)badN;
    return "\"ok\":true,\"values\":" + std::to_string(n) + ",\"unknown\":" + std::to_string(unk) + ",\"bad\":" + std::to_string(badN);
}
// {"cmd":"ph","gen":G,"h":h,"on":0|1}: the hand took or let go of a parameter (status pv.held). The modulation graph's value law reads it
// (task VE7): while it is on, the parameter's lane does not apply and the hand's value is the base.
static std::string phCmd(const Msg& m) {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!T || T->graph != E.graph || !m.has("gen") || (uint64_t)std::max(0.0, m.num("gen", -1)) != T->gen) { E.pvStale++; return "\"ok\":false,\"stale\":true"; }
    const double h = m.num("h", -1);
    if (!(h >= 0) || h != std::floor(h) || !T->setHold((int)h, m.num("on", 0) != 0 || m.flag("on"))) { E.pvUnknown++; return "\"ok\":false,\"unknown\":true"; }
    E.pvHolds++;
    return "\"ok\":true";
}
static std::string pvStatus() {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire); int held = 0, res = 0;
    if (T) for (int h = 0; h < T->n; h++) { if (T->ok(h)) res++; if (T->e[h].hold.load(std::memory_order_relaxed)) held++; }
    return ",\"pv\":{\"gen\":" + std::to_string(T ? T->gen : 0) + ",\"handles\":" + std::to_string(T ? T->n : 0) + ",\"resolved\":" + std::to_string(res) + ",\"maps\":" + std::to_string(E.pvMaps.load()) +
           ",\"in\":" + std::to_string(E.pvIn.load()) + ",\"values\":" + std::to_string(E.pvVals.load()) + ",\"applied\":" + std::to_string(E.pvApplied.load()) + ",\"stale\":" + std::to_string(E.pvStale.load()) +
           ",\"unknown\":" + std::to_string(E.pvUnknown.load()) + ",\"bad\":" + std::to_string(E.pvBad.load()) + ",\"slow\":" + std::to_string(E.pvSlow.load()) + ",\"ramps\":" + std::to_string(E.pvRamps.load()) +
           ",\"holds\":" + std::to_string(E.pvHolds.load()) + ",\"held\":" + std::to_string(held) + "}" +
           ",\"pvr\":{\"sub\":" + tf(E.pvSub.load()) + ",\"lines\":" + std::to_string(E.pvrLines.load()) + ",\"values\":" + std::to_string(E.pvrVals.load()) +
           ",\"bytes\":" + std::to_string(E.pvrBytes.load()) + ",\"maxBytes\":" + std::to_string(E.pvrMaxBytes.load()) + ",\"ahead\":" + std::to_string(E.pvrAhead.load()) +
           ",\"full\":" + std::to_string(E.pvrFull.load()) + ",\"us\":" + std::to_string(E.pvrUs.load()) + "}";   // task VE8
}
// ---- end task VE3 ----

// ---- task VE8 (alengine 1.46): the engine reports the values ----
// {"cmd":"pvsub","on":true|false,"all":true|false}: the editor wants the values that sound (on) and, with "all", every one once
// more at the next report (after it redrew). Off by default: an editor that does not ask gets no "pv" (an older page, the lab).
static std::string pvsubCmd(const Msg& m) {
    const bool on = m.has("on") ? (m.flag("on") || m.num("on", 0) != 0) : true;
    E.pvSub.store(on); if (on && (m.flag("all") || m.num("all", 0) != 0)) E.pvSubAll.store(true);
    return std::string("\"ok\":true,\"sub\":") + tf(on);
}
// The meter thread's part, about 30 times a second: ',"pv":[G,h,q,h,q,...],"pvf":F' for every target of the modulation graph
// (a lane, a modulator or a macro drives it) whose sounding value moved by more than 1/2048 since it was last reported. q is the
// value (0..1) times 4095, rounded; G the handle table's generation; F the device's play frame the values belong to. A value made
// ahead of the sound (the two buffers) is reported when its slot plays (ParamTable::Ent::sounding). Nothing for a handle that is
// not a target (its value is the editor's own). No lock: the table is held by the hazard pointer pvMtUse.
struct PvRep { const ParamTable* T = nullptr; uint64_t gen = UINT64_MAX; std::vector<int> q; std::vector<uint32_t> t; };
static std::string pvReport(PvRep& R) {
    if (!E.pvSub.load(std::memory_order_relaxed)) { R.T = nullptr; return std::string(); }
    const auto t0 = std::chrono::steady_clock::now();
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    E.pvMtUse.store(T);
    if (!T || T != E.pvTab.load()) { E.pvMtUse.store(nullptr); return std::string(); }
    const bool all = E.pvSubAll.exchange(false);
    if (T != R.T || T->gen != R.gen || all) { R.T = T; R.gen = T->gen; R.q.assign((size_t)T->n, -1); R.t.assign((size_t)T->n, 0); if (all) E.pvrFull++; }
    const int st = E.tbState.load(std::memory_order_acquire); const bool ahead = st == 2;
    const uint32_t run = (uint32_t)(E.tbRuns.load(std::memory_order_relaxed) % 255 + 1), played = (uint32_t)(E.tbR.load(std::memory_order_acquire) & 0xFFFFFFu);
    const long long pf = E.playFrame.load(std::memory_order_relaxed);
    std::string o; int n = 0;
    for (int h = 0; h < T->n; h++) {
        const ParamTable::Ent& x = T->e[h];
        if (!x.tgt.load(std::memory_order_relaxed) || !T->ok(h)) continue;
        float v; uint32_t tg = 0;
        if (!x.sounding(v, run, played, ahead, &tg)) { E.pvrAhead++; continue; }
        if (ParamTable::Ent::olderThan(tg, R.t[(size_t)h])) { E.pvrAhead++; continue; }   // never step back to an older slot's value
        R.t[(size_t)h] = tg;
        if (!std::isfinite(v)) continue;
        const int q = (int)std::lrint(std::max(0.f, std::min(1.f, v)) * 4095.f);
        int& last = R.q[(size_t)h];
        if (last >= 0 && std::abs(q - last) < 2) continue;   // 2/4095 = more than 1/2048 apart
        last = q; n++;
        o += "," + std::to_string(h) + "," + std::to_string(q);
    }
    E.pvMtUse.store(nullptr);
    if (n) { o = ",\"pv\":[" + std::to_string(R.gen) + o + "],\"pvf\":" + std::to_string(pf); E.pvrLines++; E.pvrVals += (uint64_t)n; E.pvrBytes += o.size(); if (o.size() > E.pvrMaxBytes.load()) E.pvrMaxBytes = o.size(); }
    E.pvrUs += (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
    return o;
}
// a project load or the end: no table goes while the meter thread reads it (it holds one for microseconds)
static void pvMtWait() { for (int i = 0; E.pvMtUse.load() && i < 20000; i++) std::this_thread::sleep_for(std::chrono::microseconds(50)); }
// ---- end task VE8 ----

// task NB launch (alengine 0.56): the waiting clips of the nodes this thread renders, before the quantum at frame P.
// mode 0: every node (one path); 1: the device's thread on the two paths (its live nodes); 2: the playback thread (live: its mask)
static void applyClips(BusGraph* g, long long P, int mode, const uint8_t* live) {
    if (E.clipPend.load(std::memory_order_acquire) == 0) return;
    std::unique_lock<std::mutex> l(E.clipM, std::try_to_lock);
    if (!l.owns_lock()) return;
    int pend = 0;
    for (auto& up : E.clipQ) {
        Eng::ClipSwap& c = *up; if (c.state) continue;
        if (!g || c.gen != E.gen || c.node < 0 || c.node >= (int)g->nodes.size()) { c.state = 2; E.clipDropped++; continue; }
        const bool mine = mode == 0 ? true : mode == 1 ? (cbOwns(c.node) && c.node != E.cuK) : !(live && live[c.node]);   // a node catching up (H26 step 3) waits
        if (!mine) { pend++; continue; }
        const int ended = BusGraph::swapClips(g->nodes[c.node], c.hasNotes ? &c.notes : nullptr, c.hasAc ? &c.ac : nullptr, (long)P, g->quantum, g->sr, c.hasNotes ? &c.cenv : nullptr);
        if (c.at >= 0 && P > c.at) E.clipLate++;
        E.clipEnded += (uint64_t)ended; E.clipApplied++; c.state = 1;
    }
    E.clipPend.store(pend, std::memory_order_release);
}
// the command: read the track's clips (command thread), queue them; done and dropped swaps are freed here
static std::string clipsCmd(const Msg& m) {
    BusGraph* g = E.graph;
    auto refuse = [](const std::string& why) { E.clipRefused++; return "\"ok\":false,\"reload\":true,\"error\":" + jstr(why); };
    if (!g || E.source.load() != 4) return refuse("no project");
    if (E.bouncing.load()) return refuse("exporting");
    const int k = g->find(m.str("n")); if (k < 0) return refuse("no track " + m.str("n"));
    const BusNode& nd = g->nodes[k];
    if (!nd.nx.empty()) return refuse("the track plays slides or pressure lanes");
    JValue v; std::string err; if (!parseJson(m.str("node"), v, err)) return refuse("node: " + err);
    std::unique_ptr<Eng::ClipSwap> c(new Eng::ClipSwap()); c->node = k;
    const double fpb = g->sr * 60.0 / g->ctx.lineBpm();
    if (v["clips"].t == JValue::Array) {
        if (!nd.inst) return refuse("the track has no instrument here");
        std::vector<SceneNpX> npX;
        sceneClipNotes(v["clips"], fpb, true, c->notes, &npX, &c->cenv, g->sr);   // task NB 1.25
        if (!npX.empty()) return refuse("the clips have slides or pressure");
        BusGraph::sortNotes(c->notes); c->hasNotes = true;
    }
    if (v["aclips"].t == JValue::Array) {
        if (nd.inst || nd.hasSrc) return refuse("the track is not an audio clip track here");
        if (nd.ara) return refuse("the track's clips play through an ARA plug-in (send the project again)");   // task ARA stage 2
        SceneOpts o; o.lenient = false; o.sr = g->sr; o.cache = &E.audioCache;
        const std::string dir = pathDir(E.projPath);
        if (!sceneAudioClips(v["aclips"], g->sr, fpb, dir, o, c->ac, err)) return refuse(err);
        c->hasAc = true;
        if (nd.aclips.empty() && !c->ac.empty()) return refuse("the track had no audio clips (its graph place may differ)");
    }
    if (!c->hasNotes && !c->hasAc) return refuse("no clips");
    c->at = m.has("at") ? (long long)std::llround(m.num("at") * fpb) : -1;
    const size_t notes = c->notes.size(), ac = c->ac.size();
    {
        std::lock_guard<std::mutex> l(E.clipM);   // the render threads only try this lock
        c->gen = E.gen;
        for (auto& o : E.clipQ) if (o->state == 0 && o->node == k) { o->state = 2; E.clipDropped++; }   // a newer list for the same track wins
        E.clipQ.erase(std::remove_if(E.clipQ.begin(), E.clipQ.end(), [](const std::unique_ptr<Eng::ClipSwap>& o) { return o->state != 0; }), E.clipQ.end());
        E.clipQ.push_back(std::move(c));
        int pend = 0; for (auto& o : E.clipQ) if (o->state == 0) pend++;
        E.clipPend.store(pend, std::memory_order_release);
    }
    E.clipIn++;
    return "\"ok\":true,\"notes\":" + std::to_string(notes) + ",\"audioClips\":" + std::to_string(ac);
}
static std::string clipsStatus() {
    return ",\"launch\":{\"in\":" + std::to_string(E.clipIn.load()) + ",\"applied\":" + std::to_string(E.clipApplied.load()) + ",\"waiting\":" + std::to_string(E.clipPend.load()) +
           ",\"late\":" + std::to_string(E.clipLate.load()) + ",\"ended\":" + std::to_string(E.clipEnded.load()) + ",\"dropped\":" + std::to_string(E.clipDropped.load()) + ",\"refused\":" + std::to_string(E.clipRefused.load()) + "}";
}

static void applyAuto(BusGraph* g, long long frame);   // task NB, automation in the engine (below)
static bool applyAutoStand(BusGraph* g, long long frame);   // task VE7
static inline Eng::AutoSet* mgTakeNext();

// task NB, live notes: the queued keys and controllers into the playing (or standing) project, on the device's thread
enum { LV_ON, LV_OFF, LV_CC, LV_BEND, LV_PRESS, LV_PANIC, LV_MON, LV_MOFF, LV_MBEND, LV_MPRESS };   // task NP 23: LV_M*, live MPE
static void applyLiveOne(BusGraph* g, int ni, const Eng::LiveEv& e, int64_t now);
static void applyLive(BusGraph* g) {
    uint64_t r = E.lvR.load(std::memory_order_relaxed); const uint64_t w = E.lvW.load(std::memory_order_acquire);
    if (r == w) return;
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    for (; r < w; r++) {
        const Eng::LiveEv& e = E.liveQ[r % Eng::LIVEN];
        int ni = -1;
        if (g) for (size_t i = 0; i < g->nodes.size(); i++) if (std::strcmp(g->nodes[i].id.c_str(), e.id) == 0) { ni = (int)i; break; }
        if (ni < 0 || !g->nodes[ni].inst) { E.liveUnknown++; continue; }
        if (ni < Eng::TBN) E.tbLastNote[ni] = now;
        // task NB H26: a key for a track on the playback path takes it to the live path; the key waits for the hand-over
        bool waitsBefore = false; for (int d = 0; d < E.tbDefN; d++) if (std::strcmp(E.tbDef[d].id, e.id) == 0) { waitsBefore = true; break; }
        if (!cbOwns(ni) || waitsBefore) {
            if (ni < Eng::TBN) E.tbDyn[ni].store(1, std::memory_order_relaxed);
            if (E.tbDefN < 256) { E.tbDef[E.tbDefN++] = e; E.tbDeferred++; } else E.liveDropped++;
            continue;
        }
        applyLiveOne(g, ni, e, now);
    }
    E.lvR.store(r, std::memory_order_release);
    if (E.liveHeldN < 0) E.liveHeldN = 0;
}
// task NB H26: the waiting keys whose track is now on the live path (device's thread, after each new slot)
static void applyLiveDeferred(BusGraph* g) {
    if (!E.tbDefN || !g) return;
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    int k = 0;
    for (int d = 0; d < E.tbDefN; d++) {
        const Eng::LiveEv e = E.tbDef[d]; int ni = -1;
        for (size_t i = 0; i < g->nodes.size(); i++) if (std::strcmp(g->nodes[i].id.c_str(), e.id) == 0) { ni = (int)i; break; }
        bool earlier = false; for (int j = 0; j < k; j++) if (std::strcmp(E.tbDef[j].id, e.id) == 0) { earlier = true; break; }
        if (ni >= 0 && cbOwns(ni) && !earlier) applyLiveOne(g, ni, e, now);
        else if (ni >= 0) E.tbDef[k++] = e;
    }
    E.tbDefN = k;
}
static void applyLiveOne(BusGraph* g, int ni, const Eng::LiveEv& e, int64_t now) {
    {
        const uint64_t us = (uint64_t)std::max<int64_t>(0, (now - e.ns) / 1000);
        E.liveWaitSumUs += us; if (us > E.liveWaitMaxUs.load(std::memory_order_relaxed)) E.liveWaitMaxUs.store(us, std::memory_order_relaxed);
        BusNode& nd = g->nodes[ni]; inst::Instrument& I = *nd.inst;
        const int p = std::max(0, std::min(127, e.a));   // (task NP 23: the LV_M* kinds read e.a themselves)
        switch (e.kind) {
            // task NB FX run 48: keys go through the track's Chord device too (nOn/nOff, bus_graph.h)
            case LV_ON: nd.liveOns++; if (nd.liveHeld[p]) nd.nOff(0, p, g->quantum); else E.liveHeldN++; nd.liveHeld[p] = 1; nd.nOn(0, p, std::max(0.01f, std::min(1.f, e.v)), -1, g->quantum, g->sr); break;
            case LV_OFF: if (nd.liveHeld[p]) { nd.liveHeld[p] = 0; E.liveHeldN--; } nd.nOff(0, p, g->quantum); break;
            case LV_CC: I.control(1, p, std::max(0.f, std::min(1.f, e.v))); for (auto& x : nd.npLv) x.inst->control(1, p, std::max(0.f, std::min(1.f, e.v))); break;   // task NP 23: the live lanes take the mod wheel too
            // task NP 23: live MPE (e.a = pitch | channel << 8)
            case LV_MON: nd.liveOns++; if (nd.npOn(e.a >> 8, e.a & 127, std::max(0.01f, std::min(1.f, e.v)), g->quantum, g->sr)) E.liveHeldN++; break;
            case LV_MOFF: if (nd.npOff(e.a >> 8, g->quantum)) E.liveHeldN--; break;
            case LV_MBEND: nd.npBend(e.a >> 8, e.v); break;
            case LV_MPRESS: nd.npPress(e.a >> 8, e.v); break;
            case LV_BEND: I.control(2, 0, std::max(-1.f, std::min(1.f, e.v))); break;
            case LV_PRESS: I.control(3, 0, std::max(0.f, std::min(1.f, e.v))); break;
            default: E.liveHeldN -= nd.npClear();   // task NP 23
                for (int k = 0; k < 128; k++) if (nd.liveHeld[k]) { nd.liveHeld[k] = 0; E.liveHeldN--; } I.allNotesOff(0); nd.chordClear(); I.control(2, 0, 0); I.control(1, 1, 0); I.control(3, 0, 0); break;
        }
        E.liveApplied++;
    }
    if (E.liveHeldN < 0) E.liveHeldN = 0;
    E.liveIdle = (long long)(E.rate.load() * 10);   // ten seconds of tail after the last key
}
// task NB, live notes: the command thread's side ({"cmd":"live","n":"<track id>","t":"on"|"off"|"cc"|"bend"|"press"|"panic",
// "p":pitch or controller number,"v":velocity or value}); answered only when it carries "req" (the page sends without)
static std::string queueLive(const Msg& m) {
    static const char* kinds[] = {"on", "off", "cc", "bend", "press", "panic"};
    const std::string t = m.str("t"), id = m.str("n");
    int k = -1; for (int i = 0; i < 6; i++) if (t == kinds[i]) k = i;
    if (k < 0) return "\"ok\":false,\"error\":\"t must be on, off, cc, bend, press or panic\"";
    if (id.empty() || id.size() >= sizeof(Eng::LiveEv::id)) return "\"ok\":false,\"error\":\"n must name a track\"";
    const uint64_t w = E.lvW.load(std::memory_order_relaxed);
    if (w - E.lvR.load(std::memory_order_acquire) >= Eng::LIVEN) { E.liveDropped++; return "\"ok\":false,\"error\":\"too many live events\""; }
    Eng::LiveEv& e = E.liveQ[w % Eng::LIVEN];
    std::memcpy(e.id, id.c_str(), id.size() + 1); e.kind = k; e.a = (int)m.num("p", 60); e.v = (float)m.num("v", k == LV_ON ? 0.8 : 0);
    e.ns = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    E.lvW.store(w + 1, std::memory_order_release); E.liveIn++;
    return "\"ok\":true";
}
// task NP 23 (alengine 0.77): live MPE, the command thread's side ({"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press",
// "c":channel,"p":pitch,"v":value}); into the live queue as LV_M* (e.a = pitch | channel << 8), answered only with "req"
static std::string queueMpe(const Msg& m) {
    static const char* kinds[] = {"on", "off", "bend", "press"};
    const std::string t = m.str("t"), id = m.str("n");
    int k = -1; for (int i = 0; i < 4; i++) if (t == kinds[i]) k = i;
    if (k < 0) return "\"ok\":false,\"error\":\"t must be on, off, bend or press\"";
    if (id.empty() || id.size() >= sizeof(Eng::LiveEv::id)) return "\"ok\":false,\"error\":\"n must name a track\"";
    const double c = m.num("c", -1), p = m.num("p", 60), v = m.num("v", k == 0 ? 0.8 : 0);
    if (!std::isfinite(c) || c < 0 || c > 15) return "\"ok\":false,\"error\":\"c is the channel, 0 to 15\"";
    if (!std::isfinite(p) || !std::isfinite(v)) return "\"ok\":false,\"error\":\"p and v must be numbers\"";
    const uint64_t w = E.lvW.load(std::memory_order_relaxed);
    if (w - E.lvR.load(std::memory_order_acquire) >= Eng::LIVEN) { E.liveDropped++; return "\"ok\":false,\"error\":\"too many live events\""; }
    Eng::LiveEv& e = E.liveQ[w % Eng::LIVEN];
    std::memcpy(e.id, id.c_str(), id.size() + 1); e.kind = LV_MON + k;
    e.a = std::max(0, std::min(127, (int)std::lround(p))) | ((int)c << 8);
    e.v = (float)(k == 2 ? std::max(-48.0, std::min(48.0, v)) : std::max(0.0, std::min(1.0, v)));
    e.ns = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    E.lvW.store(w + 1, std::memory_order_release); E.liveIn++;
    return "\"ok\":true";
}
// task NB, item 6 (the user's report: one 30 ms block in 15 s): a block that took over half the buffer's time is noted with
// what was going on: knobs applied (1), automation set (2), live notes (4), a plug-in state read or write or a window
// opening (8), a project load (16). status: "slow":[{"us","budgetUs","why":[...],"agoMs"}]
static void slowNote(std::chrono::steady_clock::time_point t0, int frames, uint64_t pa0, uint64_t as0, uint64_t lv0) {
    const auto t1 = std::chrono::steady_clock::now();
    const double us = std::chrono::duration<double, std::micro>(t1 - t0).count(), budget = frames * 1e6 / std::max(1.0, E.rate.load());
    if (us <= budget * 0.5) return;
    uint32_t why = 0;
    if (E.parApplied.load(std::memory_order_relaxed) != pa0) why |= 1;
    if (E.autoSets.load(std::memory_order_relaxed) != as0) why |= 2;
    if (E.liveApplied.load(std::memory_order_relaxed) != lv0) why |= 4;
#ifdef AL_WITH_VST3
    if (vst3Busy.load(std::memory_order_relaxed) > 0) why |= 8;
#endif
    if (E.loadBusy.load(std::memory_order_relaxed)) why |= 16;
    const uint64_t n = E.slowN.load(std::memory_order_relaxed); Eng::Slow& x = E.slow[n % 8];
    x.us = (uint32_t)us; x.budgetUs = (uint32_t)budget; x.why = why;
    x.atMs = (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(t1.time_since_epoch()).count();
    E.slowN.store(n + 1, std::memory_order_release);
}
static std::string slowJson() {
    static const char* names[] = {"knobs", "automation", "live notes", "plug-in state or window", "project load"};
    const uint64_t n = E.slowN.load(std::memory_order_acquire);
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::string s = "\"slowBlocks\":" + std::to_string(n) + ",\"slow\":[";
    for (uint64_t i = n > 8 ? n - 8 : 0, k = 0; i < n; i++, k++) {
        const Eng::Slow& x = E.slow[i % 8]; std::string w = "["; bool f = true;
        for (int b = 0; b < 5; b++) if (x.why.load() & (1u << b)) { w += (f ? "" : ",") + jstr(names[b]); f = false; }
        s += (k ? "," : "") + std::string("{\"us\":") + std::to_string(x.us.load()) + ",\"budgetUs\":" + std::to_string(x.budgetUs.load()) + ",\"why\":" + w + "],\"agoMs\":" + std::to_string(now - x.atMs.load()) + "}";
    }
    return s + "]";
}
// task NB, the bridge: the project on the device's thread, quantum by quantum (128 frames) through a small buffer
// task NB, input monitoring (alengine 0.17): which nodes listen to the input now (device's thread, every callback).
// 'in' always; 'auto' (tape style) when the track is armed and the transport stands or records, so playback plays the take
static void monApply(BusGraph* g) {
    if (!g) { E.monLive.store(false, std::memory_order_relaxed); return; }
    const uint32_t gen = E.monGen.load(std::memory_order_acquire);
    if (gen != E.monSeen || (const void*)g != E.monGraph) {
        E.monSeen = gen; E.monGraph = g;
        for (size_t k = 0; k < g->nodes.size(); k++) if (cbOwns((int)k)) g->nodes[k].monOn = false;
        const int b = (int)(gen & 1); E.monMapN = std::min(E.monCnt[b], 64);
        for (int i = 0; i < E.monMapN; i++) { E.monMap[i] = -1; for (size_t k = 0; k < g->nodes.size(); k++) if (g->nodes[k].id == E.monCfg[b][i].id) { E.monMap[i] = (int)k; break; } }
        E.monAck.store(gen, std::memory_order_release);
    }
    const bool play = E.playing.load(std::memory_order_relaxed), rec = play && E.recArmed.load(std::memory_order_relaxed), in = E.monCh.load(std::memory_order_relaxed) > 0;
    bool any = false; const int b = (int)(E.monSeen & 1);
    for (int i = 0; i < E.monMapN; i++) {
        const int k = E.monMap[i]; if (k < 0 || k >= (int)g->nodes.size()) continue;
        const Eng::MonSlot& m = E.monCfg[b][i]; BusNode& nd = g->nodes[k];
        const bool on = in && (m.mode == 1 || m.mode == 3 || (m.mode == 2 && m.armed && (!play || rec)));   // task NP 25: 3 = "add"
        if (k < Eng::TBN && (on || m.armed)) E.tbDyn[k].store(1, std::memory_order_relaxed);   // task NB H26: armed or listening: the live path
        if (!cbOwns(k)) continue;
        nd.monOn = on; nd.monC0 = m.c0; nd.monC1 = m.c1;
        if (on) { nd.monAdd = m.mode == 3; nd.monGain = m.gain; }   // task NP 25 (kept while fading out)
        any = any || nd.monOn || nd.monG > 0.f;
    }
    E.monLive.store(any, std::memory_order_relaxed);
    if (!any) { E.monR.store(E.monW.load(std::memory_order_acquire), std::memory_order_release); E.monPrimed = false; }   // nobody listens: the input passes by
}
// one quantum of input for the listening tracks (device's thread)
static void monFetch(BusGraph* g) {
    if (!E.monLive.load(std::memory_order_relaxed)) { g->monIn = nullptr; return; }
    const int Q = std::min(g->quantum, 4096), M = Eng::MONS, mg = E.monMargin.load(std::memory_order_relaxed);
    const uint64_t w = E.monW.load(std::memory_order_acquire); uint64_t r = E.monR.load(std::memory_order_relaxed);
    float* d = E.monBuf.data(); g->monIn = d; g->monCh = E.monCh.load(std::memory_order_relaxed); g->monStride = M;
    if (!E.monPrimed) { if (w - r >= (uint64_t)mg) { r = w - (uint64_t)mg; E.monPrimed = true; } }       // start with the margin in hand
    else if (w - r > (uint64_t)(2 * mg + 2 * Q)) { r = w - (uint64_t)mg; E.monSkip++; }                    // fell behind: catch up
    if (E.monPrimed && w - r < (uint64_t)Q) { E.monPrimed = false; E.monUnder++; }                       // the input is late: a gap
    if (!E.monPrimed) { memset(d, 0, sizeof(float) * (size_t)Q * M); E.monR.store(r, std::memory_order_release); return; }
    for (int i = 0; i < Q; i++) memcpy(d + (size_t)i * M, E.monRing.data() + ((r + (uint64_t)i) % Eng::MONCAP) * M, sizeof(float) * M);
    E.monR.store(r + (uint64_t)Q, std::memory_order_release);
}
// task NB H26 (factored out by task HVO): the device's thread hands the playback nodes to the playback path from frame sk on.
// Every node must stand at sk (after a seek, or at playFrame between quanta). Returns false when the path cannot run.
static bool hvoArm(BusGraph* g, long long sk) {
        if (!(E.tbState.load(std::memory_order_acquire) == 1 && E.tbOn.load() && E.tbNodes == (int)g->nodes.size() && E.tbK > 0)) return false;
        {
            const int64_t nowNs = steadyNs();
            for (int i = 0; i < Eng::TBN; i++) {
                bool keep = false;
                if (i < (int)g->nodes.size()) { const BusNode& nd = g->nodes[i]; keep = (E.tbLastNote[i] && nowNs - E.tbLastNote[i] < 4000000000LL) || nd.monOn || nd.monG > 0.f; if (nd.inst) for (int k = 0; k < 128 && !keep; k++) keep = nd.liveHeld[k]; }
                E.tbDyn[i].store(keep ? 1 : 0, std::memory_order_relaxed);
            }
            std::fill(E.cbLive.begin(), E.cbLive.end(), (uint8_t)0);   // until the first slot says which are live, the device's thread touches none
            E.tbStart.store(sk); E.tbW.store(0); E.tbR.store(0); E.tbPrime = true; E.tbPrimes++; E.tbRuns++;
            E.cuK = -1; E.cuTick = 0; E.tbRetAt.store(-1); E.tbRetOk.store(-1); E.tbRetK.store(-1); std::fill(E.cuMask.begin(), E.cuMask.end(), (uint8_t)0);
            E.tbState.store(2, std::memory_order_release);
        }
        return true;
}
// one display report into its slot (audio thread; the meter thread reads it, see DrSlot)
static inline void drPut(Eng::DrSlot& d, const float* v, int m, uint32_t sq, uint16_t node, uint16_t slot) {
    for (int q = 0; q < m; q++) d.v[q].store(v[q], std::memory_order_relaxed);
    d.n.store((uint8_t)m, std::memory_order_relaxed); d.seq.store(sq, std::memory_order_relaxed);
    d.node.store(node, std::memory_order_relaxed); d.slot.store(slot, std::memory_order_relaxed);
}
// task PW 3: the devices' display reports (read-only calls, a few per track) into one table. 14 Dec 2026: with two buffers each audio
// thread collects only the tracks it runs itself (the device's thread: cbOwns; the playback thread: !live), because a report reads
// what the device's process() writes (ThreadSanitizer, nb_twobuf_check: Duck::drRead against Duck::process on the other thread).
static uint32_t drCollect(BusGraph* g, int n, Eng::DrSlot* tab, bool playbackPath, const uint8_t* live) {
    uint32_t dn = 0;
    for (int i = 0; i < n && dn < (uint32_t)Eng::DRN; i++) { BusNode& nd = g->nodes[i]; if (!nd.chain) continue;
        if (playbackPath ? live[i] != 0 : !cbOwns(i)) continue;
        for (size_t k = 0; k < nd.chain->size() && k < 65535 && dn < (uint32_t)Eng::DRN; k++) { ChainSlot& s = nd.chain->slot(k); if (!s.on) continue;
            uint32_t sq = 0; float dv[Processor::DR_MAX]; const int m = s.dev->proc().drRead(dv, sq);
            if (m <= 0) continue; drPut(tab[dn], dv, std::min(m, Processor::DR_MAX), sq, (uint16_t)i, (uint16_t)k); dn++; } }
    for (int i = 0; i < n && dn < (uint32_t)Eng::DRN; i++) { BusNode& nd = g->nodes[i]; if (!nd.inst || nd.instByp) continue;   // task NB 0.79: instruments' reports
        if (playbackPath ? live[i] != 0 : !cbOwns(i)) continue;
        uint32_t sq = 0; float dv[Processor::DR_MAX]; const int m = nd.inst->drRead(dv, sq);
        if (m <= 0) continue; drPut(tab[dn], dv, std::min(m, Processor::DR_MAX), sq, (uint16_t)i, Eng::DR_INST); dn++; }
    return dn;
}
// task OVS (14 Dec 2026): one quantum while the transport stands (device's thread), into E.qL/E.qR. Rendered: a node with a key
// in the last 10 s, a held key or a live MPE lane still ringing, a monitored node, a node holding a plug-in while plug-ins are kept
// called (keep), and everything those feed (liveClosure: groups, returns, sidechain takers, second outputs). Every other node reads
// silence and stands still. Before, one pad hit while stopped rendered every track and device of the song here for 10 s (50 tracks
// on the cloud runner: 8.1 ms per 5.3 ms block, the Intel MacBook's 149 %). A node is never cut while it sounds: it stays in the set
// for 10 s after its last key, as the old whole-graph tail did.
static void ovsQuantum(BusGraph* g, long long pf, bool keep) {
    const size_t N = g->nodes.size(); const size_t pos = (size_t)std::max(0LL, pf);
    if (E.ovsOff || N > (size_t)Eng::TBN || g->quantum > Eng::OVSZ) { g->renderQuantum(pos, E.qL.data(), E.qR.data()); E.ovsFull++; return; }
    const int64_t now = steadyNs(); const long ring = (long)g->sr;
    for (size_t i = 0; i < N; i++) {
        const BusNode& nd = g->nodes[i];
        bool w = (E.tbLastNote[i] && now - E.tbLastNote[i] < 10000000000LL) || nd.monOn || nd.monG > 0.f || (keep && nd.plug);
        if (!w && nd.inst) { for (int k = 0; k < 128 && !w; k++) w = nd.liveHeld[k] != 0; for (const auto& x : nd.npLv) if (x.held || x.quiet < ring) { w = true; break; } }
        E.ovsWant[i] = w ? 1 : 0; E.ovsMask[i] = 0;
    }
    if (E.ovsCold) {   // the master chain still holds the song's last moment (a limiter's look-ahead): one quantum of silence through it first, not heard
        E.ovsCold = false;
        for (size_t i = 0; i < N; i++) { E.ovsSrcL[i] = E.ovsZero; E.ovsSrcR[i] = E.ovsZero; }
        g->renderLive(pos, E.ovsMask /* all zero here: no node, only the master chain */, E.ovsSrcL, E.ovsSrcR, E.qL.data(), E.qR.data());
    }
    g->liveClosure(E.ovsWant, E.ovsMask);
    uint64_t n = 0;
    for (size_t i = 0; i < N; i++) {
        if (E.ovsMask[i]) { E.ovsSrcL[i] = g->ownL[i]; E.ovsSrcR[i] = g->ownR[i]; n++; if (E.ovsStale[i]) { E.ovsStale[i] = 0; g->nodes[i].ovsRamp = true; } }
        else { E.ovsSrcL[i] = E.ovsZero; E.ovsSrcR[i] = E.ovsZero; }
    }
    g->renderLive(pos, E.ovsMask, E.ovsSrcL, E.ovsSrcR, E.qL.data(), E.qR.data());
    E.ovsQuanta++; E.ovsNodes += n;
}
static void renderProject(float* L, float* R, int frames) {
    BusGraph* g = E.graph;
    PWK.begin(g && g->ctx.lineBpm() > 0 ? g->sr * 60.0 / g->ctx.lineBpm() : 0);   // task PW 5: a new click set, this callback's clicks
    NPC.begin();   // task NP 29: the count-in set a 'play' handed over
    applyParams(g);
    pvApplyOwn(g, false, nullptr);   // task VE3: values by handle
    mgTakeNext();   // task VE7: a graph the command thread handed over is the current one from this callback on, also while the song stands
                    // (before, a set sent while stopped was taken at the first played quantum: the playback path rendered its first slots ahead with the old one)
    monApply(g);   // task NB, input monitoring
    applyLive(g);   // task NB, live notes
    if (g) {   // task NB, meters: a new period asked for: hand over the sums (no lock, no allocation)
        const uint32_t tk = E.mtTick.load(std::memory_order_acquire);
        if (tk != E.mtSeen) {
            const auto t0 = std::chrono::steady_clock::now();
            E.mtSeen = tk; const int n = (int)std::min<size_t>(g->nodes.size(), Eng::MTN);
            for (int i = 0; i < n; i++) {
                BusNode& nd = g->nodes[i]; Eng::MtSlot& m = E.mt[i];
                const double k = nd.mtN ? 1.0 / nd.mtN : 0, el = nd.mtSsL * k, er = nd.mtSsR * k;
                m.pkL.store(nd.mtPkL, std::memory_order_relaxed); m.pkR.store(nd.mtPkR, std::memory_order_relaxed);
                m.rmsL.store((float)std::sqrt(el), std::memory_order_relaxed); m.rmsR.store((float)std::sqrt(er), std::memory_order_relaxed);
                m.corr.store(el * er > 1e-14 ? (float)(nd.mtSlr * k / std::sqrt(el * er)) : 0.f, std::memory_order_relaxed);
                if (tk % 3 == 0 && E.scWanted.load(std::memory_order_relaxed)) {   // task NB scopes: about 20 times a second
                    Eng::ScSlot& c = E.sc[i]; const float pk = std::max(nd.mtPkL, nd.mtPkR); c.ok = pk > 1e-5f ? 1 : 0; c.pk = pk;
                    if (c.ok) { const uint32_t w = nd.scW; for (int f = 0; f < BusNode::SCN; f++) { const uint32_t k = (w + (uint32_t)f) & (BusNode::SCN - 1); c.L[f] = nd.scL[k]; c.R[f] = nd.scR[k]; } }
                }
                nd.mtPkL = nd.mtPkR = 0; nd.mtSsL = nd.mtSsR = nd.mtSlr = 0; nd.mtN = 0;
            }
            E.mtNodes.store((uint32_t)n, std::memory_order_relaxed);
            E.drN.store(drCollect(g, n, E.dr, false, nullptr), std::memory_order_relaxed);   // task PW 3: the devices' display reports, of the tracks this thread runs
            if (tk % 3 == 0 && E.scWanted.load(std::memory_order_relaxed)) E.scPub.store(tk, std::memory_order_release);   // task NB scopes
            E.mtPubGen.store(E.gen, std::memory_order_release);
            E.mtPubNs += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); E.mtPubs++;
        }
    }
    if (E.hushReq.exchange(false, std::memory_order_acq_rel)) {   // task VKS (Ilja 14 Dec): Stop again ends every sound at once
        if (E.playing.load()) { E.playing = false; E.stopReq = false; E.fade = 240; }   // still playing: the same 5 ms fade as Stop
        E.hushPend = true; E.hushes++;
    }
    if (E.hushPend && !E.playing.load() && E.fade == 0) {   // the notes, held keys, pedal and delay lines end; the live gain fades in 64 samples
        E.hushPend = false; E.liveIdle = 0; E.liveStopped = true;
        if (g) {
            for (auto& n : g->nodes) if (n.inst) {
                E.liveHeldN -= n.npClear();
                for (int k = 0; k < 128; k++) n.liveHeld[k] = 0;
                n.inst->allNotesOff(0); n.chordClear(); n.inst->control(1, 1, 0);
            }
            g->clearDelays();
        }
        E.liveHeldN = 0;
    }
    const bool on = E.playing.load();
    applyLiveDeferred(g);   // task NB H26
    {   // task NB H26: stopped, or a jump asked while the playback path runs: it stops first (silence until it has, well under a quantum)
        const int st = E.tbState.load(std::memory_order_acquire);
        const bool jump = E.seekReq.load(std::memory_order_relaxed) >= 0;
        if (st == 2 && ((!on && E.fade == 0) || jump)) { int x = 2; E.tbState.compare_exchange_strong(x, 3); }
        if (E.tbState.load(std::memory_order_acquire) == 3) { E.outPub.store(-1); memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames); return; }
    }
    if (g && !on && E.fade == 0) {   // task NB, live notes: the transport stands; render for live keys only
        if (!E.liveStopped) {        // just stopped: the clips' notes end; keys still held sound on
            E.liveStopped = true; E.qRead = E.qFill = 0; E.liveGain = E.liveHeldN > 0 ? 1.f : 0.f;
            E.ovsCold = E.liveHeldN == 0; std::fill(E.ovsStale, E.ovsStale + Eng::TBN, (uint8_t)(E.liveHeldN == 0 ? 1 : 0));   // task OVS: the song's state stays frozen until a key renders a track again
            if (E.liveHeldN == 0) E.liveIdle = 0;   // task VKS: a key played while the song ran no longer keeps the whole song's tails sounding for 10 s   // task NB RL1: after Stop the tails stay muted, as before
            for (auto& n : g->nodes) if (n.inst) { n.inst->allNotesOff(0); n.chordClear(); for (int k = 0; k < 128; k++) if (n.liveHeld[k]) n.nOn(0, k, 0.8, -1, g->quantum, g->sr); }
        }
        const bool audible = E.liveIdle > 0 || E.liveHeldN > 0 || E.monLive.load(std::memory_order_relaxed);   // alengine 0.17: or a track listens to the input
        const bool keep = E.plugKeep.load(std::memory_order_relaxed) && !E.bouncing.load(std::memory_order_relaxed);   // task NB RL1 (an export shares the plug-ins)
        if (audible || keep || E.liveGain > 0.f) {   // task VKS: a tail that ends fades out (64 samples) instead of being cut
            g->liveOnly = true; E.wasLiveOnly = true;
            const long long pf = E.playFrame.load(std::memory_order_relaxed);
            const float tgt = audible ? 1.f : 0.f;
            for (int i = 0; i < frames; i++) {
                if (E.qRead >= E.qFill) { monFetch(g); if (applyAutoStand(g, std::max(0LL, pf))) E.modQ++;   // task VE7: the hand's base, the macros, an idle graph's sources
                    ovsQuantum(g, pf, keep); E.qRead = 0; E.qFill = g->quantum; if (!audible) E.keepQuanta++; }   // task OVS: the nodes that can sound
                if (E.liveGain != tgt) E.liveGain = tgt > E.liveGain ? std::min(1.f, E.liveGain + 1.f / 64) : std::max(0.f, E.liveGain - 1.f / 64);
                L[i] = E.qL[E.qRead] * E.liveGain; R[i] = E.qR[E.qRead] * E.liveGain; E.qRead++;
            }
            if (E.liveHeldN == 0 && E.liveIdle > 0) E.liveIdle -= frames;
            return;
        }
        E.liveGain = 0.f; E.ovsCold = true;   // task OVS: silent now; the next render starts with the master chain flushed
    }
    if (!g || (!on && E.fade == 0)) { memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames); return; }
    const long long sk = E.seekReq.exchange(-1);
    if (sk >= 0) {
        if (E.wasLiveOnly) { g->liveOnly = false; E.wasLiveOnly = false; g->clearDelays(); }   // task NB, live notes
        E.liveStopped = false;
        g->seek((size_t)sk); E.playFrame = sk; E.qRead = E.qFill = 0; E.fade = 0;
        for (auto& n : g->nodes) if (n.inst) for (int k = 0; k < 128; k++) if (n.liveHeld[k]) n.nOn(0, k, 0.8, -1, g->quantum, g->sr);   // a held key goes on sounding
        // task NB H26: from here the playback thread renders the playback nodes ahead (the device's thread has just set every
        // node to the jump, so both start from the same place). Live: the page's tracks, armed or listening ones, and keys
        // played in the last 4 s; the rest goes (back) to the playback path.
        E.tbRearm = false; E.tbPrimeSpin = false; hvoArm(g, sk);   // task HVO: the arming is shared with the re-arm after a reload
    }
    else if (on && E.tbRearm.load(std::memory_order_acquire) && E.fade == 0 && E.waitFrames.load(std::memory_order_relaxed) == 0 && !E.tbDrain.load(std::memory_order_acquire)) {
        E.tbRearm = false;   // task HVO: after a reload while playing, the playback path takes its nodes back from the frame the sound stands on
        if (hvoArm(g, E.playFrame.load(std::memory_order_relaxed))) { E.tbPrimeSpin = true; E.tbRearms++; }
    }
    // task NB, recording: the graph frame of the next sample handed to the device, and now
    if (on && !E.tbPrime) { E.outPub.store(E.playFrame.load(std::memory_order_relaxed) - (E.qFill - E.qRead) - E.waitFrames.load(std::memory_order_relaxed)); E.outFpb.store(g->sr * 60.0 / g->ctx.lineBpm());
              E.outPubNs.store((int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
    else E.outPub.store(-1);
    bool two = E.tbState.load(std::memory_order_acquire) == 2;   // task NB H26 (task SM: no longer const, see the drain below)
    const int FADE = 240;                   // 5 ms at 48 kHz
    if (E.stopReq.exchange(false)) { E.fade = FADE; E.playing = false; }
    for (int i = 0; i < frames; i++) {
        if (!E.playing.load(std::memory_order_relaxed) && E.fade == 0) { L[i] = R[i] = 0.f; continue; }
        if (E.waitFrames.load(std::memory_order_relaxed) > 0) { NPC.at(i, E.waitFrames.load(std::memory_order_relaxed)); E.waitFrames--; L[i] = R[i] = 0.f; continue; }   // task NP 29: the count-in
        // task SM: a reload waits (tbDrain); once the playback path is idle and its queue is played out (or nothing was queued
        // yet), this thread goes on alone from here: every node is at playFrame, so the new graph can take their state over
        if (E.qRead >= E.qFill && two && E.tbDrainIdle.load(std::memory_order_acquire) && (E.tbPrime || E.tbR.load(std::memory_order_relaxed) >= E.tbW.load(std::memory_order_acquire))) {
            int x = 2; E.tbState.compare_exchange_strong(x, 1, std::memory_order_acq_rel);
            std::fill(E.cbLive.begin(), E.cbLive.end(), (uint8_t)1); E.tbPrime = false; two = false; E.tbDrains++;
        }
        if (E.qRead >= E.qFill && two) {   // task NB H26: the next quantum from the playback path's queue, the live nodes rendered now
            const uint64_t r = E.tbR.load(std::memory_order_relaxed); uint64_t w = E.tbW.load(std::memory_order_acquire);
            if (E.tbPrime && E.tbPrimeSpin) {   // task HVO: a re-arm mid-song waits here for the first two slots instead of a gap
                E.tbPrimeSpin = false; const uint64_t need = (uint64_t)std::max(1, std::min(E.tbD.load(std::memory_order_relaxed), 2));
                const auto t0 = std::chrono::steady_clock::now();
                while (w - r < need && std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(3)) w = E.tbW.load(std::memory_order_acquire);
                if (w > r) E.tbPrime = false; else E.tbRearmGaps++;
            }
            if (E.tbPrime) {   // the first quanta are in hand before the sound starts (a few ms after Play)
                if (w - r < (uint64_t)std::max(1, std::min(E.tbD.load(std::memory_order_relaxed), 4))) { E.tbPrimeFrames++; L[i] = R[i] = 0.f; continue; }
                E.tbPrime = false;
            }
            if (r >= w) { E.tbLate++; for (; i < frames; i++) L[i] = R[i] = 0.f; break; }   // the playback path ran out: a gap, counted (R7)
            Eng::TbSlot& sl = E.tbQ[r % (uint64_t)E.tbK];
            const long long pf = sl.frame; const int Q = g->quantum; const size_t N = g->nodes.size();
            if (pf != E.playFrame.load(std::memory_order_relaxed)) g->seekSome((size_t)pf, E.cbLive.data(), 1);   // the loop's wrap, for the live nodes
            int nl = 0;
            for (size_t k = 0; k < N; k++) {
                if (sl.live[k] && !E.cbLive[k] && r > 0 && !(k < E.cuMask.size() && E.cuMask[k])) E.tbHandovers++;   // the first slot after Play is no hand-over
                E.cbLive[k] = sl.live[k]; nl += sl.live[k];
                if (sl.live[k]) { E.cbSrcL[k] = g->ownL[k]; E.cbSrcR[k] = g->ownR[k]; }
                else { E.cbSrcL[k] = sl.data.data() + k * 2 * (size_t)Q; E.cbSrcR[k] = E.cbSrcL[k] + Q; }
            }
            if (cuStep(g, r, sl)) nl--;   // task NB H26 step 3: a quiet live node on its way back plays from the catch-up ring
            E.tbLiveN.store(nl, std::memory_order_relaxed); E.tbPlayN.store((int)N - nl, std::memory_order_relaxed);
            applyLiveDeferred(g);
            applyAuto(g, pf);
            applyClips(g, pf, 1, nullptr);   // task NB launch
            monFetch(g);
            g->renderLive((size_t)pf, E.cbLive.data(), E.cbSrcL.data(), E.cbSrcR.data(), E.qL.data(), E.qR.data());
            E.tbR.store(r + 1, std::memory_order_release);
            E.qRead = 0; E.qFill = sl.n;
            E.playFrame.store(pf + E.qFill, std::memory_order_relaxed); E.projQuanta++; E.modQ++;
        }
        if (E.qRead >= E.qFill) {
            long long pf = E.playFrame.load(std::memory_order_relaxed);
            const long long la = E.loopA.load(std::memory_order_relaxed), lb = E.loopB.load(std::memory_order_relaxed);
            if (la >= 0 && lb > la && pf >= lb) { g->seek((size_t)la); pf = la; }
            applyAuto(g, pf);   // task NB, automation in the engine
            applyClips(g, pf, 0, nullptr);   // task NB launch
            monFetch(g);        // task NB, input monitoring
            g->renderQuantum((size_t)pf, E.qL.data(), E.qR.data());
            E.qRead = 0; E.qFill = g->quantum;
            if (la >= 0 && lb > la && pf < lb && pf + g->quantum > lb) E.qFill = (int)(lb - pf);   // the loop's end, to the frame
            E.playFrame.store(pf + E.qFill, std::memory_order_relaxed); E.projQuanta++; E.modQ++;
        }
        float a = E.qL[E.qRead], b = E.qR[E.qRead]; E.qRead++;
        if (E.playing.load(std::memory_order_relaxed)) PWK.at(i, E.playFrame.load(std::memory_order_relaxed) - E.qFill + E.qRead - 1);   // task PW 5
        if (E.fade > 0) { const float k = (float)E.fade / FADE; a *= k; b *= k; E.fade--; }
        L[i] = a; R[i] = b;
    }
}

static void render(void*, float** out, int, int frames) {
    E.cbInNs.store(steadyNs(), std::memory_order_relaxed);   // task OVS: the watchdog's 'ping' sees a callback that never ends
    E.inRender.store(1);
    int src = E.source.load();
    if (src == 0 && E.stSwap.load()) {   // task SM: a reload is swapping the graph in: wait for it (at most 5 ms), then play on
        E.inSpin.store(1);
        const auto t0 = std::chrono::steady_clock::now();
        while (E.stSwap.load() && E.source.load() == 0 && std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(5)) {}
        src = E.source.load(); E.inSpin.store(0);
        if (src == 4) E.stWaits++; else E.stGaps++;
    }
    if (src == 1) {
        double inc = 440.0 / E.rate.load();
        for (int i = 0; i < frames; i++) { float v = (float)(std::sin(E.tonePhase * 6.283185307179586) * 0.1); out[0][i] = v; out[1][i] = v; E.tonePhase += inc; if (E.tonePhase >= 1) E.tonePhase -= 1; }
    } else if (src == 2 && E.file.frames()) {
        size_t n = E.file.frames(), p = E.filePos.load();
        for (int i = 0; i < frames; i++) { out[0][i] = E.file.data[2 * p]; out[1][i] = E.file.data[2 * p + 1]; if (++p >= n) p = 0; }
        E.filePos.store(p);
    } else if (src == 3 && E.rateOk.load()) {
        E.ring.read(out[0], out[1], (size_t)frames);
    } else if (src == 3) {   // the page renders at another rate: silence, never sound at the wrong speed
        E.mismatchFrames += E.ring.drain();
        memset(out[0], 0, sizeof(float) * frames); memset(out[1], 0, sizeof(float) * frames);
    } else if (src == 4) {
        const auto t0 = std::chrono::steady_clock::now(); const uint64_t pa0 = E.parApplied.load(std::memory_order_relaxed), as0 = E.autoSets.load(std::memory_order_relaxed), lv0 = E.liveApplied.load(std::memory_order_relaxed);
        renderProject(out[0], out[1], frames);
        slowNote(t0, frames, pa0, as0, lv0);
    } else { memset(out[0], 0, sizeof(float) * frames); memset(out[1], 0, sizeof(float) * frames); }
    // task NB-R4 (review C6): NaN and infinity become silence, anything past full scale is held at full scale. Every legal
    // sample (-1 to 1, and -0) passes untouched, so this costs nothing in bit-perfect terms.
    uint32_t nf = 0, cl = 0;
    for (int c = 0; c < 2; c++) { float* o = out[c]; for (int i = 0; i < frames; i++) { float x = o[i]; if (!std::isfinite(x)) { o[i] = 0.f; nf++; } else if (x > 1.f) { o[i] = 1.f; cl++; } else if (x < -1.f) { o[i] = -1.f; cl++; } } }
    if (nf) E.nonFinite += nf;
    if (cl) E.clipped += cl;
    float pk = E.peak.load();
    for (int i = 0; i < frames; i++) { float a = std::fabs(out[0][i]), b = std::fabs(out[1][i]); if (a > pk) pk = a; if (b > pk) pk = b; }
    E.peak.store(pk);
    if (src == 4) {   // task NB, meters: what the device plays, for the master's meters and views
        uint64_t w = E.mrW.load(std::memory_order_relaxed);
        for (int i = 0; i < frames; i++) { const size_t k = (size_t)(w + i) & (Eng::MRN - 1); E.mrL[k] = out[0][i]; E.mrR[k] = out[1][i]; }
        E.mrW.store(w + (uint64_t)frames, std::memory_order_release);
        NPR.push(out[0], out[1], frames);   // task NP 26: the sound buffer, at the meters' point (before listening and click)
        NPL.process(out[0], out[1], frames, E.rate.load());   // task NP 15b: after the meters' samples, as the web's MON
        PWK.mix(out[0], out[1], frames);   // task PW 5: the click, past the meters and the listening stage (as the web click)
        NPC.mix(out[0], out[1], frames);   // task NP 29: the count-in's clicks, at the same point
    }
    E.inRender.store(0);
    E.cbOutNs.store(steadyNs(), std::memory_order_relaxed); E.cbInNs.store(0, std::memory_order_relaxed);   // task OVS
}

// task NB FX run 47: the analysis devices' part of a meter line. Per device of the playing project (by the page's id): the
// Loudness and Meter readings of every 100 ms hop that ended since the last line ("m", the page's al-meter messages), and
// for the Spectrum, Tuner and Meter the frames that passed (16-bit, base64, at most 8192 frames a line). The readings'
// state is kept by id, so reloading the project (a knob that rebuilds, another device added) does not restart them.
struct TapRead {
    struct St { std::weak_ptr<tap::Ring> ring; uint64_t rd = 0; tap::Meter met; double rate = 0; int kind = 0; std::chrono::steady_clock::time_point seen; };
    std::map<std::string, St> st; std::vector<int16_t> pcm;
    std::string line(double rate) {
        std::vector<std::shared_ptr<tap::Ring>> live; std::vector<std::string> resets;
        { auto& g = tap::registry(); std::lock_guard<std::mutex> l(g.m);
          for (auto& w : g.list) if (auto r = w.lock()) live.push_back(r);
          resets.swap(g.resets); }
        if (live.empty() && st.empty()) return "";
        const auto now = std::chrono::steady_clock::now();
        for (auto& r : live) {   // newest last: a project being loaded takes over its ids
            St& s = st[r->id];
            if (s.ring.lock() != r) { s.ring = r; s.rd = r->w.load(std::memory_order_acquire); }   // task NB 1.31: weak (a device built for a reload and dropped by task SM's hand-over no longer holds the id)
            if (s.kind != r->kind) { s.kind = r->kind; s.rate = 0; }
            s.seen = now;
        }
        for (auto& id : resets) { auto it = st.find(id); if (it != st.end()) it->second.met.reset(); }
        std::string out;
        for (auto it = st.begin(); it != st.end();) {
            St& s = it->second;
            if (now - s.seen > std::chrono::seconds(10)) { it = st.erase(it); continue; }   // the device was removed
            const std::shared_ptr<tap::Ring> rp = s.ring.lock(); if (!rp) { ++it; continue; }
            tap::Ring& r = *rp; const uint64_t w = r.w.load(std::memory_order_acquire);
            if (w - s.rd > tap::Ring::N / 2) s.rd = w - tap::Ring::N / 2;
            const uint64_t n = w - s.rd;
            const bool meas = s.kind == tap::LOUD || s.kind == tap::MEASURE, smp = s.kind != tap::LOUD;
            if (meas && s.rate != rate) { s.met.setRate(rate); s.rate = rate; }
            s.met.out.clear();
            const uint64_t from = n > 8192 ? w - 8192 : s.rd;
            pcm.clear();
            for (uint64_t f = s.rd; f < w; f++) {
                const size_t k = (size_t)f & (tap::Ring::N - 1); const float l = r.L[k], rr = r.R[k];
                if (meas) s.met.push(l, rr);
                if (smp && f >= from) { pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, l)) * 32767.f)); pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, rr)) * 32767.f)); }
            }
            s.rd = w;
            if (n > 0 || !s.met.out.empty()) {
                out += (out.empty() ? "" : ",") + jstr(it->first) + ":{\"k\":" + std::to_string(s.kind) + ",\"n\":" + std::to_string(n);
                if (!s.met.out.empty()) out += ",\"m\":[" + s.met.out + "]";
                if (!pcm.empty()) out += ",\"s\":\"" + base64((const uint8_t*)pcm.data(), pcm.size() * sizeof(int16_t)) + "\"";
                out += "}";
            }
            ++it;
        }
        return out.empty() ? "" : ",\"tap\":{" + out + "}";
    }
};

// task NB, meters (alengine 0.14): about 60 times a second one {"ev":"meters"} line: per node (the scene's order, ids sent
// with each new project and every 2 s) peak and RMS per channel and correlation, after the fader and pan; on the master
// the same plus the true peak (4x), momentary and short-term LUFS, and the samples played since the last line (16-bit,
// base64, at most 4096 frames) for the page's spectrum, stereo field and scopes. Off the device's thread: it only hands
// over sums. While nothing sounds, one line every 250 ms.
static void meterLoop() {
    Loudness lu; TruePeak tp; double luRate = 0; uint64_t rd = 0, sentGen = UINT64_MAX; int quietN = 0;
    auto idT = std::chrono::steady_clock::now(); auto next = std::chrono::steady_clock::now();
    std::vector<int16_t> pcm; std::string line; line.reserve(16384);
    TapRead taps;   // task NB FX run 47
    std::vector<std::string> diIdsL;   // task NB 0.79
    std::vector<std::vector<std::string>> drIdsL; uint64_t drGen = UINT64_MAX; std::map<uint32_t, uint32_t> drSeen;   // task PW 3
    PvRep pvRep; uint64_t pvTick = 0;   // task VE8: the value report, every second meter period
    auto f4 = [](double v) { char b[24]; if (!(v > 1e-7)) return std::string("0"); snprintf(b, sizeof b, "%.4g", v); return std::string(b); };
    while (E.mtRun.load()) {
        next += std::chrono::microseconds(16667);
        std::this_thread::sleep_until(next);
        const auto now = std::chrono::steady_clock::now();
        if (now - next > std::chrono::milliseconds(100)) next = now;
        al::inst::vxkDrain([](const std::string& l) { say(l); });   // task NP 13b: the Mouth Kit's hits (playing or not)
        al::npsg::drain([](const std::string& l) { say(l); }, E.rate.load());   // task NP 21: user and script devices' read-outs
        if (E.source.load() != 4 || !E.mtWanted.load()) { rd = E.mrW.load(std::memory_order_acquire); quietN = 0; continue; }
        const auto t0 = std::chrono::steady_clock::now();
        // the nodes' last period (handed over at the callback after the previous tick), then ask for the next one
        const uint64_t pg = E.mtPubGen.load(std::memory_order_acquire); const uint32_t nn = E.mtNodes.load(std::memory_order_relaxed);
        std::string ids; uint64_t gen;
        { std::lock_guard<std::mutex> l(E.mtIdM); gen = E.mtGen; if (gen != sentGen || now - idT > std::chrono::seconds(2)) ids = E.mtIds; }
        bool any = false;
        std::string t = "[";
        if (pg == gen) for (uint32_t i = 0; i < nn; i++) {
            Eng::MtSlot& m = E.mt[i];
            const float a = m.pkL.load(std::memory_order_relaxed), b = m.pkR.load(std::memory_order_relaxed);
            if (a > 1e-6f || b > 1e-6f) any = true;
            t += (i ? "," : "") + f4(a) + "," + f4(b) + "," + f4(m.rmsL.load(std::memory_order_relaxed)) + "," + f4(m.rmsR.load(std::memory_order_relaxed)) + "," + jnum(std::round(m.corr.load(std::memory_order_relaxed) * 1000) / 1000);
        }
        t += "]";
        // task NB scopes (alengine 0.63): the sounding nodes' last 256 frames, about 20 times a second, as "ts":[[node index,
        // scale, base64 of 256 interleaved L R signed bytes (sample / scale * 127)], ...]; read before mtTick moves on
        std::string ts;
        { const uint32_t sp = E.scPub.load(std::memory_order_acquire);
          if (pg == gen && sp != E.scSeen) { E.scSeen = sp; uint8_t q[2 * BusNode::SCN];
            for (uint32_t i = 0; i < nn; i++) { const Eng::ScSlot& c = E.sc[i]; if (!c.ok) continue;
                float m = 1e-9f; for (int f = 0; f < BusNode::SCN; f++) m = std::max(m, std::max(std::fabs(c.L[f]), std::fabs(c.R[f])));
                const float k = 127.f / m;
                for (int f = 0; f < BusNode::SCN; f++) { q[2 * f] = (uint8_t)(int8_t)std::lrint(std::max(-127.f, std::min(127.f, c.L[f] * k))); q[2 * f + 1] = (uint8_t)(int8_t)std::lrint(std::max(-127.f, std::min(127.f, c.R[f] * k))); }
                ts += (ts.empty() ? "" : ",") + std::string("[") + std::to_string(i) + "," + f4(m) + ",\"" + base64(q, sizeof q) + "\"]";
            } } }
        E.mtTick.fetch_add(1, std::memory_order_release);
        // the master's new samples
        const double rate = E.rate.load() > 0 ? E.rate.load() : 48000;
        if (rate != luRate) { lu.setRate(rate); tp.reset(); luRate = rate; }
        const uint64_t w = E.mrW.load(std::memory_order_acquire);
        if (w - rd > Eng::MRN / 2) rd = w - Eng::MRN / 2;   // behind (a line was late): keep up
        const uint64_t n = w - rd;
        float pkL = 0, pkR = 0, tpL = 0, tpR = 0; double sl = 0, sr2 = 0, slr = 0;
        const uint64_t sendFrom = n > 4096 ? w - 4096 : rd;
        pcm.clear(); pcm.reserve((size_t)(w - sendFrom) * 2);
        for (uint64_t f = rd; f < w; f++) {
            const size_t k = (size_t)f & (Eng::MRN - 1); const float l = E.mrL[k], r = E.mrR[k];
            pkL = std::max(pkL, std::fabs(l)); pkR = std::max(pkR, std::fabs(r)); sl += (double)l * l; sr2 += (double)r * r; slr += (double)l * r;
            tp.push(l, r, tpL, tpR); lu.push(l, r);
            if (f >= sendFrom) { pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, l)) * 32767.f)); pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, r)) * 32767.f)); }
        }
        rd = w;
        if (pkL > 1e-6f || pkR > 1e-6f) any = true;
        quietN = any ? 0 : quietN + 1;
        const std::string pvs = (pvTick++ & 1) ? std::string() : pvReport(pvRep);   // task VE8: 30 a second, what moved
        if (!any && quietN > 2 && quietN % 15 && pvs.empty()) continue;   // silence: a line every 250 ms (task VE8: unless a value moved)
        tpL = std::max(tpL, pkL); tpR = std::max(tpR, pkR);
        const double k = n ? 1.0 / (double)n : 0, el = sl * k, er = sr2 * k;
        line = "{\"ev\":\"meters\",\"g\":" + std::to_string(gen) + ",\"sr\":" + jnum(rate) + ",\"n\":" + std::to_string(n) + ",\"playing\":" + tf(E.playing.load()) + ",\"t\":" + t +
               ",\"m\":[" + f4(pkL) + "," + f4(pkR) + "," + f4(std::sqrt(el)) + "," + f4(std::sqrt(er)) + "," + jnum(el * er > 1e-14 ? std::round(slr * k / std::sqrt(el * er) * 1000) / 1000 : 0) + "," +
               f4(tpL) + "," + f4(tpR) + "," + jnum(std::round(lu.over(4) * 10) / 10) + "," + jnum(std::round(lu.over(30) * 10) / 10) + "]";
        if (!ids.empty()) { line += ",\"ids\":" + ids; sentGen = gen; idT = now; }
        if (!ts.empty()) line += ",\"ts\":[" + ts + "]";   // task NB scopes
        line += taps.line(rate);   // task NB FX run 47: the analysis devices
        line += al::eqs::reader().line(rate, [](const uint8_t* b, size_t n) { return base64(b, n); }, [](const std::string& s) { return jstr(s); });   // task EQS S1
        if (pg == gen) {   // task PW 3 (alengine 0.70): the devices' display reports that are new since the last line
            if (drGen != gen) { std::lock_guard<std::mutex> l(E.mtIdM); drIdsL = E.drIds; diIdsL = E.diIds; drGen = gen; drSeen.clear(); }
            std::string dr, di; const uint32_t dn1 = std::min<uint32_t>(E.drN.load(std::memory_order_relaxed), (uint32_t)Eng::DRN);
            const int tbs = E.tbState.load(std::memory_order_acquire);   // the playback thread's table counts only while it runs (two buffers)
            const uint32_t dn = dn1 + ((tbs == 2 || tbs == 3) ? std::min<uint32_t>(E.drN2.load(std::memory_order_relaxed), (uint32_t)Eng::DRN) : 0);
            for (uint32_t j = 0; j < dn; j++) { const Eng::DrSlot& ds = j < dn1 ? E.dr[j] : E.dr2[j - dn1];
                struct { uint32_t seq; uint16_t node, slot; uint8_t n; } d{ds.seq.load(std::memory_order_relaxed), ds.node.load(std::memory_order_relaxed), ds.slot.load(std::memory_order_relaxed), (uint8_t)std::min<int>(ds.n.load(std::memory_order_relaxed), Processor::DR_MAX)};
                const bool isI = d.slot == Eng::DR_INST;   // task NB 0.79: an instrument's report, under its track's id
                if (isI ? d.node >= diIdsL.size() : (d.node >= drIdsL.size() || d.slot >= drIdsL[d.node].size())) continue;
                const std::string& id = isI ? diIdsL[d.node] : drIdsL[d.node][d.slot];
                if (id.empty() || !al::npsg::idOk(id)) continue;
                const uint32_t key = (uint32_t)d.node << 16 | d.slot; auto it = drSeen.find(key);
                const uint32_t was = it == drSeen.end() ? d.seq - 1 : it->second, dd = d.seq - was; if (!dd) continue; drSeen[key] = d.seq;
                std::string& o = isI ? di : dr;
                o += (o.empty() ? "" : ",") + std::string("\"") + id + "\":[" + std::to_string(std::min<uint32_t>(dd, 16));
                for (int q = 0; q < d.n; q++) { char b[24]; const float vq = ds.v[q].load(std::memory_order_relaxed); snprintf(b, sizeof b, ",%.4g", std::isfinite(vq) ? (double)vq : 0.0); o += b; }
                o += "]"; }
            if (!dr.empty()) { line += ",\"dr\":{" + dr + "}"; E.drSent++; }
            if (!di.empty()) { line += ",\"di\":{" + di + "}"; E.diSent++; }
        }
        // ==== task MD native: the headroom guard (H35) ====
        { static uint64_t hgSeen = 0; const md::HgOut& ho = md::hgOut(); const uint64_t lv = ho.live.load();
          if (lv != hgSeen) { hgSeen = lv; line += ",\"mdhg\":[" + jnum(std::round(ho.t.load() * 1000) / 1000) + "," + jnum(std::round(ho.g.load() * 1000) / 1000) + "," + std::to_string(ho.id.load()) + "]"; } }
        // ==== end task MD native ====
        line += pvs;   // task VE8
        line += ",\"s\":\"" + base64((const uint8_t*)pcm.data(), pcm.size() * sizeof(int16_t)) + "\"}";
        say(line);
        const uint64_t us = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
        E.mtMsgs++; E.mtUsSum += us; if (us > E.mtUsMax.load()) E.mtUsMax = us;
    }
}

// task NB H26: the playback path's thread. Renders the playback nodes quantum by quantum ahead of the device, keeps the
// loop's wrap itself, applies its own nodes' knobs and automation, and copies each playback node's output into the slot.
// task NB (Next 2): while it plays, the thread joins the device's audio workgroup (macOS: real-time, scheduled with the device's
// I/O thread); it leaves when the song stops, rejoins on another device or when the system cancels the group. AL_NO_WORKGROUP=1 skips it.
static void tbWgLeave(WorkgroupJoin& wj) { if (!wj.joined) return; leaveDeviceWorkgroup(wj); E.wgLeaves++; E.wgJoined = false; E.wgDev = 0; }
static void tbWgJoin(WorkgroupJoin& wj, double periodSec) {
    static const bool off = std::getenv("AL_NO_WORKGROUP") && std::string(std::getenv("AL_NO_WORKGROUP")) == "1";
    tbWgLeave(wj);
    std::string why = off ? "off (AL_NO_WORKGROUP)" : "";
    if (!off) { if (joinDeviceWorkgroup(E.dev.load(), periodSec, wj, why)) { E.wgJoins++; E.wgJoined = true; E.wgDev = wj.dev; } else E.wgFails++; }
    E.wgRt = wj.realtime;
    std::lock_guard<std::mutex> l(E.wgM); E.wgWhy = why;
}
static void tbWorker() {
    std::vector<uint8_t> want(Eng::TBN, 0), clo(Eng::TBN, 0), live(Eng::TBN, 0);
    long long pos = 0; bool started = false; WorkgroupJoin wj; uint64_t wgTick = 0, run = 0;
    while (E.tbThRun.load()) {
        const int st = E.tbState.load(std::memory_order_acquire);
        if (st == 3) { tbWgLeave(wj); E.autoWUse.store(nullptr); int x = 3; E.tbState.compare_exchange_strong(x, 1, std::memory_order_acq_rel); started = false; continue; }
        if (st != 2) { tbWgLeave(wj); started = false; std::this_thread::sleep_for(std::chrono::microseconds(500)); continue; }
        if (E.tbDrain.load(std::memory_order_acquire)) { E.tbDrainIdle.store(true, std::memory_order_release); std::this_thread::sleep_for(std::chrono::microseconds(100)); continue; }   // task SM
        BusGraph* g = E.graph;
        if (!g || E.tbK == 0) { std::this_thread::sleep_for(std::chrono::microseconds(500)); continue; }
        const int Q = g->quantum; const size_t N = std::min<size_t>(g->nodes.size(), Eng::TBN);
        if (!started) { pos = E.tbStart.load(); std::fill(live.begin(), live.end(), (uint8_t)0); started = true; run = E.tbRuns.load(std::memory_order_relaxed); tbWgJoin(wj, Q / std::max(1.0, (double)g->sr)); }
        else if (wj.joined && (++wgTick & 63) == 0 && (workgroupCancelled(wj) || wj.dev != E.dev.load())) { E.wgCancels++; tbWgJoin(wj, Q / std::max(1.0, (double)g->sr)); }
        const uint64_t w = E.tbW.load(std::memory_order_relaxed), r = E.tbR.load(std::memory_order_acquire);
        if (w - r >= (uint64_t)E.tbD.load(std::memory_order_relaxed)) { std::this_thread::sleep_for(std::chrono::microseconds((int64_t)(Q * 250000.0 / g->sr))); continue; }
        const long long la = E.loopA.load(std::memory_order_relaxed), lb = E.loopB.load(std::memory_order_relaxed);
        if (la >= 0 && lb > la && pos >= lb) { g->seekSome((size_t)la, live.data(), 0); pos = la; }
        for (size_t k = 0; k < N; k++) want[k] = (uint8_t)(E.tbDecl[k].load(std::memory_order_relaxed) | E.tbDyn[k].load(std::memory_order_relaxed));
        g->liveClosure(want.data(), clo.data());
        for (size_t k = 0; k < N; k++) live[k] |= clo[k];   // grows only, except a node the device's thread hands back here:
        if (E.tbRetAt.load(std::memory_order_acquire) == (long long)w) {   // task NB H26 step 3: its state is at this slot
            const int k = E.tbRetK.load(std::memory_order_relaxed); bool ok = k >= 0 && k < (int)N && live[k] && !clo[k];
            if (ok) for (auto& c : g->nodes[k].in) if (live[c.from]) { ok = false; break; }
            if (ok) for (auto& kk : g->nodes[k].keys) if (live[kk.second]) { ok = false; break; }
            if (ok) { live[k] = 0; E.tbRetOk.store((long long)w, std::memory_order_release); E.tbReturns++; }
        }
        applyParamsOwn(g, true, live.data());
        pvApplyOwn(g, true, live.data());   // task VE3
        mgTag = mgTagOf(run, w); mgStep = (uint32_t)std::max(1, (E.tbD.load(std::memory_order_relaxed) + 5) / 6); mgPlayed = (uint32_t)(E.tbR.load(std::memory_order_acquire) & 0xFFFFFFu);   // task VE8: this slot's values are reported when it plays
        {   // its own automation lanes (hazard pointer: the command thread frees a set only when this one has let it go)
            Eng::AutoSet* S = E.autoW.load(std::memory_order_acquire); E.autoWUse.store(S);
            if (S == E.autoW.load(std::memory_order_acquire) && S) applyAutoSet(S, g, pos, false, 2, live.data(), (double)(E.modQ.load(std::memory_order_relaxed) + (w - r)) * Q / g->sr);   // task SLF: the slot plays w - r quanta from now
        }
        applyClips(g, pos, 2, live.data());   // task NB launch
        g->renderPlayback((size_t)pos, live.data());
        { const uint32_t tk = E.mtTick.load(std::memory_order_acquire);   // 14 Dec 2026: its own tracks' display reports, once per meter period
          if (tk != E.drSeen2) { E.drSeen2 = tk; E.drN2.store(drCollect(g, (int)std::min<size_t>(N, Eng::MTN), E.dr2, true, live.data()), std::memory_order_relaxed); } }
        Eng::TbSlot& sl = E.tbQ[w % (uint64_t)E.tbK];
        sl.frame = pos; sl.n = Q; if (la >= 0 && lb > la && pos < lb && pos + Q > lb) sl.n = (int)(lb - pos);   // the loop's end, to the frame
        std::memcpy(sl.live.data(), live.data(), N);
        for (size_t k = 0; k < N; k++) if (!live[k]) { float* d = sl.data.data() + k * 2 * (size_t)Q; std::memcpy(d, g->nodes[k].oL.data(), sizeof(float) * Q); std::memcpy(d + Q, g->nodes[k].oR.data(), sizeof(float) * Q); }
        pos += sl.n;
        E.tbW.store(w + 1, std::memory_order_release); E.tbQuanta++;
    }
    tbWgLeave(wj);
}
// the command thread: stop the playback path and wait until it has (the device's thread then owns every node)
static void tbHalt() {
    int x = 2; E.tbState.compare_exchange_strong(x, 3);
    for (int i = 0; E.tbState.load() == 3 && i < 40000; i++) std::this_thread::sleep_for(std::chrono::microseconds(50));
    if (!E.cbLive.empty()) std::fill(E.cbLive.begin(), E.cbLive.end(), (uint8_t)1);
}
// the command thread, with the device's thread off the graph and the playback path stopped: the queue for this graph
static void tbAlloc() {
    BusGraph* g = E.graph; E.tbK = 0; E.tbNodes = 0;
    if (!g || !E.tbOn.load() || g->nodes.size() > (size_t)Eng::TBN) { E.cbLive.assign(g ? g->nodes.size() : 0, 1); return; }
    const size_t N = g->nodes.size(); const int Q = g->quantum;
    const int dmax = std::max(2, (int)std::ceil(0.25 * g->sr / Q));   // up to 250 ms ahead
    E.tbD = std::max(2, std::min(dmax, (int)std::ceil(E.tbAheadMs.load() * g->sr / 1000.0 / Q)));
    E.tbQ.assign((size_t)dmax + 1, Eng::TbSlot());
    for (auto& sl : E.tbQ) { sl.live.assign(N, 0); sl.data.assign(N * 2 * (size_t)Q, 0.f); }
    E.cbLive.assign(N, 1); E.cbSrcL.assign(N, nullptr); E.cbSrcR.assign(N, nullptr);
    E.cuRing.assign((size_t)(dmax + 1) * 2 * (size_t)Q, 0.f); E.cuMask.assign(N, 0); E.cuSrcL.assign(N, nullptr); E.cuSrcR.assign(N, nullptr);
    E.cuK = -1; E.tbRetAt.store(-1); E.tbRetOk.store(-1);
    E.tbK = dmax + 1; E.tbNodes = (int)N; E.tbDefN = 0;
    for (int i = 0; i < Eng::TBN; i++) { E.tbDyn[i].store(0); E.tbLastNote[i] = 0; }
}
// the page's live tracks by id, against the playing graph (command thread)
static int tbResolveDecl() {
    BusGraph* g = E.graph; int n = 0;
    for (int i = 0; i < Eng::TBN; i++) E.tbDecl[i].store(0);
    if (!g) return 0;
    JValue v; std::string ids; { std::lock_guard<std::mutex> l(E.tbDeclM); ids = E.tbDeclIds; }
    std::string perr; if (!parseJson(ids, v, perr) || v.t != JValue::Array) return 0;
    for (auto& x : v.a) if (x.t == JValue::String) { const int k = g->find(x.str()); if (k >= 0 && k < Eng::TBN) { E.tbDecl[k].store(1); n++; } }
    return n;
}

// task NB H29: the page's played tracks by id, against the playing graph (command thread)
static int plResolve() {
    BusGraph* g = E.graph; int n = 0;
    uint8_t want[Eng::TBN] = {};
    if (g) {
        JValue v; std::string ids; { std::lock_guard<std::mutex> l(E.plM); ids = E.plIds; }
        std::string perr;
        if (parseJson(ids, v, perr) && v.t == JValue::Array)
            for (auto& x : v.a) if (x.t == JValue::String) { const int k = g->find(x.str()); if (k >= 0 && k < Eng::TBN && !want[k]) { want[k] = 1; n++; } }
    }
    for (int i = 0; i < Eng::TBN; i++) E.plFlag[i].store(want[i], std::memory_order_relaxed);
    E.plN = n;
    return n;
}

// Takes the device's thread off every source and waits until it has left render (review C1). Sequentially
// consistent on both sides: either render saw source 0, or this sees inRender 1 and waits. No sleep guesses.
static void quiesce() {
    E.source = 0;
    for (int i = 0; E.inRender.load() && !E.inSpin.load() && i < 200000; i++) std::this_thread::sleep_for(std::chrono::microseconds(50));   // task SM: a waiting callback (inSpin) touches nothing
    tbHalt();   // task NB H26: and the playback path's thread off the graph
    E.pvEpoch.fetch_add(1);   // task VE3: both audio threads are off: whatever the caller changes in the graph now, the parameter table's found places are looked up again
}

// task NB, live knobs: {"cmd":"params","seq":N,"list":"[...]"} (the list as JSON text: commands are flat objects). Each entry:
// {"n":"<node id>"|"@master","k":"vol"|"pan"|"gain"(the master)|"fx"|"inst","v":<number>,"i":<the scene's fx index>,"p":{...}}.
// Resolved here against the playing project, applied by the device's thread at its next callback. Unknown nodes or
// devices are named in the answer (the page then sends the whole project again).
static std::string queueParams(const std::string& list, uint64_t seq) {
    JValue a; std::string err;
    if (!parseJson(list, a, err) || a.t != JValue::Array) return "\"ok\":false,\"error\":" + jstr("params: " + (err.empty() ? std::string("not a list") : err));
    BusGraph* g = E.graph;
    if (!g) return "\"ok\":false,\"error\":\"no project\"";
    std::vector<Eng::ParMsg> q; std::string miss;
    for (auto& e : a.a) {
        Eng::ParMsg pm; pm.gen = E.gen; pm.seq = seq;
        const std::string id = e["n"].str(), k = e["k"].str();
        const bool mst = id == "@master";
        if (!mst) { pm.node = g->find(id); if (pm.node < 0) { miss += (miss.empty() ? "" : ",") + jstr(id); continue; } } else pm.node = -2;
        if (k == "vol" && !mst) { pm.kind = PK_VOL; pm.v = e["v"].num(1); }
        else if (k == "pan" && !mst) { pm.kind = PK_PAN; pm.v = std::max(-1.0, std::min(1.0, e["v"].num(0))); }
        else if (k == "gain" && mst) { pm.kind = PK_MASTER; pm.v = e["v"].num(1); }
        else if (k == "fx") {
            const std::vector<int>& mp = mst ? g->masterFxMap : g->nodes[pm.node].fxMap; const int i = (int)e["i"].num(-1);
            if (i < 0 || i >= (int)mp.size() || mp[i] < 0 || e["p"].t != JValue::Object) { miss += (miss.empty() ? "" : ",") + jstr(id + " fx " + std::to_string(i)); continue; }
            pm.kind = PK_FX; pm.slot = mp[i]; pm.p = e["p"];
        }
        else if (k == "inst" && !mst && g->nodes[pm.node].inst && e["p"].t == JValue::Object) { pm.kind = PK_INST; pm.p = e["p"]; }
        else if (k == "send" && !mst) {   // task NB send lanes: {"n":"<return>","k":"send","from":"<track>","v":level}
            const int s = sendSlot(g, pm.node, e["from"].str()); const double v = e["v"].num(0);
            if (s < 0 || !std::isfinite(v)) { miss += (miss.empty() ? "" : ",") + jstr(id + " send " + e["from"].str()); continue; }
            pm.kind = PK_SEND; pm.slot = s; pm.v = std::max(0.0, std::min(4.0, v));
        }
        else { miss += (miss.empty() ? "" : ",") + jstr(id + " " + k); continue; }
        q.push_back(std::move(pm));
    }
    const size_t n = q.size();
    {   std::lock_guard<std::mutex> l(E.parM);
        if (q.empty() && seq > E.parDone) E.parDone = seq;
        for (auto& x : q) E.parQ.push_back(std::move(x));
    }
    return "\"ok\":true,\"seq\":" + std::to_string(seq) + ",\"queued\":" + std::to_string(n) + ",\"missing\":[" + miss + "]";
}

// task NB, automation in the engine: {"cmd":"auto","list":"[...]"} replaces every lane. A lane:
// {"n":"<node id>"|"@master","k":"vol"|"pan"|"gain"|"fx"|"inst"|"send"(0.45: "n" the return, "from" the sending track),"i":<the scene's fx index>,"key":"<knob>",
//  "pts":[beat,value,curve, ...] (values 0..1 as the page draws them, curve as the page's crvF), "map":[raw at 0, ..., raw at 1]
// (the knob's own scale sampled evenly: the page's spec.v, so the engine needs no table of scales)}.
// ---- task VE7 (alengine 1.45): the modulation graph (core/mod_graph.h). Eng::AutoSet is ModGraph: an 'auto' list is converted
// into one here (each lane a target, each of its "mods" a source of its own with a route), a 'pgraph' names its targets by handle. ----
// a handle of table T at the same place in the sound as lane L (an 'auto' lane finds its handle: the hand's base and hold count for it)
static void mgLink(ModGraph::Lane& L, ParamTable* T) {
    if (!T) return;
    for (int h = 0; h < T->n; h++) {
        if (!T->ok(h)) continue;
        ParamTable::Ent& x = T->e[h];
        if (x.node != L.node || x.kind != L.kind || x.slot != L.slot || x.kind == PK_CTL) continue;
        if ((x.kind == PK_FX || x.kind == PK_INST) && x.key != L.key) continue;
        L.h = h; L.ent = &x; return;
    }
}
// the lanes against a graph (command thread, or loadProject before its swap); what does not resolve is named
static Eng::AutoSet* resolveAuto(const std::string& list, const BusGraph* g, std::string& miss, std::string& err, ParamTable* T) {
    JValue a;
    if (list.empty()) { Eng::AutoSet* S = new Eng::AutoSet(); S->seal(); return S; }
    if (!parseJson(list, a, err) || a.t != JValue::Array) { if (err.empty()) err = "not a list"; return nullptr; }
    std::unique_ptr<Eng::AutoSet> S(new Eng::AutoSet()); S->g = g; S->tab = (T && T->graph == g) ? T : nullptr; S->gen = S->tab ? S->tab->gen : 0;
    auto bad = [&](const std::string& w) { miss += (miss.empty() ? "" : ",") + jstr(w); };
    for (auto& e : a.a) {
        ModGraph::Lane L; const std::string id = e["n"].str(), k = e["k"].str(); const bool mst = id == "@master";
        if (!g) { bad(id); continue; }
        if (!mst) { L.node = g->find(id); if (L.node < 0) { bad(id); continue; } } else L.node = -2;
        const JValue& P = e["pts"]; const JValue& M = e["map"];
        if (P.t != JValue::Array || P.a.size() < 3 || P.a.size() % 3) { bad(id + " " + k + " points"); continue; }
        for (size_t i = 0; i + 2 < P.a.size(); i += 3) { L.b.push_back(P.a[i].num(0)); L.v.push_back(P.a[i + 1].num(0)); L.c.push_back(P.a[i + 2].num(0)); }
        bool sorted = true; for (size_t i = 1; i < L.b.size(); i++) if (!(L.b[i] >= L.b[i - 1])) sorted = false;
        if (!sorted) { bad(id + " " + k + " points out of order"); continue; }
        if (M.t == JValue::Array) for (auto& x : M.a) L.map.push_back(x.num(0));
        bool fin = true; for (double x : L.map) if (!std::isfinite(x)) fin = false;
        if (!fin || L.map.size() == 1) { bad(id + " " + k + " map"); continue; }
        L.key = e["key"].str();
        if (k == "vol" && !mst) L.kind = PK_VOL;
        else if (k == "pan" && !mst) L.kind = PK_PAN;
        else if (k == "gain" && mst) L.kind = PK_MASTER;
        else if (k == "fx" && !L.key.empty()) {
            const std::vector<int>& mp = mst ? g->masterFxMap : g->nodes[L.node].fxMap; const int i = (int)e["i"].num(-1);
            if (i < 0 || i >= (int)mp.size() || mp[i] < 0) { bad(id + " fx " + std::to_string(i)); continue; }
            L.kind = PK_FX; L.slot = mp[i];
            L.obj.t = JValue::Object; JValue num; num.t = JValue::Number; num.n = 0; L.obj.o.push_back({L.key, num});   // made here: the device's thread only changes the number
        }
        else if (k == "inst" && !mst && !L.key.empty() && g->nodes[L.node].inst) L.kind = PK_INST;
        else if (k == "send" && !mst) {   // task NB send lanes: {"n":"<return>","k":"send","from":"<track>",...}, the page's t:<track>:sd-<return>
            const int s = sendSlot(g, L.node, e["from"].str()); if (s < 0) { bad(id + " send " + e["from"].str()); continue; }
            L.kind = PK_SEND; L.slot = s;
        }
        else { bad(id + " " + k); continue; }
        if (e["mods"].t == JValue::Array) {   // task SLF: the lane's modulators, each a source of its own on the lane's track
            std::vector<std::pair<ModGraph::Src, double>> ms;
            for (auto& q : e["mods"].a) {
                ModGraph::Src M; const double d = q["d"].num(0);
                if (ModGraph::readSrc(q, q, M) && M.type <= ModGraph::STEPS && std::isfinite(d)) { M.node = L.node; ms.push_back({M, d}); } else bad(id + " " + k + " modulator");
            }
            for (size_t i = 0; i < ms.size(); i++) {   // the id: where a Note LFO stands goes on when the same lane comes again with as many modulators
                ms[i].first.id = "a:" + std::to_string(L.node) + ":" + std::to_string(L.kind) + ":" + std::to_string(L.slot) + ":" + L.key + "#" + std::to_string(i) + "/" + std::to_string(ms.size());
                L.routes.push_back({(int)S->src.size(), ms[i].second}); S->src.push_back(ms[i].first);
            }
        }
        mgLink(L, S->tab);
        S->lanes.push_back(std::move(L));
    }
    S->seal();
    return S.release();
}
// {"cmd":"pgraph","gen":G,"g":"{...}"}: the graph as one JSON object in a string (commands are flat objects):
//   "lanes":  [{"h":<handle>,"pts":[beat,value,curve, ...],"b":<base 0..1>}]   pts: the automation lane (as 'auto'); b: the base, taken when
//             the table has no value for the handle yet (give it with every target: it is what a target without a lane, or one
//             whose lane rests while the song stands, is modulated around). An entry with neither just names a target.
//   "src":    [{"id":"<name>","t":"lfo"|"rnd"|"steps"|"x" (or 0..3),"node":"<track>" (its notes restart a Note source), sh,mode,rt,per,hz,ph,uni,amt,sd,n,gl,bi,st (as 'auto' mods; also under "p"),"x":<its number in 'px'>}]
//   "routes": [{"s":"<source id>","h":<handle>,"d":<depth>}]
//   "macros": [{"h":<a control handle>,"routes":[{"h":<handle>,"a":<at 0>,"b":<at 1>,"inv":0|1}]}]
//   "idle":1  sources and routes also run while the song stands
// Targets are handles of the table of generation G ('pmap'): the target's place, scale and ramp come from there.
static Eng::AutoSet* resolveGraph(const std::string& text, const BusGraph* g, ParamTable* T, std::string& miss, std::string& err) {
    JValue o;
    if (!parseJson(text.empty() ? std::string("{}") : text, o, err) || o.t != JValue::Object) { if (err.empty()) err = "not an object"; return nullptr; }
    std::unique_ptr<Eng::AutoSet> S(new Eng::AutoSet()); S->g = g;
    if (!g || !T || T->graph != g) { S->seal(); return S.release(); }   // no table for it (a project just loaded): nothing until the editor sends pmap and pgraph
    S->tab = T; S->gen = T->gen; S->idle = o["idle"].num(0) != 0 || o["idle"].b;
    auto bad = [&](const std::string& w) { miss += (miss.empty() ? "" : ",") + jstr(w); };
    std::vector<int> at((size_t)T->n, -1);
    auto hOf = [](const JValue& v) -> int { const double h = v.num(-1); return h >= 0 && h <= 65535 && h == std::floor(h) ? (int)h : -1; };
    auto tgt = [&](int h) -> int {
        if (!T->ok(h)) return -1;
        if (at[(size_t)h] >= 0) return at[(size_t)h];
        ParamTable::Ent& x = T->e[h]; ModGraph::Lane L;
        L.node = x.node; L.kind = x.kind; L.slot = x.slot; L.key = x.key; L.map = x.map; L.h = h; L.ent = &x; L.viaTab = true; L.ctl = x.kind == PK_CTL;
        S->lanes.push_back(std::move(L)); return at[(size_t)h] = (int)S->lanes.size() - 1;
    };
    const JValue& MC = o["macros"];
    if (MC.t == JValue::Array) for (auto& q : MC.a) { const int h = hOf(q["h"]); if (h < 0 || !T->ok(h) || T->e[h].kind != PK_CTL) bad("macro " + std::to_string(h)); else tgt(h); }   // the controls first: a driven target reads its control's value of the same quantum
    const JValue& LN = o["lanes"];
    if (LN.t == JValue::Array) for (auto& q : LN.a) {
        const int h = hOf(q["h"]), ti = h < 0 ? -1 : tgt(h);
        if (ti < 0) { bad("lane " + std::to_string(h)); continue; }
        ModGraph::Lane& L = S->lanes[(size_t)ti];
        const JValue& P = q["pts"];
        if (P.t == JValue::Array && !P.a.empty()) {
            std::vector<double> b, v, c; bool ok = P.a.size() >= 3 && P.a.size() % 3 == 0;
            for (size_t i = 0; ok && i + 2 < P.a.size(); i += 3) { b.push_back(P.a[i].num(NAN)); v.push_back(P.a[i + 1].num(NAN)); c.push_back(P.a[i + 2].num(0)); ok = std::isfinite(b.back()) && std::isfinite(v.back()) && std::isfinite(c.back()) && (b.size() < 2 || b.back() >= b[b.size() - 2]); }
            if (ok) { L.b.swap(b); L.v.swap(v); L.c.swap(c); } else bad("lane " + std::to_string(h) + " points");
        }
        const double b0 = q["b"].num(NAN);
        if (std::isfinite(b0) && T->e[h].ver.load() == 0) T->post(h, (float)std::max(0.0, std::min(1.0, b0)), 0, false);   // the base it starts from; a value the hand sent is newer and stays
    }
    const JValue& SR = o["src"];
    if (SR.t == JValue::Array) for (auto& q : SR.a) {
        ModGraph::Src M; M.id = q["id"].str();
        if (M.id.empty() || S->findSrc(M.id) >= 0 || !ModGraph::readSrc(q, q["p"].t == JValue::Object ? q["p"] : q, M)) { bad("source " + M.id); continue; }
        const std::string n = q["node"].str();   // ("n" is a Steps source's number of steps)
        M.node = n == "@master" ? -2 : n.empty() ? -1 : g->find(n);
        S->src.push_back(M);
    }
    const JValue& RT = o["routes"];
    if (RT.t == JValue::Array) for (auto& q : RT.a) {
        const int si = S->findSrc(q["s"].str()), h = hOf(q["h"]), ti = h < 0 ? -1 : tgt(h); const double d = q["d"].num(NAN);
        if (si < 0 || ti < 0 || !std::isfinite(d)) { bad("route " + q["s"].str() + " " + std::to_string(h)); continue; }
        S->lanes[(size_t)ti].routes.push_back({si, d});
    }
    if (MC.t == JValue::Array) for (auto& q : MC.a) {
        const int hc = hOf(q["h"]); if (hc < 0 || !T->ok(hc) || T->e[hc].kind != PK_CTL) continue;
        const int ci = tgt(hc); const JValue& R = q["routes"];
        if (R.t == JValue::Array) for (auto& r : R.a) {
            const int h = hOf(r["h"]), ti = h < 0 ? -1 : tgt(h); const double a = r["a"].num(0), b = r["b"].num(1);
            if (ti < 0 || ti <= ci || S->lanes[(size_t)ti].ctl || S->lanes[(size_t)ti].drv >= 0 || !std::isfinite(a) || !std::isfinite(b)) { bad("macro " + std::to_string(hc) + " drive " + std::to_string(h)); continue; }   // a control is not driven, a target has one driver: no loops
            ModGraph::Lane& L = S->lanes[(size_t)ti]; L.drv = ci; L.da = a; L.db = b; L.dinv = r["inv"].num(0) != 0 || r["inv"].b;
        }
    }
    S->seal();
    return S.release();
}
// task VE8's hook: every value the graph gives a handle passes here (val: 0..1, what sounded). own, frame: which pass made it (a
// playback-path slot plays later: VE8 reports it when the slot plays).
// task VE8 (alengine 1.46): a value made ahead of the sound (own 2: the playback path; own 3: the device thread's catch-up) is kept
// with the slot it belongs to (mgTag, set by that thread before the pass) and reported when the device plays the slot.
static inline void mgOut(ParamTable::Ent* x, double val, int own, long long frame) {
    (void)frame; if (!x) return;
    if ((own == 2 || own == 3) && mgTag) x->outAt((float)val, mgTag, mgStep, mgPlayed); else x->outNow((float)val);
}
// the device's thread: the graph the command thread handed over becomes the current one
static inline Eng::AutoSet* mgTakeNext() {
    Eng::AutoSet* nx = E.autoNext.exchange(nullptr);
    if (nx) { Eng::AutoSet* old = E.autoCur; E.autoCur = nx; E.autoW.store(nx, std::memory_order_release); Eng::AutoSet* o2 = E.autoOld.exchange(old); (void)o2; }   // o2 is almost always empty (the command thread frees before it hands over); if not, it is left, never freed on this thread
    return E.autoCur;
}
// the device's thread, before each quantum while playing: every lane at the quantum's first beat
static void applyAuto(BusGraph* g, long long frame) {
    Eng::AutoSet* S = mgTakeNext();
    if (!S || !g || S->g != g || S->lanes.empty()) return;
    const int st = E.tbState.load(std::memory_order_acquire);
    applyAutoSet(S, g, frame, E.autoDirty.exchange(false), st == 2 || st == 3 ? 1 : 0, E.cbLive.empty() ? nullptr : E.cbLive.data(), (double)E.modQ.load(std::memory_order_relaxed) * g->quantum / g->sr);   // force: a knob from the page landed on an automated value: put the lane's back
    E.autoQuanta++;
}
// task VE7, the device's thread, before a quantum rendered while the song stands (live keys): lanes rest, the hand's base, the
// macros' drive and (a graph with "idle") the sources go on. Returns true when the Free clock should run on.
static bool applyAutoStand(BusGraph* g, long long frame) {
    Eng::AutoSet* S = mgTakeNext();
    if (!S || !g || S->g != g || !S->standWork || S->lanes.empty()) return false;
    applyAutoSet(S, g, frame, false, 0, nullptr, (double)E.modQ.load(std::memory_order_relaxed) * g->quantum / g->sr, false);
    E.mgStandQ.fetch_add(1, std::memory_order_relaxed);
    return S->idle;
}
// THE VALUE LAW (core/mod_graph.h) for a graph on any graph of tracks (the live one above, or an export's own copy).
// own (task NB H26): 0 every target; 1 the live path's (live[i] and the master); 2 the playback path's (!live[i]); 3 one node's.
// playing false: the song stands (lanes rest; sources only for an "idle" graph).
static void applyAutoSet(Eng::AutoSet* S, BusGraph* g, long long frame, bool force, int own, const uint8_t* live, double fsec, bool playing) {
    if (!S || !g || S->g != g || S->lanes.empty()) return;
    if (!playing && !S->standWork) return;
    // volume, pan and the master glide over the quantum (BusNode::volNow): their target is the lane at the quantum's end, so
    // the glide draws the lane's own line; effects and instruments take the value at the quantum's middle (a step is then
    // heard at most half a quantum, 1.3 ms, from its beat)
    const double bpf = g->ctx.lineBpm() / (60.0 * g->sr), bEnd = (double)(frame + g->quantum) * bpf, bMid = ((double)frame + 0.5 * g->quantum) * bpf;
    const int N = (int)g->nodes.size(); const bool srcOn = playing || S->idle;
    const double f0 = fsec >= 0 ? fsec : (double)frame / g->sr;   // the Free clock: fsec, or the frame in an export
    auto mine = [&](int node) -> bool {
        if (own == 3) return live && node >= 0 && node < N && live[node];   // task NB H26 step 3: one node's
        if (own && live) { const bool m = node < 0; const bool lv = m || (node < N && live[node]); return (own == 1) == lv; }
        return true;
    };
    // the sources that keep a state: a Note one restarts at its track's newest note (one in this quantum's clip notes, else a live key)
    if (srcOn) for (size_t i = 0; i < S->src.size(); i++) {
        const ModGraph::Src& M = S->src[i];
        if (M.rt != 1 || M.type == ModGraph::EXT || !mine(M.node)) continue;
        ModGraph::SrcSt& st = S->ss[i];
        const double fl = st.fLast.load(std::memory_order_relaxed);
        if (fl >= 0 && f0 < fl) st.trig.store(-1, std::memory_order_relaxed);   // Play again: the Free clock started over
        st.fLast.store(f0, std::memory_order_relaxed);
        if (M.node < 0 || M.node >= N) continue;
        BusNode& nd = g->nodes[M.node]; const long long Q = g->quantum; long long at = -1;
        if (playing) {
            for (size_t k = nd.notePos; k < nd.notes.size() && nd.notes[k].frame < frame + Q; k++) if (nd.notes[k].on == 1) at = std::max<long long>(at, nd.notes[k].frame);
            for (auto& xl : nd.nx) for (size_t k = xl.pos; k < xl.notes.size() && xl.notes[k].frame < frame + Q; k++) if (xl.notes[k].on == 1) at = std::max<long long>(at, xl.notes[k].frame);
        }
        const uint32_t ons = st.ons.load(std::memory_order_relaxed);
        if (at >= 0) st.trig.store(f0 + (double)(std::max(frame, at) - frame) / g->sr, std::memory_order_relaxed);
        else if (ons != 0xFFFFFFFFu && ons != nd.liveOns) st.trig.store(f0, std::memory_order_relaxed);
        st.ons.store(nd.liveOns, std::memory_order_relaxed);
    }
    const uint64_t ep = E.pvEpoch.load(std::memory_order_relaxed);
    const double bpm = g->ctx.lineBpm(), kx = 1 - std::exp(-(double)g->quantum / (0.020 * g->sr));   // an external source reaches its number in about 20 ms
    for (size_t li = 0; li < S->lanes.size(); li++) {
        ModGraph::Lane& L = S->lanes[li];
        if (!mine(L.node)) continue;
        ParamTable::Ent* x = L.ent;
        const bool rt = srcOn && !L.routes.empty();
        if (!playing && !x && L.drv < 0 && !rt) continue;   // a lane without a handle rests while the song stands, as always
        ModGraph::LaneSt& st = S->ls[li];
        const bool mid = L.kind == PK_FX || L.kind == PK_INST, held = x && x->hold.load(std::memory_order_relaxed) != 0;
        const bool laneOn = !L.b.empty() && playing && !held;
        bool fo = force;
        if (held != L.wasHeld) { L.wasHeld = held; fo = true; }
        double hand = NAN;   // the hand's base: a value taken from the table after the lane last ruled
        if (x) {
            if (x->curN != L.curSeen) { L.curSeen = x->curN; fo = true; }
            if (laneOn) st.laneN.store(x->curN, std::memory_order_relaxed);
            else if (x->curN && x->curN != st.laneN.load(std::memory_order_relaxed)) hand = x->cur;
            if (held && playing && !L.b.empty()) E.mgHeldQ.fetch_add(1, std::memory_order_relaxed);
        }
        const double rest = laneOn ? 0 : (std::isfinite(hand) ? hand : st.base.load(std::memory_order_relaxed));   // no lane now: the hand's value, else where it was
        if (rt) for (size_t r = 0; r < L.routes.size(); r++) {   // an external source's number, smoothed here (this target's thread)
            const ModGraph::Route& R = L.routes[r]; if (S->src[(size_t)R.src].type != ModGraph::EXT) continue;
            std::atomic<double>& c = S->rs[L.r0 + (int)r]; const double xv = S->ss[R.src].x.load(std::memory_order_relaxed), cu = c.load(std::memory_order_relaxed);
            c.store(std::isfinite(cu) ? cu + (xv - cu) * kx : xv, std::memory_order_relaxed);
        }
        auto modAt = [&](bool m) -> double {   // the routes' sum at the quantum's middle or end
            const double fs = f0 + (m ? 0.5 : 1.0) * g->quantum / g->sr, beat = m ? bMid : bEnd; double s = 0;
            for (size_t r = 0; r < L.routes.size(); r++) {
                const ModGraph::Route& R = L.routes[r]; const ModGraph::Src& M = S->src[(size_t)R.src];
                if (M.type == ModGraph::EXT) s += S->rs[L.r0 + (int)r].load(std::memory_order_relaxed) * R.d;
                else s += ModGraph::srcVal(M, S->ss[R.src].trig.load(std::memory_order_relaxed), beat, fs, bpm) * R.d;
            }
            return s;
        };
        if (L.ctl) {   // a control: its value at the middle and at the end, for the targets it drives (they read the one of their own moment)
            const double bm = laneOn ? ModGraph::laneAt(L, bMid) : rest, be = laneOn ? ModGraph::laneAt(L, bEnd) : rest;
            if (!std::isfinite(be)) { if (playing || L.b.empty()) E.mgNoBase.fetch_add(1, std::memory_order_relaxed); continue; }
            const double vm = std::max(0.0, std::min(1.0, bm + (rt ? modAt(true) : 0.0))), ve = std::max(0.0, std::min(1.0, be + (rt ? modAt(false) : 0.0)));
            st.base.store(be, std::memory_order_relaxed); st.mid.store(vm, std::memory_order_relaxed); st.end.store(ve, std::memory_order_relaxed);
            mgOut(x, ve, own, frame);
            continue;
        }
        double base = laneOn ? ModGraph::laneAt(L, mid ? bMid : bEnd) : rest;
        if (L.drv >= 0 && !held) {   // a macro drives: a at the control's 0, b at its 1
            const ModGraph::LaneSt& c = S->ls[L.drv]; double cv = (mid ? c.mid : c.end).load(std::memory_order_relaxed);
            if (L.dinv) cv = 1 - cv;
            base = L.da + (L.db - L.da) * cv;
        }
        if (!std::isfinite(base)) { if (playing || L.b.empty()) E.mgNoBase.fetch_add(1, std::memory_order_relaxed); continue; }   // no lane (or it rests) and no value from the hand yet: what sounds stays. Counted when the editor forgot the base ("b")
        st.base.store(base, std::memory_order_relaxed);
        double ms = 0;
        if (rt) {   // task SLF: the modulators at the same moment
            ms = modAt(mid);
            const uint64_t pa = E.parApplied.load(std::memory_order_relaxed); if (pa != L.parSeen) { L.parSeen = pa; fo = true; }   // a knob the page sent: the value back now
        }
        const double v = ModGraph::mapV(L, base + ms);
        if (!fo && std::fabs(v - L.last) <= 1e-9 * std::max(1.0, std::fabs(v))) continue;
        L.last = v;
        if (x) mgOut(x, std::max(0.0, std::min(1.0, base + ms)), own, frame);
        if (L.viaTab) { pvSet(g, *x, v, ep); continue; }   // by its place in the device, in steps where the handle asks
        if (L.kind == PK_MASTER) { g->master = (float)v; continue; }
        if (L.kind == PK_FX && L.node == -2) { Chain* c = g->masterChain.get(); if (c && L.slot < (int)c->size()) { L.obj.o[0].second.n = v; c->slot(L.slot).dev->proc().set(L.obj); } continue; }
        if (L.node < 0 || L.node >= (int)g->nodes.size()) continue;
        BusNode& nd = g->nodes[L.node];
        if (L.kind == PK_VOL) nd.vol = (float)v;
        else if (L.kind == PK_PAN) nd.pan = (float)std::max(-1.0, std::min(1.0, v));
        else if (L.kind == PK_FX) { Chain* c = nd.chain.get(); if (c && L.slot < (int)c->size()) { L.obj.o[0].second.n = v; c->slot(L.slot).dev->proc().set(L.obj); devLatCheck(g, L.node); } }
        else if (L.kind == PK_INST && nd.inst) nd.inst->set(L.key, v);
        else if (L.kind == PK_SEND) { if (L.slot >= 0 && L.slot < (int)nd.in.size()) nd.in[L.slot].level = (float)std::max(0.0, std::min(4.0, v)); }   // glides over the quantum (BusConn::levelNow)
    }
}
// task NB H26 step 3: one quantum of node k ahead, for queue slot a, into the catch-up ring (device's thread). Its inputs and
// keys come from the slot (they are playback nodes there); false when one of them is live in that slot (the catch-up stops).
static bool cuRender(BusGraph* g, int k, uint64_t a) {
    const Eng::TbSlot& sa = E.tbQ[a % (uint64_t)E.tbK]; const int Q = g->quantum; BusNode& nd = g->nodes[k];
    if (!sa.live[k]) return false;
    for (auto& c : nd.in) { if (sa.live[c.from]) return false; E.cuSrcL[c.from] = sa.data.data() + (size_t)c.from * 2 * Q; E.cuSrcR[c.from] = E.cuSrcL[c.from] + Q; }
    for (auto& kk : nd.keys) { if (sa.live[kk.second]) return false; E.cuSrcL[kk.second] = sa.data.data() + (size_t)kk.second * 2 * Q; E.cuSrcR[kk.second] = E.cuSrcL[kk.second] + Q; }
    if (sa.frame != E.cuFrame) BusGraph::seekNode(nd, (size_t)sa.frame);   // the loop's wrap, as the queue made it
    mgTag = mgTagOf(E.tbRuns.load(std::memory_order_relaxed), a); mgStep = (uint32_t)std::max(1, (E.tbD.load(std::memory_order_relaxed) + 5) / 6); mgPlayed = (uint32_t)(E.tbR.load(std::memory_order_relaxed) & 0xFFFFFFu);   // task VE8: reported when slot a plays
    Eng::AutoSet* S = E.autoCur; if (S && S->g == g) applyAutoSet(S, g, sa.frame, false, 3, E.cuMask.data(), (double)(E.modQ.load(std::memory_order_relaxed) + (a - E.tbR.load(std::memory_order_relaxed))) * Q / g->sr);
    g->ctx.currentFrame = (double)sa.frame; g->tempoHere((size_t)sa.frame);   // task NB tempo
    float* w[8] = {g->wL.data(), g->wR.data(), g->wtL.data(), g->wtR.data(), g->wvL.data(), g->wvR.data(), g->wsL.data(), g->wsR.data()};
    g->renderNode(k, (size_t)sa.frame, w, E.cuSrcL.data(), E.cuSrcR.data(), nullptr, false);
    float* d = E.cuRing.data() + (size_t)(a % (uint64_t)E.tbK) * 2 * Q;
    std::memcpy(d, nd.oL.data(), sizeof(float) * Q); std::memcpy(d + Q, nd.oR.data(), sizeof(float) * Q);
    E.cuFrame = sa.frame + sa.n; E.tbRetRenders++;
    return true;
}
static void cuEnd(int k, bool stopped) { if (k >= 0 && k < (int)E.cuMask.size()) E.cuMask[k] = 0; E.cuK = -1; E.tbRetK.store(-1, std::memory_order_relaxed); if (stopped) E.tbRetStops++; }
// the device's thread, each slot r while the two paths run: pick a quiet live node now and then, render it ahead, offer it at the
// queue's frontier. Returns true when node k plays from the ring in this slot (cbLive[k] = 0, its source the ring).
static bool cuStep(BusGraph* g, uint64_t r, const Eng::TbSlot& sl) {
    if (E.cuMask.size() != g->nodes.size()) return false;
    const int Q = g->quantum;
    if (E.cuK < 0) {
        if (++E.cuTick < 16) return false;
        E.cuTick = 0;
        const int64_t now = steadyNs(); const int b = (int)(E.monSeen & 1);
        for (int ni : g->topo) {
            if (ni >= Eng::TBN || !sl.live[ni] || E.tbDecl[ni].load(std::memory_order_relaxed)) continue;
            const BusNode& nd = g->nodes[ni];
            if ((E.tbLastNote[ni] && now - E.tbLastNote[ni] < 4000000000LL) || nd.monOn || nd.monG > 0.f) continue;
            bool ok = true;
            if (nd.inst) for (int q = 0; q < 128 && ok; q++) ok = !nd.liveHeld[q];
            for (auto& c : nd.in) if (ok && sl.live[c.from]) ok = false;
            for (auto& kk : nd.keys) if (ok && sl.live[kk.second]) ok = false;
            for (int i = 0; i < E.monMapN && ok; i++) if (E.monMap[i] == ni && (E.monCfg[b][i].armed || E.monCfg[b][i].mode == 1)) ok = false;
            if (!ok) continue;
            E.cuK = ni; E.cuA = r; E.cuFrame = sl.frame; E.cuPend = E.cuStop = E.cuOk = false; E.cuMask[ni] = 1;
            E.tbDyn[ni].store(0, std::memory_order_relaxed); E.tbRetK.store(ni, std::memory_order_relaxed);
            break;
        }
        if (E.cuK < 0) return false;
    }
    const int k = E.cuK;
    if (E.cuPend) {   // the playback thread has made the slot it was offered: did it take the node?
        const uint64_t w = E.tbW.load(std::memory_order_acquire);
        if (w > E.cuA) { if (E.tbRetOk.load(std::memory_order_acquire) == (long long)E.cuA) E.cuOk = true; else E.tbRetAt.store(-1, std::memory_order_release); E.cuPend = false; }
    }
    if (E.cuOk && r >= E.cuA) { cuEnd(k, false); return false; }   // from this slot on the queue plays it
    if (!E.cuOk && !E.cuStop && (E.tbDyn[k].load(std::memory_order_relaxed) || E.tbDecl[k].load(std::memory_order_relaxed))) E.cuStop = true;   // a key, an arm
    if (!E.cuOk && !E.cuStop && !E.cuPend) {
        const uint64_t w = E.tbW.load(std::memory_order_acquire); int extra = 0;
        while (E.cuA < w && (E.cuA <= r || extra < 2)) {   // two ahead per slot: the queue grows by one, so it closes in
            if (E.cuA > r) extra++;
            if (!cuRender(g, k, E.cuA)) { E.cuStop = true; break; }
            E.cuA++;
        }
        if (!E.cuStop && E.cuA == w) { E.tbRetAt.store((long long)E.cuA, std::memory_order_release); E.cuPend = true; }   // offered at the frontier
    }
    if (r >= E.cuA) { cuEnd(k, true); return false; }   // stopped: nothing made ahead for this slot, the node is live again from here
    E.cbLive[k] = 0;
    E.cbSrcL[k] = E.cuRing.data() + (size_t)(r % (uint64_t)E.tbK) * 2 * Q; E.cbSrcR[k] = E.cbSrcL[k] + Q;
    return true;
}

// hands a set to the device's thread (command thread; frees what it let go of before)
static void publishAuto(Eng::AutoSet* S) {
    {   // task NB H26: a set the playback thread may still read is freed next time
        Eng::AutoSet* o = E.autoOld.exchange(nullptr);
        if (E.autoDefer && E.autoDefer != E.autoWUse.load() && E.autoDefer != E.autoW.load()) { delete E.autoDefer; E.autoDefer = nullptr; }
        if (o && (o == E.autoWUse.load() || o == E.autoW.load())) { if (!E.autoDefer) E.autoDefer = o; } else delete o;
    }
    Eng::AutoSet* prev = E.autoNext.exchange(S);
    delete prev;   // never seen by the device's thread
    E.autoLanes = S ? (int)S->lanes.size() : 0; E.autoSets++;
}
// task VE7: which handles are targets of the graph (ParamTable::Ent::tgt). Before the new graph is handed over: a handle that
// stops being a target takes its values straight into the sound again at once, a new target's values wait for the graph.
static void mgFlags(Eng::AutoSet* O, Eng::AutoSet* S) {
    if (S) for (auto& L : S->lanes) if (L.ent) L.ent->tgt.store(2);
    if (O) for (auto& L : O->lanes) if (L.ent && L.ent->tgt.load() == 1) L.ent->tgt.store(0);
    if (S) for (auto& L : S->lanes) if (L.ent) L.ent->tgt.store(1);
}
// a new graph for the playing project (command thread): the state of the one before goes on in it, then it is handed over
static void mgInstall(Eng::AutoSet* S) {
    Eng::AutoSet* O = E.mgLast;
    if (O && O->g == S->g) S->carryFrom(*O);   // task SLF: a modulator goes on where it was; only this thread frees a set
    mgFlags(O, S);
    E.mgLast = S;
    if (E.source.load() != 4) { delete E.autoCur; E.autoCur = S; delete E.autoNext.exchange(nullptr); E.autoLanes = (int)S->lanes.size(); E.autoSets++; }   // the device's thread is not on the project
    else publishAuto(S);
}
static std::string setAuto(const std::string& list) {
    std::string miss, err;
    Eng::AutoSet* S = resolveAuto(list, E.graph, miss, err, E.pvTab.load(std::memory_order_acquire));
    if (!S) return "\"ok\":false,\"error\":" + jstr("auto: " + err);
    E.autoText = list; E.pgOn = false; const size_t n = S->lanes.size();
    mgInstall(S);
    return "\"ok\":true,\"lanes\":" + std::to_string(n) + ",\"missing\":[" + miss + "]";
}
// {"cmd":"pgraph","gen":G,"g":"{...}"} (task VE7): replaces the project's lanes and modulation (see resolveGraph). Answered.
static std::string pgraphCmd(const Msg& m) {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!E.graph) return "\"ok\":false,\"error\":\"no project\"";
    if (!T || T->graph != E.graph || !m.has("gen") || (uint64_t)std::max(0.0, m.num("gen", -1)) != T->gen) { E.pvStale++; return "\"ok\":false,\"stale\":true"; }
    std::string miss, err; const std::string text = m.str("g");
    Eng::AutoSet* S = resolveGraph(text, E.graph, T, miss, err);
    if (!S) return "\"ok\":false,\"error\":" + jstr("pgraph: " + err);
    E.pgText = text; E.pgOn = true; E.autoText.clear(); E.pgSets++;
    const std::string r = "\"ok\":true,\"gen\":" + std::to_string(T->gen) + ",\"targets\":" + std::to_string(S->lanes.size()) + ",\"lanes\":" + std::to_string(S->lanesWithPts) + ",\"sources\":" + std::to_string(S->src.size()) +
                          ",\"routes\":" + std::to_string(S->routesN) + ",\"controls\":" + std::to_string(S->ctlN) + ",\"idle\":" + (S->idle ? "true" : "false") + ",\"missing\":[" + miss + "]";
    mgInstall(S);
    return r;
}
// {"cmd":"px","gen":G,"e":"x v x v ..."} (task VE7): the external sources' numbers (x: the source's "x" in 'pgraph'), fire and forget
// like 'pv'. "gen" may be left out. A number for a source the newest graph does not have is counted, never applied.
static std::string pxCmd(const Msg& m) {
    E.pxIn++;
    Eng::AutoSet* S = E.mgLast;
    if (!S || !E.pgOn || S->g != E.graph || (m.has("gen") && (uint64_t)std::max(0.0, m.num("gen", -1)) != S->gen)) { E.pxStale++; return "\"ok\":false,\"stale\":true"; }
    const std::string s = m.str("e"); const char* p = s.c_str(); int n = 0, unk = 0;
    while (true) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        char* q = nullptr; const double x = std::strtod(p, &q); if (q == p) break; p = q;
        while (*p == ' ' || *p == ',') p++;
        const double v = std::strtod(p, &q); if (q == p) break; p = q;
        if (x >= 0 && x == std::floor(x) && x < (double)S->xsrc.size() && S->xsrc[(size_t)x] >= 0 && std::isfinite(v)) { S->ss[S->xsrc[(size_t)x]].x.store((float)v, std::memory_order_relaxed); n++; } else unk++;
    }
    E.pxVals += (uint64_t)n; E.pxUnknown += (uint64_t)unk;
    return "\"ok\":true,\"values\":" + std::to_string(n) + ",\"unknown\":" + std::to_string(unk);
}
static std::string pgStatus() {
    Eng::AutoSet* S = E.mgLast; int held = 0;
    if (S) for (auto& L : S->lanes) if (L.ent && L.ent->hold.load(std::memory_order_relaxed)) held++;
    return ",\"pg\":{\"on\":" + std::string(E.pgOn ? "true" : "false") + ",\"gen\":" + std::to_string(S ? S->gen : 0) + ",\"targets\":" + std::to_string(S ? S->lanes.size() : 0) + ",\"lanes\":" + std::to_string(S ? S->lanesWithPts : 0) +
           ",\"sources\":" + std::to_string(S ? S->src.size() : 0) + ",\"routes\":" + std::to_string(S ? S->routesN : 0) + ",\"controls\":" + std::to_string(S ? S->ctlN : 0) + ",\"idle\":" + (S && S->idle ? "true" : "false") +
           ",\"sets\":" + std::to_string(E.pgSets.load()) + ",\"held\":" + std::to_string(held) + ",\"heldQuanta\":" + std::to_string(E.mgHeldQ.load()) + ",\"standQuanta\":" + std::to_string(E.mgStandQ.load()) + ",\"noBase\":" + std::to_string(E.mgNoBase.load()) +
           ",\"px\":{\"in\":" + std::to_string(E.pxIn.load()) + ",\"values\":" + std::to_string(E.pxVals.load()) + ",\"unknown\":" + std::to_string(E.pxUnknown.load()) + ",\"stale\":" + std::to_string(E.pxStale.load()) + "}}";
}
// ---- end task VE7 ----
// ---- task SM (the user, 8 Dec 2026: "the audio skips when you add a return track or an instrument track or an audio track ...
// all of this needs to be seamless"). A changed structure (a track added or removed, a device added, a clip edited) loads the
// whole project again. Before, the new graph started cold: every reverb and delay tail cut, every sounding note cut, the
// compressors' and limiters' gain reset, and the rest of the quantum that was playing dropped: a skip on every track.
// Now each track of the new graph whose instrument (or device chain) was built from the same settings as in the playing graph
// takes over the playing one (its voices, tails and gain state), with the knobs that differ sent as live values; the delay
// lines, the faders' glide and the master chain go on the same way; the frames already rendered are played out. The sound
// of a song that only gained a track is the same, sample for sample, as if nothing had been loaded. A track built from
// other settings starts fresh, as before.
struct StPlan { int ni = -1, oi = -1; bool inst = false, chain = false; };
struct StKept { int tracks = 0, insts = 0, chains = 0, ended = 0; bool master = false; };
static std::string stJ(const JValue& v) { std::string o; stSig(v, o); return o; }
// command thread, before the swap: which old node hands what to which new one (both graphs' build data only: never their state)
static bool stPlan(const BusGraph* old, const BusGraph* g, std::vector<StPlan>& plan, bool& master) {
    plan.clear(); master = false;
    if (!old || !g) return false;
    if (old->sr != g->sr || old->quantum != g->quantum || !old->tmW.empty() || !g->tmW.empty()) return false;
    if (old->ctx.bpm.base != g->ctx.bpm.base || old->ctx.beat0.base != g->ctx.beat0.base || old->ctx.taps != g->ctx.taps) return false;
    for (size_t i = 0; i < g->nodes.size(); i++) {
        const BusNode& n = g->nodes[i]; const int oi = old->find(n.id); if (oi < 0) continue;
        const BusNode& o = old->nodes[(size_t)oi]; if (o.kind != n.kind) continue;
        StPlan p; p.ni = (int)i; p.oi = oi;
        p.inst = o.inst && n.inst && !n.instSig.empty() && o.instSig == n.instSig && o.nx.empty() && n.nx.empty() && o.npLv.size() == n.npLv.size();
        p.chain = o.chain && n.chain && !n.chainSig.empty() && o.chainSig == n.chainSig && o.chain->size() == n.chain->size() && o.isSource() == n.isSource();
        plan.push_back(p);
    }
    master = old->masterChain && g->masterChain && !g->masterSig.empty() && old->masterSig == g->masterSig && old->masterChain->size() == g->masterChain->size();
    return true;
}
// a chain handed over: its devices get the new scene's knobs that differ from the ones they were made with (as live values)
static void stChainMsgs(Chain& kept, Chain& fresh, int node, std::vector<Eng::ParMsg>& msgs) {
    for (size_t k = 0; k < kept.size() && k < fresh.size(); k++) {
        ChainSlot& a = kept.slot(k); ChainSlot& b = fresh.slot(k);
        if (b.params.t == JValue::Object && stJ(a.params) != stJ(b.params)) { Eng::ParMsg m; m.node = node; m.kind = PK_FX; m.slot = (int)k; m.p = b.params; msgs.push_back(std::move(m)); }
        std::swap(a.params, b.params);   // the kept device now says what it was (re)set to
    }
}
// command thread, both graphs off every audio thread (quiesce), the new one already at frame P (seek)
static StKept stCarry(BusGraph* old, BusGraph* g, const std::vector<StPlan>& plan, bool master, long long P, const std::shared_ptr<BusGraph>& ghost, std::vector<Eng::ParMsg>& msgs) {
    StKept k; const int Q = g->quantum;
    for (const StPlan& p : plan) {
        BusNode& n = g->nodes[(size_t)p.ni]; BusNode& o = old->nodes[(size_t)p.oi];
        n.volNow = o.volNow; n.panNow = o.panNow; n.fresh = o.fresh; n.monG = o.monG;   // the faders glide on from where they are
        if (p.chain) {
            stChainMsgs(*o.chain, *n.chain, p.ni, msgs);
            n.chainHold = o.chainHold ? o.chainHold : std::static_pointer_cast<void>(ghost); o.chainHold.reset();
            std::swap(n.chain, o.chain); k.chains++;
        }
        if (p.inst) {
            std::swap(n.inst, o.inst); std::swap(n.npLv, o.npLv); n.npAge = o.npAge;
            std::memcpy(n.npMainP, o.npMainP, sizeof n.npMainP); std::memcpy(n.liveHeld, o.liveHeld, sizeof n.liveHeld);
            if (p.chain) std::swap(n.chs, o.chs);
            else { bool held = o.chs.nq > 0; for (auto& h : o.chs.held) if (h.n) held = true; if (held) n.inst->allNotesOff(0); }   // another chain: the chord's notes cannot be followed
            // the instrument's knobs as the new scene has them (the numbers and on/off ones; the rest is the same, see instSig)
            JValue d; d.t = JValue::Object;
            for (auto& kv : n.instCfg.o) {
                if (kv.second.t != JValue::Number && kv.second.t != JValue::Bool) continue;
                const JValue* ov = o.instCfg.get(kv.first);
                if (!ov || ov->t != kv.second.t || (kv.second.t == JValue::Number ? ov->n != kv.second.n : ov->b != kv.second.b)) d.o.push_back(kv);
            }
            if (!d.o.empty()) { Eng::ParMsg m; m.node = p.ni; m.kind = PK_INST; m.p = std::move(d); msgs.push_back(std::move(m)); }
            // a note sounding now (from the old clips) that the new clips do not hold the same way ends here, so nothing hangs
            // (the launch's rule, BusGraph::swapClips); one they still hold sounds on and ends at its note off
            if (!n.instByp) {
                const size_t e0 = BusGraph::firstAt(o.notes, (long)P);
                for (size_t i = 0; i < e0; i++) { const NoteEv& e = o.notes[i]; if (e.on != 1 || e.len <= 0 || e.frame + e.len < (long)P) continue;
                    if (!BusGraph::holds(n.notes, e, (long)P) && !n.liveHeld[e.pitch & 127]) { n.nOff(0, e.pitch, Q); k.ended++; } }
            }
            k.insts++;
        }
        // the delay line: what it holds is what this track just played (relatency()'s rule: the newest frames that fit)
        const size_t D = (size_t)std::max(0, o.delay), Dn = (size_t)std::max(0, n.delay);
        if (D > 0 && Dn > 0 && o.dlL.size() >= D && o.dlR.size() >= D && n.dlL.size() >= Dn && n.dlR.size() >= Dn) {
            if (D == Dn) { n.dlL.swap(o.dlL); n.dlR.swap(o.dlR); n.dlPos = o.dlPos; if (o.playedDelay == n.playedDelay) { n.dlCur = o.dlCur; n.dlNext = o.dlNext; n.dlFade = o.dlFade; } }
            else { const size_t keep = std::min(D, Dn);
                for (size_t j = 1; j <= keep; j++) { const size_t a = (o.dlPos + D - j) % D; n.dlL[Dn - j] = o.dlL[a]; n.dlR[Dn - j] = o.dlR[a]; }
                n.dlPos = 0; }
        }
        if (p.inst || p.chain) k.tracks++;
    }
    g->masterNow = old->masterNow; g->fresh = old->fresh;
    if (master) {
        stChainMsgs(*old->masterChain, *g->masterChain, -2, msgs);
        g->masterHold = old->masterHold ? old->masterHold : std::static_pointer_cast<void>(ghost); old->masterHold.reset();
        std::swap(g->masterChain, old->masterChain); k.master = true;
    }
    return k;
}
// command thread, before quiesce: the playback path plays out what it rendered ahead (see tbDrain); at most aheadMs + 150 ms
static void stDrain() {
    if (E.tbState.load() != 2) return;
    E.tbDrainIdle = false; E.tbDrain = true;
    const auto t0 = std::chrono::steady_clock::now(); const double lim = std::min(450.0, E.tbAheadMs.load() + 150.0);
    while (E.tbState.load() == 2 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() < lim)
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    E.tbDrain = false; E.tbDrainIdle = false;
}
// ---- end task SM (carry) ----

// task NB, the bridge: loads a scene at the device's rate (on the command thread), then swaps it in with the device's
// thread off the graph; the new graph continues at the old one's position. Answers what was loaded and left out.
static std::string loadProject(const std::string& path) {
    E.loadBusy = true; struct LB { ~LB() { E.loadBusy = false; } } lbGuard;   // task NB, item 6
    auto t0 = std::chrono::steady_clock::now();
    std::unique_ptr<BusGraph> g(new BusGraph());
    std::vector<std::string> skipped; std::string err; size_t frames = 0;
#ifdef AL_WITH_VST3
    vst3BeginLoad();
#endif
    SceneOpts o; o.lenient = true; o.sr = E.rate.load() > 0 ? E.rate.load() : 48000; o.quantum = 128; o.skipped = &skipped; o.cache = &E.audioCache;
    o.taps = true;   // task NB FX run 47: the analysis devices of the playing project report (an export's do not)
    if (!loadScene(path, *g, frames, {}, err, o)) return "\"ok\":false,\"error\":" + jstr(err);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    size_t devs = g->masterChain ? g->masterChain->size() : 0, insts = 0, aclips = 0;
    for (auto& n : g->nodes) { devs += n.chain ? n.chain->size() : 0; insts += n.inst ? 1 : 0; aclips += n.aclips.size(); }
    const int lat = g->sourceDelay(); const double sr = g->sr; const size_t nodes = g->nodes.size();
    // task NB, automation: the lanes against the new graph. task VE7: a project whose graph came by 'pgraph' gets the table of the
    // last 'pmap' built again for the new graph (the same handles, found by name), so its lanes and modulation play on through the
    // reload; the editor's next pmap and pgraph replace both.
    std::string amiss, aerr, pmiss, perr; int pok = 0; std::unique_ptr<ParamTable> NT;
    if (E.pgOn && !E.pmapText.empty()) NT = pmapBuild(E.pmapText, E.pmapGen, g.get(), pmiss, pok, perr);
    Eng::AutoSet* AS = E.pgOn ? resolveGraph(E.pgText, g.get(), NT.get(), amiss, aerr) : resolveAuto(E.autoText, g.get(), amiss, aerr);
    const int was = E.source.load();
    // task SM: everything that needs only the new graph is done before the device's thread is taken off (the swap is short)
    g->costsInit();   // task NB costs: the live graph times its nodes and devices
    std::string mIds = "["; std::vector<std::vector<std::string>> mDi; std::vector<std::string> mDii;   // task NB, meters: which node is which slot
    for (size_t i = 0; i < g->nodes.size() && i < (size_t)Eng::MTN; i++) { mIds += (i ? "," : "") + jstr(g->nodes[i].id); mDi.push_back(g->nodes[i].slotIds); mDii.push_back(g->nodes[i].inst ? g->nodes[i].id : std::string()); }   // task PW 3, NB 0.79
    std::vector<StPlan> stP; bool stM = false; const bool stOk = E.playing.load() && stPlan(E.graph, g.get(), stP, stM);   // task SM: only while the song plays (stopped, a reload starts clean as before)
    stDrain();   // task SM: the frames rendered ahead are played out first
    E.stSwap = true; struct SW { ~SW() { E.stSwap = false; } } swGuard;   // task SM: a callback in the swap waits for it
    quiesce();
    const auto tq = std::chrono::steady_clock::now();
    BusGraph* old = E.graph;
    std::shared_ptr<BusGraph> ghost(old);   // task SM: kept (emptied) while a chain it made plays on; else let go below
    const long long pf = E.playFrame.load();
    g->seek((size_t)std::max(0LL, pf));
    // task SM: the rest of the quantum that is playing was made by the old graph at the same frames: it is played out, not dropped
    if (!stOk || E.qL.size() != (size_t)g->quantum || E.qR.size() != (size_t)g->quantum) { E.qL.assign(g->quantum, 0.f); E.qR.assign(g->quantum, 0.f); E.qRead = E.qFill = 0; }
    std::vector<Eng::ParMsg> stMsgs; StKept kept;
    if (stOk && old) kept = stCarry(old, g.get(), stP, stM, pf, ghost, stMsgs);
    E.devLatDone = E.devLatSeq.load();   // task NB 0.91: the new graph counts every device's latency as it stands now
    E.graph = g.release(); E.projPath = path; E.loads++; E.graphLead = (double)lat;   // task NB, recording: takes are placed without the lead
    { std::lock_guard<std::mutex> cl(E.clipM); for (auto& o : E.clipQ) if (o->state == 0) { o->state = 2; E.clipDropped++; } E.clipPend.store(0); }   // task NB launch: the new project has its clips
    { std::lock_guard<std::mutex> pl(E.parM); E.gen++; for (auto& m : E.parQ) if (m.seq > E.parDone) E.parDone = m.seq; E.parQ.clear();   // the new project has every value already
      for (auto& m : stMsgs) { m.gen = E.gen; m.seq = 0; E.parQ.push_back(std::move(m)); } }   // task SM: but a device or instrument handed over gets the knobs that differ
    if (AS && E.mgLast) AS->carryFrom(*E.mgLast, false);   // task VE7: the sources go on where they were (targets are found again by the editor's next graph)
    E.drN2.store(0, std::memory_order_relaxed);
    { ParamTable* ot = E.pvTab.exchange(nullptr); pvMtWait(); delete ot; } E.pvOld.clear();   // task VE3: both audio threads are off (quiesce); task VE8: the meter thread let go: the old graph's tables go; the editor sends 'pmap' with the project
    if (NT) E.pvTab.store(NT.release());   // task VE7: the rebuilt table of a 'pgraph' project
    mgFlags(nullptr, AS); E.mgLast = AS;
    { std::lock_guard<std::mutex> l(E.mtIdM); E.mtIds = mIds + "]"; E.mtGen = E.gen; E.drIds.swap(mDi); E.diIds.swap(mDii); }
    E.autoW.store(nullptr); delete E.autoDefer; E.autoDefer = nullptr;   // task NB H26: the playback thread is off too (quiesce)
    delete E.autoNext.exchange(nullptr); delete E.autoOld.exchange(nullptr); delete E.autoCur; E.autoCur = AS; E.autoW.store(AS); E.autoLanes = AS ? (int)AS->lanes.size() : 0;   // the device's thread is off (quiesce)
    E.graph->played = E.plFlag; E.graph->playedN = Eng::TBN; plResolve();   // task NB H29, the played-track rule
    tbAlloc(); tbResolveDecl();   // task NB H26
    E.tbRearm = E.playing.load() && E.tbOn.load() && E.tbK > 0;   // task HVO: the playback path runs again from the next callback
    E.source = 4; E.stSwap = false;
    const double swapUs = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - tq).count();   // task SM: how long the device's thread was off
    (void)was;
    if (old) { old->nodes.clear(); old->masterChain.reset(); old->masterHold.reset(); }   // task SM: the ghost keeps only its RenderContext
    ghost.reset();
    std::string plug = "";
#ifdef AL_WITH_VST3
    const int freed = vst3Sweep();
    plug = ",\"plugins\":" + vst3TakeLog() + ",\"pluginsFreed\":" + std::to_string(freed);
    E.plugKeep = vst3Count() > 0;   // task NB RL1: every instance left after the sweep is in this project
#endif
    std::string sk = "["; for (size_t i = 0; i < skipped.size(); i++) sk += (i ? "," : "") + jstr(skipped[i]); sk += "]";
    return "\"ok\":true,\"nodes\":" + std::to_string(nodes) + ",\"devices\":" + std::to_string(devs) + ",\"instruments\":" + std::to_string(insts) +
           ",\"audioClips\":" + std::to_string(aclips) + ",\"rate\":" + jnum(sr) + ",\"latencyFrames\":" + std::to_string(lat) + ",\"loadMs\":" + jnum(ms) + ",\"skipped\":" + sk + plug +
           ",\"kept\":{\"tracks\":" + std::to_string(kept.tracks) + ",\"instruments\":" + std::to_string(kept.insts) + ",\"chains\":" + std::to_string(kept.chains) +
           ",\"master\":" + tf(kept.master) + ",\"notesEnded\":" + std::to_string(kept.ended) + ",\"knobs\":" + std::to_string(stMsgs.size()) + "},\"swapUs\":" + jnum(std::round(swapUs)) +
           ",\"drains\":" + std::to_string(E.tbDrains.load()) + ",\"swapWaits\":" + std::to_string(E.stWaits.load()) + ",\"swapGaps\":" + std::to_string(E.stGaps.load());   // task SM
}
static bool numArg(const Msg& m, const char* k, double lo, double hi, bool whole, double& out, std::string& err);
static double framesPerBeat() { BusGraph* g = E.graph; const double bpm = g ? g->ctx.lineBpm() : 120; return (g ? g->sr : E.rate.load()) * 60.0 / bpm; }

// task NB, export (alengine 0.11): see 'bounce' at the top. The scene is loaded here (command thread, tens of ms), the
// rendering runs on its own thread so status, knobs and the shell's watchdog keep their answers.
static bool wavFloatHeader(FILE* f, int sr, uint32_t frames) {
    uint32_t dl = frames * 8, u32; uint16_t u16; bool ok = fseek(f, 0, SEEK_SET) == 0;
    ok = ok && fwrite("RIFF", 1, 4, f) == 4; u32 = 36 + dl; ok = ok && fwrite(&u32, 4, 1, f) == 1; ok = ok && fwrite("WAVEfmt ", 1, 8, f) == 8;
    u32 = 16; fwrite(&u32, 4, 1, f); u16 = 3; fwrite(&u16, 2, 1, f); u16 = 2; fwrite(&u16, 2, 1, f);
    u32 = (uint32_t)sr; fwrite(&u32, 4, 1, f); u32 = (uint32_t)sr * 8; fwrite(&u32, 4, 1, f); u16 = 8; fwrite(&u16, 2, 1, f); u16 = 32; fwrite(&u16, 2, 1, f);
    ok = ok && fwrite("data", 1, 4, f) == 4; ok = ok && fwrite(&dl, 4, 1, f) == 1;
    return ok;
}
static std::string bounceStart(const Msg& m, const std::string& re) {
    if (E.bouncing.load()) return "\"ok\":false,\"error\":\"an export is already running\"";
    const std::string scene = m.str("scene").empty() ? E.projPath : m.str("scene"), outp = m.str("out");
    if (scene.empty()) return "\"ok\":false,\"error\":\"no project to export\"";
    if (outp.empty()) return "\"ok\":false,\"error\":\"out (the file to write) is missing\"";
    double from = 0, to = 0, tail = 0, rate = E.rate.load() > 0 ? E.rate.load() : 48000; std::string e;
    if ((m.has("from") && !numArg(m, "from", 0, 1e7, false, from, e)) || !numArg(m, "to", 0, 1e7, false, to, e) ||
        (m.has("tail") && !numArg(m, "tail", 0, 60, false, tail, e)) || (m.has("rate") && !numArg(m, "rate", 8000, 384000, true, rate, e))) return "\"ok\":false,\"error\":" + jstr(e);
    if (!(to > from)) return "\"ok\":false,\"error\":\"the export's end must be after its start\"";
    auto t0 = std::chrono::steady_clock::now();
    std::unique_ptr<BusGraph> g(new BusGraph());
    std::vector<std::string> skipped; std::string err; size_t sceneFrames = 0;
    SceneOpts o; o.lenient = true; o.sr = rate; o.quantum = 128; o.skipped = &skipped; o.cache = &E.audioCache;
    if (!loadScene(scene, *g, sceneFrames, {}, err, o)) return "\"ok\":false,\"error\":" + jstr(err);
    // task VE7: the export's own parameter table and graph. "pmap" (+ "pgen"), "pv" (bases and values, as the 'pv' command's "e") and
    // "pgraph" (as the 'pgraph' command's "g") come with the export; without "pgraph" and "auto" the playing project's graph is used
    // (its 'pgraph' text against its 'pmap' text, or its 'auto' lanes). Values come only with the export ("pv") or from the scene's
    // own file: the playing table's values are never copied (a value set another way since would be overwritten by an older one).
    // "auto" given = lanes the old way. The same value law as live, by construction.
    std::string amiss, aerr, pmiss, perr; int pok = 0; std::unique_ptr<ParamTable> XTu; Eng::AutoSet* AS = nullptr;
    const bool pgArg = m.has("pgraph"), usePg = pgArg || (!m.has("auto") && E.pgOn);
    if (m.has("pmap") || (usePg && !E.pmapText.empty())) {
        XTu = pmapBuild(m.has("pmap") ? m.str("pmap") : E.pmapText, (uint64_t)std::max(0.0, m.num("pgen", (double)E.pmapGen)), g.get(), pmiss, pok, perr);
        if (!XTu) return "\"ok\":false,\"error\":" + jstr(perr);
        if (m.has("pv")) { int n = 0, unk = 0, badN = 0; pvPost(XTu.get(), m.str("pv"), n, unk, badN); }
    }
    if (usePg) { AS = resolveGraph(pgArg ? m.str("pgraph") : E.pgText, g.get(), XTu.get(), amiss, aerr); if (!AS) return "\"ok\":false,\"error\":" + jstr("pgraph: " + aerr); }
    else { AS = resolveAuto(m.has("auto") ? m.str("auto") : E.autoText, g.get(), amiss, aerr, XTu.get()); if (!AS) return "\"ok\":false,\"error\":" + jstr("auto: " + aerr); }
    mgFlags(nullptr, AS);
    ParamTable* XT = XTu.release();   // freed by the export's thread (or below, when it does not start)
    const double loadMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const double fpb = g->sr * 60.0 / g->ctx.lineBpm();
    const long long f0 = std::llround(from * fpb), n = std::llround((to - from) * fpb) + std::llround(tail * g->sr);
    if (n <= 0 || n > 0x1fffffffLL) { delete AS; delete XT; return "\"ok\":false,\"error\":\"the export is too long for one WAV file\""; }
    FILE* f = fopen(outp.c_str(), "wb");
    if (!f || !wavFloatHeader(f, (int)g->sr, (uint32_t)n)) { if (f) fclose(f); delete AS; delete XT; return "\"ok\":false,\"error\":" + jstr("cannot write " + outp); }
    // playback stops (a VST3 plug-in is shared by the playing project and this copy: never both at once): the 5 ms fade,
    // then the device's thread is taken off the project and put back on it stopped (silence, the graph not touched)
    if (E.playing.load()) { E.stopReq = true; for (int i = 0; i < 100 && E.playing.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(1)); std::this_thread::sleep_for(std::chrono::milliseconds(12)); }
    E.bouncing = true; E.bounceCancel = false;
    { const int was = E.source.load(); quiesce(); E.playing = false; E.stopReq = false; E.fade = 0; E.source = was; E.outPub = -1; }
    if (E.bounceThread.joinable()) E.bounceThread.join();
    std::string sk = "["; for (size_t i = 0; i < skipped.size(); i++) sk += (i ? "," : "") + jstr(skipped[i]); sk += "]";
    BusGraph* G = g.release();
    E.bounceThread = std::thread([G, AS, XT, f, f0, n, re, outp, sk, amiss, loadMs]() {
        al::npsg::quiet() = true;   // task NP 21: an export never reports read-outs
        auto t1 = std::chrono::steady_clock::now(), tp = t1;
        const int Q = G->quantum; const long long lat = G->sourceDelay();
        std::vector<float> qL(Q), qR(Q), io; io.reserve(8192 * 2);
        long long skip = lat, done = 0, renderPos = f0; uint64_t nonFinite = 0; float peak = 0; bool ok = true, cancelled = false;
        G->seek((size_t)f0);   // the graph's sources start 'lat' frames late (delay compensation): that much more is rendered and dropped
        if (XT) { int direct = 0; for (int s : XT->used) pvTake(XT, G, s, 1, direct); }   // task VE7: the export's table: its values into this graph (a graph target's becomes its base)
        while (done < n) {
            if (E.bounceCancel.load()) { cancelled = true; break; }
            applyAutoSet(AS, G, renderPos, false, 0, nullptr, (double)(renderPos - f0) / G->sr);   // task SLF: Free modulators from the export's start
            G->renderQuantum((size_t)renderPos, qL.data(), qR.data());
            renderPos += Q;
            for (int i = 0; i < Q && done < n; i++) {
                if (skip > 0) { skip--; continue; }
                float a = qL[i], b = qR[i];
                if (!std::isfinite(a)) { a = 0; nonFinite++; } if (!std::isfinite(b)) { b = 0; nonFinite++; }
                const float pa = std::max(std::fabs(a), std::fabs(b)); if (pa > peak) peak = pa;
                io.push_back(a); io.push_back(b); done++;
            }
            if (io.size() >= 8192 * 2) { if (fwrite(io.data(), 4, io.size(), f) != io.size()) { ok = false; break; } io.clear(); }
            const auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration<double>(now - tp).count() > 0.2) { tp = now; say("{\"ev\":\"bounce\",\"done\":" + jnum(std::round((double)done / (double)n * 1000) / 1000) + "}"); }
        }
        if (ok && !cancelled && !io.empty() && fwrite(io.data(), 4, io.size(), f) != io.size()) ok = false;
        ok = fclose(f) == 0 && ok;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
        const double sr = G->sr;
        delete G; delete AS; delete XT;
        E.bounces++;
        if (cancelled || !ok) unlink(outp.c_str());
        E.bouncing = false;
        if (cancelled) say(re + "\"ok\":false,\"cancelled\":true,\"error\":\"cancelled\"}");
        else if (!ok) say(re + "\"ok\":false,\"error\":" + jstr("could not write " + outp + " (is the disk full?)") + "}");
        else say(re + "\"ok\":true,\"path\":" + jstr(outp) + ",\"frames\":" + std::to_string(n) + ",\"rate\":" + jnum(sr) + ",\"latencyFrames\":" + std::to_string(lat) +
                 ",\"peak\":" + jnum(peak) + ",\"nonFinite\":" + std::to_string(nonFinite) + ",\"loadMs\":" + jnum(std::round(loadMs * 10) / 10) + ",\"renderMs\":" + jnum(std::round(ms * 10) / 10) +
                 ",\"realtime\":" + jnum(ms > 0 ? std::round((double)n / sr * 1000.0 / ms * 10) / 10 : 0) + ",\"skipped\":" + sk + ",\"autoMissing\":[" + amiss + "]}");
    });
    return "";   // answered by the thread
}

#ifdef _WIN32
// task NB W1b: on Windows the sound arrives through a local named pipe (plat_win.cpp); the same ring, the same events
static alwin::SoundPipe gPipe;
static void stopSocket() {
    E.sockRun = false;
    gPipe.stop();   // wakes a wait for a sender and a read that would never return
    if (E.sockThread.joinable()) E.sockThread.join();
    gPipe.close();
    E.sockPath.clear();
}
static bool startSocket(const std::string& path, std::string& err) {
    stopSocket();
    if (!gPipe.open(path, err)) return false;
    E.sockPath = gPipe.name; E.sockRun = true; E.sockFrames = 0;
    E.sockThread = std::thread([]() {
        std::vector<uint8_t> buf(65536); size_t carry = 0;
        while (E.sockRun.load()) {
            if (!gPipe.accept()) break;
            if (!E.sockRun.load()) break;
            E.sockClient = true; carry = 0;
            auto lastIn = std::chrono::steady_clock::time_point();   // task NB-R5: the longest wait between arrivals
            say("{\"ev\":\"sound-connected\"}");
            while (E.sockRun.load()) {
                long n = gPipe.read(buf.data() + carry, buf.size() - carry);
                if (n <= 0) break;
                { auto now = std::chrono::steady_clock::now();
                  if (lastIn.time_since_epoch().count()) { uint64_t us = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(now - lastIn).count(); if (us > E.worstGapUs.load()) E.worstGapUs = us; }
                  lastIn = now; }
                size_t have = carry + (size_t)n, frames = have / 8;
                size_t done = 0;
                while (done < frames && E.sockRun.load()) {          // if the ring is full, wait for the device to take some
                    size_t took = E.ring.write((const float*)(buf.data() + done * 8), frames - done);
                    done += took;
                    if (took == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                E.sockFrames += frames;
                carry = have - frames * 8;
                if (carry) memmove(buf.data(), buf.data() + frames * 8, carry);
            }
            gPipe.endClient();
            E.sockClient = false;
            say("{\"ev\":\"sound-disconnected\"}");
        }
    });
    return true;
}
#else
static void stopSocket() {
    E.sockRun = false;
    if (E.listenFd >= 0) { shutdown(E.listenFd, SHUT_RDWR); close(E.listenFd); E.listenFd = -1; }
    // a sender that stopped sending (frozen, hung) would keep the socket thread in read() and this join waiting
    { std::lock_guard<std::mutex> g(E.clientLock); if (E.clientFd >= 0) shutdown(E.clientFd, SHUT_RDWR); }
    if (E.sockThread.joinable()) E.sockThread.join();
    if (!E.sockPath.empty()) unlink(E.sockPath.c_str());
}
static bool startSocket(const std::string& path, std::string& err) {
    stopSocket();
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { err = "could not make a socket"; return false; }
    sockaddr_un a; memset(&a, 0, sizeof a); a.sun_family = AF_UNIX;
    if (path.size() >= sizeof a.sun_path) { err = "the socket path is too long"; close(fd); return false; }
    strncpy(a.sun_path, path.c_str(), sizeof a.sun_path - 1);
    unlink(path.c_str());
    if (bind(fd, (sockaddr*)&a, sizeof a) != 0 || listen(fd, 1) != 0) { err = "could not open the socket at " + path; close(fd); return false; }
    E.listenFd = fd; E.sockPath = path; E.sockRun = true; E.sockFrames = 0;
    E.sockThread = std::thread([fd]() {
        std::vector<uint8_t> buf(65536); size_t carry = 0;
        while (E.sockRun.load()) {
            int c = accept(fd, nullptr, nullptr);
            if (c < 0) break;
            { std::lock_guard<std::mutex> g(E.clientLock); if (!E.sockRun.load()) { close(c); break; } E.clientFd = c; }
            E.sockClient = true; carry = 0;
            auto lastIn = std::chrono::steady_clock::time_point();   // task NB-R5: the longest wait between arrivals
            say("{\"ev\":\"sound-connected\"}");
            while (E.sockRun.load()) {
                ssize_t n = read(c, buf.data() + carry, buf.size() - carry);
                if (n <= 0) break;
                { auto now = std::chrono::steady_clock::now();
                  if (lastIn.time_since_epoch().count()) { uint64_t us = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(now - lastIn).count(); if (us > E.worstGapUs.load()) E.worstGapUs = us; }
                  lastIn = now; }
                size_t have = carry + (size_t)n, frames = have / 8;
                size_t done = 0;
                while (done < frames && E.sockRun.load()) {          // if the ring is full, wait for the device to take some
                    size_t took = E.ring.write((const float*)(buf.data() + done * 8), frames - done);
                    done += took;
                    if (took == 0) usleep(1000);
                }
                E.sockFrames += frames;
                carry = have - frames * 8;
                if (carry) memmove(buf.data(), buf.data() + frames * 8, carry);
            }
            { std::lock_guard<std::mutex> g(E.clientLock); E.clientFd = -1; close(c); }
            E.sockClient = false;
            say("{\"ev\":\"sound-disconnected\"}");
        }
    });
    return true;
}
#endif  // _WIN32 (task NB W1b)

static std::string formatsJson(uint32_t dev) {
    std::string s = "[";
    auto v = listPhysicalFormats(dev);
    for (size_t i = 0; i < v.size(); i++) s += std::string(i ? "," : "") + "{\"rate\":" + jnum(v[i].rate) + ",\"bits\":" + std::to_string(v[i].bits) + ",\"float\":" + tf(v[i].isFloat) + ",\"mixable\":" + tf(v[i].mixable) + ",\"channels\":" + std::to_string(v[i].channels) + "}";
    return s + "]";
}
static double ceilingOf(uint32_t dev) { std::lock_guard<std::mutex> g(E.ceilLock); auto it = E.ceiling.find(dev); return it == E.ceiling.end() ? -1 : it->second; }
static void raiseCeiling(uint32_t dev, double v) { if (!(v >= 0)) return; std::lock_guard<std::mutex> g(E.ceilLock); auto it = E.ceiling.find(dev); if (it == E.ceiling.end() || v > it->second) E.ceiling[dev] = v; }
static void stopRamp() { E.rampStop = true; if (E.rampThread.joinable()) E.rampThread.join(); E.rampStop = false; E.ramping = false; }

// task NB-R4 (review C10): a number from the page is used only when it is a plain finite number in range
static bool numArg(const Msg& m, const char* k, double lo, double hi, bool whole, double& out, std::string& err) {
    std::string raw = m.str(k); char* end = nullptr;
    double v = raw.empty() ? NAN : strtod(raw.c_str(), &end);
    if (raw.empty() || (end && *end) || !std::isfinite(v) || v < lo || v > hi || (whole && v != std::floor(v))) {
        err = std::string(k) + " must be " + (whole ? "a whole number" : "a number") + " from " + jnum(lo) + " to " + jnum(hi) + " (got " + (raw.empty() ? "nothing" : raw) + ")";
        return false;
    }
    out = v; return true;
}
// ---- task NB, recording (alengine 0.12) ----------------------------------------------------------------
static int64_t steadyNs() { return (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void recPushEv(int kind, uint64_t at, double beat) {   // the input's thread (or the command thread once the input has stopped)
    const uint64_t w = E.evW.load(std::memory_order_relaxed);
    if (w - E.evR.load(std::memory_order_acquire) >= 64) return;
    E.recEv[w % 64].kind = kind; E.recEv[w % 64].at = at; E.recEv[w % 64].beat = beat;
    E.evW.store(w + 1, std::memory_order_release);
}
// the input's thread: a meter, and while armed and playing every frame into the ring
// task CXR (alengine 1.57): the monitoring input at the output's rate when the two differ. Input's thread only; no allocation.
struct CxrRs {
    static constexpr int TAPS = 16, HALF = 8, PH = 256, CAP = 16384 + 64;
    double ratio = 0, pos = HALF - 1; int n = 0; float tab[(PH + 1) * TAPS] = {}; float buf[Eng::MONS][CAP] = {};
    void make(double r) {   // r = input rate / output rate
        ratio = r; pos = HALF - 1; n = 0; for (auto& b : buf) std::fill(b, b + CAP, 0.f);
        const double fc = std::min(1.0, 1.0 / r) * 0.94;   // of the input's Nyquist
        for (int p = 0; p <= PH; p++) {
            const double f = (double)p / PH; double sum = 0; float* t = tab + (size_t)p * TAPS;
            for (int k = 0; k < TAPS; k++) {
                const double x = (k - (HALF - 1)) - f, w = std::fabs(x) >= HALF ? 0.0 : 0.42 + 0.5 * std::cos(3.141592653589793 * x / HALF) + 0.08 * std::cos(2 * 3.141592653589793 * x / HALF);
                const double sx = x == 0 ? 1.0 : std::sin(3.141592653589793 * fc * x) / (3.141592653589793 * fc * x);
                t[k] = (float)(fc * sx * w); sum += t[k];
            }
            if (sum != 0) for (int k = 0; k < TAPS; k++) t[k] = (float)(t[k] / sum);   // unity gain at DC
        }
    }
} gCxr;
std::atomic<uint64_t> gCxrFrames{0}; std::atomic<bool> gCxrReset{true};
// returns false when the ring has no room (the frames are dropped, as without conversion)
static bool cxrPush(const float* const* in, int C, int frames, double ratio) {
    CxrRs& R = gCxr; const int M = Eng::MONS;
    if (gCxrReset.exchange(false, std::memory_order_acq_rel) || std::fabs(R.ratio - ratio) > 1e-9) R.make(ratio);
    if (R.n + frames > CxrRs::CAP) { R.n = 0; R.pos = CxrRs::HALF - 1; }   // cannot happen with the HAL's buffers; start over
    for (int c = 0; c < M; c++) { float* b = R.buf[c] + R.n; if (c < C) std::memcpy(b, in[c], sizeof(float) * (size_t)frames); else std::fill(b, b + frames, 0.f); }
    R.n += frames;
    const uint64_t w0 = E.monW.load(std::memory_order_relaxed), r = E.monR.load(std::memory_order_acquire);
    const int est = (int)std::ceil(frames / ratio) + 2;
    bool room = w0 - r + (uint64_t)est <= Eng::MONCAP; uint64_t w = w0;
    while ((int)R.pos + CxrRs::HALF < R.n) {
        const int i0 = (int)R.pos; const double fr = (R.pos - i0) * CxrRs::PH; const int p = (int)fr; const float a = (float)(fr - p);
        const float* t0 = R.tab + (size_t)p * CxrRs::TAPS; const float* t1 = t0 + CxrRs::TAPS;
        if (room) {
            float* d = E.monRing.data() + (w % Eng::MONCAP) * M;
            for (int c = 0; c < M; c++) {
                if (c >= C) { d[c] = 0.f; continue; }
                const float* x = R.buf[c] + i0 - (CxrRs::HALF - 1); float s = 0.f;
                for (int k = 0; k < CxrRs::TAPS; k++) s += x[k] * (t0[k] + a * (t1[k] - t0[k]));
                d[c] = s;
            }
            w++;
        }
        R.pos += R.ratio;
    }
    const int keep0 = (int)R.pos - (CxrRs::HALF - 1);   // the oldest frame still needed
    if (keep0 > 0) { for (int c = 0; c < M; c++) std::memmove(R.buf[c], R.buf[c] + keep0, sizeof(float) * (size_t)(R.n - keep0)); R.n -= keep0; R.pos -= keep0; }
    if (room) { E.monW.store(w, std::memory_order_release); gCxrFrames.fetch_add(w - w0, std::memory_order_relaxed); }
    return room;
}
static void onInput(void*, const float* const* in, int ch, int frames) {
    const int64_t nowNs = steadyNs();
    if (E.inHoldNs.load(std::memory_order_relaxed) > nowNs) return;   // alengine 0.16: a test holds the input back (a stall)
    const int64_t lastNs = E.inLastNs.exchange(nowNs);
    float pk = E.inPeak.load(std::memory_order_relaxed);
    for (int c = 0; c < ch && c < 8; c++) for (int i = 0; i < frames; i++) { const float a = std::fabs(in[c][i]); if (a > pk) pk = a; }
    E.inPeak.store(pk, std::memory_order_relaxed);
    if (E.monWant.load(std::memory_order_relaxed)) {   // alengine 0.17: input monitoring
        const int C = std::min(ch, E.monCh.load(std::memory_order_relaxed)), M = Eng::MONS; const uint64_t w = E.monW.load(std::memory_order_relaxed), r = E.monR.load(std::memory_order_acquire);
        const double ir = E.input.rate, orr = E.rate.load(std::memory_order_relaxed);
        if (ir > 0 && orr > 0 && std::fabs(ir - orr) > 0.5) { if (!cxrPush(in, C, frames, ir / orr)) E.monDrop += (uint64_t)frames; }   // task CXR: another rate
        else if (w - r + (uint64_t)frames > Eng::MONCAP) E.monDrop += (uint64_t)frames;
        else {
            for (int i = 0; i < frames; i++) { float* d = E.monRing.data() + ((w + (uint64_t)i) % Eng::MONCAP) * M; for (int c = 0; c < M; c++) d[c] = c < C ? in[c][i] : 0.f; }
            E.monW.store(w + (uint64_t)frames, std::memory_order_release);
        }
    }
    const long long pub = E.outPub.load();
    // alengine 0.15: a take starts only once the device has taken the play's seek (seekReq consumed, outPub fresh); a
    // stale outPub from an earlier play (stopped by an export or a reload, not by the callback) placed takes 30 beats late
    const bool want = E.recArmed.load() && E.playing.load() && E.source.load() == 4 && pub >= 0 && E.seekReq.load() < 0 && !E.bouncing.load() && E.inCap > 0;
    if (!want) { if (E.recOn.load()) { recPushEv(2, E.inW.load(std::memory_order_relaxed), 0); E.recOn = false; } return; }
    if (!E.recOn.load()) {
        // the graph frame the device takes now, less the way out (output latency) and the way in (input latency, this
        // buffer included): the frame that was heard when this buffer's first sample came in; less the lead: the beat
        const double nowFrame = (double)pub + (double)(steadyNs() - E.outPubNs.load()) * 1e-9 * E.rate.load();
        const double f0 = nowFrame - E.outLat.load() - (double)E.input.latencyFrames - E.graphLead.load();
        recPushEv(1, E.inW.load(std::memory_order_relaxed), f0 / E.outFpb.load());
        E.recOn = true;
    }
    uint64_t w = E.inW.load(std::memory_order_relaxed); const uint64_t r = E.inR.load(std::memory_order_acquire);
    if (w - r + (uint64_t)frames > E.inCap) { if (E.inOverruns.load(std::memory_order_relaxed) == E.recOver0.load(std::memory_order_relaxed)) E.recDisk++; E.inOverruns += (uint64_t)frames; return; }   // the writer fell 4 s behind
    E.recOver0.store(E.inOverruns.load(std::memory_order_relaxed), std::memory_order_relaxed);
    {   // alengine 0.16: the input stopped calling for a while (more than 4 buffers): silence for the gap, so what follows stays in place
        const double gap = lastNs > 0 ? (double)(nowNs - lastNs) * 1e-9 * E.input.rate - frames : 0;
        if (gap > 4.0 * frames && E.recOn.load(std::memory_order_relaxed)) {
            const uint64_t g = (uint64_t)std::min(gap, (double)(E.inCap / 2)); const int C0 = E.inCh;
            if (w - r + g + (uint64_t)frames <= E.inCap) { for (uint64_t i = 0; i < g; i++) { float* d = E.inRing.data() + ((w + i) % E.inCap) * (size_t)C0; for (int c = 0; c < C0; c++) d[c] = 0.f; } w += g; E.inGapFill += (int64_t)g; }
        }
    }
    const int C = E.inCh;
    for (int i = 0; i < frames; i++) { float* d = E.inRing.data() + ((w + (uint64_t)i) % E.inCap) * (size_t)C; for (int c = 0; c < C; c++) d[c] = c < ch ? in[c][i] : 0.f; }
    E.inW.store(w + (uint64_t)frames, std::memory_order_release);
}
// a 32-bit float stereo WAV written as it comes; the sizes are filled in when it closes
struct RecFile { FILE* f = nullptr; std::string path, id, name; int c0 = 0, c1 = 0, n = 0; uint64_t frames = 0; double beat = 0; float bpk = 0; int bn = 0; uint64_t b0 = 0, bDone = 0; std::string pk; bool bad = false; };
// alengine 0.16 (R1): the sidecar that lets the shell put back a take after a crash
static void recSide(const RecFile& f, uint32_t sr, bool open) {
    FILE* j = fopen((f.path.substr(0, f.path.size() - 4) + ".json").c_str(), "wb"); if (!j) return;
    std::string proj; { std::lock_guard<std::mutex> g(E.recM); proj = E.recProject; }
    const std::string t = "{\"id\":" + jstr(f.id) + ",\"name\":" + jstr(f.name) + ",\"project\":" + jstr(proj) + ",\"wav\":" + jstr(f.path) + ",\"beat\":" + jnum(f.beat) + ",\"rate\":" + std::to_string(sr) + ",\"take\":" + std::to_string(f.n) + ",\"open\":" + (open ? "true" : "false") + ",\"frames\":" + std::to_string(f.frames) + ",\"time\":" + std::to_string((long long)time(nullptr)) + "}\n";
    fwrite(t.data(), 1, t.size(), j); fclose(j);
}
static void recHeader(FILE* f, uint32_t sr, uint64_t frames) {
    const uint32_t dl = (uint32_t)std::min<uint64_t>(frames * 8, 0xffffffffull - 36), riff = 36 + dl, fmtLen = 16, byteRate = sr * 8; const uint16_t fmt = 3, ch = 2, align = 8, bits = 32;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtLen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&byteRate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f);
    fseek(f, 0, SEEK_END);
}
// task NP 26 (alengine 0.98): {"cmd":"retro","sec":0..600,"peaks":B,"out":path,"n":frames}: sec sets the ring (0 = off; the
// same sec keeps it), peaks answers B peaks oldest to newest, out writes the last n frames as a 32-bit float stereo WAV
static std::string retroCmd(const Msg& m) {
    const double rate = E.rate.load() > 0 ? E.rate.load() : 48000;
    if (m.has("sec")) { const double v = m.num("sec", 0); if (!std::isfinite(v) || v < 0 || v > 600) return "\"ok\":false,\"error\":\"sec: 0 to 600\""; if (!NPR.set((int)std::lround(v), rate)) return "\"ok\":false,\"error\":\"not enough memory for the sound buffer\""; }
    std::string r = "\"ok\":true,\"sec\":" + std::to_string(NPR.sec()) + ",\"rate\":" + jnum(rate) + ",\"fill\":" + jnum(std::round(NPR.fill() * 10000) / 10000);
    if (m.has("peaks")) {
        const int B = (int)std::max(0.0, std::min(4000.0, m.num("peaks", 0))); const std::vector<float> P = NPR.peaks(B);
        r += ",\"p\":["; for (size_t i = 0; i < P.size(); i++) { char t[24]; snprintf(t, sizeof t, "%s%.4g", i ? "," : "", (double)P[i]); r += t; } r += "]";
    }
    if (m.has("out")) {
        const std::string path = m.str("out"); if (path.empty()) return "\"ok\":false,\"error\":\"out: a file\"";
        const double nn = m.num("n", 0); if (!std::isfinite(nn) || nn < 0) return "\"ok\":false,\"error\":\"n: frames\"";
        std::vector<float> st; double rr = rate; const size_t n = NPR.last((size_t)std::min(nn, 600.0 * 384000), st, rr);
        FILE* f = fopen(path.c_str(), "wb"); if (!f) return "\"ok\":false,\"error\":" + jstr("cannot write " + path);
        recHeader(f, (uint32_t)std::llround(rr), n); const bool ok = fwrite(st.data(), sizeof(float), n * 2, f) == n * 2; fclose(f);
        if (!ok) return "\"ok\":false,\"error\":\"the disk refused the sound buffer\"";
        r += ",\"path\":" + jstr(path) + ",\"frames\":" + std::to_string(n) + ",\"fileRate\":" + jnum(rr);
    }
    return r;
}
static void recWriter() {
    std::vector<RecFile> open; std::vector<float> st; uint64_t dropBase = E.stream.overloads.load();
    const uint32_t sr = (uint32_t)std::llround(E.input.rate > 0 ? E.input.rate : E.rate.load());
    auto lastSay = std::chrono::steady_clock::now(), lastHdr = lastSay; uint64_t stallFlag = 0;
    static const char* HX = "0123456789abcdef";
    auto sayRec = [&](bool force) {   // alengine 0.16: new peak blocks and the counters, about 25 times a second
        const auto now = std::chrono::steady_clock::now();
        if (!force && std::chrono::duration<double>(now - lastSay).count() < 0.04) return;
        lastSay = now;
        std::string t; bool any = false;
        for (auto& f : open) { if (f.pk.empty() && !force) continue; t += std::string(any ? "," : "") + "{\"id\":" + jstr(f.id) + ",\"n\":" + std::to_string(f.n) + ",\"beat\":" + jnum(f.beat) + ",\"rate\":" + std::to_string(sr) + ",\"b0\":" + std::to_string(f.b0) + ",\"pk\":\"" + f.pk + "\"}"; any = true; f.b0 = f.bDone; f.pk.clear(); }
        if (!any && !force) return;
        say("{\"ev\":\"rec\",\"takes\":[" + t + "],\"drop\":" + std::to_string(E.recDrop.load()) + ",\"disk\":" + std::to_string(E.recDisk.load()) + ",\"stall\":" + std::to_string(E.recStall.load()) + ",\"input\":" + std::to_string(E.recInLost.load()) + ",\"frames\":" + std::to_string(E.recFrames.load()) + "}");
    };
    auto closeAll = [&] {
        sayRec(true);
        for (auto& f : open) {
            if (!f.f) continue;
            recHeader(f.f, sr, f.frames); if (fflush(f.f) != 0 || ferror(f.f)) E.recDisk++; fclose(f.f); recSide(f, sr, false);
            std::lock_guard<std::mutex> g(E.recM);
            E.takesJson += std::string(E.takesJson.empty() ? "" : ",") + "{\"id\":" + jstr(f.id) + ",\"path\":" + jstr(f.path) + ",\"beat\":" + jnum(f.beat) + ",\"frames\":" + std::to_string(f.frames) + ",\"rate\":" + std::to_string(sr) + "}";
            E.takesDone++;
        }
        open.clear();
    };
    for (;;) {
        const bool running = E.recRun.load();
        const uint64_t w = E.inW.load(std::memory_order_acquire);
        uint64_t r = E.inR.load(std::memory_order_relaxed);
        for (;;) {
            const bool hasEv = E.evR.load(std::memory_order_relaxed) < E.evW.load(std::memory_order_acquire);
            Eng::RecEv ev; if (hasEv) ev = E.recEv[E.evR.load(std::memory_order_relaxed) % 64];
            const uint64_t upto = hasEv && ev.at < w ? std::max(ev.at, r) : w;
            if (upto > r && !open.empty()) {
                const size_t n = (size_t)(upto - r); st.resize(n * 2);
                for (auto& f : open) {
                    for (size_t i = 0; i < n; i++) { const float* d = E.inRing.data() + ((r + i) % E.inCap) * (size_t)E.inCh; st[2 * i] = d[f.c0]; st[2 * i + 1] = d[f.c1]; }
                    if (f.f && fwrite(st.data(), sizeof(float), n * 2, f.f) != n * 2 && !f.bad) { f.bad = true; E.recDisk++; }
                    for (size_t i = 0; i < n; i++) {   // peak blocks of 256 frames
                        const float a = std::max(std::fabs(st[2 * i]), std::fabs(st[2 * i + 1])); if (a > f.bpk) f.bpk = a;
                        if (++f.bn == 256) { const int q = (int)std::lround(std::min(1.f, f.bpk) * 255.f); f.pk += HX[q >> 4]; f.pk += HX[q & 15]; f.bpk = 0; f.bn = 0; f.bDone++; }
                    }
                    f.frames += n;
                }
                E.recFrames += n;
            }
            r = upto; E.inR.store(r, std::memory_order_release);
            if (!hasEv || ev.at > r) break;
            if (ev.kind == 1) {
                closeAll();
                std::vector<Eng::RecTrack> tr; std::string dir; int n;
                { std::lock_guard<std::mutex> g(E.recM); tr = E.recTracks; dir = E.recDir; n = ++E.takeN; }
                dropBase = E.stream.overloads.load();   // dropouts count from the take's start (the counters run from record on)
                for (auto& t : tr) {
                    RecFile f; f.id = t.id; f.name = t.name; f.n = n; f.c0 = t.c0; f.c1 = t.c1; f.beat = ev.beat;
                    std::string safe; for (char c : t.id) safe += (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
                    f.path = dir + "/take-" + std::to_string(n) + "-" + safe + ".wav";
                    f.f = fopen(f.path.c_str(), "wb");
                    if (f.f) recHeader(f.f, sr, 0); else E.recDisk++;
                    recSide(f, sr, true);
                    open.push_back(f);
                }
            } else closeAll();
            E.evR.store(E.evR.load(std::memory_order_relaxed) + 1, std::memory_order_release);
        }
        if (!running && E.evR.load() >= E.evW.load() && E.inR.load() >= E.inW.load()) break;
        if (!open.empty()) {   // alengine 0.16: R7 counters, R1 a valid file on disk every second
            const uint64_t ov = E.stream.overloads.load(); if (ov > dropBase) { E.recDrop += ov - dropBase; dropBase = ov; }
            const int64_t li = E.inLastNs.load(), nowNs = steadyNs();
            const bool want = E.recArmed.load() && E.playing.load() && E.source.load() == 4 && E.inOn.load();
            if (want && li > 0 && nowNs - li > 1000000000LL) {
                if (!stallFlag) { stallFlag = 1; const DeviceInfo di = deviceInfo(E.input.dev); if (di.name.empty() && di.uid.empty()) E.recInLost++; else E.recStall++; }
            } else stallFlag = 0;
            const auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration<double>(now - lastHdr).count() >= 1.0) { lastHdr = now; for (auto& f : open) if (f.f) { recHeader(f.f, sr, f.frames); if (fflush(f.f) != 0 && !f.bad) { f.bad = true; E.recDisk++; } } }
            sayRec(false);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    closeAll();
}
static std::string inputCmd(const Msg& m) {
    if (!m.flag("on")) {
        if (E.recArmed.load() || E.recRun.load()) return "\"ok\":false,\"error\":\"recording: send record off first\"";
        E.monWant = false; E.monCh = 0; E.input.stop(); E.inOn = false; return "\"ok\":true,\"on\":false";
    }
    if (E.recRun.load()) return "\"ok\":false,\"error\":\"recording: send record off first\"";
    uint32_t dev = m.has("uid") && !m.str("uid").empty() ? deviceByUid(m.str("uid")) : defaultInputDevice();
    if (!dev) return "\"ok\":false,\"error\":\"no such input device\"";
    std::string err;
    if (!E.input.start(dev, onInput, nullptr, err)) { E.inOn = false; return "\"ok\":false,\"error\":" + jstr(err); }
    E.inOn = true; E.monCh = std::min(E.input.channels, (int)Eng::MONS);   // alengine 0.17: monitoring reads these
    const DeviceInfo d = deviceInfo(dev);
    std::string warn = "";
    if (E.isOpen.load() && std::fabs(E.input.rate - E.rate.load()) > 0.5) warn = "the input runs at " + jnum(E.input.rate) + " Hz and the output at " + jnum(E.rate.load()) + " Hz: set both to the same rate to record";
    return "\"ok\":true,\"on\":true,\"device\":" + jstr(d.name) + ",\"uid\":" + jstr(d.uid) + ",\"channels\":" + std::to_string(E.input.channels) + ",\"rate\":" + jnum(E.input.rate) + ",\"latencyFrames\":" + std::to_string(E.input.latencyFrames) + ",\"warning\":" + jstr(warn);
}
// alengine 0.17 (task NB, input monitoring): {"cmd":"monitor","tracks":"[{\"id\":\"t3\",\"ch\":[0,1],\"mode\":\"in\"|\"auto\",
// \"armed\":true}]","uid":"..."} the tracks that listen to the input (opened if needed, like record's); an empty list
// ends monitoring (and closes the input when nothing records).
static std::string monitorCmd(const Msg& m, bool addOk = false) {   // task NP 25: addOk for 'vxin'
    JValue a; std::string err;
    const std::string ts = m.has("tracks") ? m.str("tracks") : "[]";
    if (!parseJson(ts, a, err) || a.t != JValue::Array) return "\"ok\":false,\"error\":\"tracks: a list of {id, ch, mode, armed}\"";
    std::vector<Eng::MonSlot> sl;
    for (auto& t : a.a) {
        Eng::MonSlot x; const std::string id = t["id"].str(), md = t["mode"].str("in");
        if (id.empty() || id.size() >= sizeof(x.id)) return "\"ok\":false,\"error\":\"a track without a usable id\"";
        if (md != "in" && md != "auto" && !(addOk && md == "add")) continue;   // "off": not listed
        if (t["gain"].t == JValue::Number) x.gain = (float)std::max(0.0, std::min(4.0, t["gain"].n));   // task NP 25
        memcpy(x.id, id.c_str(), id.size() + 1); x.mode = md == "in" ? 1 : md == "add" ? 3 : 2; x.armed = t["armed"].t == JValue::Bool ? t["armed"].b : false;
        const JValue& ch = t["ch"]; int c0 = 0, c1 = -1;
        if (ch.t == JValue::Array && !ch.a.empty()) { c0 = (int)ch.a[0].num(0); c1 = ch.a.size() > 1 ? (int)ch.a[1].num(0) : -1; } else if (ch.t == JValue::Number) c0 = (int)ch.n;
        if (c1 < 0) c1 = c0;
        if (c0 < 0 || c1 < 0 || c0 > 63 || c1 > 63) return "\"ok\":false,\"error\":\"ch: input channels from 0\"";
        x.c0 = c0; x.c1 = c1; if (sl.size() < 64) sl.push_back(x);
    }
    if (!sl.empty() && !E.inOn.load()) { Msg on; on.v["on"] = "true"; if (m.has("uid")) on.v["uid"] = m.str("uid"); const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r; }
    const bool rsOn = !sl.empty() && std::fabs(E.input.rate - E.rate.load()) > 0.5;   // task CXR (alengine 1.57): converted on the input's thread, no longer refused
    if (rsOn && !E.monWant.load()) gCxrReset.store(true);
    // the table the device's thread is not reading: wait (at most 100 ms) until it has taken the last one
    const bool live = E.isOpen.load() && E.source.load() == 4;
    for (int i = 0; i < 50 && live && E.monAck.load() != E.monGen.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const uint32_t ng = E.monGen.load() + 1; const int b = (int)(ng & 1);
    for (size_t i = 0; i < sl.size(); i++) E.monCfg[b][i] = sl[i];
    E.monCnt[b] = (int)sl.size();
    const DeviceInfo od = E.dev ? deviceInfo(E.dev) : DeviceInfo();
    E.monMargin = 128 + (int)std::max<uint32_t>(256, od.buffer);   // one quantum and the larger of a device buffer or 256 frames in hand
    E.monWant = !sl.empty() && E.inOn.load();
    E.monGen.store(ng, std::memory_order_release);
    if (sl.empty() && E.inOn.load() && !E.recArmed.load() && !E.recRun.load()) { E.monCh = 0; E.input.stop(); E.inOn = false; }
    const double rt = E.rate.load() > 0 ? E.rate.load() : 48000;
    const double lat = (double)E.input.latencyFrames * (rsOn && E.input.rate > 0 ? rt / E.input.rate : 1.0) + (rsOn ? CxrRs::HALF : 0) + E.monMargin.load() + (double)(od.latency + od.safetyOffset + od.streamLatency + od.buffer);
    return "\"ok\":true,\"monitoring\":" + std::to_string(sl.size()) + ",\"channels\":" + std::to_string(E.monCh.load()) + ",\"latencyMs\":" + jnum(std::round(lat * 10000.0 / rt) / 10) + ",\"resampled\":" + (rsOn ? "true" : "false") + ",\"inRate\":" + jnum(E.input.rate);
}
static std::string recordCmd(const Msg& m) {
    if (m.flag("off")) {
        E.recArmed = false;
        for (int i = 0; i < 200 && E.recOn.load() && E.inOn.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));   // the input's thread ends the take
        if (E.recOn.load()) { recPushEv(2, E.inW.load(), 0); E.recOn = false; }   // the input stopped calling: end it here
        E.recRun = false; if (E.recThread.joinable()) E.recThread.join();
        std::string t; { std::lock_guard<std::mutex> g(E.recM); t = E.takesJson; E.takesJson.clear(); }
        return "\"ok\":true,\"takes\":[" + t + "],\"overruns\":" + std::to_string(E.inOverruns.load()) + ",\"frames\":" + std::to_string(E.recFrames.load()) + ",\"drop\":" + std::to_string(E.recDrop.load()) + ",\"disk\":" + std::to_string(E.recDisk.load()) + ",\"stall\":" + std::to_string(E.recStall.load()) + ",\"input\":" + std::to_string(E.recInLost.load()) + ",\"gapFrames\":" + std::to_string(E.inGapFill.load());
    }
    if (E.bouncing.load()) return "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"";
    if (E.recRun.load()) return "\"ok\":false,\"error\":\"already recording: send record off first\"";
    if (!E.inOn.load()) { Msg on; on.v["on"] = "true"; if (m.has("uid")) on.v["uid"] = m.str("uid"); const std::string r = inputCmd(on); if (r.compare(0, 9, "\"ok\":true") != 0) return r; }
    if (std::fabs(E.input.rate - E.rate.load()) > 0.5) return "\"ok\":false,\"error\":" + jstr("the input runs at " + jnum(E.input.rate) + " Hz and the output at " + jnum(E.rate.load()) + " Hz: set both to the same rate to record");
    const std::string dir = m.str("dir");
    if (dir.empty()) return "\"ok\":false,\"error\":\"no folder for the takes (dir)\"";
    JValue a; std::string err;
    if (!parseJson(m.str("tracks"), a, err) || a.t != JValue::Array || a.a.empty()) return "\"ok\":false,\"error\":\"tracks: a list of {id, ch}\"";
    std::vector<Eng::RecTrack> tr;
    for (auto& t : a.a) {
        Eng::RecTrack x; x.id = t["id"].str(); x.name = t["name"].str(); const JValue& ch = t["ch"];
        if (x.id.empty()) return "\"ok\":false,\"error\":\"a track without id\"";
        int c0 = 0, c1 = -1;
        if (ch.t == JValue::Array && !ch.a.empty()) { c0 = (int)ch.a[0].num(0); c1 = ch.a.size() > 1 ? (int)ch.a[1].num(0) : -1; } else if (ch.t == JValue::Number) c0 = (int)ch.n;
        if (c1 < 0) c1 = c0;   // mono: the same channel on both sides
        if (c0 < 0 || c1 < 0 || c0 >= E.input.channels || c1 >= E.input.channels) return "\"ok\":false,\"error\":" + jstr("track " + x.id + ": the input has " + std::to_string(E.input.channels) + " channels");
        x.c0 = c0; x.c1 = c1; tr.push_back(x);
    }
    { const DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo(); E.outLat = (double)(d.latency + d.safetyOffset + d.streamLatency + d.buffer); }
    E.inCap = 0;   // the input's thread writes nothing while the ring is replaced
    E.inCh = std::max(1, E.input.channels);
    std::vector<float> ring((size_t)std::max(48000.0, E.input.rate) * 4 * (size_t)E.inCh, 0.f);   // 4 s of every input channel
    E.inRing.swap(ring); E.inW = 0; E.inR = 0; E.evW = 0; E.evR = 0; E.inOverruns = 0; E.recOver0 = 0; E.recFrames = 0; E.recOn = false; E.inGapFill = 0; E.inLastNs = 0;
    E.recDrop = 0; E.recDisk = 0; E.recStall = 0; E.recInLost = 0;
    { std::lock_guard<std::mutex> g(E.recM); E.recTracks = tr; E.recDir = dir; E.takesJson.clear(); E.recProject = m.str("project"); }
    E.inCap = E.inRing.size() / (size_t)E.inCh;
    E.recRun = true; E.recThread = std::thread(recWriter);
    E.recArmed = true;
    return "\"ok\":true,\"armed\":" + std::to_string(tr.size()) + ",\"channels\":" + std::to_string(E.input.channels) + ",\"rate\":" + jnum(E.input.rate) + ",\"inputLatencyFrames\":" + std::to_string(E.input.latencyFrames) + ",\"outputLatencyFrames\":" + jnum(E.outLat.load());
}
// task NB H26: the two paths for the page (lane J's names: live_ms, playback_ms, rendered, late, liveRuns)
static std::string tbJson() {
    static const char* sn[] = {"off", "idle", "run", "halting"};
    BusGraph* g = E.graph; const double sr = g ? g->sr : E.rate.load(); const int Q = g ? g->quantum : 128;
    const uint32_t fmax = E.stream.maxFrames.load();
    const double liveMs = (fmax && fmax < 1000000 ? fmax : 0) * 1000.0 / std::max(1.0, sr) + Q * 1000.0 / std::max(1.0, sr);
    const int st = E.tbState.load();
    return ",\"twoBuf\":{\"on\":" + std::string(tf(E.tbOn.load())) + ",\"state\":\"" + sn[st & 3] + "\",\"aheadMs\":" + jnum(E.tbAheadMs.load()) +
           ",\"queueQuanta\":" + std::to_string(E.tbK ? E.tbD.load() : 0) + ",\"queued\":" + std::to_string(st == 2 ? E.tbW.load() - E.tbR.load() : 0) +
           ",\"live_ms\":" + jnum(std::round(liveMs * 10) / 10) + ",\"playback_ms\":" + jnum(E.tbK ? std::round(E.tbD.load() * Q * 10000.0 / sr) / 10 : 0) +
           ",\"liveNodes\":" + std::to_string(st == 2 ? E.tbLiveN.load() : 0) + ",\"rendered\":" + std::to_string(st == 2 ? E.tbPlayN.load() : 0) +
           ",\"late\":" + std::to_string(E.tbLate.load()) + ",\"liveRuns\":" + std::to_string(E.stream.overloads.load()) + ",\"handovers\":" + std::to_string(E.tbHandovers.load()) +
           ",\"keysWaited\":" + std::to_string(E.tbDeferred.load()) + ",\"quanta\":" + std::to_string(E.tbQuanta.load()) + ",\"runs\":" + std::to_string(E.tbRuns.load()) +
           ",\"rearms\":" + std::to_string(E.tbRearms.load()) + ",\"rearmGaps\":" + std::to_string(E.tbRearmGaps.load()) + ",\"returns\":" + std::to_string(E.tbReturns.load()) + ",\"returnStops\":" + std::to_string(E.tbRetStops.load()) + ",\"returning\":" + std::string(tf(st == 2 && E.tbRetK.load() >= 0)) +
           ",\"primeMs\":" + jnum(E.tbPrimes.load() ? std::round(E.tbPrimeFrames.load() * 1000.0 / std::max(1.0, E.rate.load()) / E.tbPrimes.load() * 10) / 10 : 0) +
           ",\"workgroup\":{\"joined\":" + std::string(tf(E.wgJoined.load())) + ",\"device\":" + std::to_string(E.wgDev.load()) + ",\"realtime\":" + tf(E.wgRt.load()) +
           ",\"joins\":" + std::to_string(E.wgJoins.load()) + ",\"leaves\":" + std::to_string(E.wgLeaves.load()) + ",\"rejoins\":" + std::to_string(E.wgCancels.load()) + ",\"fails\":" + std::to_string(E.wgFails.load()) +
           ",\"why\":" + [] { std::lock_guard<std::mutex> l(E.wgM); return jstr(E.wgWhy); }() + "}" +
           ",\"why\":" + jstr(!E.tbOn.load() ? "off" : (g && g->nodes.size() > (size_t)Eng::TBN) ? "over 512 tracks and buses: one path" : st == 1 ? "starts at the next Play or jump" : "") + "}";
}
// ---- task NB costs (UF, FT-F37 'NB needs'): costs:[{track,device,us}] for the status command: per track the instrument
// ('instrument'), each device (the page's fx id) and the rest ('track'), as average render microseconds per device buffer
// over the time since the previous status (the whole time since the project loaded on the first). The command thread
// only (status holds cmdM, as loadProject does). Nothing timed in the window: an empty list. ----
static std::string costsJson(uint32_t buffer) {
    static uint64_t seenGen = ~0ull; static std::vector<uint64_t> prev;   // per node: inst, rest, frames, dev[kCostDevs]
    BusGraph* g = E.graph;
    if (!g || !g->timeCosts || !g->costs) return "[]";
    constexpr size_t W = 3 + BusGraph::kCostDevs;
    if (seenGen != E.gen || prev.size() != g->costN * W) { seenGen = E.gen; prev.assign(g->costN * W, 0); }
    const double B = buffer > 0 ? (double)buffer : (double)g->quantum;
    std::string o = "["; bool any = false;
    auto one = [&](const std::string& tr, const std::string& dv, uint64_t ns, uint64_t fr) {
        if (!fr) return; char b[48]; snprintf(b, sizeof b, "%.2f", (double)ns / 1000.0 * B / (double)fr);
        o += std::string(any ? "," : "") + "{\"track\":" + jstr(tr) + ",\"device\":" + jstr(dv) + ",\"us\":" + b + "}"; any = true;
    };
    for (size_t i = 0; i < g->costN && i < g->nodes.size(); i++) {
        BusGraph::CostAcc& c = g->costs[i]; uint64_t* p = prev.data() + i * W; const BusNode& nd = g->nodes[i];
        const uint64_t ins = c.inst.load(std::memory_order_relaxed), rst = c.rest.load(std::memory_order_relaxed), fr = c.frames.load(std::memory_order_relaxed);
        const uint64_t dfr = fr - p[2];
        if (dfr) {
            if (nd.inst) one(nd.id, "instrument", ins - p[0], dfr);
            for (size_t k = 0; k < nd.slotNs.size(); k++) { const uint64_t d = c.dev[k].load(std::memory_order_relaxed);
                if (d - p[3 + k]) one(nd.id, k < nd.slotIds.size() && !nd.slotIds[k].empty() ? nd.slotIds[k] : "slot" + std::to_string(k), d - p[3 + k], dfr); p[3 + k] = d; }
            one(nd.id, "track", rst - p[1], dfr);
        }
        p[0] = ins; p[1] = rst; p[2] = fr;
    }
    return o + "]";
}
static std::string statusJson() {
    DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo();
    uint64_t cb = E.stream.callbacks.load();
    double vol = -1; getVolume(E.dev, vol); bool mute = false; getMute(E.dev, mute);
    std::string ch; bool chDef; { std::lock_guard<std::mutex> g(E.chLock); ch = E.chosenUid; chDef = E.chosenDefault; }   // task NB N0
    std::string s = std::string("\"open\":") + tf(E.isOpen.load()) + ",\"device\":" + jstr(d.name) + ",\"uid\":" + jstr(d.uid) +
        ",\"chosenUid\":" + jstr(ch) + ",\"followsDefault\":" + tf(chDef) + ",\"onChosen\":" + tf(E.isOpen.load() && (chDef || ch == d.uid)) + ",\"strictRefusals\":" + std::to_string(E.strictRefusals.load()) + ",\"waitingForChosen\":" + tf([] { std::lock_guard<std::mutex> g(E.pendLock); return E.pending; }()) + ",\"openedAfterWaiting\":" + std::to_string(E.pendOpened.load()) + ",\"defaultUid\":" + jstr(deviceInfo(defaultOutputDevice()).uid) + ",\"rate\":" + jnum(d.rate) + ",\"buffer\":" + std::to_string(d.buffer) +
        ",\"exclusive\":" + tf(d.hogPid == (int)getpid()) + ",\"exclusiveOwner\":" + std::to_string(d.hogPid) + ",\"onTheWire\":" + jstr(d.physicalFormat) + ",\"handedToUs\":" + jstr(E.stream.formatText) +
        ",\"deepestIntegerBits\":" + std::to_string(E.deepBits.load()) + ",\"keepsDeepest\":" + tf(E.wantDeepest.load()) +
        "," + slowJson() + ",\"volume\":" + jnum(vol) + ",\"mute\":" + tf(mute) + ",\"latencyFrames\":" + std::to_string(d.latency + d.safetyOffset + d.streamLatency + d.buffer) +
        // task NB-R4 (review C8): the figure above is the device's part only; sound from the page also waits in the ring
        ",\"deviceLatencyFrames\":" + std::to_string(d.latency + d.safetyOffset + d.streamLatency + d.buffer) +
        ",\"ringLatencyFrames\":" + std::to_string(E.source.load() == 3 && E.ring.frames ? E.ring.fill() : 0) +
        ",\"latencyNote\":" + jstr("device part (buffer, device, safety and stream latency) plus, for sound from the page, the ring; the page's own output buffering is not included") +
        ",\"protect\":{\"nonFinite\":" + std::to_string(E.nonFinite.load()) + ",\"clipped\":" + std::to_string(E.clipped.load()) + "}" +
        ",\"dither\":" + tf(E.stream.dither16) + ",\"formatRestarts\":" + std::to_string(E.formatRestarts.load()) + ",\"watchRepeatsIgnored\":" + std::to_string(E.watchSame.load()) + ",\"hushes\":" + std::to_string(E.hushes.load()) +
        ",\"output\":{\"waiting\":" + std::to_string(out::waiting.load()) + ",\"waitingMax\":" + std::to_string(out::waitingMax.load()) + ",\"eventsDropped\":" + std::to_string(out::dropped.load()) + "}" + ",\"volumeCeiling\":" + jnum(ceilingOf(E.dev)) + ",\"ramping\":" + tf(E.ramping.load()) +
        ",\"callbacks\":" + std::to_string(cb) + ",\"framesPerCallbackMin\":" + std::to_string(cb ? E.stream.minFrames.load() : 0) + ",\"framesPerCallbackMax\":" + std::to_string(E.stream.maxFrames.load()) +
        ",\"overloads\":" + std::to_string(E.stream.overloads.load()) + ",\"renderAvgMicroseconds\":" + jnum(cb ? E.stream.sumNs.load() / 1000.0 / cb : 0) + ",\"renderWorstMicroseconds\":" + jnum(E.stream.worstNs.load() / 1000.0) +
        ",\"source\":" + std::to_string(E.source.load()) + ",\"playing\":" + tf(E.playing.load()) + ",\"beat\":" + jnum((double)E.playFrame.load() / framesPerBeat()) + ",\"projectQuanta\":" + std::to_string(E.projQuanta.load()) + ",\"paramsDone\":" + std::to_string(E.parDone.load()) + ",\"paramsApplied\":" + std::to_string(E.parApplied.load()) + ",\"autoLanes\":" + std::to_string(E.autoLanes.load()) + ",\"autoQuanta\":" + std::to_string(E.autoQuanta.load()) + ",\"autoSets\":" + std::to_string(E.autoSets.load()) + ",\"projectLoads\":" + std::to_string(E.loads.load()) + ",\"inputOn\":" + tf(E.inOn.load()) + ",\"recording\":" + tf(E.recOn.load()) + ",\"recArmed\":" + tf(E.recArmed.load()) + ",\"recFrames\":" + std::to_string(E.recFrames.load()) + ",\"inPeak\":" + jnum(E.inPeak.exchange(0)) + ",\"takes\":" + std::to_string(E.takesDone.load()) + ",\"live\":{\"in\":" + std::to_string(E.liveIn.load()) + ",\"applied\":" + std::to_string(E.liveApplied.load()) + ",\"unknown\":" + std::to_string(E.liveUnknown.load()) + ",\"dropped\":" + std::to_string(E.liveDropped.load()) + ",\"waitMaxUs\":" + std::to_string(E.liveWaitMaxUs.load()) + ",\"waitAvgUs\":" + std::to_string(E.liveApplied.load() ? E.liveWaitSumUs.load() / E.liveApplied.load() : 0) + "}" + ",\"monitor\":{\"live\":" + tf(E.monLive.load()) + ",\"want\":" + tf(E.monWant.load()) + ",\"drop\":" + std::to_string(E.monDrop.load()) + ",\"under\":" + std::to_string(E.monUnder.load()) + ",\"skip\":" + std::to_string(E.monSkip.load()) + ",\"marginFrames\":" + std::to_string(E.monMargin.load()) + ",\"rs\":" + std::to_string(gCxrFrames.load()) + ",\"inRate\":" + jnum(E.inOn.load() ? E.input.rate : 0) + "}" + ",\"meters\":{\"on\":" + tf(E.mtWanted.load()) + ",\"lines\":" + std::to_string(E.mtMsgs.load()) + ",\"usAvg\":" + jnum(E.mtMsgs.load() ? std::round(E.mtUsSum.load() * 10.0 / E.mtMsgs.load()) / 10 : 0) + ",\"usMax\":" + std::to_string(E.mtUsMax.load()) + ",\"handOverNsAvg\":" + std::to_string(E.mtPubs.load() ? E.mtPubNs.load() / E.mtPubs.load() : 0) + "}" + tbJson() + pvStatus() + ",\"exporting\":" + tf(E.bouncing.load()) + ",\"exports\":" + std::to_string(E.bounces.load()) + ",\"peak\":" + jnum(E.peak.load()) +
        ",\"pageRate\":" + jnum(E.pageRate.load()) + ",\"rateOk\":" + tf(E.source.load() != 3 || E.rateOk.load()) + ",\"framesAtWrongRate\":" + std::to_string(E.mismatchFrames.load()) +
        ",\"ring\":{\"fill\":" + std::to_string(E.ring.frames ? E.ring.fill() : 0) + ",\"received\":" + std::to_string(E.sockFrames.load()) + ",\"ranEmpty\":" + std::to_string(E.ring.underruns.load()) +
        ",\"fillMinMs\":" + (E.ring.fillMin.load() == UINT64_MAX || E.ring.fillMinResetReq.load() ? std::string("null") : jnum(std::round(E.ring.fillMin.load() * 10000.0 / E.rate.load()) / 10)) +   // task NB-R5
        ",\"targetMs\":" + jnum(std::round(E.ring.target * 10000.0 / E.rate.load()) / 10) + ",\"worstGapMs\":" + jnum(std::round(E.worstGapUs.load() / 100.0) / 10) +
        ",\"droppedTimes\":" + std::to_string(E.ring.skips.load()) + ",\"droppedFrames\":" + std::to_string(E.ring.skippedFrames.load()) + ",\"silentFrames\":" + std::to_string(E.ring.silentFrames.load()) + ",\"connected\":" + tf(E.sockClient.load()) +
        ",\"clock\":" + jstr(E.ring.follow.load() ? "follow" : "exact") + ",\"ppm\":" + jnum(E.ring.ppmMilli.load() / 1000.0) + ",\"ppmMin\":" + jnum(E.ring.ppmMinMilli.load() / 1000.0) + ",\"ppmMax\":" + jnum(E.ring.ppmMaxMilli.load() / 1000.0) + "}";
    s += clipsStatus();   // task NB launch
    s += pgStatus();   // task VE7
    return s;
}

static void closeDeviceLocked(bool releaseHog);
static void closeDevice(bool releaseHog) { std::lock_guard<std::mutex> g(E.devLock); closeDeviceLocked(releaseHog); }
static void closeDeviceLocked(bool releaseHog) {
    if (E.isOpen) { E.stream.stop(); E.isOpen = false; }
    if (releaseHog && E.hog && E.dev) { int o; std::string e; setHog(E.dev, false, o, e); E.hog = false; }
}
static void resetCounters() {
    E.stream.callbacks = 0; E.stream.framesTotal = 0; E.stream.overloads = 0; E.stream.minFrames = 0xffffffffu; E.stream.maxFrames = 0; E.stream.worstNs = 0; E.stream.sumNs = 0; E.peak = 0;
    E.worstGapUs = 0; E.ring.fillMinResetReq = true;   // task NB-R5
}
// task NB-N1c: the user's reports 6 and 7 found the iFi Gryphon at 16-bit integer on the wire (set so in Audio MIDI
// Setup): macOS turned the float mix into 16 bits before the DAC. With "bits":"deepest" the engine sets the deepest
// integer format the device offers at the rate it runs, mixed by the system or (with "integer":true) not, and keeps it
// after a rate change. Returns the notes for the answer. Called with the device lock held.
static std::string applyDeepest(uint32_t dev) {
    double r = deviceInfo(dev).rate; bool mix = E.deepMixable.load();
    int b = deepestIntegerBits(dev, r, mix);
    if (b <= 0) return "no " + std::string(mix ? "" : "unmixed ") + "integer format at " + jnum(r) + " Hz, the device runs " + deviceInfo(dev).physicalFormat + "; ";
    std::string now, e;
    if (!setIntegerFormat(dev, r, b, mix, now, e)) return std::to_string(b) + "-bit integer not set, the device runs " + now + (e.empty() ? "" : " (" + e + ")") + "; ";
    return "";
}
// task NB 1.03: a device name compared without case, punctuation or spacing ("ZOOM AMS-24" = "Zoom AMS 24")
static std::string nbNormName(const std::string& s) {
    std::string o; bool sp = false;
    for (unsigned char c : s) { if (std::isalnum(c)) { if (sp && !o.empty()) o += ' '; o += (char)std::tolower(c); sp = false; } else sp = true; }
    return o;
}
// an output whose name is the chosen one: the same name without case, punctuation or spacing, also once the system's label
// extras are off ("Default - " in front, "(Built-in)", "(Bluetooth)", "(Virtual)", a USB id at the end). Never a part of a
// name: "Speakers 2" is another device than "Speakers". For a device whose uid changed (another port, a re-pair) or one
// the page knew only by name.
static uint32_t nbDeviceByName(const std::string& name) {
    std::string bare = name;
    if (bare.rfind("Default - ", 0) == 0) bare = bare.substr(10);
    while (!bare.empty() && bare.back() == ' ') bare.pop_back();
    if (!bare.empty() && bare.back() == ')') { size_t o = bare.rfind('('); if (o != std::string::npos && o > 0) bare = bare.substr(0, o); }
    const std::string n = nbNormName(name), nb = nbNormName(bare);
    if (n.empty() && nb.empty()) return 0;
    uint32_t hit = 0;
    for (auto& d : listDevices()) {
        if (d.outChannels < 1) continue;
        const std::string m = nbNormName(d.name); if (m.empty()) continue;
        if (m == n) return d.id;
        if (m == nb && !hit) hit = d.id;
    }
    return hit;
}
// the output a strict open asks for, as the device list is now (0: not there)
static uint32_t nbChosenNow(const Msg& m) {
    if (!m.has("uid") || m.str("uid").empty()) return defaultOutputDevice();
    uint32_t d = deviceByUid(m.str("uid"));
    if (!d && !m.str("name").empty()) d = nbDeviceByName(m.str("name"));
    return d;
}
static thread_local bool nbRetrying = false;   // the waiting thread's own open: keeps the first deadline
static std::string openDevice(const Msg& m) {
    auto t0 = std::chrono::steady_clock::now();
    if (!nbRetrying) { std::lock_guard<std::mutex> g(E.pendLock); E.pending = false; E.pendGen++; }   // task NB 1.03: any new open ends a wait
    uint32_t want = 0; std::string bad; double x = 0;
    if (m.has("id") && !m.has("uid") && !numArg(m, "id", 1, 4294967295.0, true, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    if (m.has("buffer") && !numArg(m, "buffer", 1, 65536, true, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    const bool deepest = m.str("bits") == "deepest" || m.flag("deepest", false);   // task NB-N1c
    if (m.has("bits") && !deepest && !numArg(m, "bits", 8, 32, true, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    if (m.has("rate") && !numArg(m, "rate", 0, 10000000, false, x, bad)) return "\"ok\":false,\"error\":" + jstr(bad);
    std::lock_guard<std::mutex> dl(E.devLock);
    if (m.has("uid")) want = deviceByUid(m.str("uid"));
    else if (m.has("id")) want = (uint32_t)m.num("id");
    else want = defaultOutputDevice();
    // task NB N0 (the user, 3 Dec: the Zoom chosen, 421Brain played through the Mac's speakers): with "strict" the engine
    // plays on exactly the output named by uid or nowhere. A chosen output that is missing closes the old one (never a
    // silent fallback to another device) and the answer says why in one sentence; "uid":"" (or none) is the system default.
    const bool strict = m.flag("strict", false);
    if (strict) { std::lock_guard<std::mutex> g(E.chLock); E.chosenUid = m.str("uid"); E.chosenDefault = !m.has("uid") || m.str("uid").empty(); E.chosenName = m.str("name"); }
    if (strict && !want && m.has("uid") && !m.str("uid").empty() && !m.str("name").empty()) want = nbDeviceByName(m.str("name"));   // task NB 1.03: the uid changed
    if (strict && !want) {
        E.strictRefusals++; stopRamp(); closeDeviceLocked(true); E.dev = 0;
        std::string nm = m.str("name").empty() ? m.str("uid") : m.str("name");
        if (nm.rfind("missing:", 0) == 0) nm = nm.substr(8);
        const bool chosen = m.has("uid") && !m.str("uid").empty();
        const std::string why = chosen ? "\u201c" + nm + "\u201d is not connected or is switched off, so 421Thalamus plays nowhere until it is back or another output is chosen" : "this computer has no output device yet, so 421Thalamus plays nowhere until one is there";
        // task NB 1.03: wait for it (USB, Bluetooth and virtual outputs can appear seconds after the app starts)
        if (!nbRetrying) {
            { std::lock_guard<std::mutex> g(E.pendLock); E.pendMsg = m; E.pending = true; E.pendSaidMissing = false; E.pendFrom = std::chrono::steady_clock::now(); E.pendUntil = E.pendFrom + std::chrono::seconds(10); }
            E.pendCv.notify_all();
            say("{\"ev\":\"chosen-output\",\"state\":\"waiting\",\"name\":" + jstr(chosen ? nm : std::string()) + "}");
        }
        else { std::lock_guard<std::mutex> g(E.pendLock); E.pending = true; }
        return "\"ok\":false,\"waiting\":true,\"error\":" + jstr(why) + "," + statusJson();
    }
    if (!want) return "\"ok\":false,\"error\":\"no such device\"";
    std::string notes, err;
    if (want != E.dev) stopRamp();
    closeDeviceLocked(want != E.dev || !m.flag("exclusive"));
    E.dev = want; E.fallback = m.flag("fallback", true);
    DeviceInfo before = deviceInfo(want);
    if (before.outChannels < 1) return "\"ok\":false,\"error\":\"this device has no outputs\"";
    if (m.flag("exclusive") && !E.hog) { int owner = -1; std::string e; bool ok = setHog(want, true, owner, e); E.hog = ok; if (!ok) notes += "exclusive use not taken (" + (e.empty() ? "held by process " + std::to_string(owner) : e) + "); "; }
    double rate = m.num("rate", 0);
    if (rate > 0 && rate != before.rate) { double now = 0; std::string e; if (!setDeviceRate(want, rate, now, e)) notes += "rate not set, the device runs " + jnum(now) + " Hz" + (e.empty() ? "" : " (" + e + ")") + "; "; }
    E.wantDeepest = deepest; E.deepMixable = !m.flag("integer");
    if (deepest) notes += applyDeepest(want);
    else if (m.has("bits")) {
        double r2 = deviceInfo(want).rate; std::string now, e;
        if (!setPhysicalFormat(want, r2, (int)m.num("bits"), !m.flag("integer"), now, e)) notes += "format not set, the device runs " + now + (e.empty() ? "" : " (" + e + ")") + "; ";
    }
    E.deepBits = deepestIntegerBits(want, deviceInfo(want).rate, E.deepMixable.load());
    if (m.has("buffer")) { uint32_t now = 0; std::string e; if (!setDeviceBuffer(want, (uint32_t)m.num("buffer"), now, e)) notes += "buffer not set, the device runs " + std::to_string(now) + " frames; "; }
    E.rate = deviceInfo(want).rate;
    if (E.source.load() == 3) E.rateOk = E.pageRate.load() == E.rate.load();   // another device or rate: the contract is checked again
    if (E.graph && E.graph->sr != E.rate.load() && !E.projPath.empty()) notes += "project reloaded at the device's rate: " + loadProject(E.projPath) + "; ";   // task NB
    resetCounters();
    { double v0 = -1; if (getVolume(want, v0)) { std::lock_guard<std::mutex> g(E.ceilLock); if (!E.ceiling.count(want)) E.ceiling[want] = v0; } }
    E.stream.dither16 = m.flag("dither", false);   // task NB-R4 (review C7): off unless asked for
    E.nonFinite = 0; E.clipped = 0;
    bool ok = E.stream.start(want, render, nullptr, err);
    E.isOpen = ok;
    E.watcher.watchDevice(want);
    { std::lock_guard<std::mutex> g(E.watchM); E.volSaid = -2; E.muteSaid = -1; E.bufSaid = deviceInfo(want).buffer; }   // task VKS: a new device says its first real change
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return std::string("\"ok\":") + tf(ok) + ",\"error\":" + jstr(err) + ",\"notes\":" + jstr(notes) + ",\"tookMilliseconds\":" + jnum(ms) + "," + statusJson();
}

// task NB-R4 (review C7), as a worker since NB-R4b: start the stream again so it writes the new layout (never the old
// bytes into a new format). Several changes in a row give one restart once the device lock is free.
static void formatWorker() {
    std::unique_lock<std::mutex> lk(E.fmtM);
    for (;;) {
        E.fmtCv.wait(lk, [] { return !E.fmtRun || E.fmtReq || E.deepReq; });
        if (!E.fmtRun) break;
        const bool deep = E.deepReq; E.deepReq = false;
        E.fmtReq = false; lk.unlock();
        if (deep) {   // task NB-N1c: the rate changed from outside; the deepest integer format at the new rate
            std::lock_guard<std::mutex> g(E.devLock);
            if (E.dev && E.wantDeepest.load()) {
                std::string n = applyDeepest(E.dev);
                E.deepBits = deepestIntegerBits(E.dev, deviceInfo(E.dev).rate, E.deepMixable.load());
                say("{\"ev\":\"deepest\",\"onTheWire\":" + jstr(deviceInfo(E.dev).physicalFormat) + ",\"notes\":" + jstr(n) + "}");
            }
        }
        {
            std::lock_guard<std::mutex> g(E.devLock);
            if (E.isOpen) {
                std::string now = virtualFormatText(E.dev);
                if (now == E.stream.formatText) E.watchSame++;   // task VKS: the same format again: the stream keeps running, nothing to say
                else {
                    bool d16 = E.stream.dither16; E.stream.stop(); E.stream.dither16 = d16;
                    std::string err; bool ok = E.stream.start(E.dev, render, nullptr, err); E.isOpen = ok; E.formatRestarts++;
                    say("{\"ev\":\"format\",\"handedToUs\":" + jstr(E.stream.formatText) + ",\"restarted\":" + tf(ok) + ",\"error\":" + jstr(err) + "}");
                }
            }
        }
        lk.lock();
    }
}

// task NB 1.03: the waiting thread. Every 250 ms for 10 s, and on every device-list change after that, it looks for the
// chosen output; when it is there it opens it with the page's own message (rate, buffer, bits, exclusive) and says so.
static void nbPendWorker() {
    std::unique_lock<std::mutex> lk(E.pendLock);
    while (E.pendRun) {
        E.pendCv.wait_for(lk, std::chrono::milliseconds(250));
        if (!E.pendRun) break;
        if (!E.pending) { E.pendWake = false; continue; }
        const auto now = std::chrono::steady_clock::now();
        const bool woke = E.pendWake; E.pendWake = false;
        if (now >= E.pendUntil && !woke) {
            if (!E.pendSaidMissing) {
                E.pendSaidMissing = true; Msg m = E.pendMsg; lk.unlock();
                std::string nm = m.str("name").empty() ? m.str("uid") : m.str("name"); if (nm.rfind("missing:", 0) == 0) nm = nm.substr(8);
                const bool chosen = m.has("uid") && !m.str("uid").empty();
                say("{\"ev\":\"chosen-output\",\"state\":\"missing\",\"name\":" + jstr(chosen ? nm : std::string()) + ",\"error\":" + jstr(chosen ? "\u201c" + nm + "\u201d is not connected or is switched off, so 421Thalamus plays nowhere until it is back or another output is chosen" : "this computer has no output device yet, so 421Thalamus plays nowhere until one is there") + "}");
                lk.lock();
            }
            continue;
        }
        Msg m = E.pendMsg; const uint64_t gen = E.pendGen; const auto from = E.pendFrom;
        lk.unlock();
        bool there = nbChosenNow(m) != 0;
        std::string r;
        if (there) {
            bool still; { std::lock_guard<std::mutex> g(E.pendLock); still = E.pending && E.pendGen == gen; }
            if (still) { nbRetrying = true; r = openDevice(m); nbRetrying = false; }
        }
        lk.lock();
        if (!r.empty() && E.pendGen == gen && r.rfind("\"ok\":true", 0) == 0) {
            E.pending = false; E.pendOpened++;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
            lk.unlock();
            say("{\"ev\":\"chosen-output\",\"state\":\"open\",\"waitedMilliseconds\":" + jnum(std::round(ms)) + "," + r + "}");
            lk.lock();
        }
    }
}

static void onWatch(void*, const char* what, uint32_t dev) {
    std::string w = what;
    if (w == "devices" || w == "alive" || w == "default-output") {   // task NB 1.03: the waiting open looks again (not on this thread)
        { std::lock_guard<std::mutex> g(E.pendLock); if (E.pending) E.pendWake = true; } E.pendCv.notify_all();
    }
    if (w == "volume" || w == "mute") {
        if (E.ramping.load()) return;   // task NB-R4: the ramp's own steps; one event comes when it ends
        double v = -1; getVolume(E.dev, v); bool mu = false; getMute(E.dev, mu);
        {   // task VKS: one volume step arrives once per channel element; only a new level or mute is said
            std::lock_guard<std::mutex> g(E.watchM);
            if (v == E.volSaid && (int)mu == E.muteSaid) { E.watchSame++; return; }
            E.volSaid = v; E.muteSaid = (int)mu;
        }
        raiseCeiling(E.dev, v);         // a level set outside the engine (the user in Audio MIDI Setup, the DAC's knob reported back)
        say("{\"ev\":\"volume\",\"value\":" + jnum(v) + ",\"mute\":" + tf(mu) + "}");
    }
    else if (w == "format") {
        // task NB-R4 (review C7): another program, Audio MIDI Setup or a re-plug changed the format: start the stream
        // again so it writes the new layout (never the old bytes into a new format). Not on the listener's thread.
        E.fmtAsked++;
        { std::lock_guard<std::mutex> g(E.fmtM); E.fmtReq = true; } E.fmtCv.notify_one();   // task NB-R4b: never waits here
    }
    else if (w == "rate") {
        // task NB-R2: the device changed rate (the user, Audio MIDI Setup, another program). While the page sends at the
        // old rate the device plays silence; the page is told to make its context again at the new rate and send
        // "source" again. If the device comes back to the page's rate, sound resumes by itself.
        DeviceInfo d = deviceInfo(E.dev);
        if (d.rate > 0 && d.rate == E.rate.load()) { E.watchSame++; return; }   // task VKS: a repeat at the same rate changes nothing
        E.rate = d.rate;
        if (E.wantDeepest.load()) { { std::lock_guard<std::mutex> g(E.fmtM); E.deepReq = true; } E.fmtCv.notify_one(); }   // task NB-N1c, not on this thread
        else E.deepBits = deepestIntegerBits(E.dev, d.rate, E.deepMixable.load());
        bool sock = E.source.load() == 3; double pr = E.pageRate.load(); bool ok = !sock || pr == d.rate; bool was = E.rateOk.exchange(ok);
        say("{\"ev\":\"rate\",\"value\":" + jnum(d.rate) + (sock ? ",\"pageRate\":" + jnum(pr) + ",\"soundPaused\":" + tf(!ok) + ",\"resumed\":" + tf(ok && !was) : std::string()) + "}");
    }
    else if (w == "buffer") {   // task VKS: said only when the size really changed
        const uint32_t b = deviceInfo(E.dev).buffer;
        { std::lock_guard<std::mutex> g(E.watchM); if (b == E.bufSaid) { E.watchSame++; return; } E.bufSaid = b; }
        say("{\"ev\":\"buffer\",\"value\":" + std::to_string(b) + "}");
    }
    else if (w == "exclusive") { say("{\"ev\":\"exclusive\",\"owner\":" + std::to_string(deviceInfo(E.dev).hogPid) + "}"); }
    else if (w == "default-output") { say("{\"ev\":\"default-output\",\"id\":" + std::to_string(defaultOutputDevice()) + ",\"name\":" + jstr(deviceInfo(defaultOutputDevice()).name) + "}"); }
    else if (w == "devices" || w == "alive") {
        bool here = false; for (auto& d : listDevices()) if (d.id == E.dev) here = true;
        say(std::string("{\"ev\":\"devices\",\"ourDeviceStillThere\":") + tf(here || !E.dev) + "}");
    }
    (void)dev;
}

// task OVS (14 Dec 2026): the line reader. Commands run one at a time on run()'s thread (a project load can take seconds on a slow
// Mac, 'status' takes the device lock); before, the shell's watchdog asked 'status' through that same queue, so a busy engine that
// still played looked hung after 3 x 900 ms and was killed (SIGKILL), three times a minute meant 'gave-up' for the session.
// 'ping' is answered right here, by the thread that reads the lines, from atomics only: pid, the device's callbacks, how long ago
// the last one ended (cbAgeMs), how long the current one has been running (inCbMs, 0 outside), "stuck" when that passed 3 s (a
// render that never returns: the only real hang), and which command runs and since when (cmd, cmdMs). Every other line is queued.
namespace rdq {
std::mutex m; std::condition_variable cv; std::deque<std::string> q; bool eof = false;
static std::string pingJson(const std::string& rq) {
    const int64_t now = steadyNs(), in = E.cbInNs.load(std::memory_order_relaxed), outN = E.cbOutNs.load(std::memory_order_relaxed), cs = E.cmdSinceNs.load(std::memory_order_relaxed);
    const double inMs = in ? (now - in) / 1e6 : 0, age = outN ? (now - outN) / 1e6 : -1, cmdMs = cs ? (now - cs) / 1e6 : 0;
    std::string cmd; { std::lock_guard<std::mutex> l(E.cmdNameM); cmd = E.cmdName; }
    E.pings++;
    return "{\"re\":\"ping\"" + rq + ",\"ok\":true,\"pid\":" + std::to_string((int)getpid()) + ",\"callbacks\":" + std::to_string(E.stream.callbacks.load()) +
           ",\"overloads\":" + std::to_string(E.stream.overloads.load()) + ",\"cbAgeMs\":" + jnum(std::round(age * 10) / 10) + ",\"inCbMs\":" + jnum(std::round(inMs * 10) / 10) +
           ",\"stuck\":" + tf(inMs > 3000) + ",\"cmd\":" + jstr(cmd) + ",\"cmdMs\":" + jnum(std::round(cmdMs)) + ",\"playing\":" + tf(E.playing.load()) + "}";
}
static void reader() {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.find("\"ping\"") != std::string::npos) {
            Msg m; std::string rq;
            if (parseMsg(line, m) && m.str("cmd") == "ping") {
                double v = 0; std::string e; if (m.has("req") && numArg(m, "req", -9007199254740991.0, 9007199254740991.0, false, v, e)) rq = ",\"req\":" + jnum(v);
                say(pingJson(rq)); continue;
            }
        }
        std::lock_guard<std::mutex> l(m); q.push_back(std::move(line)); line.clear(); cv.notify_one();
    }
    std::lock_guard<std::mutex> l(m); eof = true; cv.notify_one();
}
static bool next(std::string& line) {
    std::unique_lock<std::mutex> l(m);
    cv.wait(l, [] { return !q.empty() || eof; });
    if (q.empty()) return false;
    line = std::move(q.front()); q.pop_front(); return true;
}
}  // namespace rdq

static int run() {
    E.ovsOff = getenv("AL_OVS_OFF") != nullptr;   // task OVS: every node renders while stopped, as before (a comparison)
    SincTable::get();   // built here, not on the device's thread the first time follow mode reads (review C2)
    out::start();       // task NB-R4b: the writer thread (review C9)
    // task NB-R4b: std::cin is tied to std::cout, so every getline flushed stdout and the command thread waited on the
    // stdio lock whenever the writer was stuck on a full pipe (found by engine_null_test.py's unread-pipe case)
    std::cin.tie(nullptr);
    { std::lock_guard<std::mutex> g(E.fmtM); E.fmtRun = true; }
    E.fmtThread = std::thread(formatWorker);
    { std::lock_guard<std::mutex> g(E.pendLock); E.pendRun = true; } E.pendThread = std::thread(nbPendWorker);   // task NB 1.03
    E.watcher.start(onWatch, nullptr);
    E.mtRun = true; E.mtThread = std::thread(meterLoop);   // task NB, meters
#ifdef __APPLE__
    const char* backend = "coreaudio";
#elif defined(AL_WASAPI)
    const char* backend = "wasapi";   // task NB N3 W2: Windows' shared mode (common/wasapi.cpp)
#else
    const char* backend = "null";
#endif
    say("{\"ev\":\"ready\",\"engine\":\"alengine 1.69\",\"devices\":\"" + std::string(backend) + "\",\"rateContract\":true,\"protocol\":1,\"pv\":1,\"pgraph\":1,\"pvr\":1,\"ping\":1,\"pid\":" + std::to_string((int)getpid()) + "}");
    // task NB (the user's report of 30 Nov: the test app did not quit): the engine never outlives the app. If the app
    // is gone (it was force quit, or crashed, and our stdin stays open because a child holds it) the engine ends
    // within a quarter of a second; and a shutdown that hangs (a device or a plug-in that does not let go) is cut
    // short after 1.5 s.
#ifdef _WIN32
    alwin::exitWithParent();   // task NB W1b: Windows waits on the parent process itself
#else
    {
        const pid_t parent = getppid();
        std::thread([parent] { for (;;) { std::this_thread::sleep_for(std::chrono::milliseconds(250)); if (getppid() != parent) _exit(0); } }).detach();
    }
#endif
    // task NB, 0.9: a plug-in that changed its latency (its window, a mode switch) gets delay compensation again
    // (0.91: and a built-in device whose latency follows a knob, on every build, not only with VST3)
    E.latRun = true;
    E.latThread = std::thread([] {
        uint64_t devSeen = 0;
        while (E.latRun.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            std::lock_guard<std::mutex> g(E.cmdM);
            if (!E.latRun.load() || !E.graph || E.projPath.empty()) continue;
            {   // task NB 0.91: once the knob has stood for a quarter second (a drag does not redo it every tick)
                const uint64_t sq = E.devLatSeq.load();
                if (sq != E.devLatDone.load() && sq == devSeen && !E.bouncing.load() && E.source.load() == 4) {
                    const int was = E.source.load(); quiesce();
                    const int ch = E.graph->relatency();
                    E.graphLead = (double)E.graph->sourceDelay();
                    if (E.tbOn.load()) { tbAlloc(); if (E.playing.load()) E.seekReq = E.playFrame.load(); }   // as 'twobuf': the playback path was ahead
                    E.source = was; E.devLatDone = sq; E.devLatRuns++;
                    say("{\"ev\":\"devlatency\",\"latencyFrames\":" + std::to_string(E.graph->sourceDelay()) + ",\"nodes\":" + std::to_string(ch) + "}");
                }
                devSeen = sq;
            }
#ifdef AL_WITH_VST3
            const std::vector<std::string> rl = vst3TakeReload();   // task NB RL1: restartComponent(kReloadComponent)
            if (!rl.empty() && !E.bouncing.load()) {
                const int was = E.source.load(); quiesce(); std::string rs;
                for (const auto& k : rl) rs += (rs.empty() ? "" : ",") + std::string("{") + vst3Renew(k) + "}";
                E.source = was;
                say("{\"ev\":\"plugreload\",\"done\":[" + rs + "]}");
            }
            const std::string ch = vst3TakeLatencyJson();
            if (ch.empty()) continue;
            const std::string r = loadProject(E.projPath);
            say("{\"ev\":\"pluglatency\",\"changed\":" + ch + ",\"latencyFrames\":" + std::to_string(E.graph ? E.graph->sourceDelay() : 0) + ",\"reloaded\":" + tf(r.compare(0, 9, "\"ok\":true") == 0) + "}");
#endif
        }
    });
    std::string line;
    std::thread(rdq::reader).detach();   // task OVS: 'ping' answered at once, the rest in order here
    while (rdq::next(line)) {
        if (line.empty()) continue;
        std::unique_lock<std::mutex> cmdLock(E.cmdM);   // task NB, 0.9
        Msg m;
        // task NB-R4 (review A10): "req" comes back in the answer, so a caller matches answers by number, not by name
        if (!parseMsg(line, m)) {
            std::string rq; size_t k = line.find("\"req\":");
            if (k != std::string::npos) { char* e = nullptr; double v = strtod(line.c_str() + k + 6, &e); if (e != line.c_str() + k + 6 && std::isfinite(v)) rq = ",\"req\":" + jnum(v); }
            say("{\"re\":\"?\"" + rq + ",\"ok\":false,\"error\":\"not a JSON object\"}"); continue;
        }
        std::string c = m.str("cmd"), rq;
        { double v = 0; std::string e; if (m.has("req") && numArg(m, "req", -9007199254740991.0, 9007199254740991.0, false, v, e)) rq = ",\"req\":" + jnum(v); }
        std::string re = "{\"re\":" + jstr(c) + rq + ",";
        { std::lock_guard<std::mutex> l(E.cmdNameM); E.cmdName = c; } E.cmdSinceNs.store(steadyNs(), std::memory_order_relaxed);   // task OVS: what 'ping' reports
        struct CmdDone { ~CmdDone() { E.cmdSinceNs.store(0, std::memory_order_relaxed); std::lock_guard<std::mutex> l(E.cmdNameM); E.cmdName.clear(); } } cmdDone;
        if (c == "ping") { say(rdq::pingJson(rq)); continue; }   // a ping the reader did not catch (never, kept for safety)
        if (c == "devices") say(re + "\"defaultOutput\":" + std::to_string(defaultOutputDevice()) + ",\"devices\":" + devicesJson(listDevices()) + "}");
        else if (c == "formats") { double x = 0; std::string e; if (m.has("id") && !m.has("uid") && !numArg(m, "id", 1, 4294967295.0, true, x, e)) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); continue; }
            uint32_t d = m.has("uid") ? deviceByUid(m.str("uid")) : m.has("id") ? (uint32_t)x : E.dev.load(); say(re + "\"formats\":" + formatsJson(d) + "}"); }
        else if (c == "open") say(re + openDevice(m) + "}");
        else if (c == "close") { { std::lock_guard<std::mutex> g(E.pendLock); E.pending = false; E.pendGen++; } closeDevice(true); say(re + "\"ok\":true}"); }   // task NB 1.03: ends a wait
        else if (c == "volume") {
            // task NB-R4 (review C6): a ramp, never a jump; louder than the device has been only with "confirm":true
            double want = 0, cur = -1; std::string e; uint32_t dev = E.dev.load();
            if (!numArg(m, "value", 0, 1, false, want, e)) { getVolume(dev, cur); say(re + "\"ok\":false,\"error\":" + jstr(e) + ",\"value\":" + jnum(cur) + "}"); continue; }
            if (!getVolume(dev, cur)) { bool ok = setVolume(dev, want, e); say(re + "\"ok\":" + tf(ok) + ",\"error\":" + jstr(e) + ",\"value\":-1}"); continue; }
            double ceil = ceilingOf(dev); if (ceil < 0) { raiseCeiling(dev, cur); ceil = ceilingOf(dev); }
            if (want > ceil + 1e-6 && !m.flag("confirm")) {
                say(re + "\"ok\":false,\"needsConfirm\":true,\"ceiling\":" + jnum(ceil) + ",\"value\":" + jnum(cur) + ",\"error\":" + jstr("louder than this device has been (" + jnum(ceil) + "): ask the user, then send it again with confirm") + "}");
                continue;
            }
            if (m.flag("confirm")) raiseCeiling(dev, want);
            stopRamp(); E.ramping = true;
            E.rampThread = std::thread([dev, cur, want] {
                double x = cur; const double step = 0.02;
                while (!E.rampStop.load()) {
                    if (std::fabs(want - x) <= step) x = want; else x += want > x ? step : -step;
                    std::string er; setVolume(dev, x, er);
                    if (x == want) break;
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));   // the last step's own event passes while ramping is still set
                E.ramping = false;
                double v = -1; getVolume(dev, v); bool mu = false; getMute(dev, mu);
                { std::lock_guard<std::mutex> g(E.watchM); E.volSaid = v; E.muteSaid = (int)mu; }   // task VKS
                say("{\"ev\":\"volume\",\"value\":" + jnum(v) + ",\"mute\":" + tf(mu) + ",\"ramped\":true}");
            });
            int steps = (int)std::ceil(std::fabs(want - cur) / 0.02);
            say(re + "\"ok\":true,\"error\":\"\",\"value\":" + jnum(cur) + ",\"target\":" + jnum(want) + ",\"ramping\":true,\"rampMilliseconds\":" + std::to_string(steps * 5) + ",\"ceiling\":" + jnum(ceilingOf(dev)) + "}");
        }
        else if (c == "mute") { bool ok = setMute(E.dev, m.flag("on")); bool mu = false; getMute(E.dev, mu); say(re + "\"ok\":" + tf(ok) + ",\"mute\":" + tf(mu) + "}"); }
        else if (c == "source") {
            // task NB-R2: every switch stops the socket's thread first and waits for the device's thread to leave
            // render (quiesce), so nothing touches the ring or the file while they are replaced (review C1)
            std::string t = m.str("type"), err, extra; bool ok = true;
            if (t == "tone") { stopSocket(); E.source = 1; }
            else if (t == "file") {
                Wav w; ok = wavRead(m.str("path"), w, err) && w.ch == 2;
                // task NB-R4b: a file at another rate than the device would play at the wrong speed and pitch; refused unless anyRate
                if (ok && !m.flag("anyRate") && (double)w.sr != E.rate.load()) { ok = false; err = "the file is at " + std::to_string(w.sr) + " Hz but the device runs " + jnum(E.rate.load()) + " Hz"; }
                if (ok) { stopSocket(); quiesce(); E.file = w; E.filePos = 0; E.source = 2; } else if (err.empty()) err = "needs a stereo 32-bit float WAV";
            }
            else if (t == "socket") {
                double dr = E.rate.load(); if (!(dr > 0)) dr = 48000;
                double pr = m.num("pageRate", 0), pf = 40, hm = 120, lp = 2000; std::string be;
                // task NB-R4 (review C10): the ring's sizes come from these, so they are checked first (the ring holds 2 s)
                if (m.has("prefillMs") && !numArg(m, "prefillMs", 1, 1000, false, pf, be)) { ok = false; err = be; }
                if (ok && m.has("highMs") && !numArg(m, "highMs", 2, 1900, false, hm, be)) { ok = false; err = be; }
                if (ok && hm <= pf) { ok = false; err = "highMs must be above prefillMs"; }
                if (ok && m.has("limitPpm") && !numArg(m, "limitPpm", 0, 20000, false, lp, be)) { ok = false; err = be; }
                if (!ok) { say(re + "\"ok\":false,\"error\":" + jstr(err) + ",\"type\":\"socket\"}"); continue; }
                if (!(pr > 0)) { ok = false; err = "the page's sample rate is missing (pageRate); the device runs " + jnum(dr) + " Hz"; }
                else if (pr != dr) { ok = false; err = "the page renders at " + jnum(pr) + " Hz but the device runs " + jnum(dr) + " Hz: make the page's AudioContext at " + jnum(dr) + " Hz"; }
                extra = ",\"pageRate\":" + jnum(pr) + ",\"deviceRate\":" + jnum(dr);
                if (ok) {
                    stopSocket(); quiesce();
                    E.ring.init((size_t)(dr * 2), (size_t)(dr * pf / 1000), (size_t)(dr * hm / 1000));
                    E.ring.rate = dr; E.ring.follow = m.str("clock") == "follow";   // task NB-N2b: "exact" (default) or "follow"
                    E.ring.steer.limit = lp / 1e6;
                    E.pageRate = pr; E.rateOk = true; E.mismatchFrames = 0;
                    ok = startSocket(m.str("path"), err);
                    if (ok) E.source = 3;
                }
            } else { stopSocket(); quiesce(); }
            say(re + "\"ok\":" + tf(ok) + ",\"error\":" + jstr(err) + ",\"type\":" + jstr(t) + extra + "}");
        }
        // task NB, the bridge: the project and its transport
        else if (c == "project" && E.bouncing.load()) say(re + "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"}");   // task NB, export
        else if (c == "project") say(re + loadProject(m.str("path")) + "}");
        else if (c == "bounce") { const std::string r = bounceStart(m, re); if (!r.empty()) say(re + r + "}"); }   // task NB, export (answered when the file is written)
        else if (c == "bouncecancel") { const bool was = E.bouncing.load(); E.bounceCancel = true; say(re + "\"ok\":true,\"wasExporting\":" + tf(was) + "}"); }
        else if (c == "auto") say(re + setAuto(m.str("list")) + "}");
        else if (c == "pgraph") say(re + pgraphCmd(m) + "}");   // task VE7: the modulation graph
        else if (c == "pvsub") say(re + pvsubCmd(m) + "}");     // task VE8: the value report
        else if (c == "px") { const std::string r = pxCmd(m); if (!rq.empty()) say(re + r + "}"); }   // task VE7: external sources (fire and forget)
        else if (c == "input") say(re + inputCmd(m) + "}");   // task NB, recording
        else if (c == "record") say(re + recordCmd(m) + "}");
        else if (c == "monitor") say(re + monitorCmd(m) + "}");   // alengine 0.17, input monitoring
        else if (c == "vxin") say(re + monitorCmd(m, true) + "}");   // task NP 25 (alengine 0.89): monitoring with mode "add"
        else if (c == "retro") say(re + retroCmd(m) + "}");   // task NP 26 (alengine 0.98): the Capture panel's sound buffer
        else if (c == "rectest") {   // alengine 0.16: tests only (AL_REC_TEST=1): hold the input back for holdMs (a stall)
            double ms = 0; std::string e;
            if (!getenv("AL_REC_TEST")) say(re + "\"ok\":false,\"error\":\"tests only\"}");
            else if (!numArg(m, "holdMs", 0, 10000, false, ms, e)) say(re + "\"ok\":false,\"error\":" + jstr(e) + "}");
            else { E.inHoldNs = steadyNs() + (int64_t)(ms * 1e6); say(re + "\"ok\":true}"); }
        }   // task NB, automation in the engine
        else if (c == "live") { const std::string r = queueLive(m); if (!rq.empty() || r.compare(0, 9, "\"ok\":true") != 0) say(re + r + "}"); }   // task NB, live notes
        else if (c == "mpe") { const std::string r = queueMpe(m); if (!rq.empty() || r.compare(0, 9, "\"ok\":true") != 0) say(re + r + "}"); }   // task NP 23, live MPE
        else if (c == "ajob") {   // task CPP (alengine 1.65): a job on the job threads; with "req" answered when it is done
            if (rq.empty()) { al::aj::runner().push([m]() { al::aj::run(m); }); say(re + "\"ok\":true,\"queued\":true}"); }
            else al::aj::runner().push([m, re]() { say(re + al::aj::run(m) + "}"); });
        }
        else if (c == "clips") say(re + clipsCmd(m) + "}");   // task NB launch (alengine 0.56)
        else if (c == "caps") say(re + "\"ok\":true,\"instIn\":true,\"userDev\":true,\"vxk\":true,\"listen\":true,\"listenCeil\":true,\"scriptDev\":true,\"scriptInst\":true,\"devRead\":true,\"devGr\":true,\"devDuck\":true,\"where\":true,\"click\":true,\"mpe\":true,\"instDr\":true,\"eqSpec\":true,\"drMax\":64,\"devOut2\":true,\"voiceIn\":true,\"retro\":true,\"cin\":true,\"sendPre\":true,\"clipEnv\":true,\"effIn\":true,\"cortex\":true,\"cortexIn\":true,\"cortexV2\":true,\"cortexBody\":true,\"sing\":true,\"singh\":true,\"synapse\":true,\"ajob\":[\"wave\",\"hits\",\"listen\",\"map\",\"warp\",\"cx\",\"a2m\",\"cpe\"]}");   // task CPP 1.69: a2m, cpe   // task CPP 1.68: cx   // task CPP 1.67: warp   // task CPP 1.66: hits, listen, map   // task SNG5 1.64: singh   // task RV-E1 1.60: synapse   // task SNG3 1.54: sing   // task CX-E4 1.53: cortexBody   // task CX-E3 1.52: cortexV2   // task CX-E2 1.51: cortexIn   // task CX-E1 1.50: cortex   // task NB 1.33: effIn   // task NB 1.25: clipEnv   // task NB 1.24: sendPre   // task NP 29: cin   // task NP 26: retro   // task NP 25: voiceIn   // NB 0.84: devOut2   // NB 0.81: drMax   // task PW 3: devGr; PW 3b: devDuck; NB 0.79: instDr
        else if (c == "cin") {   // task NP 29 (alengine 1.14): the count-in's clicks for the next 'play'
            std::string e; bool ok = true; al::np::CinSet* S = nullptr;
            if (m.has("on") && !m.flag("on")) NPC.put(nullptr);
            else if (m.has("before")) {
                S = new al::np::CinSet();
                const double gn = m.has("gain") ? m.num("gain", -1) : 0.5;
                if (!std::isfinite(gn) || gn < 0 || gn > 4) { ok = false; e = "gain is 0 to 4"; }
                ok = ok && al::pw::clickB64(m.str("hi"), S->s[0], e) && al::pw::clickB64(m.str("lo"), S->s[1], e) && al::np::cinBefore(m.str("before"), *S, e);
                if (ok) { S->gain = (float)gn; NPC.put(S); } else delete S;
            }
            if (!ok) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); continue; }
            say(re + "\"ok\":true,\"armed\":" + std::to_string(NPC.pending ? NPC.pending->sec.size() : 0) + ",\"sets\":" + std::to_string(NPC.sets.load()) + ",\"taken\":" + std::to_string(NPC.taken.load()) + ",\"fired\":" + std::to_string(NPC.fired.load()) + ",\"missed\":" + std::to_string(NPC.missed.load()) + "}"); }
        else if (c == "click") {   // task PW 5 (alengine 0.76): the metronome's click in the engine
            std::string e; bool ok = true;
            if (m.has("gain")) { const double gn = m.num("gain", -1); if (!std::isfinite(gn) || gn < 0 || gn > 4) { ok = false; e = "gain is 0 to 4"; } }
            al::pw::ClickSet* S = nullptr;
            if (ok && m.has("on")) {
                S = new al::pw::ClickSet();
                if (m.flag("on")) ok = al::pw::clickB64(m.str("hi"), S->s[0], e) && al::pw::clickB64(m.str("lo"), S->s[1], e) && al::pw::clickAt(m.str("at"), *S, e);
            }
            if (!ok) { delete S; say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); continue; }
            if (m.has("gain")) PWK.gain.store((float)m.num("gain", 0.5));
            size_t nb = S ? S->b.size() : 0; if (S) PWK.hand(S);
            say(re + "\"ok\":true,\"clicks\":" + std::to_string(nb) + ",\"sets\":" + std::to_string(PWK.sets.load()) + ",\"taken\":" + std::to_string(PWK.taken.load()) + ",\"fired\":" + std::to_string(PWK.fired.load()) + ",\"gain\":" + jnum(PWK.gain.load()) + "}"); }
        else if (c == "where") {   // task NP 22 (alengine 0.73): the song's second heard now, for MIDI clock and time code sent by the page
            const DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo();
            const long long lat = (long long)(d.latency + d.safetyOffset + d.streamLatency + d.buffer), pub = E.outPub.load();
            const double rate = E.rate.load(); const bool pl = E.playing.load();
            const double age = pub >= 0 ? (double)(steadyNs() - E.outPubNs.load()) * 1e-9 : 0;
            if (!pl || pub < 0 || !(rate > 0) || age > 0.5 || age < 0)
                say(re + "\"ok\":true,\"playing\":" + tf(pl) + ",\"heard\":null,\"latencyFrames\":" + std::to_string(lat) + ",\"rate\":" + jnum(rate) + "}");
            else say(re + "\"ok\":true,\"playing\":true,\"heard\":" + jnum(((double)pub + age * rate - (double)lat) / rate) + ",\"frame\":" + std::to_string(pub) +
                     ",\"ageUs\":" + std::to_string((long long)std::llround(age * 1e6)) + ",\"latencyFrames\":" + std::to_string(lat) + ",\"rate\":" + jnum(rate) + "}");
        }
        else if (c == "listen") {   // task NP 15b (alengine 0.62): the listening stage on what the project plays
            const int md = al::np::listenMode(m.has("mode") ? m.str("mode") : std::string("stereo")); const double bal = m.num("bal", 0); double npCe = NAN;
            if (md < 0) say(re + "\"ok\":false,\"error\":\"mode is stereo, mono, side, sub or small\"}");
            else if (!std::isfinite(bal) || bal < -100 || bal > 100) say(re + "\"ok\":false,\"error\":\"bal is -100 to 100\"}");
            else if (!al::np::ceilParse(m.has("ceil"), m.str("ceil"), npCe)) say(re + "\"ok\":false,\"error\":\"ceil is -24 to 0 dB (null or left out: off)\"}");   // task NP 18
            else { NPL.want.store(al::np::listenPack(md, m.flag("mono"), m.flag("swap"), m.flag("dim"), m.flag("dc"), (int)std::lround(bal)));
                   NPL.ceilWant.store(std::isfinite(npCe) ? (int)std::lround(npCe * 100) : al::np::kCeilOff);   // task NP 18 (alengine 0.65): the safety ceiling
                   NPL.changes++; say(re + "\"ok\":true,\"word\":" + std::to_string(NPL.want.load()) + ",\"ceil\":" + (std::isfinite(npCe) ? jnum(npCe) : std::string("null")) + "}"); } }
        else if (c == "vxk") {   // task NP 13b (alengine 0.61): a Mouth Kit track's gate, window, teaching and examples
            al::JValue v; std::string e; const bool ok = al::parseJson(m.str("cfg"), v, e) && v.t == al::JValue::Object && al::inst::vxkSetCfg(m.str("track"), v, e);
            say(re + (ok ? std::string("\"ok\":true}") : "\"ok\":false,\"error\":" + jstr(e.empty() ? "cfg is not an object" : e) + "}")); }   // task NP 13 (alengine 0.57): what this engine can do
        else if (c == "pv") { const std::string r = pvCmd(m); if (!rq.empty()) say(re + r + "}"); }   // task VE3: values by handle (fire and forget)
        else if (c == "ph") { const std::string r = phCmd(m); if (!rq.empty()) say(re + r + "}"); }
        else if (c == "pmap") say(re + pmapCmd(m) + "}");
        else if (c == "params") say(re + queueParams(m.str("list"), (uint64_t)std::max(0.0, m.num("seq", 0))) + "}");   // task NB, live knobs
        else if (c == "play") {
            double beat = 0, inMs = 0; std::string e;
            if ((m.has("beat") && !numArg(m, "beat", 0, 1e7, false, beat, e)) || (m.has("inMs") && !numArg(m, "inMs", 0, 30000, false, inMs, e))) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); continue; }
            if (!E.graph) { say(re + "\"ok\":false,\"error\":\"no project loaded\"}"); continue; }
            if (E.bouncing.load()) { say(re + "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"}"); continue; }   // task NB, export
            E.outPub = -1; E.stopReq = false; E.seekReq = (long long)std::llround(beat * framesPerBeat()); E.modQ = 0;   // task SLF: Free modulators start again
            { const long long wf = (long long)std::llround(inMs * E.rate.load() / 1000.0); NPC.play(wf, E.rate.load()); E.waitFrames = wf; }   // task NP 29: the count-in set first, then the head start
            E.playing = true;
            if (E.source.load() != 4) { stopSocket(); quiesce(); E.source = 4; }
            say(re + "\"ok\":true,\"beat\":" + jnum(beat) + "}");
        }
        else if (c == "stop") { if (m.flag("hush", false)) E.hushReq = true; else if (E.playing.load()) E.stopReq = true; say(re + "\"ok\":true}"); }   // task VKS: "hush":true ends every sound now
        else if (c == "twobuf") {   // task NB H26: {"cmd":"twobuf","on":true,"aheadMs":40,"live":"[\"<track id>\",...]"}
            double ah = E.tbAheadMs.load(); std::string e;
            if (m.has("aheadMs") && !numArg(m, "aheadMs", 3, 250, false, ah, e)) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); continue; }
            const bool on = m.has("on") ? m.flag("on") : E.tbOn.load();
            if (on != E.tbOn.load() || ah != E.tbAheadMs.load()) {
                const int was = E.source.load(); quiesce();
                E.tbOn = on; E.tbAheadMs = ah; E.tbState = on ? 1 : 0;
                tbAlloc();
                if (on && !E.tbThRun.load()) { E.tbThRun = true; E.tbThread = std::thread(tbWorker); }
                E.source = was;
                if (E.playing.load() && E.graph) E.seekReq = E.playFrame.load();   // the playback nodes were ahead: every node to where the sound is
            }
            int nd = -1;
            if (m.has("live")) { { std::lock_guard<std::mutex> l(E.tbDeclM); E.tbDeclIds = m.str("live").empty() ? "[]" : m.str("live"); } nd = tbResolveDecl(); }
            say(re + "\"ok\":true" + (nd >= 0 ? ",\"liveTracks\":" + std::to_string(nd) : std::string()) + tbJson() + "}");
        }
        else if (c == "played") {   // task NB H29: {"ids":"[...]"}, the page's played tracks (lane J's liveTracks)
            { std::lock_guard<std::mutex> l(E.plM); E.plIds = m.str("ids").empty() ? "[]" : m.str("ids"); }
            say(re + "\"ok\":true,\"played\":" + std::to_string(plResolve()) + "}");
        }
        else if (c == "loop") {
            double a = 0, b = 0; std::string e; const bool on = m.flag("on");
            if (on && (!numArg(m, "a", 0, 1e7, false, a, e) || !numArg(m, "b", 0, 1e7, false, b, e) || b <= a)) { say(re + "\"ok\":false,\"error\":" + jstr(e.empty() ? "the loop's end must be after its start" : e) + "}"); continue; }
            const double fpb = framesPerBeat();
            if (on) { E.loopB = -1; E.loopA = std::llround(a * fpb); E.loopB = std::llround(b * fpb); } else { E.loopA = -1; E.loopB = -1; }
            say(re + "\"ok\":true,\"on\":" + tf(on) + "}");
        }
        else if (c == "clock") { std::string mo = m.str("mode"); bool ok = mo == "follow" || mo == "exact"; if (ok) { E.ring.requestSteerReset(); E.ring.follow = mo == "follow"; } say(re + "\"ok\":" + tf(ok) + ",\"mode\":" + jstr(E.ring.follow.load() ? "follow" : "exact") + "}"); }
        else if (c == "status") {
            std::string pl;
#ifdef AL_WITH_VST3
            pl = ",\"plugins\":" + vst3ListJson() + ",\"pluginsKept\":" + tf(E.plugKeep.load()) + ",\"keepQuanta\":" + std::to_string(E.keepQuanta.load());   // task NB RL1: per plug-in: instance, active, processing, blocks, idleMs
#endif
            pl += ",\"played\":" + std::to_string(E.plN.load());
            { const uint64_t oq = E.ovsQuanta.load(); pl += ",\"standing\":{\"quanta\":" + std::to_string(oq) + ",\"nodesAvg\":" + jnum(oq ? std::round(E.ovsNodes.load() * 10.0 / oq) / 10 : 0) + ",\"full\":" + std::to_string(E.ovsFull.load()) + ",\"off\":" + tf(E.ovsOff) + ",\"pings\":" + std::to_string(E.pings.load()) + "}"; }   // task OVS   // task NB H29: the page's played tracks found in the project
            std::lock_guard<std::mutex> g(E.devLock);
            pl += ",\"costs\":" + costsJson(E.dev ? deviceInfo(E.dev).buffer : 0);   // task NB costs (UF, FT-F37)
            say(re + statusJson() + pl + "}");
        }   // the stream's format text may be rewritten by the format worker (task NB-R4b)
        else if (c == "reset") { resetCounters(); say(re + "\"ok\":true}"); }
        else if (c == "selftest") selftest();
#ifdef AL_WITH_VST3
        else if (c == "plugins") {   // the scan takes seconds to a minute: on its own thread, answered when done
            std::vector<std::string> folders; { std::string fs = m.str("folders"); size_t a = 0; while (a < fs.size()) { size_t b = fs.find('|', a); if (b == std::string::npos) b = fs.size(); if (b > a) folders.push_back(fs.substr(a, b - a)); a = b + 1; } }
            const double to = m.num("timeout", 30);
            std::thread([re, folders, to]() { say(re + "\"ok\":true," + vst3ScanJson(E.selfExe, folders, (int)to) + "}"); }).detach();
        }
        else if (c == "plugstate") say(re + "\"ok\":true," + vst3StateJson(m.str("key"), m.flag("all")) + "}");
        else if (c == "pluglist") say(re + "\"ok\":true,\"loaded\":" + vst3ListJson() + "}");
        else if (c == "plugrenew") {   // task NB RL1: 'Try again' on the device panel: the plug-in is switched off and on again
            if (E.bouncing.load()) say(re + "\"ok\":false,\"error\":\"an export is running: try again when it is done\"}");
            else { const int was = E.source.load(); quiesce(); const std::string r = vst3Renew(m.str("key")); E.source = was; say(re + r + "}"); }
        }
        else if (c == "plugparams") say(re + vst3ParamsJson(m.str("key")) + "}");   // task VRC (alengine 1.55): the device panel's parameters and presets
        else if (c == "plugset") say(re + vst3SetJson(m.str("key"), m.has("id"), m.num("id", 0), m.num("v", 0), m.str("list")) + "}");
        else if (c == "plugvals") say(re + vst3ValsJson(m.str("key")) + "}");
        else if (c == "plugpreset") say(re + vst3PresetJson(m.str("key"), (int)m.num("i", -1)) + "}");
        else if (c == "editor") {   // task NB, 0.9: the plug-in's own window
            const std::string a = m.has("action") ? m.str("action") : std::string("open");
            PlugEditorArgs ex;   // task NB N1 part 2: the in-app panel
            ex.inApp = m.flag("inapp"); ex.shown = m.has("shown") ? m.flag("shown") : true; ex.zoom = m.num("zoom", 0);
            ex.fr.x = m.num("x", NAN); ex.fr.y = m.num("y", NAN); ex.fr.w = m.num("w", NAN); ex.fr.h = m.num("h", NAN); ex.fr.show = m.has("show") ? m.flag("show") : true;
            say(re + vst3EditorJson(m.str("key"), a, [](const std::string& k) { say("{\"ev\":\"editor\",\"key\":" + jstr(k) + ",\"open\":false}"); }, ex) + "}");
        }
#endif
#ifndef __APPLE__
        // the null device only: change a pretend device as another program would ({"change":"rate","value":96000})
        else if (c == "null") { double x = 0; std::string e; if (m.has("id") && !numArg(m, "id", 1, 4294967295.0, true, x, e)) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); continue; }
            e = nullExternal(m.str("change"), m.num("value", 0), m.has("id") ? (uint32_t)x : E.dev.load()); say(re + "\"ok\":" + tf(e.empty()) + ",\"error\":" + jstr(e) + "}"); }
#endif
        else if (c == "tap") {   // task NB FX run 47: a Loudness or Meter device's Reset (integrated loudness, range, maxima start again)
            if (m.str("id").empty()) say(re + "\"ok\":false,\"error\":\"id is missing\"}");
            else { { auto& tg = tap::registry(); std::lock_guard<std::mutex> l(tg.m); if (tg.resets.size() < 64) tg.resets.push_back(m.str("id")); } say(re + "\"ok\":true}"); }
        }
        else if (c == "eqspec") {   // task EQS S1 (alengine 0.80): the Pro EQs whose spectrum the page shows
            const size_t k = al::eqs::ask(m.str("ids"), m.str("pre")); const al::eqs::Reader& q = al::eqs::reader();
            say(re + "\"ok\":true,\"shown\":" + std::to_string(k) + ",\"reports\":" + std::to_string(q.reports) + ",\"usPerReport\":" + jnum(q.reports ? std::round(q.ns / 1e3 / q.reports * 10) / 10 : 0) + "}");
        }
        else if (c == "meters") { if (m.has("on")) E.mtWanted = m.flag("on"); if (m.has("scopes")) E.scWanted = m.flag("scopes"); say(re + "\"ok\":true,\"on\":" + tf(E.mtWanted.load()) + "}"); }   // task NB, meters
        else if (c == "quit") { say(re + "\"ok\":true}"); break; }
        else say(re + "\"ok\":false,\"error\":\"unknown command\"}");
    }
    std::thread([] { std::this_thread::sleep_for(std::chrono::milliseconds(1500)); _exit(0); }).detach();   // task NB: a shutdown never hangs
    E.latRun = false;   // task NB 0.91: the latency watcher runs on every build
    { std::lock_guard<std::mutex> g(E.cmdM); }
    if (E.latThread.joinable()) E.latThread.join();
#ifdef AL_WITH_VST3
    vst3CloseAllWindows();
#endif
    E.bounceCancel = true; if (E.bounceThread.joinable()) E.bounceThread.join();   // task NB, export: a running export stops
    E.mtRun = false; if (E.mtThread.joinable()) E.mtThread.join();   // task NB, meters
    if (E.recRun.load()) { Msg off; off.v["off"] = "true"; recordCmd(off); }   // task NB, recording: the takes are closed
    E.input.stop();
    E.source = 0;
    quiesce(); E.tbThRun = false; if (E.tbThread.joinable()) E.tbThread.join();   // task NB H26
    delete E.pvTab.exchange(nullptr); E.pvOld.clear();   // task VE3
    delete E.graph; E.graph = nullptr;
    stopRamp();
    stopSocket();
    E.watcher.stop();
    { std::lock_guard<std::mutex> g(E.pendLock); E.pendRun = false; E.pending = false; } E.pendCv.notify_all();   // task NB 1.03
    if (E.pendThread.joinable()) E.pendThread.join();
    { std::lock_guard<std::mutex> g(E.fmtM); E.fmtRun = false; } E.fmtCv.notify_all();
    if (E.fmtThread.joinable()) E.fmtThread.join();
    closeDevice(true);
    out::stop();   // every line said so far is written before the engine exits
    return 0;
}

int main(int argc, char** argv) {
#ifdef AL_WITH_VST3
    { int code = 0; if (vst3ScannerChild(argc, argv, code)) return code; }   // the scanner child (--al-scan-one)
    vst3Install();
    vst3SetEventOut([](const std::string& l) { say(l); });   // task VRC
#ifdef _WIN32
    E.selfExe = alwin::selfPath();   // task NB N3 W4: the scanner child is this program on Windows too
#else
    { char b[PATH_MAX]; E.selfExe = realpath(argv[0], b) ? b : argv[0]; }
#endif
#endif
    if (argc > 1 && std::string(argv[1]) == "selftest") return selftest();
#ifdef AL_WASAPI
    // task NB N3 W2: 'alengine devices' prints what WASAPI sees and ends (the Windows job's look at the runner's devices)
    if (argc > 1 && std::string(argv[1]) == "devices") { printf("{\"backend\":\"wasapi\",\"defaultOutput\":%u,\"devices\":%s}\n", (unsigned)defaultOutputDevice(), devicesJson(listDevices()).c_str()); return 0; }
#endif
#ifdef AL_WITH_VST3
    plugUiKeySink([](const PlugKey& k) { say(plugKeyLine(k)); });
    plugUiSizeSink([](const std::string& k, int w, int h) {   // task NB N1 part 2: a plug-in in the app resized itself
        say("{\"ev\":\"editor\",\"key\":" + jstr(k) + ",\"open\":true,\"inApp\":true,\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h) + "}");
    });   // task NB N1 part 1: keys from a plug-in window to the page
    return plugUiMain([] { return run(); });   // task NB, 0.9: on the Mac the main thread runs the plug-ins' windows
#else
    return run();
#endif
}
