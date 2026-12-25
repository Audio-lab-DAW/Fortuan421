// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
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
    std::atomic<float> peak{0}; std::atomic<int64_t> loudNs{0};   // when something last sounded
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
    std::mutex watchM; double volSaid = -2; int muteSaid = -1; uint32_t bufSaid = 0; std::atomic<bool> steady{false}; std::atomic<uint64_t> watchSame{0};
    // the computer's notices about its devices, handled on a thread of the engine's own (watchWorker), equal ones once
    std::thread noteThread; std::mutex noteM; std::condition_variable noteCv; std::vector<std::string> notes; bool noteRun = false;
    std::map<uint32_t, double> ceiling;      // per device: the loudest level it has had (command thread only)
    std::mutex ceilLock;
    // task NB, the bridge: the project's graph. Swapped only while the device's thread is off it (quiesce); the
    // transport reaches the device's thread through atomics, read in render in the order play, seek, stop.
    BusGraph* graph = nullptr; std::string projPath; std::map<std::string, SceneOpts::Buf> audioCache;
    std::atomic<bool> hushReq{false}; bool hushPend = false; std::atomic<uint64_t> hushes{0};   // task VKS: Stop pressed again: every sound ends now (see renderProject)
    std::atomic<bool> playing{false}, stopReq{false}, devGone{false}; std::atomic<long long> seekReq{-1}, waitFrames{0};
    std::atomic<long long> loopA{-1}, loopB{-1};
    std::atomic<long long> playFrame{0};    // the graph's next frame to render (device's thread)
    std::vector<float> qL, qR; int qRead = 0, qFill = 0, fade = 0;
    std::atomic<uint64_t> projQuanta{0};
    // task NB, live knobs (the 'params' command): changed values for the playing project, applied by the device's
    // thread at the start of its next callback (one quantum: 128 frames, 2.7 ms at 48 kHz), never by reloading it.
    // gen: the project they were resolved against (a reload makes older ones stale). parDone: the last seq applied.
    struct ParMsg { int node = -1; int kind = 0; int slot = -1; double v = 0; JValue p; uint64_t gen = 0; uint64_t seq = 0; std::shared_ptr<const FrzTake> frz; };
    // the automatic background freeze (parts/freeze.inc). Command thread: the recordings by track, the one each track was given, what the
    // tracks cost, the signatures that cannot be recorded, the messages sent; frzM: what the recording thread hands over
    std::map<std::string, std::shared_ptr<FrzTake>> frzTakes; std::map<std::string, std::string> frzOn; std::map<std::string, double> frzCost; std::set<std::string> frzNo;
    std::mutex frzM; std::pair<std::string, std::shared_ptr<FrzTake>> frzDone; std::vector<std::string> frzNew;
    uint64_t frzSent = 0; std::atomic<uint64_t> frzAck{0}; std::atomic<bool> frzMaking{false};
    std::mutex parM; std::vector<ParMsg> parQ, parBin; uint64_t gen = 0;   // parBin (task W2-C): messages an audio thread is done with, let go by the command thread
    // task W2-C: the scene that plays (parts/edit.inc), the tracks that got values it does not have (by node, the master last),
    // the edits by the way they took (values, clips, part, whole) and what the last load left out
    SceneDoc doc; std::vector<uint8_t> dirty; std::atomic<uint64_t> edits[4] = {}; std::string skippedText = "[]";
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
    struct ClipSwap { bool frz = false;   // the track's recording was made with these clips already (parts/freeze.inc)
        int node = -1; uint64_t gen = 0; long long at = -1; bool hasNotes = false, hasAc = false; int state = 0;   // 0 waiting, 1 done, 2 dropped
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
    // random ranges on automation dots (core/rand_range.h): the pass numbers. Play, a jump and each round of the loop take a new one.
    // passDev: the device's thread; the playback path starts from passStart and its slots carry theirs. passHeard: for the screen
    std::atomic<uint32_t> passGen{(uint32_t)std::chrono::steady_clock::now().time_since_epoch().count()}, passStart{1}, passHeard{1}; uint32_t passDev = 1;
    std::atomic<uint64_t> modQ{0};   // task SLF: quanta played since the last Play (the Free clock of the lanes' modulators)
    std::string selfExe;   // task NB, N4: the scanner child is this program
    std::mutex cmdM;       // task NB, 0.9: one command at a time, and the latency watcher's project reload between them
    std::atomic<bool> latRun{false}; std::thread latThread;
    std::atomic<uint64_t> devLatSeq{0}, devLatDone{0}, devLatRuns{0};   // task NB 0.91: a source's device latency changed (the audio threads count it)
    // task NB, export (the 'bounce' command): one at a time, on its own thread
    std::atomic<bool> bouncing{false}, bounceCancel{false}, bounceBg{false}, bounceShares{false}; std::atomic<int64_t> liveLastNs{-4000000000LL};   // task W1-E: a render that steps aside; the last live key; bounceShares = it may use a plug-in the song uses
    std::thread bounceThread; std::atomic<uint64_t> bounces{0};
    // task NB, recording (alengine 0.12): the input's thread writes into inRing (frames of inCh samples, single producer)
    // and says where a take starts or ends through recEv (both read by the writer thread, which writes the WAV files).
    // The device's thread publishes the graph frame of the next sample it hands over and when (outPub*), so the input's
    // thread can tell which beat was heard when a sample came in.
    InputStream input; std::atomic<bool> inOn{false};
    std::vector<float> inRing; size_t inCap = 0; int inCh = 0; std::atomic<uint64_t> inW{0}, inR{0}, inOverruns{0};
    struct RecEv { int kind = 0; uint64_t at = 0; double beat = 0; uint64_t early = ~0ull; };   // early: where the take's first buffer stands in the kept sound (mix/early_ring.h)
    RecEv recEv[64]; std::atomic<uint64_t> evW{0}, evR{0};
    std::atomic<bool> recArmed{false}, recOn{false}, recRun{false}; std::thread recThread;
    std::atomic<long long> outPub{-1}; std::atomic<int64_t> outPubNs{0}; std::atomic<double> outFpb{24000}, outLat{0}, graphLead{0};
    std::atomic<float> inPeak{0}; std::atomic<uint64_t> recFrames{0}, takesDone{0};
    struct RecTrack { std::string id, name; int c0 = 0, c1 = 0; bool early = false; };   // early: with the sound from before Record
    std::mutex recM; std::vector<RecTrack> recTracks; std::string recDir; std::string takesJson; int takeN = 0;
    // alengine 0.16: what went wrong while recording (R7), the input's last call, a test hold of the input
    std::atomic<uint64_t> recDrop{0}, recDisk{0}, recStall{0}, recInLost{0}, recOver0{0}; std::atomic<int64_t> inLastNs{0}, inHoldNs{0}, inGapFill{0};
    std::string recProject;
    // alengine 0.17 (task NB, input monitoring, the user's H22 pick R3): the input's thread also writes every frame into
    // monRing (MONS floats a frame, the first monCh channels) while any track listens; the device's thread takes one
    // quantum at a time, keeping monMargin frames in hand (a jittery input never clicks), and puts it in the place of
    // each listening track's source. The 'monitor' command fills one of two slot tables and flips monGen; the device's
    // thread maps the slots to the graph's nodes (again after a reload) and says so in monAck.
    static constexpr int MONS = 8; static constexpr size_t MONCAP = 65536;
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
    std::atomic<int> mrB{0}; std::atomic<int64_t> mrNs{0};   // the size of the block that came last, and when: with a big buffer the meters read it as it is heard
    std::shared_ptr<al::eqs::Ring> mrSpec;   // task RST-A: the master's live spectrum ("trk:@master"), made with the first project
    std::mutex mtIdM; std::string mtIds = "[]"; std::vector<std::string> mtIdL; uint64_t mtGen = 0;
    std::atomic<bool> mtRun{false}, mtWanted{true}, luReset{false}; std::thread mtThread;
    // task NB scopes (alengine 0.63): every third hand-over the device's thread also copies each sounding node's last
    // BusNode::SCN frames here (oldest first; ok 0 = silent) and raises scPub; the meter thread sends them as "ts"
    struct ScSlot { float L[BusNode::SCN], R[BusNode::SCN]; float pk; uint8_t ok; };
    ScSlot sc[MTN]; std::atomic<uint32_t> scPub{0}; uint32_t scSeen = 0; std::atomic<bool> scWanted{true};
    // task MWV: the watched tracks ({"cmd":"meters","watch":"id,id"}); the meter thread turns ids into node numbers of the
    // playing project, the hand-over marks the nodes
    std::mutex waM; std::vector<std::string> waIds; std::atomic<uint32_t> waVer{0}; std::atomic<int> waIdx[WATCHN] = {-1, -1, -1};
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
    // parts/levels.inc: a device's level goes the same way, marked in its slot; the Master's devices under a node number of their own
    static constexpr uint16_t DR_LEVEL = 0x8000, DR_MASTER = 0xFFFF, DR_SOURCE = 0x7FFE;
    std::string dlNode; std::vector<std::string> dmIds;   // dmIds: under mtIdM, the Master's chain slot -> the app's fx id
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
    int tbDSet = 8, tbNeed = 2;   // task SPB: the depth aheadMs asks for; the quanta one device callback takes (device's thread, hvoArm)
    int startOff = -1; long long startFrame = 0;   // task SPB, device's thread: the queue filled inside this block: the graph frame at that sample (MIDI clock)
    // Live with parts (parts/live.inc). lvCfg: what the app asked for, under lvM; each audio thread has its own copy. lvDev: the clock as
    // the device's thread stands (lvStart: where the playback path begins); lvH*: the held tracks' rounds by node; lvPub: for the screen
    std::mutex lvM; PartCfg lvCfg, lvDevCfg, lvTbCfg; std::atomic<uint64_t> lvGen{0}; std::atomic<bool> lvOn{false}; std::atomic<uint32_t> lvRun{0}; std::string lvText;
    PartNow lvDev, lvStart; std::atomic<long long> lvHA[TBN] = {}, lvHB[TBN] = {}, lvHT[TBN] = {}; std::atomic<uint64_t> lvHN[TBN] = {};   // lvHN: hNo and hRound
    bool lvJoin = false, lvHead = false;   // parts/bridge.inc: the next song's graph is in its place and waits (waitFrames) until its head is over
    static constexpr int LVP = 13; std::atomic<uint32_t> lvSeq{0}; std::atomic<long long> lvPub[LVP] = {};
    struct TbSlot { long long frame = 0; int n = 0; PartNow pn; std::vector<uint8_t> live; std::vector<float> data; uint32_t pass = 1;
        uint64_t dfId = 0; bool dfOn = false; float dfVol = 1; std::vector<float> df; };   // parts/difference.inc: the difference that belongs to this slot (dfId 0: none)
    // hear only what an effect changes (parts/difference.inc): the command thread's, then the one the audio threads take, then the device's thread's own
    std::unique_ptr<Difference> dfObj; std::vector<std::pair<int64_t, std::unique_ptr<Difference>>> dfOld; std::string dfNode, dfFx; int dfAt = -1; uint64_t dfIds = 0;
    std::atomic<Difference*> dfCur{nullptr};
    static constexpr int DF_FADE = 256; uint64_t dfHeard = 0; bool dfSome = true; int dfLeft = 0; float dfLastL = 0, dfLastR = 0, dfJumpL = 0, dfJumpR = 0, dfVol = 1;
    std::vector<TbSlot> tbQ; std::atomic<uint64_t> tbW{0}, tbR{0}; std::atomic<long long> tbStart{0};
    std::atomic<uint8_t> tbDecl[TBN] = {}, tbDyn[TBN] = {};          // the page's live tracks; the device's thread's (keys, monitoring)
    int64_t tbLastNote[TBN] = {};                                    // device's thread: the last key per node (ns)
    std::vector<uint8_t> cbLive; std::vector<const float*> cbSrcL, cbSrcR; bool tbPrime = false;
    LiveEv tbDef[256]; int tbDefN = 0;                               // keys for a node still on the playback path (device's thread)
    std::mutex tbDeclM; std::string tbDeclIds = "[]";
    // task NB H29, lane J's played-track rule (LT-2): the tracks the page says are played (armed, or the computer keyboard's
    // track); their delay drops to their own late nudge (BusGraph::played reads these flags by node index)
    std::atomic<uint8_t> plFlag[TBN] = {}; std::mutex plM; std::string plIds = "[]", plNow = "[]"; std::atomic<int> plN{0};
    std::atomic<int> lowWay{1};   // reduced latency while a track is played or sung on (BusGraph::lowStep); 0: off
    std::atomic<uint64_t> tbLate{0}, tbPrimes{0}, tbPrimeFrames{0}, tbHandovers{0}, tbQuanta{0}, tbDeferred{0}, tbRuns{0};
    // The playback path over all cores (mix/node_pool.h). tbThreads: the setting "Processing threads" (0 = automatic); tbPool: that many
    // threads less one, made by tbAlloc (command thread, the playback path stopped). How many of them a quantum uses follows the
    // song: one while one thread is quick enough (then the pool sleeps), more as the tracks cost more, all while the queue is low.
    std::atomic<int> tbThreads{0}, tbUsed{1}; std::unique_ptr<al::NodePool> tbPool; std::atomic<float> tbWork{0};   // tbWork: the tracks' render time, 1 = one core full
    std::atomic<int> wgGen{0}; std::atomic<uint32_t> wgPoolDev{0}; std::atomic<double> wgPeriod{0.003};             // the pool threads follow the playback thread into the device's audio group
    std::atomic<bool> tbAway{true};   // the playback thread touches neither the graph nor the pool now
    al::Sem tbSem; std::atomic<uint64_t> tbNap{0};   // the playback thread sleeps until slot tbNap - 1 has been played (0: awake)
    // dropouts: how many, and which track took the longest then (dropNode by index in the graph dropGen; written by the audio threads)
    std::atomic<uint64_t> dropN{0}, dropGen{0}; std::atomic<int> dropNode{-1}, dropReq{0}; std::atomic<float> dropLoad{0}, dropAll{0}; std::atomic<bool> dropLive{false};
    std::atomic<uint64_t> tbBusyNs{0}, tbBusyFrames{0};   // the playback thread's render time and the frames it made (thal::load)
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
static void applyAutoSet(Eng::AutoSet* S, BusGraph* g, long long frame, bool force, int own = 0, const uint8_t* live = nullptr, double fsec = -1, bool playing = true, uint32_t pass = 1, const PartNow* pn = nullptr);   // task NB H26: own, live; task SLF: fsec; task VE7: playing
static void stampPass(BusGraph* g, int own, const uint8_t* live, uint32_t pass);   // this quantum's pass for the clip envelopes' random dots
// task NB H26: whether the device's thread may touch node i now (every node unless the playback path runs)
static bool cuStep(BusGraph* g, uint64_t r, const Eng::TbSlot& sl);   // task NB H26 step 3
static inline bool cbOwns(int i) { const int st = E.tbState.load(std::memory_order_acquire); return (st != 2 && st != 3) || (i >= 0 && i < (int)E.cbLive.size() && E.cbLive[i]); }

// task NB, live knobs: the queued values into the playing project (on the device's thread; try_lock, so a command
// that is queueing never makes the sound wait: the values then come one callback later)
enum { PK_VOL, PK_PAN, PK_FX, PK_INST, PK_MASTER, PK_SEND, PK_CTL, PK_FRZ, PK_PANL, PK_PANR };   // PK_FRZ: a recording for a track, or back to its instrument (parts/freeze.inc). PK_CTL (task VE7): a control (a macro), ParamTable::CTL
// task NB send lanes: the send from node "from" into node t (its place in t's inputs), -1 when the project has none
// the slot of the device a value, a handle or a lane names (node -2 = the master): "d" = its id, or "i" = its place in the scene's fx list. -1: none
static int fxSlot(const BusGraph* g, int node, const std::string& d, int i) {
    const std::vector<int>& mp = node == -2 ? g->masterFxMap : g->nodes[(size_t)node].fxMap;
    if (d.empty()) return i < 0 || i >= (int)mp.size() ? -1 : mp[(size_t)i];
    const std::vector<std::string>& ids = node == -2 ? g->masterIds : g->nodes[(size_t)node].slotIds;
    for (size_t k = 0; k < ids.size(); k++) if (ids[k] == d) return (int)k;
    return -1;
}
static int sendSlot(const BusGraph* g, int t, const std::string& from) {
    if (!g || t < 0 || t >= (int)g->nodes.size()) return -1;
    const int f = g->find(from); if (f < 0) return -1;
    const auto& in = g->nodes[t].in; for (size_t i = 0; i < in.size(); i++) if (in[i].send && in[i].from == f) return (int)i;
    return -1;
}
// task NB H26: each path applies the values of its own nodes (owns); the others stay queued for the other path
static void applyParamsOwn(BusGraph* g, bool playbackPath, const uint8_t* live);
static void applyParams(BusGraph* g) { applyParamsOwn(g, false, nullptr); }
// task NB 0.91: after a knob reached a track's device, does that track's latency still match the delay compensation?
// (the audio thread that just set it: the device's values are read on their own thread)
static inline void devLatCheck(BusGraph* g, int node) {
    if (!g || g != E.graph || node < 0 || node >= (int)g->nodes.size()) return;   // an export's own graph: never
    BusNode& nd = g->nodes[node];
    if (!nd.chain) return;
    if (BusGraph::ownLatOf(nd) != nd.ownLat) E.devLatSeq.fetch_add(1, std::memory_order_relaxed);
}
// one message into the sound; false: its place is gone
static bool parApply(BusGraph* g, Eng::ParMsg& m) {
    if (m.kind == PK_MASTER) { g->master = (float)m.v; return true; }
    if (m.kind == PK_FX && m.node == -2) { Chain* c = g->masterChain.get(); if (c && m.slot >= 0 && m.slot < (int)c->size()) { c->slot(m.slot).take(m.p); return true; } return false; }
    if (m.node < 0 || m.node >= (int)g->nodes.size()) return false;
    BusNode& nd = g->nodes[m.node];
    if (m.kind == PK_FRZ) {
        const bool on = E.playing.load();
        if (m.slot == 0) { if (!on && m.frz) { nd.frz.swap(m.frz); nd.frzNext = -1; nd.frzWrap = false; nd.frzD = 0; g->frzSet(nd, BusNode::FRZ_ON); } }   // only while the song stands; the old one goes with the message
        else g->frzThaw(m.node, m.slot == 2, on);
        E.frzAck++; return true;
    }
    if (nd.frzM && (m.kind == PK_FX || m.kind == PK_INST)) g->frzThaw(m.node, true, E.playing.load());   // a knob: the track plays itself again
    if (m.kind == PK_VOL) nd.vol = (float)m.v;
    else if (m.kind == PK_PAN) nd.pan = (float)m.v;
    else if (m.kind == PK_PANL) nd.panL = BusGraph::splitAt(m.v);
    else if (m.kind == PK_PANR) nd.panR = BusGraph::splitAt(m.v);
    else if (m.kind == PK_SEND) { if (m.slot >= 0 && m.slot < (int)nd.in.size()) nd.in[m.slot].level = (float)m.v; else return false; }
    else if (m.kind == PK_FX) { Chain* c = nd.chain.get(); if (c && m.slot >= 0 && m.slot < (int)c->size()) { c->slot(m.slot).take(m.p); devLatCheck(g, m.node); } else return false; }
    else if (m.kind == PK_INST && nd.inst) {   // numbers and on/off by key: the instruments' own set(), as automation does
        for (auto& kv : m.p.o) { if (kv.second.t == JValue::Number) nd.inst->set(kv.first, kv.second.n); else if (kv.second.t == JValue::Bool) nd.inst->set(kv.first, kv.second.b ? 1 : 0);
            else if (kv.second.t == JValue::String && nd.inst->liveText(kv.first, kv.second.s)) { nd.inst->setText(kv.first, kv.second.s); nd.inst->stir(); } }
    } else return false;
    return true;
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
        struct Bin { Eng::ParMsg& m; ~Bin() { if (E.parBin.size() < E.parBin.capacity()) E.parBin.push_back(std::move(m)); } } bin{m};   // room was made when it was queued: no allocation, and nothing is freed here
        if (!g || m.gen != E.gen) continue;
        if (parApply(g, m)) n++;
    }
    E.parQ.resize(keep);   // never grows: no allocation
    E.parApplied += n; if (last > E.parDone.load(std::memory_order_relaxed)) E.parDone = last;
    if (n) E.autoDirty = true;   // task NB, automation: an automated value the page set gets the lane's value back at the next quantum
}
// task W2-C: which tracks got values the scene does not have (parts/edit.inc reads it), and the way to the audio threads
enum { DT_MIX = 1, DT_DEV = 2 };
static void dirtyMark(int node, int kind) {   // command thread
    BusGraph* g = E.graph; if (!g) return;
    const size_t i = node == -2 ? g->nodes.size() : (size_t)std::max(0, node);
    if (i < E.dirty.size()) E.dirty[i] |= kind == PK_FX || kind == PK_INST ? DT_DEV : DT_MIX;
}
// messages for the audio threads; what they are done with is let go here, never there
static void parSend(std::vector<Eng::ParMsg>& q, uint64_t seq) {
    std::vector<Eng::ParMsg> done;
    std::lock_guard<std::mutex> l(E.parM);
    done.swap(E.parBin);
    if (q.empty() && seq > E.parDone) E.parDone = seq;
    for (auto& x : q) { x.gen = E.gen; x.seq = seq; E.parQ.push_back(std::move(x)); }
    E.parBin.reserve(E.parQ.size());
}
// An export that holds the engine. One made in the background ("bg", a picture for the app: its own graph, no plug-ins)
// never does; exportInWay also tells it to give up, and does not wait for it: play starts at once.
static bool exporting() { return E.bouncing.load(std::memory_order_relaxed) && !E.bounceBg.load(std::memory_order_relaxed); }
static bool exportInWay() {
    if (E.bouncing.load() && E.bounceBg.load()) E.bounceCancel = true;
    return exporting();
}
