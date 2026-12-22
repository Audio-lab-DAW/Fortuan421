// Fortuan Native (task NGP7 part B): reference tracks (ref.panel, ref.flip, ref.mode, ref.loopLoud), the mastering page
// for an album (album.page, album.export) and Fit to headroom (mix.mfit).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

#include "arrange/arrange.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "json.h"
#include "rest/analysis.h"
#include "rest/rest.h"
#include "rest/rest_util.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;
using frame::Json;

namespace {
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }
std::string dbText(double d) { char b[32]; std::snprintf(b, sizeof b, "%+.1f dB", d); return b; }
std::string timeText(double s) { char b[32]; std::snprintf(b, sizeof b, "%d:%04.1f", (int)(s / 60), std::fmod(s, 60.0)); return b; }
std::string barText(double beat) { char b[32]; std::snprintf(b, sizeof b, "bar %d", (int)std::floor(beat / 4) + 1); return b; }
ai::Audio toAudio(const files::Pcm& p) {
  ai::Audio a;
  a.sr = p.sr;
  a.ch.push_back(p.L);
  if (!p.R.empty()) a.ch.push_back(p.R);
  return a;
}
double masterGain(const song::Song& s) { return s.masterDb <= -60 ? 0 : std::pow(10, -6.0 / 20) * std::pow(10, s.masterDb / 20); }
void setMasterLive(AppCore& app, double g) {
  char b[96];
  std::snprintf(b, sizeof b, "[{\"n\":\"@master\",\"k\":\"gain\",\"v\":%.6f}]", g);
  app.arrangement()->engine().params(b);
}

// ---------------------------------------------------------------- reference tracks
// S.refs = [{path, name, gain (dB, matched loudness), cue (s, where it starts playing), lufs}]
struct RefRun {
  bool onRef = false;
  int active = 0, mode = 0;
  std::map<std::string, files::Pcm> cache;
};
RefRun& refRun() { static RefRun r; return r; }
const char* kModes[] = {"stereo", "mono", "side", "sub", "small"};
const char* kModeNames[] = {"Stereo", "Mono", "Side only", "Sub only", "Small speaker"};

std::vector<Value> refList(const song::Song& s) {
  std::vector<Value> v;
  Value R = s.value().get("refs");
  for (size_t i = 0; i < R.size(); ++i) if (R.at(i).get("path").isStr()) v.push_back(R.at(i));
  return v;
}
void setRefs(song::Song& s, std::vector<Value> v) { s.setSongKey("refs", fm::makeArr(std::move(v))); }
const files::Pcm* refPcm(const std::string& path) {
  auto& c = refRun().cache;
  auto it = c.find(path);
  if (it != c.end()) return it->second.L.empty() ? nullptr : &it->second;
  files::Pcm p;
  std::string e;
  if (!files::readAudio(path, p, e)) p = files::Pcm();
  return (c[path] = std::move(p)).L.empty() ? nullptr : &c[path];
}

void stopRef(AppCore& app) {
  RefRun& r = refRun();
  if (!r.onRef) return;
  r.onRef = false;
  if (ui::ArrangeScreen* A = app.arrangement()) {
    A->engine().previewStop();
    if (A->song()) setMasterLive(app, masterGain(*A->song()));
  }
}
bool playRef(AppCore& app, int i) {
  song::Song* S = songOf(app);
  if (!S) return false;
  auto refs = refList(*S);
  if (i < 0 || i >= (int)refs.size()) return false;
  const files::Pcm* p = refPcm(std::string(refs[i].get("path").str()));
  if (!p) { app.ui().notify("Can't read " + std::string(refs[i].get("name").str()), 3); return false; }
  RefRun& r = refRun();
  r.active = i;
  r.onRef = true;
  const size_t at = std::min(p->frames(), (size_t)std::max(0.0, refs[i].get("cue").num() * p->sr));
  std::vector<float> L(p->L.begin() + (long)at, p->L.end()), R;
  if (!p->R.empty()) R.assign(p->R.begin() + (long)at, p->R.end());
  setMasterLive(app, 0);
  app.arrangement()->engine().preview(L, R, p->sr, (float)std::min(2.0, 0.8 * std::pow(10, refs[i].get("gain").num() / 20)));
  return true;
}

void fillRefs(AppCore& app, Sheet* sh);
void refreshRefs(AppCore& app) { if (Sheet* s = findSheet("refs")) fillRefs(app, s); }

