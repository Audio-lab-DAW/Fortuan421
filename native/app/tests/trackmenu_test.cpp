// Fortuan Native (task RST-A): the track menus and the menu under the tracks: every entry of the web app's menus is there, in
// its order, and does its work; several selected tracks; freeze and bounce give the same sound; the spectrum overlay.
//   fortuan_native_trackmenu_test --out DIR [--song FILE]      (exit 0 = every check passed)
// With the engine linked (FN_ENGINE) the recordings are made by 421Thalamus and compared with the live tracks.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "cmds/track_menu.h"
#include "core/app_core.h"
#include "core/ui/live_sign.h"
#include "devices/dock.h"
#include "files/audio.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/midi_file.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "rest/spectrum_overlay.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using song::Song;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir, saveTo;
  std::vector<std::string> openThese;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(openThese); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(saveTo); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
double rms(const files::Pcm& p) {
  double e = 0;
  for (float v : p.L) e += (double)v * v;
  return std::sqrt(e / std::max<size_t>(1, p.L.size()));
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "trackmenu-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
#ifdef FN_WITH_ENGINE
  song::useThalamus();
#endif
  {
    TestHost host;
    host.dir = out + "/state";
    const int W = 1440, H = 900;
    auto app = std::make_unique<AppCore>(host, 0, false);
    auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    double now = 0;
    auto frame = [&](double dt = 1 / 60.0) {
      now += dt;
      if (!app->needsFrame(now)) return;
      app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, dt * 1000});
    };
    auto settle = [&](double s = 0.1) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
    auto wait = [&](std::function<bool()> until, double s) {  // in real time: the engine works on its own threads
      const auto t0 = std::chrono::steady_clock::now();
      while (!until() && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < s) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(4)); }
      return until();
    };
    auto shot = [&](const std::string& name) {
      settle(0.1);
      SkFILEWStream f((out + "/" + name + ".png").c_str());
      SkPixmap pm;
      if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    };
    settle(0.2);
    check(app->openSong(songPath), "the song opens");
    ui::ArrangeScreen* A = app->arrangement();
    Song* S = A->song();
    if (!S) return 1;
    wait([&] { return !A->engine().loading(); }, 20);
    auto menu = [&](int t, bool single = false, double beat = 0) {
      ui::ArrangeScreen::TrackMenu m = A->trackMenuFill(t, beat, single, {300, 300});
      std::vector<ui::MenuItem> v = m.top;
      for (auto& x : m.end) v.push_back(x);
      return v;
    };
    std::function<const ui::MenuItem*(const std::vector<ui::MenuItem>&, const std::string&)> find = [&](const std::vector<ui::MenuItem>& v, const std::string& l) -> const ui::MenuItem* {
      for (auto& m : v) { if (m.label == l) return &m; if (auto* k = find(m.kids, l)) return k; }
      return nullptr;
    };
    auto run = [&](int t, const std::string& label, bool single = false, double beat = 0) {
      const auto v = menu(t, single, beat);
      const ui::MenuItem* m = find(v, label);
      if (!m || !m->run || m->disabled) { check(false, "the menu has \"" + label + "\""); return; }
      auto f = m->run;
      f();
      settle();
    };
    auto by = [&](const std::string& kind) { for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == kind || (kind == "inst" && !S->tracks[i].group && !S->tracks[i].bus && S->tracks[i].kind != "audio" && !S->tracks[i].grp.empty() && !S->tracks[i].clips.empty() && !S->tracks[i].fx.empty())) return (int)i; return -1; };
    auto steps = [&] { return S->history().undoSteps().size(); };

    // an audio track, placed by the app itself
    std::vector<float> L(48000 * 4), Rr(48000 * 4);
    for (int i = 0; i < 48000 * 4; ++i) L[i] = Rr[i] = 0.5f * (float)std::sin(i * 2 * 3.14159265358979 * 440 / 48000);
    files::Pcm tone;
    tone.L = L; tone.R = Rr; tone.sr = 48000;
    const std::string wav = out + "/tone.flac";
    { std::ofstream f(wav, std::ios::binary); f << files::encodeFlac(tone, 24); }
    {
      const size_t n = S->tracks.size();
      const auto e = A->emptyMenuFill();
      check(e.size() == 4 && e[0].label == "Add audio track" && e[1].label == "Add instrument track…" && e[3].label == "Song overview", "under the tracks: the web app's three entries");
      e[0].run();
      settle();
      check(S->tracks.size() == n + 1 && S->tracks.back().kind == "audio" && S->tracks.back().grp.empty() && A->selTrack == (int)n, "Add audio track: at the end, in no group");
      const auto e2 = A->emptyMenuFill();
      e2[1].run();
      settle();
      check(S->tracks.size() == n + 2 && S->tracks.back().grp.empty() && app->devicesDock()->browserOpen(), "Add instrument track: a track, and the browser asks which instrument");
      app->devicesDock()->closeBrowser();
      A->undo();
      settle();
    }
    if (by("return") < 0) { S->addReturn(fm::Value(), -1); A->edited(true); settle(); }
    const int inst = by("inst"), aud = by("audio"), grp = by("group"), ret = by("return");
    check(inst >= 0 && aud >= 0 && grp >= 0 && ret >= 0, "the song has a track of each kind");
    if (inst < 0 || aud < 0 || grp < 0 || ret < 0) return 1;
    const std::string iid = S->tracks[inst].id, aid = S->tracks[aud].id, gid = S->tracks[grp].id, rid = S->tracks[ret].id;
    auto T = [&](const std::string& id) { return S->trackIndex(id); };

    // every entry, in the web app's order
    auto order = [&](int t, std::vector<std::string> want, const std::string& what) {
      const auto v = menu(t);
      size_t k = 0;
      for (auto& m : v) if (k < want.size() && m.label == want[k]) ++k;
      check(k == want.size(), what + ": every entry in the old order" + (k < want.size() ? " (missing or out of place: " + want[k] + ")" : ""));
    };
    order(inst, {S->tracks[inst].name + " · instrument track", "Rename…", "Colour", "Change instrument…", "Add MIDI clip here", "Add step sequencer clip here", "Follow the chord lane", "Mute", "Solo",
                 "Duplicate track", "Spectrum overlay", "Freeze track…", "Bounce to new audio track", "Add audio track below", "Add instrument track below…", "Export track as MIDI file…", "Groups, returns and sends", "Customise track controls…", "Archive track", "Delete track…"}, "instrument track");
    order(aud, {S->tracks[aud].name + " · audio track", "Rename…", "Colour", "Import audio…", "Record computer audio", "Mute", "Solo", "Duplicate track", "Spectrum overlay", "Freeze track…",
                "Bounce to new audio track", "Add audio track below", "Add instrument track below…", "Groups, returns and sends", "Customise track controls…", "Archive track", "Delete track…"}, "audio track");
    order(grp, {S->tracks[grp].name + " · group", "Rename…", "Colour", "Import audio…", "Mute", "Solo", "Duplicate track", "Spectrum overlay", "Freeze track…", "Bounce to new audio track", "Add audio track below",
                "Add instrument track below…", "Groups, returns and sends", S->tracks[grp].fold ? "Unfold group" : "Fold group", "Ungroup", "Customise track controls…", "Archive group (with its tracks)", "Delete group (with its tracks)…"}, "group");
    order(ret, {S->tracks[ret].name + " · return track", "Rename…", "Colour", "Import audio…", "Mute", "Solo", "Duplicate track", "Spectrum overlay", "Freeze track…", "Bounce to new audio track", "Add audio track below",
                "Add instrument track below…", "Routing", "Add another return", "Customise track controls…", "Archive track", "Delete track…"}, "return");
    // on the screen: a right-click on a header, and on an empty part of a row
    {
      const SkRect h = A->headers()->winRect();
      const float y = h.top() + A->rowTop(inst) - A->view().y0 + 10;
      app->pointer({PointerEvent::Move, h.left() + 60, y});
      app->pointer({PointerEvent::Down, h.left() + 60, y, 1, 1, 0});
      app->pointer({PointerEvent::Up, h.left() + 60, y, 1, 1, 0});
      shot("track-menu");
      check(app->ui().layers().size() == 1, "right-click on a header opens the menu");
      app->ui().closeLayersAbove(nullptr);
      settle();
    }

    // names, colour, mute, solo
    run(inst, "Rename…");
    app->key({true, false, Key::A, kPrimary});
    app->text({"Lead one"});
    app->key({true, false, Key::Enter, 0});
    settle();
    check(S->tracks[inst].name == "Lead one", "Rename (" + S->tracks[inst].name + ")");
    for (auto& m : menu(inst)) if (m.label == "Colour" && m.pick) { auto f = m.pick; f(0xffff6b6b); break; }
    settle();
    check(S->tracks[inst].color == 0xffff6b6b, "a colour square colours the track");
    run(inst, "Mute");
    run(inst, "Solo");
    check(S->tracks[inst].mute && S->tracks[inst].solo, "Mute and Solo");
    run(inst, "Mute");
    run(inst, "Solo");
    check(!S->tracks[inst].mute && !S->tracks[inst].solo, "and off again");

    // clips
    size_t clips = S->tracks[inst].clips.size();
    run(inst, "Add MIDI clip here", false, 402.5);
    check(S->tracks[inst].clips.size() == clips + 1 && std::any_of(S->tracks[inst].clips.begin(), S->tracks[inst].clips.end(), [](const song::Clip& c) { return c.start == 400 && c.len == 16; }), "Add MIDI clip here: four bars from the bar of the click");
    run(inst, "Add step sequencer clip here", false, 433);
    check(std::any_of(S->tracks[inst].clips.begin(), S->tracks[inst].clips.end(), [](const song::Clip& c) { return c.start == 432; }), "Add step sequencer clip here");
    A->undo(); A->undo(); A->undo();
    settle();
    while (S->tracks[inst].clips.size() > clips && A->undo()) {}
    run(aud, "Import audio…");  // nothing chosen
    host.openThese = {wav};
    run(aud, "Import audio…", false, 200);
    check(std::any_of(S->tracks[T(aid)].clips.begin(), S->tracks[T(aid)].clips.end(), [](const song::Clip& c) { return !c.midi && c.start == 200; }), "Import audio puts the file on this track at the click");
    run(inst, "Change instrument…");
    check(app->devicesDock()->browserOpen() && A->selTrack == inst, "Change instrument opens the browser for this track");
    app->devicesDock()->closeBrowser();
    host.saveTo = out + "/lead";
    run(inst, "Export track as MIDI file…");
    {
      std::ifstream f(out + "/lead.mid", std::ios::binary);
      const std::string b((std::istreambuf_iterator<char>(f)), {});
      size_t notes = 0;
      for (auto& c : S->tracks[inst].clips) if (!c.mute) for (auto& n : S->clipNotes(c.id)) notes += !n.m && n.s + n.l > c.off && n.s < c.off + c.len;
      check(!b.empty() && pr::readMidi(b).size() == notes && notes > 0, "Export track as MIDI file: its " + std::to_string(notes) + " notes");
    }

    // duplicate: own ids, own automation
    S->showLane(inst, "p:t:" + iid + ":vol", true);
    { song::Pt a, b; a.b = 0; a.v = 0.2; b.b = 8; b.v = 0.9; S->setPoints(inst, "p:t:" + iid + ":vol", "", {a, b}, false); }
    size_t n = S->tracks.size(), st = steps();
    run(inst, "Duplicate track");
    {
      const song::Track &o = S->tracks[inst], &c = S->tracks[inst + 1];
      bool own = c.id != o.id && c.clips.size() == o.clips.size() && c.fx.size() == o.fx.size();
      for (size_t i = 0; own && i < c.clips.size(); ++i) own = c.clips[i].id != o.clips[i].id && c.clips[i].start == o.clips[i].start;
      for (size_t i = 0; own && i < c.fx.size(); ++i) own = c.fx[i].id != o.fx[i].id && c.fx[i].type == o.fx[i].type;
      check(S->tracks.size() == n + 1 && own && c.name == "Lead one copy" && c.grp == o.grp && steps() == st + 1, "Duplicate track: under it, with its own clips and effects, one undo step");
      auto p = S->pauto.find("t:" + c.id + ":vol");
      check(p != S->pauto.end() && p->second.size() == 2 && c.lanes.size() == o.lanes.size() && c.lanes.back().key == "p:t:" + c.id + ":vol", "the copy has its own automation");
      A->undo();
    }
    n = S->tracks.size();
    const size_t members = S->trackBlock(T(gid)).size();
    run(T(gid), "Duplicate track");
    check(S->tracks.size() == n + members && S->tracks[A->selTrack].group && S->trackBlock(A->selTrack).size() == members, "Duplicate on a group copies its tracks too");
    A->undo();
    settle();
    check(S->tracks.size() == n, "undo takes the copies out");

    // groups, sends, returns
    const std::string g0 = S->tracks[inst].grp, g0name = S->tracks[T(g0)].name;
    run(T(iid), "Take out of " + g0name);
    check(S->tracks[T(iid)].grp == S->tracks[T(g0)].grp, "Take out of the group");
    run(T(iid), "Move into " + g0name);
    check(S->tracks[T(iid)].grp == g0 && T(iid) == S->trackBlock(T(g0)).back(), "Move into the group: its last track");
    run(T(aid), "Put in a new group");
    check(S->tracks[T(aid)].grp == S->tracks[A->selTrack].id && S->tracks[A->selTrack].group, "Put in a new group");
    run(A->selTrack, "Ungroup");
    check(S->tracks[T(aid)].grp.empty(), "Ungroup: the track stays");
    const std::string rname = S->tracks[T(rid)].name;
    auto sends = [&](const std::string& t, const std::string& r) { for (auto& [k, v] : S->tracks[T(t)].sends) if (k == r) return v; return 0.0; };
    if (sends(aid, rid) > 0) run(T(aid), "Stop sending to " + rname);
    run(T(aid), "Send to " + rname);
    check(sends(aid, rid) == 0.5, "Send to a return");
    run(T(aid), "Stop sending to " + rname);
    check(sends(aid, rid) == 0, "Stop sending to it");
    n = S->tracks.size();
    run(T(aid), "New reverb return, send this track");
    check(S->tracks.size() == n + 1 && S->tracks.back().kind == "return" && S->tracks.back().fx.size() == 1 && S->tracks.back().fx[0].type == "reverb" && sends(aid, S->tracks.back().id) == 0.5, "New reverb return, send this track");
    run(T(aid), "New delay return, send this track");
    check(S->tracks.size() == n + 2 && S->tracks.back().fx[0].type == "delay", "New delay return, send this track");
    run(T(rid), "Add another return");
    check(S->tracks.size() == n + 3 && S->tracks.back().fx.empty(), "Add another return");
    A->undo(); A->undo(); A->undo();
    settle();
    const bool fold = S->tracks[T(gid)].fold;
    run(T(gid), fold ? "Unfold group" : "Fold group");
    check(S->tracks[T(gid)].fold != fold, "Fold group");
    if (!fold) run(T(gid), "Unfold group");
    run(T(aid), "Add audio track below");
    check(S->tracks[T(aid) + 1].kind == "audio" && S->tracks[T(aid) + 1].clips.empty(), "Add audio track below");
    A->undo();
    run(T(aid), "Add instrument track below…");  // asks which one first
    {
      auto* br = app->devicesDock()->browser();
      settle();
      br->setQuery("orbit");
      settle();
      const auto cards = br->visibleCards();
      if (!cards.empty()) cards[0]->onClick(cards[0], 2);
      settle();
    }
    check(S->tracks[T(aid) + 1].kind == "inst", "Add instrument track below");
    app->devicesDock()->closeBrowser();
    A->undo();
    settle();

    // archive and delete
    n = S->tracks.size();
    run(T(aid), "Archive track");
    check(S->tracks.size() == n - 1 && !S->arch.empty(), "Archive track");
    A->undo();
    A->showRow(T(aid));
    settle();
    run(T(aid), "Delete track…");  // it holds clips: a small question beside the track first
    {
      ui::View* q = app->ui().topLayer();
      const SkRect at = A->trackSpot(T(aid));
      check(S->tracks.size() == n && q && !q->nearTo.isEmpty() && !q->dimsUnder, "Delete track asks beside the track, the window stays bright");
      const SkRect box = q ? q->winRect() : SkRect::MakeEmpty();
      SkRect over = box;
      check(!at.isEmpty() && !over.intersect(at) && std::fabs(box.left() - at.right()) < 40, "the question is next to the track, not over it");
      app->key({true, false, Key::Escape, 0});
      settle();
      check(S->tracks.size() == n && T(aid) >= 0, "Escape keeps the track");
    }
    run(T(aid), "Delete track…");
    app->key({true, false, Key::Enter, 0});
    settle();
    check(S->tracks.size() == n - 1 && T(aid) < 0, "Delete track");
    A->undo();
    settle();
    check(T(aid) >= 0, "undo brings it back");

    // several tracks: Cmd-click and Shift-click on the headers
    {
      for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[i].group && S->tracks[i].fold) S->setFold(i, false);
      A->edited(false);
      // four plain tracks in a row
      int f = -1;
      for (int i = 0; f < 0 && i + 3 < (int)S->tracks.size(); ++i) { f = i; for (int k = i; k < i + 4; ++k) if (S->tracks[k].group || S->tracks[k].bus) f = -1; }
      check(f >= 0, "four tracks in a row");
      if (f < 0) return 1;
      A->selectTrack(f);
      A->view().y0 = A->rowTop(f);
      settle();
      const SkRect h = A->headers()->winRect();
      auto click = [&](int t, uint32_t mods) {
        const float y = h.top() + A->rowTop(t) - A->view().y0 + 8;
        app->pointer({PointerEvent::Move, h.left() + 90, y});
        app->pointer({PointerEvent::Down, h.left() + 90, y, 0, 1, mods});
        app->pointer({PointerEvent::Up, h.left() + 90, y, 0, 1, mods});
        settle(0.05);
      };
      click(f + 2, kPrimary);
      check(A->trackSel.size() == 2 && A->severalTracks(f + 2) == std::vector<int>({f, f + 2}), "Cmd-click adds a track to the selection");
      click(f + 3, kShift);
      check(A->severalTracks(f + 1) == std::vector<int>({f, f + 1, f + 2, f + 3}), "Shift-click selects up to there");
      shot("several");
      auto v = menu(f + 1);
      check(v[0].label == "4 tracks selected" && find(v, "Only " + S->tracks[f + 1].name + "…") && find(v, "Clear the selection") && !find(v, "Rename…"), "their menu works on all of them");
      st = steps();
      run(f + 1, "Mute 4 tracks");
      check(S->tracks[f].mute && S->tracks[f + 1].mute && S->tracks[f + 2].mute && S->tracks[f + 3].mute && steps() == st + 1, "Mute 4 tracks, one undo step");
      A->undo();
      n = S->tracks.size();
      run(f + 1, "Duplicate 4 tracks");
      check(S->tracks.size() == n + 4 && A->trackSel.size() == 4, "Duplicate 4 tracks: the copies are selected");
      st = steps();
      for (int i = 0; i < (int)S->tracks.size(); ++i) if (A->trackSel.count(S->tracks[i].id)) { run(i, "Delete 4 tracks\u2026"); break; }
      app->key({true, false, Key::Enter, 0});  // one question for all of them
      settle();
      check(S->tracks.size() == n && steps() == st + 1, "Delete 4 tracks, one undo step");
      A->undo(); A->undo();
      settle();
      check(S->tracks.size() == n && A->trackSel.empty(), "undo");
      click(f + 1, 0);
      check(A->trackSel.empty() && A->selTrack == f + 1, "a plain click selects one track again");
    }

    // ---- freeze and bounce
    auto render = [&](int t, Song::Render mode) {
      song::Engine::BounceJob j;
      j.scene = S->trackRenderScene(t, mode, false, 48000);
      j.autoList = "[]";
      j.to = 32;
      j.out = out + "/r.wav";
      bool done = false;
      fs::remove(j.out);
      A->engine().bounce(j, out, [&](bool, std::string) { done = true; });
      wait([&] { A->engine().poll(); return done; }, 60);
      files::Pcm p;
      std::string e;
      files::readAudio(j.out, p, e);
      return p;
    };
    auto diffDb = [&](const files::Pcm& a, const files::Pcm& b) {
      double d = 0;
      const size_t k = std::min(a.L.size(), b.L.size());
      for (size_t i = 0; i < k; ++i) d += std::pow((double)a.L[i] - b.L[i], 2) + std::pow((double)a.R[i] - b.R[i], 2);
      return 20 * std::log10(std::sqrt(d / std::max<size_t>(1, 2 * k)) / std::max(1e-9, rms(a)) + 1e-12);
    };
    const int fz = T(iid);
    // the test song's instrument, kept short so the test stays quick
    S->editTrack(fz, "Short", [&](fm::Value& t) {
      std::vector<fm::Value> c;
      for (size_t i = 0; i < t.get("clips").size(); ++i) if (c.empty()) c.push_back(fm::objWith(fm::objWith(t.get("clips").at(i), fm::key("start"), fm::Value::num(4)), fm::key("len"), fm::Value::num(16)));
      t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::move(c)));
      return true;
    });
    A->edited(true);
    settle();
    const fm::Value was = S->trackValue(fz);
    const std::string wasText = fm::json::toText(was);
