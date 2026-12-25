// The devices the engine core has so far (task NB-N3a). Each line: the app's device type, the ported processor.
#include <mutex>
#include "dev_comp.h"
#include "dev_crush.h"
#include "dev_dynamics.h"
#include "dev_eq.h"
#include "dev_reverb.h"
#include "dev_modulation.h"
#include "dev_side.h"
#include "dev_shape.h"
#include "dev_tdelay.h"
#include "dev_nb.h"
#include "dev_echotape.h"
#include "dev_mb.h"
#include "dev_md.h"  // task MD native
#include "dev_fx2.h"
#include "dev_filt.h"
#include "dev_hall.h"
#include "dev_crk.h"
#include "dev_dly2.h"
#include "dev_sat.h"
#include "dev_conv.h"   // task NB FX run 44
#include "dev_stft.h"   // task NB FX run 45
#include "dev_voice.h"  // task NB FX run 46
#include "dev_tap.h"    // task NB FX run 47
#include "dev_midi.h"   // task NB FX run 48
#include "dev_cmb.h"    // task NB FX run 48
#include "dev_cld.h"    // task NB FX run 51
#include "dev_ftseq.h"  // task NB N2 rest: lane C's Multi Shaper and Step FX
#include "dev_lfosh.h"  // task NB FX run 48
#include "dev_xu.h"     // task NP 16 (lane V): user devices (.audiolabdevice files)
#include "dev_xs.h"     // task NP 19 (lane V): script devices (XT-EX6), a checked stack program from the page
#include "dev_blackhole.h"   // task BH2: Black Hole, native only
// ==== task PHY2: the physical family's effect ====
#include "dev_prism.h"
#include "dev_tide.h"
#include "dev_synapse.h"   // task RV-E1: Synapse
#include "dev_kstone.h"    // task KST: Keystone
#include "dev_fila.h"      // Filament and Resonant Matter as effects
#include "dev_ceiba.h"     // group G4, ringing and feedback: Ceiba
#include "dev_obsid.h"     // Crystal
#include "dev_serp.h"      // Serpent
#include "dev_latt.h"      // task LTC: Lattice as an effect
// ==== end task PHY2 ====
#include "dev_gdb.h"     // task GDB: Glue Compressor and Drum Bus
#include "dev_rack.h"    // task NGP8: the Rack (chains side by side)
#include "dev_stage.h"   // the Stage's room: a placed sound and the room's ring
// ---- creative devices, group Time ----
#include "dev_abac.h"    // Abacus
#include "dev_colib.h"   // Colibri
#include "dev_bsig.h"    // Bad Signal
#include "dev_pcard.h"   // Punch Card
#include "dev_thrt.h"    // Throat
// ---- end group Time ----
#include "dev_tala.h"    // G3 spectrum: Talavera
#include "dev_chim.h"    // G3 spectrum: Chimera
#include "dev_dune.h"    // G3 spectrum: Dune