// read and measured beside the frames: a long file takes a moment
void addRefFiles(AppCore& app, const std::vector<std::string>& paths) {
  AppCore* ap = &app;
  if (!songOf(app) || paths.empty()) return;
  struct In { std::string path; files::Pcm pcm; double lufs = 0; };
  background(app, [ap, paths]() -> std::function<void()> {
    auto got = std::make_shared<std::vector<In>>();
    for (const std::string& p : paths) {
      In f;
      f.path = p;
      std::string err;
      if (files::readAudio(p, f.pcm, err) && !f.pcm.L.empty()) f.lufs = files::measure(f.pcm).integrated;
      else f.pcm = files::Pcm();
      got->push_back(std::move(f));
    }
    return [ap, got] {
      song::Song* S = songOf(*ap);
      if (!S) return;
      auto refs = refList(*S);
      std::string first;
      int added = 0;
      for (In& f : *got) {
        const std::string name = fs::path(f.path).stem().string();
        if (f.pcm.L.empty()) { ap->ui().notify("Can't read " + fs::path(f.path).filename().string() + " (WAV or FLAC)", 3); continue; }
        refRun().cache[f.path] = std::move(f.pcm);
        fm::ObjBuilder o;
        o.set(fm::key("path"), Value::str(f.path));
        o.set(fm::key("name"), Value::str(name));
        o.set(fm::key("gain"), Value::num(0));
        o.set(fm::key("cue"), Value::num(0));
        o.set(fm::key("lufs"), Value::num(std::round(f.lufs * 10) / 10));
        refs.push_back(o.build());
        if (!added++) first = name;
      }
      if (!added) return;
      setRefs(*S, std::move(refs));
      ap->arrangement()->edited(false);
      refreshRefs(*ap);
      ap->ui().notify(added == 1 ? "Reference song: " + first + ". Switch to it with Reference on in the Map menu." : std::to_string(added) + " reference songs added", 1);
    };
  });
}
void addRefs(AppCore& app) {
  AppCore* ap = &app;
  app.host().openFileDialog([ap](std::vector<std::string> paths) { addRefFiles(*ap, paths); });
}

// the mix rendered over the analysis range at 24 kHz; done(audio, from beat) on the UI thread
void renderMix(AppCore& app, std::function<void(const ai::Audio*, double)> done) {
  song::Song* S = songOf(app);
  if (!S) return done(nullptr, 0);
  double a, b;
  analysisRange(*S, a, b);
  RenderReq r{mixScene(*S), renderDir() + "/mix.wav", a, b, 0, 24000};
  AppCore* ap = &app;
  renderAll(app, {r}, [ap, done, a](std::vector<std::string> got) {
    background(*ap, [done, a, got]() -> std::function<void()> {
      auto m = std::make_shared<ai::Audio>();
      if (got.empty() || !loadWav(got[0], *m)) return [done, a] { done(nullptr, a); };
      return [done, a, m] { done(m.get(), a); };
    });
  });
}

void matchRefs(AppCore& app) {
  AppCore* ap = &app;
  if (Sheet* s = findSheet("refs")) s->note->setText("Rendering the mix to measure it…");
  renderMix(app, [ap](const ai::Audio* m, double) {
    song::Song* S = songOf(*ap);
    if (!S) return;
    if (!m) { ap->ui().notify("The mix render failed.", 3); return; }
    files::Pcm p;
    p.sr = m->sr;
    p.L = m->ch[0];
    if (m->ch.size() > 1) p.R = m->ch[1];
    const double mix = files::measure(p).integrated;
    auto refs = refList(*S);
    for (auto& r : refs) r = fm::objWith(r, fm::key("gain"), Value::num(std::round((mix - r.get("lufs").num()) * 10) / 10));
    setRefs(*S, std::move(refs));
    ap->arrangement()->edited(false);
    refreshRefs(*ap);
    if (Sheet* s = findSheet("refs")) s->note->setText("The mix is " + std::to_string((int)std::lround(mix)) + " LUFS; the references play at the same loudness.");
  });
}

