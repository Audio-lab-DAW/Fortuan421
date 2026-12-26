// What the user sees of the search by sound: the Samples tab, the Sample browser window and the switch, in the whole app with
// StandIn for the model. Part of sound_search_test.cpp, included after its helpers. Pictures go to <out>/views.
#pragma once
#include "arrange/arrange.h"
#include "core/safe_text.h"
#include "devices/browser.h"
#include "devices/dock.h"
#include "frame/settings.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"

namespace {
struct ViewApp {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  long frames = 0;
  static constexpr int W = 1280, H = 860;
  ViewApp(const fs::path& root, const std::string& theme) : out((root / "views").string()) {
    host.dir = (root / "views-state").string();
    fs::remove_all(host.dir);
    fs::create_directories(host.dir);
    fs::create_directories(out);
    app = std::make_unique<AppCore>(host, 0, false);
    if (!theme.empty()) app->frame().prefs.set("look.theme", frame::Json(theme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    song::Song s;
    fm::Value v;
    std::string err;
    const bool read = fm::json::read(R"({"bpm":120,"master":0.8,"mfx":[],"tracks":[
      {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[]},
      {"id":"tb","name":"Drums","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"clips":[],"fx":[]}]})", v, err);
    s.openValue(v, "");
    const std::string p = host.dir + "/views.421";
    check(read && s.save(p, err) && app->openSong(p), "the app opens a song " + err);
    app->showArrangement(true);
    settle(0.4);
  }
  bool frame() {
    now += 1 / 60.0;
    app->engineReady();
    if (!app->needsFrame(now)) return false;
    ++frames;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
    return true;
  }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  bool till(const std::function<bool()>& done) { return waitFor([&] { frame(); return done(); }, 20); }
  void png(const std::string& n, SkRect r = SkRect::MakeWH(W, H)) {
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    SkPixmap all, part;
    const SkIRect at = SkRect::MakeLTRB(r.left() * 2, r.top() * 2, r.right() * 2, r.bottom() * 2).roundOut();
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&all) && all.extractSubset(&part, at)) SkPngEncoder::Encode(&f, part, {});
  }
  static ui::View* in(ui::View* v, const std::string& label) {
    if (v->hidden()) return nullptr;
    if (v->describe() == label) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), label)) return r;
    return nullptr;
  }
  ui::View* find(const std::string& label) {  // the newest layer first, then the window
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = in(L[i], label)) return r;
    return in(app->ui().root(), label);
  }
  void click(SkPoint p, int button = 0, int times = 1) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= times; ++k) {
      app->pointer({PointerEvent::Down, p.x(), p.y(), button, k, 0});
      app->pointer({PointerEvent::Up, p.x(), p.y(), button, k, 0});
    }
    settle(0.2);
  }
  bool press(const std::string& label, int button = 0, int times = 1) {
    ui::View* v = find(label);
    if (!v) { std::printf("     no \"%s\" in sight\n", label.c_str()); return false; }
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()}, button, times);
    return true;
  }
  void key(Key k) { KeyEvent e; e.key = k; e.down = true; app->key(e); settle(0.1); }
  void type(const std::string& s) { TextEvent e; e.utf8 = s; app->text(e); }
  dev::BrowserDrawer* B() { return app->devicesDock()->browser(); }
};
std::string shown(SampleBrowser* b) {  // "names | sounds"
  std::string s;
  const auto p = b->shownPaths();
  for (size_t i = 0; i <= p.size(); ++i) {
    if (i == b->byName()) s += (i ? " |" : "|");
    if (i < p.size()) s += (s.empty() ? "" : " ") + U8(fs::path(std::u8string(p[i].begin(), p[i].end())).stem());
  }
  return s;
}

