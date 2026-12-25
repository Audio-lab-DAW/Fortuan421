#include "frame/updater.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "arrange/fortuan_logo.h"
#include "core/ui/live_sign.h"
#include "core/ui/materials.h"
#include "frame/store.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "core/ui/win_tab.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

static const char* const kDownloadPage = "https://github.com/Audio-lab-DAW/Fortuan421/releases/latest";

int compareVersions(const std::string& a, const std::string& b) {
  auto parts = [](const std::string& s) {
    std::vector<int> v;
    std::string cur;
    for (char c : s + ".") {
      if (c == '.') { v.push_back(cur.empty() ? 0 : std::atoi(cur.c_str())); cur.clear(); }
      else if (c >= '0' && c <= '9') cur += c;
    }
    return v;
  };
  auto x = parts(a), y = parts(b);
  for (size_t i = 0; i < std::max({x.size(), y.size(), (size_t)3}); ++i) {
    int d = (i < x.size() ? x[i] : 0) - (i < y.size() ? y[i] : 0);
    if (d) return d > 0 ? 1 : -1;
  }
  return 0;
}

// ---- SHA-256 (FIPS 180-4)
namespace {
struct Sha {
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  uint8_t buf[64];
  size_t n = 0;
  uint64_t total = 0;
  static uint32_t rr(uint32_t x, int k) { return (x >> k) | (x << (32 - k)); }
  void block(const uint8_t* p) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; ++i) {
      uint32_t s0 = rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      uint32_t t1 = hh + (rr(e, 6) ^ rr(e, 11) ^ rr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
      uint32_t t2 = (rr(a, 2) ^ rr(a, 13) ^ rr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  void add(const uint8_t* p, size_t len) {
    total += len;
    while (len) {
      size_t k = std::min(len, 64 - n);
      std::copy(p, p + k, buf + n);
      n += k; p += k; len -= k;
      if (n == 64) { block(buf); n = 0; }
    }
  }
  std::string done() {
    uint64_t bits = total * 8;
    uint8_t pad = 0x80;
    add(&pad, 1);
    uint8_t z = 0;
    while (n != 56) add(&z, 1);
    uint8_t l[8];
    for (int i = 0; i < 8; ++i) l[i] = uint8_t(bits >> (56 - 8 * i));
    add(l, 8);
    char out[65];
    for (int i = 0; i < 8; ++i) std::snprintf(out + i * 8, 9, "%08x", h[i]);
    return out;
  }
};
}  // namespace

std::string sha256Hex(const std::string& s) {
  Sha h;
  h.add((const uint8_t*)s.data(), s.size());
  return h.done();
}

bool sha256File(const std::string& path, std::string* hex) {
  std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
  if (!f) return false;
  Sha h;
  std::vector<char> b(1 << 16);
  while (f) {
    f.read(b.data(), b.size());
    h.add((const uint8_t*)b.data(), (size_t)f.gcount());
  }
  *hex = h.done();
  return true;
}

// ---- manifest

Manifest Manifest::parse(const Json& j, const std::string& platform) {
  Manifest m;
  if (j.type != Json::Obj) return m;
  const Json* src = &j;
  const char* alt = platform == "win-x64" ? "win" : platform == "mac-x64" ? "macx64" : nullptr;
  if (alt) {  // an Intel Mac or Windows app reads only its own block, never the Apple Silicon zip
    src = j.find(alt);
    if (!src || src->type != Json::Obj) return m;
  }
  m.version = j.get("version");
  m.notes = j.get("notes");
  m.date = j.get("date");
  m.build = (int)j.getNum("build");
  m.url = src->get("url", j.get("url"));
  m.sha256 = src->get("sha256", j.get("sha256"));
  m.size = src->getNum("size", j.getNum("size"));
  bool hex = m.sha256.size() == 64;
  for (char c : m.sha256) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) hex = false;
  m.valid = !m.version.empty() && !m.url.empty() && hex && m.size > 0;  // an incomplete manifest = "still being published"
  return m;
}

// ---- updater

Updater::Updater(std::string cur, std::string plat, std::string dir, UpdateIO io)
    : fCur(std::move(cur)), fPlat(std::move(plat)), fDir(std::move(dir)), fIO(std::move(io)) {}

const char* Updater::stateName(State s) {
  static const char* n[] = {"idle", "checking", "up to date", "update available", "downloading", "preparing", "ready to install", "failed"};
  return n[s];
}

bool Updater::newer(const Manifest& m) const {
  const int d = compareVersions(m.version, fCur);
  return d > 0 || (d == 0 && fBuild > 0 && m.build > fBuild);  // the same version built again
}

void Updater::check(bool quiet) {
  if (fState == Checking) { fQuiet = fQuiet && quiet; return; }
  if (fState == Downloading || fState == Preparing || fState == Ready) return;
  fError.clear();
  fBack = false;
  fQuiet = quiet;
  if (!fIO.fetch || fFeeds.empty()) { if (!quiet) fail("No update feed is set"); return; }
  set(Checking);
  tryFeed(0);
}

void Updater::tryFeed(size_t i) {
  if (i >= fFeeds.size()) {
    if (fQuiet) set(Idle);
    else fail("Could not reach the update page. Are you online?");
    return;
  }
  fIO.fetch(fFeeds[i], [this, i](bool ok, std::string body) {
    bool parsed = false;
    Json j = ok ? Json::parse(body, &parsed) : Json();
    if (!ok || !parsed) { tryFeed(i + 1); return; }  // the next of the repo's names
    fMan = Manifest::parse(j, fPlat);
    if (!fMan.valid || fMan.url.rfind(fOrigin, 0) != 0) { fError = "The new version is still being published"; set(UpToDate); return; }
    fTop = fMan;
    lastCheck = (double)std::time(nullptr);
    if (onChecked) onChecked();
    const bool found = newer(fMan);
    fNewest = found ? fMan.label() : "";
    set(found ? Available : UpToDate);
    if (found && fQuiet && onFound) onFound();
  });
}

void Updater::download() {
  if (fState == Available) start();
}

void Updater::measure() {
  if (fMeasured || !fIO.appSize) return;
  fMeasured = true;
  auto work = [this, size = fIO.appSize]() -> std::function<void()> {
    const double b = size();
    return [this, b] { fAppSize = b; if (onChange) onChange(); };
  };
  if (fIO.background) fIO.background(work);
  else work()();
}

void Updater::findOlder() {
  if (fOlderState == Asking) return;
  fOlder.clear();
  if (!fIO.fetch || fOlderFeed.empty()) { fOlderState = NoAnswer; if (onChange) onChange(); return; }
  fOlderState = Asking;
  if (onChange) onChange();
  fIO.fetch(fOlderFeed, [this](bool ok, std::string body) {
    bool parsed = false;
    Json j = ok ? Json::parse(body, &parsed) : Json();
    const Json* v = parsed && j.type == Json::Obj ? j.find("versions") : nullptr;
    fOlderState = v && v->type == Json::Arr ? Listed : NoAnswer;
    if (fOlderState == Listed)
      for (auto& e : v->a) {
        Manifest m = Manifest::parse(e, fPlat);
        if (m.valid && m.url.rfind(fOrigin, 0) == 0 && compareVersions(m.version, fCur) < 0) fOlder.push_back(std::move(m));
      }
    std::stable_sort(fOlder.begin(), fOlder.end(), [](const Manifest& a, const Manifest& b) { return compareVersions(a.version, b.version) > 0; });
    if (onChange) onChange();
  });
}

void Updater::revert(const Manifest& m) {
  if (fState == Checking || fState == Downloading || fState == Preparing || !m.valid) return;
  fMan = Manifest(m);
  fBack = true;
  fError.clear();
  start();
}

void Updater::cancelRevert() {
  if (!fBack || fState != Ready) return;
  fBack = fArmed = false;
  fError.clear();
  set(Idle);
}

void Updater::disarm() {
  if (fArmed && fBack && onRevert) onRevert("");
  fArmed = false;
}

void Updater::start() {
  if (!fIO.download || !whyNot().empty()) return;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::u8path(fDir + "/updates"), ec);
  const size_t dot = fMan.url.find_last_of('.');
  std::string ext = dot == std::string::npos ? "" : fMan.url.substr(dot);
  if (ext.size() > 6) ext.clear();
  fFile = fDir + "/updates/Fortuan-Native-" + fMan.version + ext;
  fShare = 0;
  set(Downloading);
  fIO.download(fMan.url, fFile,
               [this](double share) {
                 if (fState != Downloading) return;
                 fShare = std::clamp(share, 0.0, 1.0);
                 if (onChange) onChange();
               },
               [this](bool ok, std::string err) {
                 if (!ok) { fail("The download did not finish" + (err.empty() ? "." : ": " + err)); return; }
                 set(Preparing);
                 verify();
               });
}

