// libthalamus: 421Thalamus, the engine, as a library (task NUI1, 21 Dec 2026; before: alengine, engine_main.cpp).
// alengine (alengine_main.cpp) is the program over it for the Electron app; the native app links it in-process
// (thalamus.h). Below, the notes of the line protocol, which alengine speaks unchanged.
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
//   "bg":true (task NTE, the note editor's sound wave): only while the song stands ("playing" is refused), the output is
//   not touched, no progress lines; play, a reload, recording or a real export cancel it and go ahead.
//   Task W1-E: "measure":"/.../x.mixm" in place of "out" writes no sound but the measurements of every track from one pass
//   (dsp/al_mixmeasure.h); "bg":true = in the background: refused with "busy" while something plays, and given up
//   ("cancelled") as soon as somebody plays, loads, records or exports.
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
// alengine 0.25, new rule 1.76: {"cmd":"played","ids":"[ids]","now":"[ids]","on":bool} names the tracks that may be played live
//   and those about to be (armed). While such a track is played or sung on it waits for nobody (no compensation hold, no early
//   shift), and its own clips stay in time with the others: BusGraph::lowStep. Renders and exports never see it.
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
// 22 Dec 2026, stems: "bounce" takes "more" (a JSON list of {"scene","out","auto"}): more files of the same stretch, each rendered on
//   a core of its own; the answer has "files". An export leaves out the tracks nobody can hear (BusGraph::skipUnheard): a stem's
//   scene holds the whole song with the other tracks at volume 0. Same bits. Check tools/native-lab/nb_stems_check.py.
// 22 Dec 2026, sleep: an instrument with no key down that was silent for 3 s is not rendered until its next note, controller or
//   knob (Instrument::process); not one bit of the sound changes (instruments/tests/rest_check.cpp; five instruments whose clocks
//   run on stay awake, and every plug-in). The Delay sleeps when its repeats are over, the Ducker when its trigger is silent too.
//   AL_REST_OFF=1: nothing sleeps (tools/native-lab/nb_sleep_check.py compares the two).
// 24 Dec 2026, Sing plays: a track whose Sing effect hears the microphone gets its notes in the engine (BusGraph::singRun), in Drums
//   mode the hits by their sound (instruments/vx_hits.h, shared with the Mouth Kit). It tells {"ev":"vxp"} about 50 times a second
//   while a voice is there. The null input can play hits: AL_NULL_INPUT_HITS=milliseconds. Check tools/native-lab/sing_plays_check.py.
// 22 Dec 2026, several processor cores: the playback path and exports render the tracks on a pool of threads (mix/node_pool.h), a
//   track as soon as what it hears is done, with the same bits for any number of threads. "twobuf" takes "threads" (0 = automatic);
//   status "twoBuf" says threads, threadsUsed, threadsAuto, work. A gap is told as {"ev":"dropout","n","track","share","all","live"}:
//   the track that cost the most then, in % of the time there is. Check tools/native-lab/nb_cores_check.py.
// alengine 1.75 (24 Dec): every voice of the Grid runs at twice the song's rate, 4x with "High quality everywhere", 1x (the old sound bit for
//   bit) with "High quality off everywhere"; the halfband filters stand in dsp/al_halfband.h (check inst_check, section SE6).
// alengine 1.89 (25 Dec): the slide on the pads: "mpe" takes "t":"slide" ("v" 0..1, .5 = the middle), a note's "nex" has "pt", and the node's
//   "slide" {k, a, lo, hi, log} says which dial of the instrument it moves (BusNode::Slide in mix/bus_graph.h). An instrument's "gkey":1
//   lets its Glide land only on notes of the song's key (inst::KeyGlide). Without them every sound is the same to the bit.
//   Check tools/native-lab/np_padslide_check.py.
// alengine 1.88 (25 Dec): a device at rest keeps no copy of its input (core/graph.h, core/device.h); the same sound to the bit.
// alengine 1.87 (25 Dec): buffer sizes from 32 to 8192 samples; status says what the card takes (thal::Position has "block"). Gain, Mix, cuts
//   and Mid/Side/Left/Right at the corner of every device (core/graph.h, parts/levels.inc).
// alengine 1.86 (25 Dec): the modulator Pressure (core/mod_graph.h, PRESS); the instruments Carousel, Throat and Canvas (canvas_sound.h: a
//   sound under the sheet, "liveText": the sheet while it is painted) and the effect Throat; Echo Tape's eight heads, Echo delay on one band,
//   Reverse on loud hits, Bad Signal's crushers, Dune's Glitter.
// alengine 1.85 (25 Dec): each part of Live with its own mix: a modulator can start again with the part ("rt":3; no rate = once a part)
//   or count its rounds ("t":"pass"), a part's knobs can pick a value each round (the pass is al::partPass of the part and its round);
//   without Live "sp" says where the song's parts are (core/mod_graph.h, core/rand_range.h).
// alengine 1.82 (25 Dec): {"cmd":"setnext"}: the set list, the next song loaded beside the one that plays (parts/setlist.inc).
// alengine 1.81 (25 Dec): the modulator Weather (core/weather.h), and the net of the modulator Web (core/web.h).
// alengine 1.84 (25 Dec): the modulator Tide (core/tide_mod.h): water with a float for every knob, stones thrown by notes or a sound.
// alengine 1.83 (25 Dec): the Morph pad (core/morph.h): one finger between up to five settings of a device; its choices switch in a fade ("vals").
// alengine 1.80 (25 Dec): {"cmd":"record","now":true}: what is recorded so far as valid files, listed as the end would, while the recording
//   goes on (parts/record.inc); Live's layers read each round from it.
// alengine 1.79 (25 Dec): {"cmd":"parts"}: Live with parts: a part goes round, the next one takes over on the bar, tracks are held (parts/live.inc).
// alengine 1.78 (24 Dec, Ilja: an advanced metronome "just like Cubase has"): the click and the count-in have four levels. 'click' and
//   'cin' take "s3" and "s4" beside "hi" and "lo", and "at" / "before" name levels 1 to 4 (3 = a soft beat, 4 = between the beats);
//   a level without its sound is silent. 'caps' says "clickLevels":4. No message changed: two levels play as before, bit for bit.
// alengine 1.77 (24 Dec): {"cmd":"difference"} plays only what one effect adds and takes away (parts/difference.inc); {"cmd":"early"} keeps the
//   last seconds of armed inputs, so a take can begin before Record was pressed (parts/early.inc); a take says "pre", its frames before the beat.
// alengine 1.76 (24 Dec): lowest latency by itself. The track that is played or sung on skips delay compensation while its own clips
//   stay in time (see 0.25 above); with it on, the sound card's buffer is small while a track is armed, monitored or played
//   (parts/low_buffer.inc, status and 'running' "lowBuffer"); 'lat' says how late every device
//   is (status.inc); the Compressor, OTT, Multiband Dynamics and the Transient Shaper look ahead only when told to; Timeless delay, the Convolution
//   Reverb and the user's own devices no longer hold a block back.
// alengine 1.74 (24 Dec): the rings of the Stage, the Reverb and the Hall and the Black Hole and Quasar cost less, the same sound bit for bit
//   (dsp/al_ring.h, dsp/al_stage.h, dsp/al_v2.h); the reverbs built into Ballistic, Plant, FX and the Grid stand on the Stage's ring
//   (instruments/ring_room.h, space.h, grid_verb.h; checks room_check, space_check, grid_verb_check).
//   New display reports of what each effect does (Clipper, Volume Shaper, Saturation, Resonance Suppressor, a chain slot's wet part): read only.
// alengine 1.73 (24 Dec): "listen" takes "trim" (-24 to 0 dB), the Mixer's Match loudness: behind the Master and its meters, never in an export
//   (mix/np_listen.h, check np_listen_check.py). The Reverb and the Hall are rebuilt on the Stage's ring (dsp/al_ring.h, docs/reverb-ring.md).
// alengine 1.72 (24 Dec, Ilja: still a stutter at every volume key): "open" without "buffer" gives a Bluetooth output 1024 frames, or
//   the most it takes, also after a change of rate (steadyBuffer). A chosen buffer stays. Check volume_keys_check.py.
// alengine 1.71 (23 Dec, Ilja: the sound still stutters when the Mac's volume changes while a song plays): the notices of a
//   volume step are written down on Core Audio's thread and handled on the engine's own (watchWorker), equal ones once, and each
//   reads one number of the device in use. Before, every rate and buffer notice asked every device of the computer for everything
//   it has, on Core Audio's thread. deviceInfo asks one device only. status and 'running' "deviceSkips": the device's own clock
//   left out or repeated time; status "deviceScans": looks through all devices. Check volume_keys_check.py.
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
#include "../../common/json.h"
#include "../../common/wav.h"
#include "../minijson.h"
#include "../ring.h"
#include "../sample_convert.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <array>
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
#include <functional>
#include "thalamus.h"
#include "../mix/scene_load.h"   // task NB: the engine plays the project (the bridge)
#include "../mix/meters.h"       // task NB, meters from the engine
#include "../core/dev_tap.h"     // task NB FX run 47, the analysis devices
#include "../core/eqs_spec.h"    // task EQS S1: the Pro EQ's live spectrum
#include "../core/np_sg_out.h"   // task NP 21: the read-outs of user and script devices
#include "../core/dev_md.h"   // task MD native: the headroom guard's read-out
#include "../../instruments/vx_kit_io.h"   // task NP 13b: the Mouth Kit's settings in, its hits out
#include "../mix/np_listen.h"   // task NP 15b: the listening stage (Mono, Side, Swap, Dim...) on what the project plays
static al::np::Listen NPL;
#include "../mix/pw_click.h"   // task PW 5: the metronome's click in the engine
static al::pw::Click PWK;
#include "../mix/early_ring.h"
#include "../mix/np_retro.h"   // task NP 26 (alengine 0.98): the Capture panel's sound buffer on what the project plays
#include "../mix/np_cin.h"   // task NP 29 (alengine 1.14): the count-in's clicks in the head start of a Play
#include "../core/jsmath.h"   // task SLF: the modulators' sin and cos as the page's
#include "../../dsp/al_mixmeasure.h"   // task W1-E: what the measuring export notes down
#include "../jobs/ajob.h"   // task CPP: the page's analysis and renders as jobs (waveform first)
#include "../core/param_table.h"   // task VE3: the parameter table (values by handle)
#include "../core/mod_graph.h"     // task VE7: the modulation graph (lanes, sources, routes, controls, the value law)
static al::np::Retro NPR;
static al::np::CountIn NPC;   // task NP 29
#include "../mix/pv_preview.h"   // task NGP2: one-shot previews (Sample browser, spectral Hear) over what the device plays
static al::pv::Preview PVW;
#include "../mix/np_reference.h"   // the reference track, before the listening stage
static al::ref::Reference RFT;
#include "../mix/pv_scrub.h"   // the song's sound under the hand (the Listen tool on the ruler)
static al::pv::Scrub SCR;
static std::mutex gPreviewLock;   // the previews' one writer at a time (command thread, typed calls); never the command lock
#include "../mix/sp_test.h"   // the Stage's test sound: a sound of the room's own, past every meter (docs/stage-space.md)
static al::sptest::Player SPT;
#include "../mix/np_sound.h"   // Settings > Audio: the test tone, the delay measurement, the output's starting level
static al::np::Tone NPT;
static al::np::OutLevel NPO;
static al::np::RoundTrip NPX;
static std::thread gTripThread;
static std::atomic<double> gRecOffMs{0};   // Settings > Audio: takes land this much earlier (below 0: later)
#include "../mix/np_sync.h"   // task NGP8: MIDI clock and time code out (np_sync.h), sample-timed on the device's thread
// the generator's settings arrive through atomics; its messages go to the app through a ring of 256 (dropped when full)
struct SyncOutRing {
    struct Ev { int64_t ns; al::sync::Msg m; };
    std::atomic<bool> on{false}, clock{true}, mtc{false}; std::atomic<double> fps{25}; std::atomic<int> gen{0};
    Ev ev[256]; std::atomic<uint64_t> w{0}, r{0}; std::atomic<uint64_t> sent{0}, dropped{0};
    al::sync::SyncGen g; int seen = -1;   // device's thread only
    // task W2-F: the playing song's tempo changes. The command thread puts the next map in `slot` (and frees the one that comes
    // back); the device's thread only tries the lock and swaps pointers, so it never waits, allocates or frees.
    std::mutex mapM; std::unique_ptr<al::sync::BeatMap> slot, cur; std::atomic<bool> mapNew{false};
    void publish(std::unique_ptr<al::sync::BeatMap> m) { std::lock_guard<std::mutex> l(mapM); slot = std::move(m); mapNew.store(true, std::memory_order_release); }
    void takeMap() {
        if (!mapNew.load(std::memory_order_acquire) || !mapM.try_lock()) return;
        std::swap(slot, cur); mapNew.store(false, std::memory_order_relaxed); g.setMap(cur.get());
        mapM.unlock();
    }
};
static SyncOutRing NPS;
#include "../plug/plug_keys.h"   // task NB N1: keys from a plug-in window
#include "../plug/plug_frame.h"  // task NB N1 part 2: the in-app panel's place
#include "../../host/ctl_params.h"   // task NB P1F: pitch bend and mod wheel by title
#ifdef AL_WITH_VST3
#include "../plug/vst3_nodes.h"   // task NB, N4
#include "../plug/plug_snap.h"
#include "../plug/plug_ui.h"      // task NB, VST3 part 3: the plug-ins' windows
#endif
#include <climits>
#include <cstdlib>
#include "../../common/coreaudio.h"   // on the Mac Core Audio; elsewhere the null device (common/nulldevice.cpp, task NB-R2)
#ifndef __APPLE__
#include "../../common/nulldevice.h"
#endif
#ifdef _WIN32
#include "../plat_win.h"   // task NB W1b: the few POSIX calls the engine uses, on Windows (the sound socket is a named pipe there)
#else
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