#ifdef FN_WITH_ENGINE
    const files::Pcm live = render(fz, Song::Render::Post);
    check(live.frames() > 48000 && rms(live) > 1e-4, "the track sounds (" + std::to_string(rms(live)) + ")");
#endif
    run(fz, "Freeze track…");
    shot("freeze-question");
    check(app->ui().layers().size() >= 1 && !cmds::freezing(), "Freeze asks: with or without the effects");
    app->key({true, false, Key::Enter, 0});  // With effects
    const std::string fzId = S->tracks[fz].id;
    check(A->trackSign(fzId).on && A->trackSign(fzId).sign == ui::Sign::Crystal, "an ice crystal stands in its header while it is frozen");
    A->view().y0 = A->rowTop(fz);
    A->viewChanged();
    settle();
    if (A->trackSign(fzId).on) shot("freezing");
    check(wait([&] { return S->tracks[fz].frozen; }, 60), "the track is frozen");
    settle();
    check(S->tracks[fz].clips.size() == 1 && !S->tracks[fz].clips[0].midi && S->tracks[fz].fx.empty() && !cmds::freezing(), "it plays one recording, its effects are in it");
    check(!A->trackSign(fzId).on, "the crystal is gone");
    A->view().y0 = A->rowTop(fz);
    A->selectTrack(fz);
    A->viewChanged();
    shot("frozen");