namespace al {
template <class T> static ProcessorFactory mk() { return [](RenderContext& c) { return std::unique_ptr<Processor>(new T(c)); }; }
void registerCoreDevices() {
    static std::once_flag once;   // also asked by a worker that renders Clip FX while a project loads (offline_fx.h)
    std::call_once(once, [] {
    deviceRegistry()["ftrack"] = mk<rack::Rack>();   // task NGP8
    deviceRegistry()["stage"] = mk<stagedev::Place>();       // the Stage's room (the song model puts them into the scene)
    deviceRegistry()["stagetail"] = mk<stagedev::Ring>();
    deviceRegistry()["limit"] = mk<dyn::Lim>();
    deviceRegistry()["gate"] = mk<dyn::Gate>();
    deviceRegistry()["trans"] = mk<dyn::Trn>();
    deviceRegistry()["deess"] = mk<dyn::Dss>();
    deviceRegistry()["crush"] = mk<fx::Crush>();
    // task NB-N3c: modulation and time
    deviceRegistry()["chorus"] = mk<mod::Cho>();
    deviceRegistry()["imager"] = mk<mod::Img>();
    deviceRegistry()["fshift"] = mk<mod::FSh>();
    deviceRegistry()["vocoder"] = mk<mod::Voc>();
    deviceRegistry()["tstop"] = mk<mod::Tps>();
    // task NB-N3e: the first device made of browser nodes (Chromium's BiquadFilterNode and GainNode)
    deviceRegistry()["eq"] = mk<eq::ProEQ>();
    // task NB-N3f: Chromium's DynamicsCompressorNode
    deviceRegistry()["comp"] = mk<comp::Comp>();
    // task NB-N3g: the Sidechain device (an oscillator, a wave shaper and a constant source on a GainNode's gain)
    deviceRegistry()["side"] = mk<side::Side>();
    // task NB-N3g: Chromium's WaveShaperNode (oversampled, with its FFT) and DelayNode
    deviceRegistry()["clip"] = mk<shape::Clip>();
    deviceRegistry()["drive"] = mk<sat::Drive>();   // task NB FX run 43: the Saturate core, one band (was shape::Drive)
    // task NB-N3h: the Timeless delay (a DelayNode feedback loop run quantum by quantum as Chromium pulls it)
    deviceRegistry()["tdelay"] = mk<tdl::TDelay>();
    // task NB-N3i: the Space reverb (Chromium's ConvolverNode with the app's generated impulse)
    deviceRegistry()["reverb"] = mk<rvb::SpaceReverb>();
    // task NB (29 Nov, streamline X1): written fresh on the shared toolkit (native/dsp), close in sound, not bit for bit
    deviceRegistry()["filter"] = mk<nb::Filter>();
    deviceRegistry()["delay"] = mk<nb::Echo>();
    deviceRegistry()["duck"] = mk<nb::Duck>();
    deviceRegistry()["util"] = mk<nb::Util>();
    // task NB H30 (2 Dec): Echo Tape, an effect built only for the native engine (no web version)
    deviceRegistry()["etape"] = mk<et::EchoTape>();
    // task NB FX run 37 (2 Dec): lane L's SND-3 OTT and Multiband Dynamics, written fresh on the toolkit (dev_mb.h)
    deviceRegistry()["ott"] = mk<mb::Ott>();
    deviceRegistry()["mband"] = mk<mb::Multiband>();
    // ==== task MD native (lane O) ====
    // the current Transient shaper (H33) and Clipper (H34) replace the older ports above (dyn::Trn, shape::Clip)
    deviceRegistry()["trans"] = mk<md::Trn>();
    deviceRegistry()["clip"] = mk<md::Clip>();
    // the master headroom guard (H35): the page puts it at the end of the master chain while it is on
    deviceRegistry()["mdhg"] = mk<md::Hg>();
    // the Volume Shaper (H32, lane C's FT-F16 extended): a drawn volume curve locked to the song, notes or a key
    deviceRegistry()["ftvs"] = mk<md::Vs>();
    // ==== end task MD native ====
    // task NB FX run 38 (2 Dec): the Phaser and the Blur, written fresh on the toolkit (dev_fx2.h)
    deviceRegistry()["phaser"] = mk<fx2::Phaser>();
    deviceRegistry()["blur"] = mk<fx2::Blur>();
    // task NB FX run 39 (2 Dec): lane L's Filter v2 and the Auto Filter (with its Hi-Fi models), written fresh on the toolkit (dev_filt.h)
    deviceRegistry()["filter2"] = mk<flt::Filter2>();
    deviceRegistry()["afilt"] = mk<flt::AutoFilter>();
    // task NB FX run 40 (3 Dec): lane L's SND-13 Hall reverb, written on the toolkit (dev_hall.h)
    deviceRegistry()["hall"] = mk<hall::Hall>();
    // task NB FX run 41 (3 Dec): Fractal, the pulse-pattern effect (dev_crk.h, ported from crkCore / CrkFx; the instrument is lane J's)
    deviceRegistry()["crk"] = mk<crk::Fractal>();
    // task NB FX run 42 (3 Dec): the Bounce Delay and the Vector Delay (dev_dly2.h, written fresh on the toolkit)
    deviceRegistry()["bdelay"] = mk<dly2::BounceDelay>();
    deviceRegistry()["vdelay"] = mk<dly2::VectorDelay>();
    // task NB FX run 43: Saturate (lane L SND-16a)
    deviceRegistry()["sat"] = mk<sat::Saturate>();
    deviceRegistry()["conv"] = mk<cvr::ConvReverb>();   // task NB FX run 44: Convolution reverb with True stereo
    // task NB FX run 45: the spectral three on one STFT base (2048 frames late, as the page's fxLat already compensates)
    deviceRegistry()["reson"] = mk<stft::Reson>();
    deviceRegistry()["pshift"] = mk<stft::PitchShifter>();
    deviceRegistry()["pcorr"] = mk<stft::PitchCorrect>();
    deviceRegistry()["voice"] = mk<vox::Voice>();   // task NB FX run 46: the Voice (PSOLA; D frames late, as the page's vxLat)
    // task NB FX run 47: the analysis devices: the sound passes untouched, the meter thread sends their readings and samples
    deviceRegistry()["loud"] = mk<tap::Loud>();
    deviceRegistry()["spec"] = mk<tap::Spec>();
    deviceRegistry()["tuner"] = mk<tap::Tuner>();
    deviceRegistry()["measure"] = mk<tap::Measure>();
    // task NB FX run 48: the MIDI devices (notes before the instrument; the sound passes through)
    deviceRegistry()["chord"] = mk<midi::Chord>();
    deviceRegistry()["sing"] = mk<midi::Sing>();   // task SNG3: the Sing device (alengine 1.54)
    deviceRegistry()["arp"] = mk<midi::Arp>();
    deviceRegistry()["mutil"] = mk<midi::Toolkit>();
    deviceRegistry()["bnotes"] = mk<midi::Bouncy>();
    // the note effects of 23 Dec 2026 (dev_notefx2.h)
    deviceRegistry()["ndelay"] = mk<midi::NoteDelay>();
    deviceRegistry()["nlen"] = mk<midi::NoteLength>();
    deviceRegistry()["nlatch"] = mk<midi::Latch>();
    deviceRegistry()["nstrum"] = mk<midi::Strum>();
    deviceRegistry()["nquant"] = mk<midi::Quantize>();
    deviceRegistry()["nvel"] = mk<midi::Velocity>();
    deviceRegistry()["nfilt"] = mk<midi::NoteFilter>();
    deviceRegistry()["nmono"] = mk<midi::Mono>();
    deviceRegistry()["nrand"] = mk<midi::Randomize>();
    deviceRegistry()["nrep"] = mk<midi::Repeats>();
    deviceRegistry()["nacc"] = mk<midi::Accent>();
    // part 2 (dev_notefx3.h)
    deviceRegistry()["nharm"] = mk<midi::Harmonize>();
    deviceRegistry()["nseq"] = mk<midi::StepSeq>();
    deviceRegistry()["ntide"] = mk<midi::TideNotes>();   // Tide Notes (dev_notefx4.h)
    deviceRegistry()["nbend"] = mk<midi::Bend>();
    deviceRegistry()["nlfo"] = mk<midi::NoteLfo>();
    deviceRegistry()["ncan"] = mk<midi::Canon>();   // dev_canon.h
    // they make their own notes (dev_notefx5.h)
    deviceRegistry()["colny"] = mk<midi::Colony>();
    deviceRegistry()["nhab"] = mk<midi::Habit>();
    deviceRegistry()["nmet"] = mk<midi::Metro>();
    deviceRegistry()["nffl"] = mk<midi::Fireflies>();
    deviceRegistry()["nans"] = mk<midi::Answer>();
    deviceRegistry()["shaper"] = mk<lfosh::Shaper>();   // the LFO Shaper
    deviceRegistry()["ftrot"] = mk<lfosh::PhaseRot>();  // lane C's Phase Rotate
    deviceRegistry()["comb"] = mk<cmb::Comb>();   // lane L's SND-18a Comb and Resonator
    deviceRegistry()["clouds"] = mk<cld::Clouds>();   // task NB FX run 51: lane L's SND-19 Clouds (granular)
    deviceRegistry()["ftms"] = mk<ftx::MultiShaper>();   // task NB N2 rest: FT-F17 Multi Shaper
    deviceRegistry()["ftsf"] = mk<ftx::StepFx>();        // task NB N2 rest: FT-F19 Step FX
    deviceRegistry()["xu"] = mk<xu::XuDevice>();          // task NP 16: a user device's graph behind its safety stage (dev_xu.h)
    deviceRegistry()["xs"] = mk<xs::XsDevice>();          // task NP 19: a script device behind its safety stage (dev_xs.h)
    deviceRegistry()["bhole"] = mk<bh2::BlackHole>();     // task BH2: Black Hole (dev_blackhole.h), built only in 421Thalamus
    // ==== task PHY2 ====
    deviceRegistry()["prism"] = mk<prism::Prism>();      // Prism, the dispersion effect (dev_prism.h), built only in 421Thalamus
    deviceRegistry()["tide"] = mk<tide::Tide>();         // Tide, the sound under moving water (dev_tide.h, water.h), built only in 421Thalamus
    // ==== end task PHY2 ====
    deviceRegistry()["glue"] = mk<gdb::Glue>();   // task GDB: the Glue Compressor (dev_gdb.h)
    deviceRegistry()["dbus"] = mk<gdb::Bus>();    // task GDB: the Drum Bus (dev_gdb.h)
    deviceRegistry()["snps"] = mk<snpsdev::Synapse>();   // task RV-E1: Synapse, the RAVE-style neural effect (dev_synapse.h), built only in 421Thalamus
    deviceRegistry()["kstone"] = mk<kst::Keystone>();   // task KST: Keystone, the key-aware spectral reverb (dev_kstone.h)
    deviceRegistry()["latt"] = mk<lattdev::Lattice>();   // task LTC: Lattice as an effect (dev_latt.h; the instrument is native/instruments/latt.cpp)
    deviceRegistry()["fila"] = mk<filadev::Filament>();   // Filament as an effect (dev_fila.h; the instrument is native/instruments/fila.cpp)
    deviceRegistry()["rmat"] = mk<filadev::Matter>();     // Resonant Matter as an effect (dev_fila.h; the instrument is native/instruments/rmat.cpp)
    // ---- creative devices, group Time ----
    deviceRegistry()["abac"] = mk<abac::Abacus>();
    deviceRegistry()["colib"] = mk<colib::Colibri>();
    deviceRegistry()["bsig"] = mk<bsig::BadSignal>();
    deviceRegistry()["pcard"] = mk<pcard::PunchCard>();
    // ---- end group Time ----
    // ==== G3 spectrum, 25 Dec 2026 ====
    deviceRegistry()["tala"] = mk<tala::Talavera>();       // Talavera, a sound laid again out of pieces of others (dev_tala.h)
    deviceRegistry()["chim"] = mk<chim::Chimera>();       // Chimera, two sounds melted into one (dev_chim.h)
    deviceRegistry()["dune"] = mk<dune::Dune>();          // Dune, the sound as sand (dev_dune.h)
    // ==== end G3 ====
    deviceRegistry()["ceiba"] = mk<ceiba::Ceiba>();       // group G4: Ceiba, the tree that rings (dev_ceiba.h)
    deviceRegistry()["obsid"] = mk<obsid::Obsidian>();    // Crystal Forest, the glass that breaks when it is hit (dev_obsid.h)
    deviceRegistry()["serp"] = mk<serp::Serpent>();       // Serpent, a loop with effects inside it (dev_serp.h)
    // ---- creative devices, group G5 ----
    deviceRegistry()["thrt"] = mk<thrtfx::Throat>();   // Throat as an effect (the instrument is native/instruments/thrt.cpp)
    // ---- end group G5 ----
    });
}
}  // namespace al