void loopLoud(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  AppCore* ap = &app;
  // the whole song, whatever the loop says
  const bool lo = S->loopOn;
  const double la = S->loopA, lb = S->loopB;
  S->loopOn = false;
  if (Sheet* s = findSheet("refs")) s->note->setText("Finding the loudest 8 bars…");
  renderMix(app, [ap, lo, la, lb](const ai::Audio* m, double from) {
    song::Song* S = songOf(*ap);
    if (!S) return;
    S->loopOn = lo; S->loopA = la; S->loopB = lb;
    if (!m) { ap->ui().notify("The mix render failed.", 3); return; }
    const double spb = 60.0 / std::max(1.0, S->bpm), win = 32 * spb;
    double beat = from + loudestStart(*m, win) / spb;
    beat = std::floor(beat / 4 + 0.5) * 4;
    S->setLoop(true, beat, beat + 32);
    ap->arrangement()->edited(false);
    auto refs = refList(*S);
    for (auto& r : refs)
      if (const files::Pcm* p = refPcm(std::string(r.get("path").str())))
        {
        ai::Audio au = toAudio(*p);  // a reference shorter than the window: its loudest half
        r = fm::objWith(r, fm::key("cue"), Value::num(std::round(loudestStart(au, std::min(win, au.seconds() / 2)) * 10) / 10));
      }
    if (!refs.empty()) setRefs(*S, std::move(refs));
    refreshRefs(*ap);
    ap->ui().notify("Looping the loudest 8 bars (from " + barText(beat) + "); the references start at their loudest part.", 0);
  });
}

void fillRefs(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  song::Song* S = songOf(app);
  View* top = sh->body->add<View>();
  top->row().gap(6);
  top->add<ui::Button>("Add…", [ap] { addRefs(*ap); });
  top->add<ui::Button>("Match loudness", [ap] { matchRefs(*ap); });
  top->add<ui::Button>("Loudest 8 bars", [ap] { loopLoud(*ap); });
  top->add<ui::Button>(std::string("Listen: ") + kModeNames[refRun().mode], [ap] { ap->frame().cmds.run("ref.mode"); });
  auto refs = S ? refList(*S) : std::vector<Value>{};
  if (refs.empty()) sh->body->add<ui::Label>("No reference yet: add a finished track you like (WAV or FLAC).", 2, ui::Label::Mut);
  for (int i = 0; i < (int)refs.size(); ++i) {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(6);
    const bool on = refRun().onRef && refRun().active == i;
    char info[96];
    std::snprintf(info, sizeof info, "%.1f LUFS · plays at %s · from %s", refs[i].get("lufs").num(), dbText(refs[i].get("gain").num()).c_str(),
                  timeText(refs[i].get("cue").num()).c_str());
    View* col = r->add<View>();
    col->grow();
    col->add<ui::Label>(std::string(refs[i].get("name").str()), 2, on ? ui::Label::Accent : ui::Label::Ink, 600);
    col->add<ui::Label>(info, 1, ui::Label::Mut);
    auto* b = r->add<ui::Button>(on ? "Back to the mix" : "Listen", [ap, i] {
      if (refRun().onRef && refRun().active == i) stopRef(*ap); else playRef(*ap, i);
      refreshRefs(*ap);
    });
    b->setOn(on);
    r->add<ui::Button>("Remove", [ap, i] {
      song::Song* S = songOf(*ap);
      if (!S) return;
      stopRef(*ap);
      auto v = refList(*S);
      if (i < (int)v.size()) v.erase(v.begin() + i);
      setRefs(*S, std::move(v));
      ap->arrangement()->edited(false);
      refreshRefs(*ap);
    });
  }
  sh->note->setText("Shift+X flips between the mix and the reference (the song is muted while the reference plays).");
}

// ---------------------------------------------------------------- the mastering page (album)
// prefs album.list = [{path, gap (s; negative = crossfade)}], album.lufs, album.oneFile
Value albumList(frame::Prefs& P) { Value v = parse(P.text("album.list")); return v.isArr() ? v : fm::makeArr({}); }
void setAlbum(frame::Prefs& P, Value v) { P.set("album.list", Json(fm::json::toText(v))); }

void fillAlbum(AppCore& app, Sheet* sh);
void refreshAlbum(AppCore& app) { if (Sheet* s = findSheet("album")) fillAlbum(app, s); }