#ifdef FN_WITH_ENGINE
    {
      const files::Pcm froz = render(fz, Song::Render::Post);
      const double d = diffDb(live, froz), d2 = diffDb(live, render(fz, Song::Render::Post));
      check(d < -30 && std::fabs(rms(froz) / rms(live) - 1) < 0.02, "the recording sounds like the live track (difference " + std::to_string(d) + " dB, " + std::to_string(d2) + ")");
    }
#endif
    {
      const std::string f = out + "/frozen.421";
      std::string err;
      check(S->save(f, err), "saves " + err);
      Song Q;
      check(Q.open(f, err) && Q.tracks[fz].frozen && Q.audio.count(Q.tracks[fz].clips[0].buf), "a frozen track is frozen after opening the file again");
      auto v = menu(fz);
      check(find(v, "Unfreeze track") && find(v, "Bounce to new audio track")->disabled && find(v, "Add MIDI clip here")->disabled, "its menu: Unfreeze, no notes, no bounce");
    }
    run(fz, "Unfreeze track");
    check(fm::json::toText(S->trackValue(fz)) == wasText, "Unfreeze: exactly the track it was");
    check(cmds::freezeTracks(*app, {fz}, Song::Render::Pre) && wait([&] { return S->tracks[fz].frozen; }, 60) && S->tracks[fz].fx.size() == was.get("fx").size(), "without effects: they stay live");