// size and checksum, then unpacking and the trial start: all on the worker
void Updater::verify() {
  auto work = [this, file = fFile, man = fMan, prepare = fIO.prepare]() -> std::function<void()> {
    std::error_code ec;
    const auto p = std::filesystem::u8path(file);
    std::string hex, why, payload;
    if ((double)std::filesystem::file_size(p, ec) != man.size || ec) why = "The downloaded file has the wrong size, so it was not used.";
    else if (!sha256File(file, &hex) || hex != man.sha256) why = "The downloaded file did not pass the check, so it was not used.";
    else if (prepare && !prepare(file, man, &payload, &why) && why.empty()) why = "The update could not be unpacked.";
    if (!why.empty() || prepare) std::filesystem::remove(p, ec);  // refused, or unpacked: the zip is not needed any more
    return [this, why, payload] {
      if (!why.empty()) { fail(why); return; }
      fPayload = payload;
      set(Ready);
      if (onReady) onReady();
    };
  };
  if (fIO.background) fIO.background(work);
  else work()();
}

void Updater::installNow() {
  if (fState != Ready) return;
  if (fIO.notNow) {
    fError = fIO.notNow();
    if (!fError.empty()) { if (onChange) onChange(); return; }
  }
  if (fIO.beforeInstall) fIO.beforeInstall();
  fArmed = true;
  if (fBack && onRevert) onRevert(!fNewest.empty() ? fNewest : fCur + (fBuild ? " (build " + std::to_string(fBuild) + ")" : ""));
  if (fIO.quit) fIO.quit();
  else closing();
}