void fillAlbum(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  sh->body->clearChildren();
  View* top = sh->body->add<View>();
  top->row().alignItems(1).gap(6);
  top->add<ui::Button>("Add songs…", [ap] {
    ap->host().openFileDialog([ap](std::vector<std::string> paths) {
      frame::Prefs& P = ap->frame().prefs;
      Value L = albumList(P);
      std::vector<Value> v;
      for (size_t i = 0; i < L.size(); ++i) v.push_back(L.at(i));
      for (auto& p : paths) {
        fm::ObjBuilder o;
        o.set(fm::key("path"), Value::str(p));
        o.set(fm::key("gap"), Value::num(2));
        v.push_back(o.build());
      }
      setAlbum(P, fm::makeArr(std::move(v)));
      refreshAlbum(*ap);
    });
  });
  top->add<View>()->grow();
  top->add<ui::Label>("Loudness", 1, ui::Label::Mut);
  auto* lu = top->add<ui::NumberField>(P.number("album.lufs"), -24, -6, "LUFS", 1);
  lu->onChange = [ap](double v) { ap->frame().prefs.set("album.lufs", Json(v)); };
  Value L = albumList(P);
  if (!L.size()) sh->body->add<ui::Label>("Put the album's songs in order: each one is rendered, matched in loudness and joined.", 2, ui::Label::Mut);
  for (int i = 0; i < (int)L.size(); ++i) {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<ui::Label>(std::to_string(i + 1) + ". " + fs::path(L.at(i).get("path").str()).stem().string(), 2, ui::Label::Ink)->grow();
    r->add<ui::Label>(i + 1 < (int)L.size() ? "then" : "end", 1, ui::Label::Mut);
    auto* g = r->add<ui::NumberField>(L.at(i).get("gap").num(), -8, 10, "s", 1);
    g->onChange = [ap, i](double v) {
      frame::Prefs& P = ap->frame().prefs;
      Value L = albumList(P);
      if (i >= (int)L.size()) return;
      std::vector<Value> w;
      for (size_t k = 0; k < L.size(); ++k) w.push_back((int)k == i ? fm::objWith(L.at(k), fm::key("gap"), Value::num(v)) : L.at(k));
      setAlbum(P, fm::makeArr(std::move(w)));
    };
    auto move = [ap, i](int d) {
      frame::Prefs& P = ap->frame().prefs;
      Value L = albumList(P);
      std::vector<Value> w;
      for (size_t k = 0; k < L.size(); ++k) w.push_back(L.at(k));
      const int j = i + d;
      if (d == 0) w.erase(w.begin() + i);
      else if (j >= 0 && j < (int)w.size()) std::swap(w[i], w[j]);
      setAlbum(P, fm::makeArr(std::move(w)));
      refreshAlbum(*ap);
    };
    r->add<ui::Button>("Up", [move] { move(-1); });
    r->add<ui::Button>("Down", [move] { move(1); });
    r->add<ui::Button>("Remove", [move] { move(0); });
  }
  View* bot = sh->body->add<View>();
  bot->row().alignItems(1).gap(6);
  auto* one = bot->add<ui::Toggle>(P.flag("album.oneFile"), [ap](bool on) { ap->frame().prefs.set("album.oneFile", Json(on)); });
  (void)one;
  bot->add<ui::Label>("One WAV with a cue sheet (CD); off = one WAV per song, gapless", 1, ui::Label::Lab)->grow();
  bot->add<ui::Button>("Export the album…", [ap] { ap->frame().cmds.run("album.export"); });
  sh->note->setText("Gap: seconds of silence after the song; a negative gap crossfades into the next one.");
}

void writeCue(const std::string& wav, const std::vector<std::pair<std::string, double>>& starts) {
  std::ofstream f(fs::path(wav).replace_extension(".cue"));
  f << "FILE \"" << fs::path(wav).filename().string() << "\" WAVE\n";
  for (size_t i = 0; i < starts.size(); ++i) {
    const long fr = std::lround(starts[i].second * 75);
    char b[160];
    std::snprintf(b, sizeof b, "  TRACK %02d AUDIO\n    TITLE \"%s\"\n    INDEX 01 %02ld:%02ld:%02ld\n", (int)i + 1, starts[i].first.c_str(), fr / 4500,
                  (fr / 75) % 60, fr % 75);
    f << b;
  }
}

}  // namespace