#ifdef FN_WITH_ENGINE
    { const double d = diffDb(live, render(fz, Song::Render::Post)); check(d < -25, "and the track still sounds the same (" + std::to_string(d) + " dB)"); }
#endif
    A->undo();
    settle();
    check(!S->tracks[fz].frozen && fm::json::toText(S->trackValue(fz)) == wasText, "undo takes the freeze back");
    {  // Freeze up to here: the first effect is in the recording, a later one stays live, and what is done to the live part stays
      S->editTracks({fz}, "test", [&](fm::Value& x) {
        std::vector<fm::Value> F;
        for (const char* q : {R"({"id":"up1","type":"filter","p":{"freq":900}})", R"({"id":"up2","type":"util","p":{"gain":-3}})"}) { fm::Value v; std::string e; fm::json::read(q, v, e); F.push_back(v); }
        x = fm::objWith(x, fm::key("fx"), fm::makeArr(std::move(F)));
      });
      A->edited(true);
      settle();
      const std::string before = fm::json::toText(S->trackValue(fz));
#ifdef FN_WITH_ENGINE
      const files::Pcm all = render(fz, Song::Render::Post);
#endif
      check(cmds::freezeUpTo(*app, fz, "up1") && wait([&] { return S->tracks[fz].frozen; }, 60) && S->tracks[fz].fx.size() == 1 && S->tracks[fz].fx[0].type == "util", "Freeze up to here: the effect after it stays live");
#ifdef FN_WITH_ENGINE
      { const double d = diffDb(all, render(fz, Song::Render::Post)); check(d < -25, "and the track sounds the same (" + std::to_string(d) + " dB)"); }
#endif
      const fm::Value froze = S->trackValue(fz);
      S->unfreezeTrack(fz);
      check(fm::json::toText(S->trackValue(fz)) == before, "Unfreeze: exactly the track it was");
      S->editTracks({fz}, "test", [&](fm::Value& x) {  // frozen again, with a new effect at the end and the live one gone
        fm::Value v; std::string e; fm::json::read(R"({"id":"up3","type":"util","p":{}})", v, e);
        x = fm::objWith(froze, fm::key("fx"), fm::makeArr({v}));
      });
      S->unfreezeTrack(fz);
      const fm::Value F = S->trackValue(fz).get("fx");
      check(F.size() == 2 && F.at(0).get("id").str() == "up1" && F.at(1).get("id").str() == "up3", "an effect added while it was frozen stays, a deleted one stays away");
      S->editTracks({fz}, "test", [&](fm::Value& x) { x = was; });
      A->edited(true);
      settle();
    }
    n = S->tracks.size();
    run(fz, "Bounce to new audio track");
    check(wait([&] { return S->tracks.size() == n + 1; }, 60), "Bounce makes a track");
    settle();
    check(S->tracks[fz].mute && S->tracks[fz + 1].kind == "audio" && S->tracks[fz + 1].name == "Lead one (bounced)" && S->tracks[fz + 1].vol == S->tracks[fz].vol && S->tracks[fz + 1].grp == S->tracks[fz].grp, "under the original, which is muted, at the same level, in the same group");