void Updater::closing() {
  if (!fArmed) return;
  fArmed = false;
  if (fIO.install) fIO.install(fPayload, fMan.label());
}

std::vector<std::string> Updater::newSince() const {
  std::vector<std::string> r;
  std::istringstream is(fMan.notes);
  for (std::string l; std::getline(is, l);) {
    size_t i = l.find_first_not_of('v');
    std::string rest = l.substr(i == std::string::npos ? 0 : i);
    std::string ver = rest.substr(0, rest.find_first_of(" :"));
    if (!ver.empty() && ver[0] >= '0' && ver[0] <= '9' && compareVersions(ver, fCur) > 0) r.push_back(l);
  }
  return r;
}

// ---- window

namespace {
// a line of the notes without its end, cut between words
std::string shortLine(const std::string& l, size_t n = 90) {
  if (l.size() <= n) return l;
  size_t k = l.rfind(' ', n);
  if (k == std::string::npos) for (k = n; k > 0 && ((unsigned char)l[k] & 0xC0) == 0x80;) --k;
  return l.substr(0, k) + "…";
}

// "v1.829 The devices panel…" without its number
std::string bareLine(const std::string& l) {
  const size_t k = l.find(' ');
  return l.size() > 1 && l[0] == 'v' && l[1] >= '0' && l[1] <= '9' && k != std::string::npos ? l.substr(k + 1) : l;
}

// a note as a short point: its first sentence, or as many whole parts of it as fit
std::string pointOf(const std::string& l, size_t n = 76) {
  std::string t = bareLine(l);
  size_t end = std::string::npos;
  for (const char* stop : {". ", ": ", "; "}) end = std::min(end, t.find(stop));
  if (end != std::string::npos) t.resize(end);
  while (!t.empty() && t.back() == '.') t.pop_back();
  if (t.size() <= n) return t;
  const size_t k = t.rfind(", ", n);
  return k != std::string::npos && k > 24 ? t.substr(0, k) : shortLine(t, n);
}

class ShareBar : public View {  // how much of the download is there; repaints only when the number changes
 public:
  ShareBar() { height(6); }
  void setShare(double s) { if (s != fS) { fS = s; invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect r = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.line);
    c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(3), ui::ctlCorner(3)), p);
    r.fRight = r.fLeft + r.width() * (float)fS;
    p.setColor(x.th.accent);
    if (r.width() > 1) c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(3), ui::ctlCorner(3)), p);
  }

 private:
  double fS = 0;
};