// the album: every song rendered by 421Thalamus, matched to the loudness, joined (or one file per song)
bool exportAlbum(AppCore& app, const std::string& outWav, std::function<void(bool, std::string)> done) {
  frame::Prefs& P = app.frame().prefs;
  Value L = albumList(P);
  if (!L.size() || !app.arrangement()) return false;
  auto songs = std::make_shared<std::vector<std::unique_ptr<song::Song>>>();
  auto names = std::make_shared<std::vector<std::string>>();
  auto gaps = std::make_shared<std::vector<double>>();
  std::vector<RenderReq> reqs;
  for (size_t i = 0; i < L.size(); ++i) {
    auto s = std::make_unique<song::Song>();
    std::string err;
    if (!s->open(std::string(L.at(i).get("path").str()), err)) { done(false, "Can't open " + std::string(L.at(i).get("path").str()) + ": " + err); return true; }
    char nm[64];
    std::snprintf(nm, sizeof nm, "/album-%02d.wav", (int)i + 1);
    reqs.push_back({s->sceneJson(48000, s->audioDir()), renderDir() + nm, 0, songEndBeat(*s), 2, 48000});
    names->push_back(fs::path(L.at(i).get("path").str()).stem().string());
    gaps->push_back(L.at(i).get("gap").num());
    songs->push_back(std::move(s));
  }
  const double lufs = P.number("album.lufs");
  const bool oneFile = P.flag("album.oneFile");
  AppCore* ap = &app;
  renderAll(app, std::move(reqs), [ap, songs, names, gaps, lufs, oneFile, outWav, done](std::vector<std::string> got) {
   background(*ap, [songs, names, gaps, lufs, oneFile, outWav, done, got]() -> std::function<void()> {
    auto res = [&]() -> std::pair<bool, std::string> {
    files::Pcm all;
    all.sr = 48000;
    all.R.clear();
    std::vector<std::pair<std::string, double>> starts;
    std::string err;
    files::WriteOpts wo;
    wo.bits = 24;
    for (size_t i = 0; i < got.size(); ++i) {
      files::Pcm p;
      if (got[i].empty() || !files::readAudio(got[i], p, err)) return {false, "The render of " + (*names)[i] + " failed"};
      if (p.R.empty()) p.R = p.L;
      files::PostOpts po;
      po.lufsTarget = lufs;
      po.limiter = true;
      po.ceiling = -1;
      files::postProcess(p, po);
      if (!oneFile) {
        const std::string o = (fs::path(outWav).parent_path() / (fs::path(outWav).stem().string() + " " + std::to_string(i + 1) + " " + (*names)[i] + ".wav")).string();
        if (!files::writeAudio(o, p, wo, err)) return {false, err};
        continue;
      }
      // join: a positive gap = silence after, a negative gap = the next song starts that much earlier (equal-power crossfade)
      const double prevGap = i ? (*gaps)[i - 1] : 0;
      size_t at = all.L.size();
      if (i && prevGap < 0) {
        const size_t xf = std::min({(size_t)(-prevGap * all.sr), at, p.frames()});
        at -= xf;
        for (size_t k = 0; k < xf; ++k) {
          const double u = (k + 0.5) / xf, go = std::cos(u * ai::kPi / 2), gi = std::sin(u * ai::kPi / 2);
          all.L[at + k] = (float)(all.L[at + k] * go + p.L[k] * gi);
          all.R[at + k] = (float)(all.R[at + k] * go + p.R[k] * gi);
        }
        all.L.insert(all.L.end(), p.L.begin() + (long)xf, p.L.end());
        all.R.insert(all.R.end(), p.R.begin() + (long)xf, p.R.end());
      } else {
        all.L.insert(all.L.end(), p.L.begin(), p.L.end());
        all.R.insert(all.R.end(), p.R.begin(), p.R.end());
      }
      starts.push_back({(*names)[i], at / all.sr});
      if ((*gaps)[i] > 0 && i + 1 < got.size()) {
        all.L.resize(all.L.size() + (size_t)((*gaps)[i] * all.sr), 0.f);
        all.R.resize(all.L.size(), 0.f);
      }
    }
    if (oneFile) {
      if (!files::writeAudio(outWav, all, wo, err)) return {false, err};
      writeCue(outWav, starts);
    }
    return {true, oneFile ? fs::path(outWav).filename().string() + " and its cue sheet" : std::to_string(got.size()) + " files next to " + fs::path(outWav).filename().string()};
    }();
    return [done, res] { done(res.first, res.second); };
   });
  });
  return true;
}