void viewChecks(const fs::path& root, const std::string& theme) {
  const fs::path dir = root / "view-sounds" / "Field";
  fs::create_directories(dir);
  gSounds.clear();
  auto put = [&](const std::string& n, double like, double len, double hz) {  // like: how much it sounds like a car
    gSounds[n] = {axis(1, like, 9, std::sqrt(1 - like * like)), 0.1f};
    std::vector<float> x((size_t)(44100 * len));
    for (size_t i = 0; i < x.size(); ++i) {
      const double t = (double)i / 44100, beat = std::fmod(t * (2 + hz / 200), 1.0);
      x[i] = (float)(0.6 * std::exp(-beat * (1 + hz / 150)) * std::sin(6.283185307 * hz * t * (1 + 0.2 * std::sin(3 * t))));
    }
    writeWav((dir / (n + ".wav")).string(), x, {}, 44100);
  };
  put("Car door slam", 0.7, 0.4, 90);
  put("Race car pass", 0.9, 2.5, 240);
  put("Oscar voice 03", 0.1, 1.2, 310);  // "car" is in the name only
  put("Street 04", 0.88, 3, 130);
  put("Honk short", 0.85, 0.5, 420);
  put("Engine idle", 0.8, 2, 70);
  put("Field rec 0117", 0.76, 4, 180);
  put("Kick deep", 0.2, 0.3, 60);
  put("Rim", 0.15, 0.1, 800);
  put("Rain on tin", 0.1, 3, 900);
  const std::string byName = "Car door slam Oscar voice 03 Race car pass", both = byName + " | Street 04 Honk short Engine idle Field rec 0117";

  testSoundModel = []() -> std::shared_ptr<SoundModel> { return std::make_shared<StandIn>(); };
  StandIn::missing = 0;
  StandIn::asleep = true;
  StandIn::most = 0;  // the test says when something is heard
  {
    ViewApp a(root, theme);
    SamplesFeature* F = a.app->samples();
    SoundSearch& s = F->sound;
    F->lib.addFolder(dir.string());
    check(waitFor([&] { return F->lib.todo() == 0; }), "the app looks through ten sounds");
    StandIn::missing = 181;
    a.app->showBrowserTab(dev::BrowserDrawer::Samples);
    a.settle(0.5);
    auto* P = static_cast<SampleBrowser*>(a.find("samples"));
    check(P && a.B()->samplesMode(), "the Samples tab is open");
    if (!P) return;
    auto panel = [&] { return a.B()->winRect(); };
    auto type = [&](const std::string& t) { a.app->ui().focus(P->searchField()); P->searchField()->selectAll(); a.type(t); a.settle(0.2); };
    // ---- off
    type("car");
    check(shown(P) == byName + " |" && a.find("Search by sound") && P->soundLine().empty(), "off: names only, and the button Search by sound: " + shown(P));
    a.png("1-off.png", panel());
    a.press("Search by sound");
    check(a.find("Search samples by sound?") && a.find("Get") && a.find("Not now") && !s.on(), "the button asks first");
    check(a.find("Type car and find what sounds like one, whatever its name. Downloads 181 MB once, then works on this computer."), "it says what there is to download");
    a.png("2-question.png");
    a.press("Not now");
    check(!s.on() && !a.find("Get") && a.find("Search by sound"), "Not now: nothing happens");
    a.press("Search by sound");
    a.key(Key::Escape);
    check(!s.on() && !a.find("Get"), "neither does Escape");
    a.press("Search by sound");
    a.press("Get");
    // ---- downloading
    check(s.on() && s.state() == State::Downloading && a.app->frame().prefs.flag(kSoundSearchPref), "Get: it downloads, and the setting is on");
    StandIn::part = 0.42;
    check(a.till([&] { return a.find("Getting sound search 42 %") != nullptr; }) && !a.find("Search by sound"), "the foot says how far it is: " + P->soundLine());
    a.png("3-downloading.png", panel());
    StandIn::part = 1;
    check(a.till([&] { return P->soundLine() == "Listening\xE2\x80\xA6"; }), "then it gets ready: " + P->soundLine());
    StandIn::asleep = false;
    check(a.till([&] { return s.state() == State::Ready; }), "it is ready");
    // ---- the samples are heard
    check(a.till([&] { return a.find("Listening 0 of 10") != nullptr; }), "nothing is heard yet: " + P->soundLine());
    StandIn::most = 4;
    check(a.till([&] { return a.find("Listening 4 of 10") != nullptr; }), "the foot counts along: " + P->soundLine());
    a.png("4-listening.png", panel());
    check(P->searchField()->describe() == "Search name or sound\xE2\x80\xA6", "the field says that it finds sounds");
    StandIn::most = 1 << 30;
    check(a.till([&] { return P->soundLine().empty(); }), "the rest is heard");
    a.settle(1.2);
    check(P->soundLine().empty() && !a.find("Search by sound"), "all are heard: the foot is quiet");
    // ---- names, the line, sounds
    check(a.till([&] { return shown(P) == both; }), "the typed words show both parts: " + shown(P));
    ui::View* line = a.find("Sounds like \"car\"");
    const auto top = [&](const char* n) { ui::View* v = a.find(std::string("sample ") + n); return v ? v->winRect().top() : -1.f; };
    check(line && line->winRect().top() > top("Race car pass") && line->winRect().bottom() <= top("Street 04") + 1, "one line stands between them");
    a.png("5-both.png", panel());
    a.png("6-app.png");
    // the names do not move when the sounds come
    StandIn::slow = true;
    type("race");
    check(shown(P) == "Race car pass | Street 04 Honk short Engine idle Field rec 0117", "while the next words are read the sounds before stay: " + shown(P));
    const float was = top("Race car pass");
    StandIn::slow = false;
    check(a.till([&] { return a.find("Sounds like \"race\"") && !a.find("Sounds like \"car\""); }) && top("Race car pass") == was, "then theirs come, and the name stays where it was: " + shown(P));
    type("zzz");
    check(a.till([&] { return !s.search({.text = "zzz", .song = {}}).waiting; }), "words in no name");
    type("car");
    check(a.till([&] { return shown(P) == both; }), "back to car");
    // ---- a click on the line picks nothing, the arrows step over it
    P->select("");
    if ((line = a.find("Sounds like \"car\""))) { const SkRect r = line->winRect(); a.click({r.left() + 40, r.centerY()}); }
    check(P->selection().empty(), "a click on the line picks nothing");
    a.press("sample Race car pass");
    a.app->ui().focus(P);
    a.key(Key::Down);
    check(P->selection().find("Street 04") != std::string::npos && P->lastMessage.find("Preview Street 04") == 0, "Down goes from the last name to the first sound and plays it: " + P->lastMessage);
    a.png("7-picked.png", panel());
    ui::View *last = a.find("To Sampler"), *foot = a.find("7 shown \xC2\xB7 10 samples");
    check(last && foot && last->winRect().bottom() <= foot->winRect().top() + 1, "the buttons of the picked sample stand over the foot, not on it");
    a.key(Key::Up);
    check(P->selection().find("Race car pass") != std::string::npos, "and Up goes back");
    // ---- a row found by sound is a row like any other
    P->lastMessage.clear();
    a.press("sample Honk short", 0, 2);
    check(P->lastMessage.find("Preview Honk short") == 0, "a double-click plays it: " + P->lastMessage);
    a.settle(0.8);
    a.press("sample Honk short", 1);
    check(a.find("Find similar") && a.find("Add to favourites"), "a right-click opens its menu");
    a.png("8-menu.png");
    a.press("Add to favourites");
    a.settle(0.3);
    Sample honk;
    check(sampleNamed(F->lib, "Honk short", &honk) && honk.fav && shown(P) == both, "a star from it, and the list stays: " + shown(P));
    P->setFavOnly(true);
    a.settle();
    check(shown(P) == "| Honk short", "favourites only holds for the sounds too: " + shown(P));
    P->setFavOnly(false);
    P->showSimilar(honk.path);
    a.settle();
    check(P->similarMode() && !a.find("Sounds like \"car\""), "Find similar from it");
    P->clearSimilar();
    a.settle();
    {  // onto a track, while more samples are heard
      const SkRect r = a.find("sample Honk short")->winRect();
      auto* A = a.app->arrangement();
      const size_t tracks = A->song()->tracks.size();
      size_t clips = 0;
      for (auto& t : A->song()->tracks) clips += t.clips.size();
      const SkRect head = A->headers()->winRect();
      const SkPoint to{head.right() + 200, head.top() + 90};
      a.app->pointer({PointerEvent::Move, r.left() + 110, r.centerY()});
      a.app->pointer({PointerEvent::Down, r.left() + 110, r.centerY(), 0, 1, 0});
      F->lib.touch();
      a.settle(0.3);
      for (int k = 1; k <= 8; ++k) {
        a.app->pointer({PointerEvent::Move, r.left() + 110 + (to.x() - r.left() - 110) * k / 8, r.centerY() + (to.y() - r.centerY()) * k / 8, 0, 0, 0});
        a.frame();
      }
      a.settle(0.3);
      a.png("9-drag.png");
      a.app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, 0});
      a.settle(0.4);
      size_t after = 0;
      bool named = false;
      for (auto& t : A->song()->tracks) { after += t.clips.size(); for (auto& c : t.clips) named = named || c.name.find("Honk short") == 0; }
      check(after == clips + 1 && named, "it is dragged onto a track, although the list changed meanwhile (" + std::to_string(tracks) + " to " + std::to_string(A->song()->tracks.size()) + " tracks)");
    }
    // ---- the other views, a long text, letters of several bytes
    a.app->devicesDock()->setBrowserAt(dev::BrowserAt::Window);
    a.settle(0.5);
    a.png("10-wide.png");
    a.press("Pictures");
    a.settle();
    check(P->cards()->sections().size() == 2 && P->cards()->sections()[1].name == "Sounds like \"car\"" && P->cards()->sections()[1].items.size() == 4, "Pictures: the sounds are a group of their own");
    a.png("11-pictures.png");
    a.press("Columns");
    a.settle();
    P->columns()->open(0, 0);
    a.settle();
    a.png("12-columns.png");
    check(P->columns()->levels() == 2 && P->columns()->nodes(1).size() == 7 && P->columns()->nodes(1)[3].sub == "by sound" && P->columns()->nodes(1)[0].sub.empty(), "Columns: what was found by its sound says so");
    a.press("List");
    std::string longWords = "x";
    for (int i = 0; i < 40; ++i) longWords += "\xC3\xBC\xE7\x8A\xAC";
    StandIn::asCar = true;
    type(longWords);
    check(a.till([&] { return P->shownPaths().size() > 3; }), "a long text of large letters finds by sound too");
    ui::View* head = nullptr;
    std::function<void(ui::View*)> go = [&](ui::View* v) { if (v->describe().rfind("Sounds like", 0) == 0) head = v; for (auto& k : v->children()) go(k.get()); };
    go(P);
    check(head && utf8::valid(head->describe()) && head->describe().size() < 60 && head->describe().back() == '"', "the line shortens it in whole letters: " + (head ? head->describe() : ""));
    a.settle();
    a.png("13-long.png");
    StandIn::asCar = false;
    a.app->devicesDock()->setBrowserAt(dev::BrowserAt::Left);
    type("car");
    a.settle(0.4);
    // ---- nothing runs when nothing happens; closed, it does not look
    a.app->ui().focus(nullptr);
    a.settle(3);
    long f0 = a.frames;
    a.settle(1);
    check(a.frames - f0 <= 2, "all heard: the window stands still (" + std::to_string(a.frames - f0) + " frames in a second)");
    StandIn::most = 0;
    put("Rim two", 0.15, 0.1, 700);
    F->lib.rescan();
    check(waitFor([&] { return F->lib.todo() == 0; }), "it gets its fingerprint");
    a.settle(1);
    check(P->soundLine() == "Listening 10 of 11", "a new sample waits: " + P->soundLine());
    a.app->showBrowserTab(dev::BrowserDrawer::Samples);  // closes it
    a.settle(3);
    f0 = a.frames;
    a.settle(1);
    check(a.frames - f0 <= 2, "the Browser is closed: nobody looks how far it is (" + std::to_string(a.frames - f0) + " frames in a second)");
    StandIn::most = 1 << 30;
    check(waitFor([&] { return s.progress().done == 11; }), "it is heard meanwhile");
    a.app->showBrowserTab(dev::BrowserDrawer::Samples);
    a.settle(1);
    check(P->soundLine().empty() && !a.find("Listening 10 of 11"), "opened again it knows");
    // ---- it fails
    StandIn::fails = true;
    type("something new");
    check(a.till([&] { return a.find("Sound search failed") && a.find("Try again"); }), "a failure is said, with Try again");
    check(a.find("Sound search failed") && a.find("Sound search failed")->parent()->tip == "it does not work", "why is in its tip");
    a.png("14-failed.png", panel());
    StandIn::fails = false;
    a.press("Try again");
    check(a.till([&] { return s.state() == State::Ready && !a.find("Try again"); }), "Try again: it is ready");
    // ---- the big window, closed while the words are read
    type("car");
    SampleBrowser* big = nullptr;
    const size_t watchers = s.observers();
    ui::View* layer = F->openBrowser(&big);
    a.settle(0.4);
    a.app->ui().focus(big->searchField());
    a.type("car");
    a.settle(0.4);
    check(shown(big) == both, "the Sample browser window finds them too: " + shown(big));
    a.png("15-window.png");
    check(s.observers() == watchers + 1, "it listens for the answer");
    StandIn::slow = true;
    big->setQuery("a new word");
    a.settle(0.1);
    a.app->ui().closeLayer(layer);
    a.settle(0.4);
    check(s.observers() == watchers, "closed, it does not any more");
    StandIn::slow = false;
    check(a.till([&] { return !s.busy(); }), "the answer comes to nobody, and nothing breaks");
    // ---- the setting
    const auto notes = frame::settingNotes();
    check(notes.count(kSoundSearchPref) && notes.at(kSoundSearchPref)() == "Finds samples that sound like what you type", "the setting's note, once it is downloaded");
    StandIn::missing = 181;
    check(notes.at(kSoundSearchPref)() == "Finds samples that sound like what you type. Downloads 181 MB once", "and before: " + notes.at(kSoundSearchPref)());
    a.app->frame().prefs.set(kSoundSearchPref, frame::Json(false));
    a.settle(0.5);
    check(!s.on() && a.find("Search by sound") && shown(P) == byName + " |", "switched off in Settings: names only, the button is back: " + shown(P));
    StandIn::missing = 0;
    a.press("Search by sound");
    check(s.on() && !a.find("Get"), "everything is there already: it starts without a question");
    a.till([&] { return s.state() == State::Ready; });
    StandIn::slow = true;
    type("the last words");  // the app goes while they are read
    StandIn::slow = false;
  }
  check(true, "the app closes while words are read");
  testSoundModel = nullptr;
}
}  // namespace