#ifdef FN_WITH_ENGINE
    { const double d = diffDb(live, render(fz + 1, Song::Render::Post)); check(d < -30, "the bounce sounds like the live track (" + std::to_string(d) + " dB)"); }
#endif
    A->undo();
    settle();

    // ---- the Master lane: four pictures, its lines, its height, measured without playing and while playing
    {
      using MM = ui::MasterMap;
      ui::ArrangeScreen* B = A;
      B->selectTrack(0);
      // the song's first 60 bars only: the lane is measured three times below
      for (int t = 0; t < (int)S->tracks.size(); ++t)
        if (!S->tracks[t].clips.empty())
          S->editTrack(t, "Short", [&](fm::Value& v) {
            std::vector<fm::Value> c;
            for (size_t i = 0; i < v.get("clips").size(); ++i) if (v.get("clips").at(i).get("start").num() + v.get("clips").at(i).get("len").num() <= 240) c.push_back(v.get("clips").at(i));
            v = fm::objWith(v, fm::key("clips"), fm::makeArr(std::move(c)));
            return true;
          });
      B->edited(true);
      auto bottom = [&] { B->view().y0 = 1e6f; B->viewChanged(); settle(); };
      bottom();
      B->master.update(*S);
      int lit = 0;
      for (int i = 0; i < B->master.cells(); ++i) lit += B->master.lufs(i) > -48;
      check(B->master.cells() > 100 && lit > B->master.cells() / 3, "the Master lane shows the song before it was played (" + std::to_string(lit) + " of " + std::to_string(B->master.cells()) + " cells)");
      auto open = [&] {
        const SkRect h = B->headers()->winRect(), r = B->headers()->masterRect(4);
        app->pointer({PointerEvent::Move, h.left() + r.centerX(), h.top() + r.centerY()});
        app->pointer({PointerEvent::Down, h.left() + r.centerX(), h.top() + r.centerY(), 0, 1, 0});
        app->pointer({PointerEvent::Up, h.left() + r.centerX(), h.top() + r.centerY(), 0, 1, 0});
        settle();
      };
      open();
      check(app->ui().layers().size() >= 1, "the Map button opens the Master lane's menu");
      shot("master-menu");
      app->ui().closeLayersAbove(nullptr);
      // the height: both edges, on the lane and on the header
      const float h0 = B->view().masterH;
      const SkRect tl = B->timeline()->winRect();
      auto drag = [&](float x, float y, float dy) {
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        app->pointer({PointerEvent::Move, x, y + dy, 0, 1, 0});
        app->pointer({PointerEvent::Up, x, y + dy, 0, 1, 0});
        settle();
      };
      drag(tl.left() + 300, tl.top() + B->masterTop() - B->view().y0 + ui::ArrangeScreen::kAddH, -60);
      check(std::fabs(B->view().masterH - h0 - 60) < 2, "dragging its upper edge up makes the Master lane taller (" + std::to_string(B->view().masterH - h0) + ")");
      check(std::fabs(app->frame().prefs.number("arrange.masterScale") - B->masterScale()) < 1e-3, "and is kept");
      bottom();
      drag(B->headers()->winRect().left() + 200, tl.top() + B->masterTop() - B->view().y0 + ui::ArrangeScreen::kAddH, 30);
      check(std::fabs(B->view().masterH - h0 - 30) < 2, "on the header too");
      drag(tl.left() + 300, tl.top() + B->masterTop() - B->view().y0 + ui::ArrangeScreen::kAddH, -50);
      bottom();
      B->drawMapNow();
      const bool answered = wait([&] { return !B->mapRendering; }, 90);
      const int got = B->master.count(MM::Measured);
      check(answered && got == B->master.cells(), "Re-analyse now measures every cell (" + std::to_string(got) + " of " + std::to_string(B->master.cells()) + ")");
      for (int v = 0; v < MM::ViewCount; ++v) {
        B->setMasterView(v, true);
        shot(std::string("master-") + MM::key(v));
      }
      B->setMasterView(MM::Loud, true);
#ifdef FN_WITH_ENGINE
      {  // the 440 Hz tone alone at beat 200: its loudness is the known one
        S->setTrackFlag(T(aid), "solo", true);
        B->edited(true);
        settle();
        wait([&] { return !B->engine().loading(); }, 20);
        B->drawMapNow();
        wait([&] { return !B->mapRendering; }, 90);
        const MM::Cell& c = B->master.cell(204 * 4);
        const double g = S->tracks[T(aid)].vol, want = -0.691 + 20 * std::log10(c.pk);  // a sine in both channels: K-weighting leaves 440 Hz alone
        check(std::fabs(B->master.lufs(204 * 4) - want) < 1.0, "a tone of known level reads right (" + std::to_string(B->master.lufs(204 * 4)) + " LUFS, expected about " + std::to_string(want) + ")");
        check(B->master.lufs(150 * 4) < -60 || S->tracks[T(aid)].clips.size() > 1, "silence reads as silence");
        S->setTrackValue(T(aid), "vol", g / 2, false);
        B->master.update(*S);
        check(std::fabs(B->master.lufs(204 * 4) - (want - 6.02)) < 1.0, "a fader pulled down lowers it at once");
        S->undo(); S->undo();
        B->edited(true);
        settle();
      }
#endif
      B->master.reset();
      B->master.update(*S);
#ifndef FN_WITH_ENGINE
      song::setSimMeters(true);  // the test clock has no levels unless asked
#endif
      B->play(200);
      check(wait([&] { return B->master.count(MM::Heard) > 8; }, 10), "playing fills it in as it is heard");
      B->stop();
      settle();
      B->master.clearHeard();
      check(B->master.count(MM::Heard) == 0, "Clear live loudness");
      B->setMasterScale(1);
      B->view().y0 = 0;
      B->viewChanged();
      settle();
    }

    // ---- the spectrum overlay
    run(T(aid), "Spectrum overlay");
    check(rest::openSpectra().size() == 1, "Spectrum overlay opens");
    if (rest::openSpectra().size() == 1) {
      rest::SpectrumOverlay* o = rest::openSpectra()[0];
      settle();
#ifdef FN_WITH_ENGINE
      wait([&] { return !A->engine().loading(); }, 20);
      A->play(200);
      const bool got = wait([&] { return o->level(0, 440) > -60; }, 8);
      wait([] { return false; }, 0.6);
      check(got && o->level(0, 440) > o->level(0, 3000) + 30 && o->level(0, 440) > o->level(0, 80) + 30, "a 440 Hz tone stands at 440 Hz (" + std::to_string(o->level(0, 440)) + ", " + std::to_string(o->level(0, 3000)) + " at 3 kHz)");
      A->stop();
#endif
      const SkRect w = o->winRect();
      auto click = [&](SkRect r, SkPoint to = {0, 0}) {
        const float x = w.left() + r.centerX(), y = w.top() + r.centerY();
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        if (to.x() || to.y()) { app->pointer({PointerEvent::Move, x + to.x(), y + to.y(), 0, 1, 0}); }
        app->pointer({PointerEvent::Up, x + to.x(), y + to.y(), 0, 1, 0});
        settle(0.05);
      };
      using O = rest::SpectrumOverlay;
      settle();
      check(!o->bare(), "it has its title bar");
      click(o->part(O::Add));
      check(app->ui().layers().size() >= 2, "+ asks what to compare with");
      app->key({true, false, Key::Down, 0});
      app->key({true, false, Key::Enter, 0});
      settle();
      check(o->src.size() == 2 && o->src[1] == "@master", "the master is compared (" + std::to_string(o->src.size()) + ")");
#ifdef FN_WITH_ENGINE
      A->play(200);
      check(wait([&] { return o->level(1, 440) > -80; }, 8), "the master's curve comes too");
      shot("spectrum");
      A->stop();
#endif
      click(o->part(O::Name, 1));
      check(o->src.size() == 1, "a click on a name takes it out");
      click(o->part(O::Peak));
      check(!o->hold, "Peak switches the peak line");
      const SkRect a = o->winRect();
      click(SkRect::MakeXYWH(a.width() / 2, 60, 2, 2), {-200, 100});
      check(std::fabs(o->winRect().left() - (a.left() - 200)) < 2 && std::fabs(o->winRect().top() - (a.top() + 100)) < 2, "drag moves it");
    }
    if (rest::openSpectra().size() == 1) {
      using O = rest::SpectrumOverlay;
      O* o = rest::openSpectra()[0];
      const SkRect w = o->winRect();
      auto click = [&](SkRect r, SkPoint d) {
        const float x = w.left() + r.centerX(), y = w.top() + r.centerY();
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        if (d.x()) app->pointer({PointerEvent::Move, x + d.x(), y + d.y(), 0, 1, 0});
        app->pointer({PointerEvent::Up, x + d.x(), y + d.y(), 0, 1, 0});
        settle(0.05);
      };
      click(o->part(O::Size), {60, 40});
      check(std::fabs(o->winRect().width() - w.width() - 60) < 2 && std::fabs(o->winRect().height() - w.height() - 40) < 2, "the corner sizes it");
      click(o->part(O::Pin), {0, 0});
      check(o->pinned && o->bare() && app->frame().prefs.get("spectrum.pinned").a.size() == 1, "pinned: only the curve, and kept for the next start");
      const std::string src = o->src[0];
      S->deleteTrack(S->trackIndex(src));
      A->edited(true);
      settle();
      check(rest::openSpectra().empty(), "it closes when its track is deleted");
    }
  }
  std::printf("%s: %d failed\n", gFails ? "FAILED" : "ok", gFails);
  return gFails ? 1 : 0;
}