// ---------------------------------------------------------------- Fit to headroom
namespace {
void openFit(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  AppCore* ap = &app;
  auto sh = std::make_unique<Sheet>("Fit to headroom", 480);
  Sheet* p = openSheet(app, "mfit", std::move(sh));
  double a, b;
  std::string what;
  analysisRange(*S, a, b, &what);
  p->note->setText("Rendering " + what + " and each track…");
  auto ids = playingTracks(*S);
  std::vector<RenderReq> reqs{{mixScene(*S), renderDir() + "/fit-mix.wav", a, b, 0, 24000}};
  for (size_t i = 0; i < ids.size(); ++i) reqs.push_back({trackScene(*S, ids[i]), renderDir() + "/fit-" + std::to_string(i) + ".wav", a, b, 0, 24000, ids[i]});
  renderAll(app, std::move(reqs), [ap, p, ids, a](std::vector<std::string> got) {
    background(*ap, [ap, p, ids, a, got]() -> std::function<void()> {
    auto mix = std::make_shared<ai::Audio>();
    if (got.empty() || !loadWav(got[0], *mix)) return [p] { if (findSheet("mfit") == p) p->note->setText("The render failed."); };
    auto moments = loudestMoments(*mix, 5, 2);
    // per moment: each track's peak (dB) within 0.25 s of it
    auto lvls = std::make_shared<std::vector<std::vector<std::pair<double, std::string>>>>();
    for (auto& m : moments) {
      std::vector<std::pair<double, std::string>> lv;
      for (size_t i = 0; i < ids.size(); ++i) {
        ai::Audio st;
        if (i + 1 >= got.size() || !loadWav(got[i + 1], st)) continue;
        const size_t c = (size_t)(m.t * st.sr), h = (size_t)(0.25 * st.sr), s0 = c > h ? c - h : 0, s1 = std::min(st.frames(), c + h);
        float pk = 0;
        for (auto& ch : st.ch) for (size_t k = s0; k < s1; ++k) pk = std::max(pk, std::fabs(ch[k]));
        if (pk > 0) lv.push_back({20 * std::log10((double)pk), ids[i]});
      }
      std::sort(lv.rbegin(), lv.rend());
      lvls->push_back(std::move(lv));
    }
    return [ap, p, a, moments, lvls] {
    if (findSheet("mfit") != p) return;
    song::Song* S = songOf(*ap);
    if (!S) return;
    const double spb = 60.0 / std::max(1.0, S->bpm);
    const double need = moments.empty() ? 0 : moments[0].peakDb - (-1.0);
    std::map<std::string, int> makers;
    for (size_t mi = 0; mi < moments.size(); ++mi) {
      const Moment& m = moments[mi];
      const auto& lv = (*lvls)[mi];
      std::string who;
      for (size_t k = 0; k < lv.size() && k < 3; ++k) {
        const int ti = S->trackIndex(lv[k].second);
        who += (k ? ", " : "") + (ti >= 0 ? S->tracks[ti].name : lv[k].second) + " " + dbText(lv[k].first);
        if (k == 0) makers[lv[k].second]++;
      }
      char line[96];
      std::snprintf(line, sizeof line, "%s (%s): peak %.1f dBFS", barText(a + m.t / spb).c_str(), timeText(m.t).c_str(), m.peakDb);
      View* r = p->body->add<View>();
      r->add<ui::Label>(line, 2, m.peakDb > -1 ? ui::Label::Accent : ui::Label::Ink, 600);
      r->add<ui::Label>(who.empty() ? "no single track stands out" : "made by " + who, 1, ui::Label::Mut);
    }
    if (moments.empty()) { p->note->setText("Silence: nothing to fit."); return; }
    if (need <= 0.05) { p->note->setText("The loudest moment peaks at " + dbText(moments[0].peakDb) + ": it already fits under -1 dBFS."); return; }
    std::vector<std::string> who;
    for (auto& m : makers) who.push_back(m.first);
    char b[160];
    std::snprintf(b, sizeof b, "Turn down the %d track(s) that make the loudest moments by %.1f dB", (int)who.size(), need);
    p->body->add<ui::Button>(b, [ap, who, need, p] {
      song::Song* S = songOf(*ap);
      if (!S) return;
      const size_t before = S->history().undoSteps().size();
      const double g = std::pow(10, -need / 20);
      for (auto& id : who) {
        const int ti = S->trackIndex(id);
        if (ti >= 0) S->setTrackNum(ti, "vol", S->tracks[ti].vol * g);
      }
      S->squashSince(before, "Fit to headroom");
      ap->arrangement()->edited(true);
      p->note->setText("Done (one undo step). Measure again to check.");
    });
    p->note->setText("The five loudest moments of the song, 2 s apart, and the tracks loudest in each.");
    };
    });
  });
}
}  // namespace