// "2026-12-22" as "22 Dec 2026"
std::string dayText(const std::string& d) {
  static const char* const mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int y = 0, m = 0, n = 0;
  if (std::sscanf(d.c_str(), "%4d-%2d-%2d", &y, &m, &n) != 3 || m < 1 || m > 12) return "";
  return std::to_string(n) + " " + mon[m - 1] + " " + std::to_string(y);
}

std::string megabytes(double b) { return std::to_string((long long)(b / 1e6 + 0.5)) + " MB"; }

// "Today 14:05", "Yesterday 09:10", "20 Dec 2026"
std::string checkedText(double t) {
  if (t <= 0) return "Never";
  auto day = [](std::time_t s) { std::tm m = *std::localtime(&s); return m; };
  const std::time_t now = std::time(nullptr);
  const std::tm a = day((std::time_t)t), b = day(now), y = day(now - 86400);
  auto same = [](const std::tm& p, const std::tm& q) { return p.tm_year == q.tm_year && p.tm_yday == q.tm_yday; };
  char s[40];
  if (same(a, b) || same(a, y)) std::snprintf(s, sizeof s, "%s %02d:%02d", same(a, b) ? "Today" : "Yesterday", a.tm_hour, a.tm_min);
  else {
    std::snprintf(s, sizeof s, "%04d-%02d-%02d", a.tm_year + 1900, a.tm_mon + 1, a.tm_mday);
    return dayText(s);
  }
  return s;
}

class LogoView : public View {
 public:
  LogoView() { width(52).height(52); shrink(0); }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override { drawFortuanLogo(c, bounds(), logoLook(x.th.flat ? x.th.panel : x.th.panel2, true)); }
};

// a sunk-in box with a name and a value; its walls catch the light of the lit button near it
class FactBox : public View {
 public:
  FactBox(const std::string& name) {
    padding(9, 12).gap(3);
    grow().shrink(1);
    width(0);
    add<Label>(name, 1, Label::Mut)->oneLine();
    fV = add<Label>("", 3, Label::Ink, 600);
    fV->oneLine();
    fS = add<Label>("", 1, Label::Mut);
    fS->oneLine();
  }
  void set(const std::string& v, const std::string& s, bool lit = false) {
    if (v != fV->text()) fV->setText(v);
    if (s != fS->text()) fS->setText(s);
    fV->setRole(lit ? Label::Accent : Label::Ink);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    Lit lit(this, c, x);
    lit.ready();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::cardCorner(7), ui::cardCorner(7)), p);
    lit.screen(bounds(), ui::ctlCorner(7));
  }

 private:
  Label *fV, *fS;
};

// a line of the version menu: number, day, and the first thing that was new in it
class VersionRow : public View {
 public:
  VersionRow(const Manifest& m, std::function<void(int clicks)> click) : fClick(std::move(click)) {
    cursor = Cursor::Point;
    row().alignItems(1).gap(12).padding(0, 10);
    height(kHeight).shrink(0);
    fV = add<Label>(m.version, 3, Label::Ink, 600);
    fV->width(46).shrink(0);
    fV->oneLine();
    fD = add<Label>(dayText(m.date), 1, Label::Mut);
    fD->width(74).shrink(0);
    fD->oneLine();
    fW = add<Label>(pointOf(m.notes.substr(0, m.notes.find('\n'))), 2, Label::Lab);
    fW->grow().shrink(1);
    fW->width(0);
    fW->oneLine();
  }
  static constexpr float kHeight = 28;
  void setPicked(bool on) {
    if (on == fOn) return;
    fOn = on;
    fD->setRole(on ? Label::Ink : Label::Mut);  // grey is hard to read on the blue line
    fW->setRole(on ? Label::Ink : Label::Lab);
    invalidate();
  }
  bool picked() const { return fOn; }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fOn && !hovered()) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fOn ? x.th.accentFill : ui::faceBody(withAlpha(x.th.accentFill, 0.4f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(x.th.radius), ui::ctlCorner(x.th.radius)), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && e.button == 0) { fClick(e.clicks); return true; }
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return "version " + fV->text(); }

 private:
  std::function<void(int)> fClick;
  Label *fV, *fD, *fW;
  bool fOn = false;
};