using namespace al;

#include "parts/out.inc"
#include "parts/selftest.inc"
#include "parts/state.inc"
#include "parts/values.inc"
#include "parts/clips_live.inc"
static double framesPerBeat();
#include "parts/live.inc"
#include "parts/bridge.inc"
#include "parts/difference.inc"
#include "parts/levels.inc"
#include "parts/render.inc"
#include "parts/meters.inc"
#include "parts/twobuf.inc"
#include "parts/modgraph.inc"
#include "parts/scene.inc"
#include "parts/bounce.inc"
#include "parts/freeze.inc"
#include "parts/setlist.inc"
#include "parts/socket.inc"
#include "parts/device_args.inc"
#include "parts/record.inc"
#include "parts/low_buffer.inc"
#include "parts/early.inc"
#include "parts/status.inc"
#include "parts/device.inc"
#include "parts/commands.inc"

// ---- task NUI1: the library's API (thalamus.h) ------------------------------------------------------------------------
namespace thal {
void setSink(std::function<void(const std::string&)> line, std::function<void()> flush) {
    std::lock_guard<std::mutex> g(out::m);
    out::wr = line ? std::move(line) : std::function<void(const std::string&)>(out::stdWrite);
    out::fl = flush ? std::move(flush) : std::function<void()>(out::stdFlush);
}
void setMeters(std::function<void(MeterFrame&)> sink) { gMeterSink = std::move(sink); }
void say(const std::string& line) { ::say(line); }
bool scannerChild(int argc, char** argv, int& code) {
#ifdef AL_WITH_VST3
    return vst3ScannerChild(argc, argv, code);
#else
    (void)argc; (void)argv; (void)code; return false;
#endif
}
bool plugWindowPicture(const std::string& path, const std::string& uid, const std::string& file, int seconds, const std::function<bool()>& stopped) {
#ifdef AL_WITH_VST3
    return !E.selfExe.empty() && plugShot(E.selfExe, path, uid, file, seconds, stopped);
#else
    (void)path; (void)uid; (void)file; (void)seconds; (void)stopped; return false;
#endif
}
bool plugPresetNames(const std::string& path, const std::string& uid, const std::string& file, int seconds, const std::function<bool()>& stopped) {
#ifdef AL_WITH_VST3
    return !E.selfExe.empty() && plugPresets(E.selfExe, path, uid, file, seconds, stopped);
#else
    (void)path; (void)uid; (void)file; (void)seconds; (void)stopped; return false;
#endif
}
void init(const char* argv0) {
#ifdef AL_WITH_VST3
    vst3Install();
    vst3SetEventOut([](const std::string& l) { ::say(l); });   // task VRC
#ifdef _WIN32
    (void)argv0; E.selfExe = alwin::selfPath();   // task NB N3 W4: the scanner child is this program on Windows too
#else
    { char b[PATH_MAX]; E.selfExe = realpath(argv0, b) ? b : argv0; }
#endif
    plugUiKeySink([](const PlugKey& k) { ::say(plugKeyLine(k)); });   // task NB N1 part 1: keys from a plug-in window to the page
    plugUiSizeSink([](const std::string& k, int w, int h) {   // task NB N1 part 2: a plug-in in the app resized itself
        ::say("{\"ev\":\"editor\",\"key\":" + jstr(k) + ",\"open\":true,\"inApp\":true,\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h) + "}");
    });
#else
    (void)argv0;
#endif
}
int hostMain(const std::function<int()>& body) {
#ifdef AL_WITH_VST3
    return plugUiMain(body);   // task NB, 0.9: on the Mac the main thread runs the plug-ins' windows
#else
    return body();
#endif
}
void attachWindows() {
#ifdef AL_WITH_VST3
    plugUiAttach();
#endif
}
#ifdef AL_ALSA
void windowHost(unsigned long window, std::function<double()> scale, std::function<void()> wake) {
#ifdef AL_WITH_VST3
    plugUiHost(window, std::move(scale), std::move(wake));
#else
    (void)window; (void)scale; (void)wake;
#endif
}
void runWindows() {
#ifdef AL_WITH_VST3
    plugUiRun();
#endif
}
#endif
void pumpWindows(int ms) {
#ifdef AL_WITH_VST3
    plugUiPump(ms);
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}
void pluginsOff(bool off) {
#ifdef AL_WITH_VST3
    vst3Off = off;
#else
    (void)off;
#endif
}
void start() { startEngine(); }
bool command(const std::string& line) { return commandLine(line); }
bool pingLine(const std::string& line) {
    if (line.find("\"ping\"") == std::string::npos) return false;
    Msg m; std::string rq;
    if (!parseMsg(line, m) || m.str("cmd") != "ping") return false;
    double v = 0; std::string e; if (m.has("req") && numArg(m, "req", -9007199254740991.0, 9007199254740991.0, false, v, e)) rq = ",\"req\":" + jnum(v);
    ::say(pingJson(rq)); return true;
}
void shutdown() { shutdownEngine(); }
int selftest() { return ::selftest(); }
std::string devicesLine() {
#ifdef __APPLE__
    const char* backend = "coreaudio";
#elif defined(AL_WASAPI)
    const char* backend = "wasapi";
#elif defined(AL_ALSA)
    const char* backend = "alsa";
#else
    const char* backend = "null";
#endif
    return std::string("{\"backend\":\"") + backend + "\",\"defaultOutput\":" + std::to_string(defaultOutputDevice()) + ",\"devices\":" + devicesJson(listDevices()) + "}";
}

// The typed calls hold the command lock, as a command line does (the latency watcher reloads between commands).
std::string loadProject(const std::string& scenePath) {
    std::lock_guard<std::mutex> l(E.cmdM);
    if (exportInWay()) return "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"";   // task NB, export
    return ::loadProject(scenePath);
}
std::string applyScene(const al::SceneDoc& doc, bool fresh) {
    std::lock_guard<std::mutex> l(E.cmdM);
    if (exportInWay()) return "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"";
    return ::applyScene(doc, fresh);
}
std::string openOutput(const std::string& uid, double rate, int buffer) {
    std::lock_guard<std::mutex> l(E.cmdM);
    Msg m;
    if (!uid.empty()) m.v["uid"] = uid;
    if (rate > 0) m.v["rate"] = jnum(rate);
    if (buffer > 0) m.v["buffer"] = std::to_string(buffer);
    return openDevice(m);
}
void closeOutput() {
    std::lock_guard<std::mutex> l(E.cmdM);
    { std::lock_guard<std::mutex> g(E.pendLock); E.pending = false; E.pendGen++; }   // task NB 1.03: ends a wait
    closeDevice(true);
}
std::string play(double beat, double inMs) {
    if (!(beat >= 0 && beat <= 1e7) || !(inMs >= 0 && inMs <= 30000)) return "\"ok\":false,\"error\":\"beat is 0 to 1e7, inMs 0 to 30000\"";
    std::lock_guard<std::mutex> l(E.cmdM);
    return playAt(beat, inMs);
}
void stop(bool hush) { std::lock_guard<std::mutex> l(E.cmdM); stopNow(hush); }
bool loop(bool on, double aBeat, double bBeat) {
    if (on && !(aBeat >= 0 && bBeat <= 1e7 && bBeat > aBeat)) return false;
    std::lock_guard<std::mutex> l(E.cmdM);
    loopSet(on, aBeat, bBeat); return true;
}
std::string status() {
    std::lock_guard<std::mutex> l(E.cmdM);
    return statusFull();
}
int setParam(uint64_t gen, int handle, double base, double raw, bool hasRaw) {
    std::lock_guard<std::mutex> l(E.cmdM);   // as 'pv' (E.graph is swapped under it); the audio thread reads the table lock-free
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    E.pvIn++;
    if (!T || T->graph != E.graph || T->gen != gen) { E.pvStale++; return -1; }
    if (!std::isfinite(base) || (hasRaw && !std::isfinite(raw)) || handle < 0 || handle > 65535) { E.pvBad++; return -2; }
    if (!hasRaw && T->ok(handle) && T->e[handle].map.size() < 2 && T->e[handle].kind != PK_CTL) { E.pvBad++; return -2; }   // as pvPost
    if (!T->post(handle, (float)std::max(0.0, std::min(1.0, base)), raw, hasRaw)) { E.pvUnknown++; return 0; }
    dirtyMark(T->e[handle].node, T->e[handle].kind); E.pvVals++; return 1;
}
std::string setValues(const std::string& list) {
    std::lock_guard<std::mutex> l(E.cmdM);
    return queueParams(list, 0);
}
uint64_t previewPlay(std::vector<float> L, std::vector<float> R, double rate, float gain) {
    std::lock_guard<std::mutex> l(gPreviewLock);
    auto* S = new al::pv::Sound(); S->L = std::move(L); S->R = std::move(R); S->rate = rate; S->gain = std::max(0.f, std::min(4.f, gain));
    if (!S->R.empty() && S->R.size() != S->L.size()) S->R.resize(S->L.size(), 0.f);
    return PVW.play(S);
}
uint64_t previewPlay(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double at, float gain) {
    if (!L) return 0;
    std::lock_guard<std::mutex> l(gPreviewLock);
    auto* S = new al::pv::Sound(); S->sL = std::move(L); S->sR = std::move(R); S->rate = rate; S->at = std::max(0.0, at);
    S->gain = std::max(0.f, std::min(4.f, gain));
    return PVW.play(S);
}
void referencePlay(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double at) {
    std::lock_guard<std::mutex> l(gPreviewLock);
    RFT.pv.stop();   // the one before fades out in 6 ms
    if (!L) return;
    auto* S = new al::pv::Sound(); S->sL = std::move(L); S->sR = std::move(R); S->rate = rate; S->at = at;
    RFT.pv.play(S);
}
void referenceLevel(bool on, float gain) { RFT.gain = std::max(0.f, std::min(16.f, gain)); RFT.on = on; }
void previewStop() { std::lock_guard<std::mutex> l(gPreviewLock); PVW.stop(); }
void scrubSound(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double from) {
    std::lock_guard<std::mutex> l(gPreviewLock);
    SCR.sound(std::move(L), std::move(R), rate, from);
}
void scrubTo(double sec) { SCR.to(sec); }
void scrubStop() { std::lock_guard<std::mutex> l(gPreviewLock); SCR.stop(); }
static al::sptest::Want roomWant(const RoomTest& t) {
    al::sptest::Want w; w.on = t.on; w.again = t.again; w.sound = t.sound;
    auto in = [](double v, double lo, double hi, double def) { return std::isfinite(v) ? std::max(lo, std::min(hi, v)) : def; };
    w.set.x = in(t.x, -60, 60, 0); w.set.y = in(t.y, -60, 60, 2); w.set.z = in(t.z, -10, 40, 0);
    w.set.round = t.round; w.set.turnSec = in(t.turnSec, -120, 120, 8); w.set.gainDb = in(t.db, -60, 6, -6);
    int nr = 0, nw = 0; al::stage::rooms(nr); al::stage::wallMaterials(nw);
    w.set.room.room = std::max(0, std::min(nr - 1, t.room)); w.set.room.wall = std::max(0, std::min(nw - 1, t.wall));
    w.set.room.size = in(t.size, 0.5, 2, 1); w.set.room.tail = in(t.tailPct, 50, 200, 100) / 100; w.set.room.amtDb = in(t.amtDb, -24, 12, 0);
    w.set.room.headphones = t.headphones;
    return w;
}
std::string roomTest(const RoomTest& t) {
    std::lock_guard<std::mutex> l(gPreviewLock);
    if (t.on && !E.isOpen.load()) return "no output is open";
    return SPT.apply(roomWant(t), E.rate.load());
}
bool roomTestWhere(double& x, double& y, double& z) {
    x = SPT.nowX.load(std::memory_order_relaxed); y = SPT.nowY.load(std::memory_order_relaxed); z = SPT.nowZ.load(std::memory_order_relaxed);
    return SPT.live.load(std::memory_order_relaxed) || SPT.on.load(std::memory_order_relaxed);
}
bool previewPlaying() { std::lock_guard<std::mutex> l(gPreviewLock); PVW.collect(); return PVW.playing(); }
double hearTake(std::vector<float>& mono, std::vector<HearBlock>& blocks) {
    uint64_t r = gHear.r.load(std::memory_order_relaxed), k = gHear.br.load(std::memory_order_relaxed);
    const uint64_t kw = gHear.bw.load(std::memory_order_acquire);
    for (; k < kw; k++) {
        const auto b = gHear.blk[k % HearRing::B];
        for (int i = 0; i < b.n; i++) mono.push_back(gHear.x[(r + (uint64_t)i) % HearRing::N]);
        r += (uint64_t)b.n; blocks.push_back({b.n, b.beat});
    }
    gHear.r.store(r, std::memory_order_release); gHear.br.store(k, std::memory_order_release);
    return E.input.rate;
}
void syncOut(bool on, bool clock, bool mtc, double fps) {
    NPS.clock = clock; NPS.mtc = mtc; NPS.fps = fps == 24 || fps == 25 || fps == 30 || std::fabs(fps - 29.97) < 0.01 ? fps : 25;
    NPS.gen++; NPS.on = on;
}
size_t syncDrain(std::vector<SyncEvent>& out) {
    size_t n = 0;
    uint64_t r = NPS.r.load(std::memory_order_relaxed);
    const uint64_t w = NPS.w.load(std::memory_order_acquire);
    for (; r < w; r++, n++) { const auto& e = NPS.ev[r % 256]; SyncEvent x; x.ns = e.ns; x.bytes.assign(e.m.b, e.m.b + e.m.len); out.push_back(std::move(x)); }
    NPS.r.store(r, std::memory_order_release);
    return n;
}
Position position() {
    Position p;
    p.playing = E.playing.load(std::memory_order_relaxed);
    p.frame = E.playFrame.load(std::memory_order_relaxed);
    p.heardFrame = E.outPub.load(std::memory_order_relaxed);
    p.rate = E.rate.load(std::memory_order_relaxed);
    p.framesPerBeat = E.outFpb.load(std::memory_order_relaxed);
    p.block = E.mrB.load(std::memory_order_relaxed);
    return p;
}
void setPrepare(const al::SceneDoc& doc, const std::string& autoList, const std::string& parts, uint32_t id) { std::lock_guard<std::mutex> g(E.cmdM); ::setPrepare(doc, autoList, parts, id); }
void setDrop() { std::lock_guard<std::mutex> g(E.cmdM); ::setDrop(); }
SetNext setNext() { SetNext n; n.state = (SetNext::State)::setState(n.id, n.why, n.clash); return n; }
std::string setTake(uint32_t id) { std::lock_guard<std::mutex> g(E.cmdM); return ::setTake(id); }
std::string parts(const std::string& state) { std::lock_guard<std::mutex> g(E.cmdM); return partsCmd(state); }
PartsNow partsNow(long long ns) {
    PartsNow r; long long v[Eng::LVP]; const double fpb = E.outFpb.load(), rate = E.rate.load(); if (!partsRead(v) || !(fpb > 0) || !(rate > 0)) return r;
    if (!ns) ns = steadyNs();
    const long long t = v[3] + (E.playing.load() ? (long long)std::llround((double)(ns - v[12]) * 1e-9 * rate - E.outLat.load() - E.graphLead.load()) : 0);   // what is heard then
    r.on = (v[0] & 1) && (uint32_t)(v[0] >> 8) == E.lvRun.load(std::memory_order_relaxed); r.rest = v[0] & 2; r.id = (uint32_t)v[1]; r.pass = (uint32_t)v[2]; long long p = v[4] + (r.rest ? 0 : t - v[3]);
    if (t < v[7]) { r.id = (uint32_t)v[10]; r.pass = (uint32_t)v[11]; p = v[8] - (v[7] - t); r.rest = false; }   // the seam is still on its way out
    r.beat = (double)std::max(0LL, p) / fpb; r.tick = (double)t / fpb; r.made = (uint32_t)v[1];
    return r;
}
static int heldNode(const std::string& track) {
    int k = -1; { std::lock_guard<std::mutex> l(E.mtIdM); for (size_t i = 0; i < E.mtIdL.size(); i++) if (E.mtIdL[i] == track) { k = (int)i; break; } }
    return k < Eng::TBN && E.outFpb.load() > 0 && k >= 0 && E.lvHB[k].load(std::memory_order_relaxed) > E.lvHA[k].load(std::memory_order_relaxed) ? k : -1;
}
bool partHeld(const std::string& track, double tick, double& beat) {
    const int k = heldNode(track); if (k < 0) return false;
    const long long a = E.lvHA[k].load(std::memory_order_relaxed), b = E.lvHB[k].load(std::memory_order_relaxed); const double fpb = E.outFpb.load(); if (b <= a) return false;
    beat = (double)(a + partRound(std::llround(tick * fpb) - E.lvHT[k].load(std::memory_order_relaxed), b - a)) / fpb; return true;
}
bool partHeldRound(const std::string& track, double tick, uint32_t& no, uint32_t& round) {
    const int k = heldNode(track); if (k < 0) return false;
    const long long n = E.lvHB[k].load(std::memory_order_relaxed) - E.lvHA[k].load(std::memory_order_relaxed); if (n <= 0) return false;
    const uint64_t hn = E.lvHN[k].load(std::memory_order_relaxed);
    no = (uint32_t)(hn >> 32); round = (uint32_t)std::max(1LL, (long long)(uint32_t)hn + partRounds(std::llround(tick * E.outFpb.load()) - E.lvHT[k].load(std::memory_order_relaxed), n)); return true;
}
uint32_t pass() { return E.passHeard.load(std::memory_order_relaxed); }
static uint32_t gTapRead = 0;
void watchNotes(const std::string& track) {
    NOTE_TAP.want.store(NoteTap::hash(track), std::memory_order_relaxed);
    gTapRead = NOTE_TAP.w.load(std::memory_order_acquire);
}
void playedNotes(std::vector<PlayedNote>& out) {
    const uint32_t w = NOTE_TAP.w.load(std::memory_order_acquire);
    if (w - gTapRead > NoteTap::N) gTapRead = w - NoteTap::N;
    for (; gTapRead != w; gTapRead++) {
        const uint64_t e = NOTE_TAP.ev[gTapRead % NoteTap::N].load(std::memory_order_acquire);
        if ((uint32_t)(e >> 32) != gTapRead + 1) { if ((int32_t)((uint32_t)(e >> 32) - gTapRead - 1) < 0) break; continue; }   // not written yet: next time; overwritten: skipped
        out.push_back({(int)(e & 127), ((e >> 8) & 127) / 127.f, ((e >> 16) & 0xffff) / 100.f});
    }
}
Load load() {
    Load l;
    l.renderNs = E.stream.sumNs.load(std::memory_order_relaxed); l.frames = E.stream.framesTotal.load(std::memory_order_relaxed);
    l.aheadNs = E.tbBusyNs.load(std::memory_order_relaxed); l.aheadFrames = E.tbBusyFrames.load(std::memory_order_relaxed);
    l.overloads = E.stream.overloads.load(std::memory_order_relaxed) + E.tbLate.load(std::memory_order_relaxed); l.rate = E.rate.load(std::memory_order_relaxed);
    return l;
}
bool trackCosts(TrackCosts& out) {
    std::unique_lock<std::mutex> l(E.cmdM, std::try_to_lock);
    if (!l.owns_lock()) return false;
    BusGraph* g = E.graph;
    if (!g || !g->timeCosts || !g->costs) return false;
    out.gen = E.gen; out.rate = g->sr; out.tracks.clear(); out.tracks.reserve(g->costN + 1);
    auto one = [&](const std::string& id, bool inst, bool frozen, BusGraph::CostAcc& c, size_t slots, const std::vector<std::string>& ids) {
        TrackCost t; t.id = id; t.inst = inst; t.frozen = frozen;
        t.frames = c.frames.load(std::memory_order_relaxed); t.instNs = c.inst.load(std::memory_order_relaxed); t.restNs = c.rest.load(std::memory_order_relaxed);
        for (size_t k = 0; k < slots && k < BusGraph::kCostDevs; k++) t.devs.push_back({k < ids.size() ? ids[k] : std::string(), c.dev[k].load(std::memory_order_relaxed)});
        out.tracks.push_back(std::move(t));
    };
    for (size_t i = 0; i < g->costN && i < g->nodes.size(); i++) { const BusNode& n = g->nodes[i]; one(n.id, !!n.inst, g->frzSay && g->frzSay[i].load(std::memory_order_acquire) != 0, g->costs[i], n.slotNs.size(), n.slotIds); }
    one("@master", false, false, g->masterCost, g->masterNs.size(), g->masterIds);
    return true;
}
double heardBeat(long long ns) {
    long long pub; int64_t at;
    do { pub = E.outPub.load(); at = E.outPubNs.load(); } while (pub != E.outPub.load());   // one block's pair
    const double fpb = E.outFpb.load(), rate = E.rate.load();
    if (!E.playing.load() || pub < 0 || !(fpb > 0) || !(rate > 0)) return NAN;
    return ((double)pub + (double)(ns - at) * 1e-9 * rate - E.outLat.load() - E.graphLead.load()) / fpb;
}
void latencyRefresh() {
    const DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo();
    E.outLat = (double)(d.latency + d.safetyOffset + d.streamLatency + d.buffer);
}
}  // namespace thal