void installB(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  P.define("album.list", Json(std::string("[]")));
  P.define("album.lufs", Json(-14.0));
  P.define("album.oneFile", Json(true));

  C("ref.panel", "Reference tracks…", "View", "reference compare a/b loudness match", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    fillRefs(*ap, openSheet(*ap, "refs", std::make_unique<Sheet>("Reference tracks", 500)));
  });
  C("ref.add", "Load a reference song…", "View", "reference add load wav flac", [ap] { if (!songOf(*ap)) return needSong(*ap); addRefs(*ap); });
  C("ref.remove", "Remove the reference", "View", "reference remove delete", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    auto v = refList(*S);
    if (v.empty()) { ap->ui().notify("No reference is loaded", 0); return; }
    stopRef(*ap);
    v.erase(v.begin() + std::clamp(refRun().active, 0, (int)v.size() - 1));
    refRun().active = 0;
    setRefs(*S, std::move(v));
    ap->arrangement()->edited(false);
    refreshRefs(*ap);
  });
  if (ui::ArrangeScreen* A = app.arrangement()) {
    A->refIsOn = [] { return refRun().onRef; };
    A->onReference = [ap](const std::vector<std::string>& paths) { addRefFiles(*ap, paths); };
  }
  C("ref.flip", "Flip between mix and reference", "Transport", "reference flip a/b compare", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    if (refList(*S).empty()) { ap->frame().cmds.run("ref.panel"); return; }
    if (refRun().onRef) { stopRef(*ap); ap->ui().notify("The mix", 0); }
    else if (playRef(*ap, std::min(refRun().active, (int)refList(*S).size() - 1))) ap->ui().notify("Reference: " + std::string(refList(*S)[refRun().active].get("name").str()), 0);
    refreshRefs(*ap);
  });
  C("ref.mode", "Next listening mode (stereo, mono, side, sub, small speaker)", "Transport", "mono side sub small speaker listen", [ap] {
    ui::ArrangeScreen* A = ap->arrangement();
    RefRun& r = refRun();
    r.mode = (r.mode + 1) % 5;
    ap->setListenMode(kModes[r.mode]);
    ap->ui().notify(std::string("Listening: ") + kModeNames[r.mode] + (r.mode ? " (only what you hear; exports are untouched)" : ""), 0);
    refreshRefs(*ap);
  });
  C("ref.loopLoud", "Loop the loudest 8 bars (and cue each reference at its loudest part)", "Transport", "loudest loop reference chorus drop",
    [ap] { loopLoud(*ap); });
  C("album.page", "Mastering page (album sequence)…", "File", "album mastering sequence gap crossfade loudness cd", [ap] {
    fillAlbum(*ap, openSheet(*ap, "album", std::make_unique<Sheet>("Mastering page", 560)));
  });
  C("album.export", "Export the album…", "File", "album export cue sheet cd wav gapless", [ap] {
    if (!albumList(ap->frame().prefs).size()) { ap->frame().cmds.run("album.page"); ap->ui().notify("Add the album's songs first.", 2); return; }
    ap->host().saveFileDialog("Album.wav", [ap](std::string path) {
      if (path.empty()) return;
      if (fs::path(path).extension() != ".wav") path += ".wav";
      ap->ui().notify("Rendering the album…", 0);
      exportAlbum(*ap, path, [ap](bool ok, std::string what) {
        ap->ui().notify(ok ? "Album exported: " + what : what, ok ? 1 : 3);
        if (Sheet* s = findSheet("album")) s->note->setText(ok ? "Exported: " + what : what);
      });
    });
  });
  C("mix.mfit", "Fit to headroom (the song's loudest moments and the tracks that make them)", "Mix", "headroom loudest peak fit clip", [ap] { openFit(*ap); });
  (void)P;
  installViews(app, C);
}

}  // namespace fn::rest
