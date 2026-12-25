// Fortuan Native (task NGP7 part B): the mastering page for an album (album.page, album.export).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

#include "arrange/arrange.h"

#include "../../dsp/al_level.h"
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
  if (Sheet* s = findSheet("album")) s->sign->work(ui::Sign::Record);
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
    return [done, res] {
      if (Sheet* s = findSheet("album")) s->sign->rest();
      done(res.first, res.second);
    };
   });
  });
  return true;
}

void installB(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  P.define("album.list", Json(std::string("[]")));
  P.define("album.lufs", Json(-14.0));
  P.define("album.oneFile", Json(true));

  installRefs(app, C);
  C("album.page", "Mastering page (album sequence)…", "File", "album mastering sequence gap crossfade loudness cd", [ap] {
    fillAlbum(*ap, openSheet(*ap, "album", std::make_unique<Sheet>("Mastering page", 560)));
  });
  C("album.export", "Export the album…", "File", "album export cue sheet cd wav gapless", [ap] {
    if (!albumList(ap->frame().prefs).size()) { ap->frame().cmds.run("album.page"); ap->ui().notify("Add the album's songs first.", 2); return; }
    ap->host().saveFileDialog("Album.wav", [ap](std::string path) {
      if (path.empty()) return;
      if (fs::path(path).extension() != ".wav") path += ".wav";
      ap->ui().notify("Rendering the album…", 0);
      if (Sheet* s = findSheet("album")) s->note->setText("Rendering the album…");
      exportAlbum(*ap, path, [ap](bool ok, std::string what) {
        ap->ui().notify(ok ? "Album exported: " + what : what, ok ? 1 : 3);
        if (Sheet* s = findSheet("album")) s->note->setText(ok ? "Exported: " + what : what);
      });
    });
  });
  (void)P;
  installViews(app, C);
}

}  // namespace fn::rest