class UpdateView : public Box {
 public:
  UpdateView(Updater& u, bool older) : Box(Box::Panel2, 8, true), fU(u) {
    width(520).padding(18).gap(12);
    outset = 14;
    addFloatPill(this, "Updates", [this] { later(); });
    View* top = add<View>();
    top->row().gap(12).alignItems(1);
    View* words = top->add<View>();
    words->grow().shrink(1).gap(5);
    words->width(0);
    fTitle = words->add<Label>("", 4, Label::Ink, 600);
    fBody = words->add<Label>("", 2, Label::Lab);
    fBody->lines(6);
    top->add<LogoView>();
    fFacts = add<View>();
    fFacts->row().gap(8);
    fInstalled = fFacts->add<FactBox>("Installed");
    fNewest = fFacts->add<FactBox>("Newest");
    View* apart = fFacts->add<View>();  // the time stands on its own
    apart->width(8);
    fChecked = fFacts->add<FactBox>("Last checked");
    fPoints = add<View>();
    fPoints->gap(5);
    View* way = add<View>();
    way->row().alignItems(1).gap(10);
    fDish = way->add<ui::SignView>(ui::Sign::Dish, 28);
    fDish->setHidden(true);
    fBar = way->add<ShareBar>();
    fBar->grow();
    fSizes = add<Label>("", 1, Label::Mut);
    fScroll = add<ScrollView>();
    fScroll->height(VersionRow::kHeight * 8);
    YGNodeStyleSetPadding(fScroll->content()->node(), YGEdgeRight, 12);  // the scroll bar stands beside the rows
    fPicked = add<View>();
    fPicked->gap(5);
    fPicked->height(98);  // always the same, so the list stays under the pointer when another line is picked
    View* row = add<View>();
    row->row().gap(8).justify(2);
    fOlder = row->add<Button>("Revert to older version…", [this] { showOlder(true); });
    row->add<View>()->grow();
    fLater = row->add<Button>("Later", [this] { later(); });
    fGo = row->add<Button>("Update now", [this] { act(); });
    fGo->setOn(true);
    fU.view = this;
    fU.onChange = [this] { refresh(); };
    fU.measure();
    if (older) showOlder(true, true);
    else refresh();
  }
  ~UpdateView() override { if (fU.view == this) { fU.view = nullptr; fU.onChange = nullptr; } }
  std::string describe() const override { return "updates"; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { later(); return true; }
    if (fList) {
      if (e.key == Key::Up || e.key == Key::Down) pick(fPick + (e.key == Key::Down ? 1 : -1));
      else if (e.key == Key::Enter) act();
      return e.key != Key::Tab;
    }
    if (e.key == Key::Enter) { act(); return true; }
    return e.key != Key::Tab;
  }

  // the window is open already: the menu bar can still switch it to the versions
  void showOlder(bool on, bool direct = false) {
    fDirect = on && direct;
    if (on && busy()) on = false;  // a download is on its way: its progress is what counts
    fList = on;
    fPick = 0;
    if (on) fU.findOlder();
    refresh();
  }

 private:
  bool busy() const { return fU.state() == Updater::Downloading || fU.state() == Updater::Preparing; }
  bool canRevert() const { return !busy() && fU.state() != Updater::Checking && fPick < (int)fU.older().size() && fU.whyNot().empty(); }
  void later() {
    if (fList && !fDirect) { showOlder(false); return; }
    if (fU.reverting()) fU.cancelRevert();
    else if (fU.state() == Updater::Available && fU.onLater) fU.onLater();
    window()->closeLayer(this);
  }
  void act() {
    if (fList) {
      if (!canRevert()) return;
      const Manifest m = fU.older()[fPick];
      fList = false;
      fU.revert(m);
      refresh();
      return;
    }
    switch (fU.state()) {
      case Updater::Available:
        if (fU.whyNot().empty()) fU.download();
        else {
          window()->host().setClipboardText(kDownloadPage);
          window()->notify("Address of the download page copied", 1);
        }
        break;
      case Updater::Ready: fU.installNow(); break;
      case Updater::Failed:
        if (fU.reverting()) fU.revert(fU.manifest());
        else fU.check();
        break;
      case Updater::Idle: case Updater::UpToDate: fU.check(); break;
      default: break;
    }
  }
  // the menu: one line per version, the picked one with what was new in it below
  void fillList() {
    View* c = fScroll->content();
    c->clearChildren();
    fRows.clear();
    fScroll->scrollTo(0);
    for (size_t i = 0; i < fU.older().size(); ++i)
      fRows.push_back(c->add<VersionRow>(fU.older()[i], [this, i](int clicks) { pick((int)i); if (clicks > 1) act(); }));
    pick(fPick);
  }
  void pick(int i) {
    if (fRows.empty()) return;
    fPick = std::clamp(i, 0, (int)fRows.size() - 1);
    for (size_t k = 0; k < fRows.size(); ++k) fRows[k]->setPicked((int)k == fPick);
    const float top = fPick * VersionRow::kHeight, page = VersionRow::kHeight * 8;
    if (top < fScroll->offset()) fScroll->scrollTo(top);
    else if (top + VersionRow::kHeight > fScroll->offset() + page) fScroll->scrollTo(top + VersionRow::kHeight - page);
    const Manifest& m = fU.older()[fPick];
    fPicked->clearChildren();
    fPicked->add<Label>("New in " + m.version, 2, Label::Ink, 600);
    std::istringstream is(m.notes);
    int n = 0;
    for (std::string l; std::getline(is, l);)
      if (++n <= 3) fPicked->add<Label>("• " + pointOf(l), 2, Label::Lab)->oneLine();
    if (n > 3) fPicked->add<Label>("and " + std::to_string(n - 3) + " more", 1, Label::Mut);
    fGo->setText("Revert to " + m.version);
    relayout();
  }
  void refreshList() {
    const auto st = fU.olderState();
    std::string b = "You have version " + fU.current() + ". ";
    if (st == Updater::Asking) b += "Looking for older versions…";
    else if (st != Updater::Listed) b = "The list of older versions could not be reached. Are you online?";
    else if (fU.older().empty()) b += "There is no older version to go back to yet.";
    else if (const std::string why = fU.whyNot(); !why.empty()) b = why;
    else b += "Pick the one you want back. It takes the place of this one, so there is only ever one Fortuan. A song you saved in " + fU.current() +
              " may not open completely in it.";
    fTitle->setText("Revert to older version");
    fBody->setText(b);
    fBar->setHidden(true);
    fDish->rest();
    for (View* v : {(View*)fFacts, (View*)fPoints, (View*)fSizes}) v->setHidden(true);
    fOlder->setHidden(true);
    const bool any = st == Updater::Listed && !fU.older().empty();
    fGo->setHidden(!any);
    fGo->setEnabled(canRevert());
    fLater->setText(fDirect ? "Close" : "Back");
    fScroll->setHidden(!any);
    fPicked->setHidden(!any);
    if (fListShown != (int)st) { fillList(); relayout(); }
    fListShown = st;
    fShown = -1;
  }
  // short points: what is new since this version
  void fillPoints(bool on) {
    const std::string key = on ? fU.manifest().label() : "";
    if (key == fPointsOf) return;
    fPointsOf = key;
    fPoints->clearChildren();
    fPoints->setHidden(!on);
    if (on) {
      const auto lines = fU.newSince();
      if (!lines.empty()) fPoints->add<Label>("What's new", 2, Label::Ink, 600);
      for (size_t i = 0; i < lines.size() && i < 5; ++i) fPoints->add<Label>("• " + pointOf(lines[i]), 2, Label::Lab)->lines(2);
      if (lines.size() > 5) fPoints->add<Label>("and " + std::to_string(lines.size() - 5) + " more", 1, Label::Mut);
    }
    relayout();
  }
  void refreshFacts() {
    auto build = [](int b) { return b ? "Build " + std::to_string(b) : std::string("Built by hand"); };
    const Manifest& n = fU.newest();
    const bool newer = n.valid && fU.newer(n);
    fInstalled->set(fU.current(), build(fU.build()));
    if (n.valid) fNewest->set(newer ? n.version : fU.current(), build(newer ? n.build : fU.build()), newer);
    else fNewest->set("–", "Not known yet");
    const std::string when = checkedText(fU.lastCheck);
    const size_t gap = when.find(' ');
    const bool time = when.find(':') != std::string::npos;
    fChecked->set(time ? when.substr(gap + 1) : when, time ? when.substr(0, gap) : "");
    std::string s;
    if (fU.appSize() > 0) s = "Fortuan is " + megabytes(fU.appSize()) + " on this computer";
    const auto st = fU.state();
    if ((st == Updater::Available || st == Updater::Downloading) && fU.manifest().size > 5e5)
      s += (s.empty() ? "The download is " : ", the download ") + megabytes(fU.manifest().size);
    if (s != fSizes->text()) { fSizes->setText(s); relayout(); }
    fSizes->setHidden(s.empty());
  }
  void refresh() {
    if (fList) { refreshList(); return; }
    fFacts->setHidden(false);
    fPoints->setHidden(fPointsOf.empty());
    refreshFacts();
    fListShown = -1;
    fScroll->setHidden(true);
    fPicked->setHidden(true);
    fGo->setHidden(false);
    const bool back = fU.reverting();
    std::string t, b, g = "Update now", l = "Later";
    const auto st = fU.state();
    switch (st) {
      case Updater::Idle: t = "Check for updates"; b = "See whether there is a newer Fortuan."; g = "Check now"; break;
      case Updater::Checking: t = "Looking for a new version…"; g = "Checking"; l = "Close"; break;
      case Updater::UpToDate:
        t = "Fortuan is up to date";
        b = fU.error().empty() ? "You have the newest version." : fU.error();
        g = "Check again"; l = "Close";
        break;
      case Updater::Available: {
        t = "New update available";
        b = "Fortuan " + fU.manifest().version + " is out.";
        const std::string why = fU.whyNot();
        if (!why.empty()) { b = why; g = "Copy the download address"; }
        break;
      }
      case Updater::Downloading:
        t = "Downloading " + fU.manifest().version + "… " + std::to_string((int)(fU.progress() * 100)) + " %";
        b = "You can keep working."; g = "Downloading"; l = "Hide";
        break;
      case Updater::Preparing: t = "Checking the download…"; b = "You can keep working."; g = "Checking"; l = "Hide"; break;
      case Updater::Ready:
        t = (back ? "Ready to go back to " : "Ready to install ") + fU.manifest().version;
        b = !fU.error().empty() ? fU.error()
            : back ? "Fortuan closes, version " + fU.manifest().version + " takes its place and opens by itself. Nothing happens until you click."
                   : "Fortuan closes, the new version takes its place and opens by itself. Nothing happens until you click.";
        g = back ? "Restart and go back" : "Restart and update";
        if (back) l = "Cancel";
        break;
      case Updater::Failed: t = back ? "Going back did not work" : "The update did not work"; b = fU.error() + "\nYour Fortuan was not changed."; g = "Try again"; l = "Close"; break;
    }
    fillPoints(!back && (st == Updater::Available || st == Updater::Downloading || st == Updater::Preparing || st == Updater::Ready));
    fTitle->setText(t);
    fBody->setText(b);
    fBar->setHidden(st != Updater::Downloading && st != Updater::Preparing);
    fBar->setShare(st == Updater::Preparing ? 1 : fU.progress());
    if (st == Updater::Downloading) fDish->work(ui::Sign::Dish, (float)fU.progress());
    else fDish->rest();
    fOlder->setHidden(st == Updater::Checking || st == Updater::Downloading || st == Updater::Preparing || st == Updater::Ready);
    fLater->setText(l);
    fGo->setText(g);
    fGo->setEnabled(st != Updater::Checking && st != Updater::Downloading && st != Updater::Preparing);
    if (st != fShown || t.size() != fLen) relayout();
    fShown = st;
    fLen = t.size();
  }
  Updater& fU;
  Label *fTitle, *fBody;
  View *fFacts, *fPoints;
  FactBox *fInstalled, *fNewest, *fChecked;
  Label* fSizes;
  std::string fPointsOf;
  ShareBar* fBar;
  ui::SignView* fDish;
  ScrollView* fScroll;
  View* fPicked;
  std::vector<VersionRow*> fRows;
  bool fDirect = false;  // opened from the menu bar as the list of versions: closing it does not lead to the update page
  int fPick = 0;  // the line of the older versions that is picked
  Button *fLater, *fGo, *fOlder;
  bool fList = false;  // the older versions are shown
  int fShown = -1, fListShown = -1;
  size_t fLen = 0;
};
}  // namespace

View* openUpdates(Window& w, Updater& u, bool older) {
  for (View* l : w.layers())
    if (l->describe() == "updates") {
      if (older) static_cast<UpdateView*>(l)->showOlder(true);
      return l;
    }
  return w.openLayer(std::make_unique<UpdateView>(u, older), {0, 0}, true);
}

}  // namespace fn::frame
