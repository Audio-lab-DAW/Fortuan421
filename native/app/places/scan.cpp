// Fortuan Native: see scan.h.
#include "places/scan.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "files/files.h"
#include "frame/json.h"
#include "samples/library.h"
#include "song/song.h"
#include "zip.h"

namespace fn::places {
namespace fs = std::filesystem;

namespace {
fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
bool hasEnd(const std::string& s, const char* e) {
  const size_t n = std::char_traits<char>::length(e);
  return s.size() > n && lower(s.substr(s.size() - n)) == e;
}

// ---- a .421 read in pieces: the list of its parts from the end of the file, then only the parts that are asked for
class SongFile {
 public:
  bool open(const std::string& path, std::string& err) {
    fF.open(u8(path), std::ios::binary);
    if (!fF) { err = "cannot be read"; return false; }
    fF.seekg(0, std::ios::end);
    fSize = (uint64_t)fF.tellg();
    if (fSize < 22) { err = "is too short to be a song file"; return false; }
    const uint64_t tailAt = fSize > 65557 + 20 ? fSize - 65557 - 20 : 0;
    std::string tail;
    if (!read(tailAt, (size_t)(fSize - tailAt), tail)) { err = "cannot be read"; return false; }
    size_t e = std::string::npos;
    for (size_t i = tail.size() - 22 + 1; i-- > 0;) if (fm::zip::rd32(tail.data() + i) == 0x06054b50) { e = i; break; }
    if (e == std::string::npos) { err = "is not a Fortuan song"; return false; }
    uint64_t n = fm::zip::rd16(tail.data() + e + 10), size = fm::zip::rd32(tail.data() + e + 12), off = fm::zip::rd32(tail.data() + e + 16);
    if (e >= 20 && fm::zip::rd32(tail.data() + e - 20) == 0x07064b50) {  // a file past 4 GB keeps the real numbers elsewhere
      const uint64_t z = fm::zip::rd64(tail.data() + e - 20 + 8);
      std::string rec;
      if (!read(z, 56, rec) || fm::zip::rd32(rec.data()) != 0x06064b50) { err = "is damaged"; return false; }
      n = fm::zip::rd64(rec.data() + 32);
      size = fm::zip::rd64(rec.data() + 40);
      off = fm::zip::rd64(rec.data() + 48);
    }
    if (n > 100000 || size > ((uint64_t)64 << 20) || off > fSize || size > fSize - off) { err = "is damaged"; return false; }
    std::string cd;
    if (!read(off, (size_t)size, cd)) { err = "is damaged"; return false; }
    size_t p = 0;
    for (uint64_t k = 0; k < n; ++k) {
      if (p + 46 > cd.size() || fm::zip::rd32(cd.data() + p) != 0x02014b50) { err = "is damaged"; return false; }
      const char* h = cd.data() + p;
      Part q;
      q.method = fm::zip::rd16(h + 10);
      q.crc = fm::zip::rd32(h + 16);
      q.csize = fm::zip::rd32(h + 20);
      q.usize = fm::zip::rd32(h + 24);
      const uint16_t nl = fm::zip::rd16(h + 28), xl = fm::zip::rd16(h + 30), cl = fm::zip::rd16(h + 32);
      q.local = fm::zip::rd32(h + 42);
      if (p + 46 + nl + xl + cl > cd.size()) { err = "is damaged"; return false; }
      q.name.assign(h + 46, nl);
      const char* x = h + 46 + nl;
      const char* xe = x + xl;
      while (x + 4 <= xe) {
        const uint16_t id = fm::zip::rd16(x), len = fm::zip::rd16(x + 2);
        const char* d = x + 4;
        if (d + len > xe) break;
        if (id == 1) {
          const char* v = d;
          if (q.usize == 0xFFFFFFFFu && v + 8 <= d + len) { q.usize = fm::zip::rd64(v); v += 8; }
          if (q.csize == 0xFFFFFFFFu && v + 8 <= d + len) { q.csize = fm::zip::rd64(v); v += 8; }
          if (q.local == 0xFFFFFFFFu && v + 8 <= d + len) { q.local = fm::zip::rd64(v); v += 8; }
        }
        x = d + len;
      }
      p += 46 + nl + xl + cl;
      fParts.push_back(std::move(q));
    }
    return true;
  }
  // a part's text; most = the longest it may be
  bool get(const std::string& name, size_t most, std::string& out) {
    for (const Part& q : fParts) {
      if (q.name != name) continue;
      if (q.usize > most || q.csize > most || (q.method != 0 && q.method != 8)) return false;
      std::string head, raw;
      if (!read(q.local, 30, head) || fm::zip::rd32(head.data()) != 0x04034b50) return false;
      const uint64_t at = q.local + 30 + fm::zip::rd16(head.data() + 26) + fm::zip::rd16(head.data() + 28);
      if (!read(at, (size_t)q.csize, raw)) return false;
      if (q.method == 0) out = std::move(raw);
      else if (!fm::zip::inflateRaw(raw, (size_t)q.usize, out)) return false;
      return out.size() == q.usize && fm::zip::crc32(out.data(), out.size()) == q.crc;
    }
    return false;
  }

 private:
  struct Part { std::string name; uint16_t method = 0; uint32_t crc = 0; uint64_t csize = 0, usize = 0, local = 0; };
  bool read(uint64_t at, size_t n, std::string& out) {
    if (at > fSize || n > fSize - at) return false;
    out.resize(n);
    fF.clear();
    fF.seekg((std::streamoff)at);
    fF.read(out.data(), (std::streamsize)n);
    return (size_t)fF.gcount() == n;
  }
  std::ifstream fF;
  uint64_t fSize = 0;
  std::vector<Part> fParts;
};

// ---- a track's piece is read without being kept: its names and colour, and how many clips, notes and effects it has
struct Skim {
  const std::string& t;
  size_t i = 0;
  bool ok = true;
  void ws() { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) ++i; }
  char peek() { ws(); return i < t.size() ? t[i] : 0; }
  bool str(std::string* out) {
    if (peek() != '"') { ok = false; return false; }
    for (++i; i < t.size(); ++i) {
      const char c = t[i];
      if (c == '"') { ++i; return true; }
      if (c != '\\') { if (out) out->push_back(c); continue; }
      if (++i >= t.size()) break;
      const char e = t[i];
      if (e != 'u') {
        if (out) out->push_back(e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e == 'b' ? '\b' : e == 'f' ? '\f' : e);
        continue;
      }
      if (i + 4 >= t.size()) break;
      unsigned cp = (unsigned)std::strtoul(t.substr(i + 1, 4).c_str(), nullptr, 16);
      i += 4;
      if (cp >= 0xD800 && cp < 0xDC00 && i + 6 < t.size() && t[i + 1] == '\\' && t[i + 2] == 'u') {  // two halves of one character
        const unsigned lo = (unsigned)std::strtoul(t.substr(i + 3, 4).c_str(), nullptr, 16);
        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
        i += 6;
      }
      if (!out) continue;
      if (cp < 0x80) out->push_back((char)cp);
      else if (cp < 0x800) { out->push_back((char)(0xC0 | cp >> 6)); out->push_back((char)(0x80 | (cp & 63))); }
      else if (cp < 0x10000) { out->push_back((char)(0xE0 | cp >> 12)); out->push_back((char)(0x80 | ((cp >> 6) & 63))); out->push_back((char)(0x80 | (cp & 63))); }
      else { out->push_back((char)(0xF0 | cp >> 18)); out->push_back((char)(0x80 | ((cp >> 12) & 63))); out->push_back((char)(0x80 | ((cp >> 6) & 63))); out->push_back((char)(0x80 | (cp & 63))); }
    }
    ok = false;
    return false;
  }
  void skip(int depth = 0) {
    const char c = peek();
    if (!ok || depth > 64) { ok = false; return; }
    if (c == '"') { str(nullptr); return; }
    if (c == '{') { object([&](const std::string&) { skip(depth + 1); }); return; }
    if (c == '[') { array([&] { skip(depth + 1); }); return; }
    const size_t from = i;
    while (i < t.size() && t[i] != ',' && t[i] != '}' && t[i] != ']' && t[i] != ' ' && t[i] != '\n' && t[i] != '\r' && t[i] != '\t') ++i;
    if (i == from) ok = false;
  }
  template <class F> void object(F each) {  // each(key) takes the value
    if (peek() != '{') { ok = false; return; }
    ++i;
    if (peek() == '}') { ++i; return; }
    while (ok) {
      std::string k;
      if (!str(&k) || peek() != ':') { ok = false; return; }
      ++i;
      ws();
      const size_t before = i;
      each(k);
      if (i == before) skip();
      const char c = peek();
      if (c == ',') { ++i; continue; }
      if (c == '}') { ++i; return; }
      ok = false;
    }
  }
  template <class F> void array(F each) {
    if (peek() != '[') { ok = false; return; }
    ++i;
    if (peek() == ']') { ++i; return; }
    while (ok) {
      ws();
      const size_t before = i;
      each();
      if (i == before) skip();
      const char c = peek();
      if (c == ',') { ++i; continue; }
      if (c == ']') { ++i; return; }
      ok = false;
    }
  }
};

bool skimTrack(const std::string& text, PeekTrack& k) {
  Skim s{text};
  std::string colour;
  s.object([&](const std::string& key) {
    const char c = s.peek();
    if (key == "id" && c == '"') s.str(&k.id);
    else if (key == "name" && c == '"') s.str(&k.name);
    else if (key == "kind" && c == '"') s.str(&k.kind);
    else if (key == "grp" && c == '"') s.str(&k.grp);
    else if (key == "color" && c == '"') s.str(&colour);
    else if (key == "inst" && c == '{') s.object([&](const std::string& q) { if (q == "preset" && s.peek() == '"') s.str(&k.inst); });
    else if (key == "fx" && c == '[') s.array([&] {
        ++k.fx;
        k.fxTypes.emplace_back();
        if (s.peek() == '{') s.object([&](const std::string& q) { if (q == "type" && s.peek() == '"') s.str(&k.fxTypes.back()); });
      });
    else if (key == "clips" && c == '[')
      s.array([&] {
        ++k.clips;
        if (s.peek() == '{') s.object([&](const std::string& q) { if (q == "notes" && s.peek() == '[') s.array([&] { ++k.notes; }); });
      });
  });
  k.color = song::parseColor(colour, 0xff7a8bff);
  if (k.kind.empty()) k.kind = k.inst.empty() ? "audio" : "inst";
  return s.ok && !k.id.empty();
}
}  // namespace

bool isSong(const std::string& path) { return hasEnd(path, ".421"); }

bool nameLess(const std::string& a, const std::string& b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    const unsigned char x = (unsigned char)a[i], y = (unsigned char)b[j];
    if (std::isdigit(x) && std::isdigit(y)) {
      size_t i2 = i, j2 = j;
      while (i2 < a.size() && a[i2] == '0') ++i2;
      while (j2 < b.size() && b[j2] == '0') ++j2;
      size_t ie = i2, je = j2;
      while (ie < a.size() && std::isdigit((unsigned char)a[ie])) ++ie;
      while (je < b.size() && std::isdigit((unsigned char)b[je])) ++je;
      if (ie - i2 != je - j2) return ie - i2 < je - j2;
      const int c = a.compare(i2, ie - i2, b, j2, je - j2);
      if (c) return c < 0;
      i = ie;
      j = je;
      continue;
    }
    const int lx = std::tolower(x), ly = std::tolower(y);
    if (lx != ly) return lx < ly;
    ++i;
    ++j;
  }
  if (a.size() - i != b.size() - j) return a.size() - i < b.size() - j;
  return a < b;
}

namespace {
// a folder, a sound, a song, or nothing the Files tab shows
bool entryOf(const fs::directory_entry& e, Entry& out) {
  out.name = str(e.path().filename());
  if (out.name.empty() || out.name[0] == '.' || out.name[0] == '$') return false;
  std::error_code ec;
  if (e.is_directory(ec)) {
    if (hasEnd(out.name, ".app") || hasEnd(out.name, ".photoslibrary")) return false;  // a Mac's packages are no folders to a person
    out.kind = Entry::Folder;
  } else if (!e.is_regular_file(ec)) return false;
  else if (isSong(out.name)) out.kind = Entry::Song;
  else if (smp::isAudioFile(out.name)) out.kind = Entry::Audio;
  else return false;
  out.path = str(e.path());
  if (const auto t = e.last_write_time(ec); !ec)
    out.at = std::chrono::duration_cast<std::chrono::seconds>(t - fs::file_time_type::clock::now() + std::chrono::system_clock::now().time_since_epoch()).count();
  if (out.kind != Entry::Folder) { const auto n = e.file_size(ec); out.size = ec ? 0 : (uint64_t)n; }
  return true;
}
void inOrder(std::vector<Entry>& v) {
  std::sort(v.begin(), v.end(), [](const Entry& a, const Entry& b) {
    if ((a.kind == Entry::Folder) != (b.kind == Entry::Folder)) return a.kind == Entry::Folder;
    return nameLess(a.name, b.name);
  });
}
}  // namespace

Listing listFolder(const std::string& dir) {
  Listing L;
  std::error_code ec;
  fs::directory_iterator it(u8(dir), fs::directory_options::skip_permission_denied, ec), end;
  if (ec) { L.ok = false; return L; }
  for (; it != end; it.increment(ec)) {
    if (ec) break;
    Entry e;
    if (!entryOf(*it, e)) continue;
    if (L.items.size() >= Listing::kMost) { L.more = true; break; }
    L.items.push_back(std::move(e));
  }
  inOrder(L.items);
  return L;
}

// the first ten minutes at most: enough to see what it is
SoundPeek peekSound(const std::string& path) {
  SoundPeek P;
  smp::Pcm a;
  if (!smp::decodeFile(path, a, 600) || a.L.empty()) return P;
  P.ok = true;
  P.sr = a.sr;
  P.ch = a.ch;
  P.secs = (double)std::max<int64_t>(a.frames, (int64_t)a.L.size()) / a.sr;
  constexpr size_t kSteps = 160;
  std::vector<float> v(kSteps, 0.f);
  float most = 1e-9f;
  for (size_t s = 0; s < kSteps; ++s) {
    for (size_t i = s * a.L.size() / kSteps; i < (s + 1) * a.L.size() / kSteps; ++i) v[s] = std::max({v[s], std::fabs(a.L[i]), a.R.size() > i ? std::fabs(a.R[i]) : 0.f});
    most = std::max(most, v[s]);
  }
  for (float x : v) {
    const int q = std::clamp((int)std::lround(std::sqrt(x / most) * 35), 0, 35);
    P.peaks += (char)(q < 10 ? '0' + q : 'a' + q - 10);
  }
  return P;
}

SongPeek peekSong(const std::string& path) {
  SongPeek P;
  SongFile f;
  if (!f.open(path, P.err)) return P;
  std::string text;
  if (!f.get("mimetype", 256, text) || text != "application/x-fortuan-song") { P.err = "is not a Fortuan song"; return P; }
  if (!f.get("manifest.json", (size_t)16 << 20, text)) { P.err = "is damaged"; return P; }
  bool ok = false;
  const frame::Json man = frame::Json::parse(text, &ok);
  const frame::Json* root = ok ? man.find("root") : nullptr;
  const frame::Json* m = root ? root->find("m") : nullptr;
  const frame::Json* t = root ? root->find("t") : nullptr;
  if (!m || m->type != frame::Json::Str || !t || t->type != frame::Json::Arr || t->a.size() > 2000) { P.err = "is damaged"; return P; }
  if (f.get("obj/" + m->s, (size_t)64 << 20, text)) {  // the song's own settings: only its tempo is wanted
    Skim s{text};
    s.object([&](const std::string& key) {
      if (key != "bpm") return;
      const size_t from = s.i;
      s.skip();
      P.bpm = std::atof(text.substr(from, s.i - from).c_str());
    });
  }
  const frame::Json* names = root->find("tn");
  for (size_t i = 0; i < t->a.size(); ++i) {
    PeekTrack k;
    if (t->a[i].type == frame::Json::Str && f.get("obj/" + t->a[i].s, (size_t)64 << 20, text) && skimTrack(text, k)) {
      if (k.name.empty() && names && i < names->a.size()) k.name = names->a[i].str();
      if (k.name.empty()) k.name = "Track " + std::to_string(i + 1);
      P.tracks.push_back(std::move(k));
    }
  }
  P.ok = true;
  return P;
}

std::string homeFolder() {
  const char* h = std::getenv("HOME");
  if (h && *h) return h;
  const char* u = std::getenv("USERPROFILE");
  return u && *u ? u : "";
}

std::vector<Place> computerPlaces() {
  std::vector<Place> v;
  std::error_code ec;
  const std::string home = homeFolder();
  auto add = [&](const std::string& name, const fs::path& p, const char* glyph) {
    if (!p.empty() && fs::is_directory(p, ec)) v.push_back({str(p), name, str(p), glyph, 1});
  };
  if (!home.empty()) {
    const fs::path h = u8(home);
    add("Home", h, "folder");
    add("Desktop", h / "Desktop", "window");
    add("Documents", h / "Documents", "folder");
    add("Music", h / "Music", "note");
    add("Downloads", h / "Downloads", "down");
  }
#if defined(_WIN32)
  for (char d = 'A'; d <= 'Z'; ++d) {
    const std::string root = std::string(1, d) + ":\\";
    if (fs::exists(fs::path(root), ec)) v.push_back({root, std::string(1, d) + ":", root, "box", 1});
  }
#elif defined(__APPLE__)
  for (fs::directory_iterator it("/Volumes", fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string n = str(it->path().filename());
    if (!n.empty() && n[0] != '.' && it->is_directory(ec)) v.push_back({str(it->path()), n, str(it->path()), "box", 1});
  }
#else
  add("Computer", "/", "box");
  for (const char* m : {"/media", "/mnt"}) add(m + 1, m, "box");
#endif
  return v;
}

// ------------------------------------------------------------------------------------------------- the thread
Scanner::Scanner(std::function<void()> wake) : fWake(std::move(wake)) {}

Scanner::~Scanner() {
  endSearch();
  {
    std::lock_guard<std::mutex> g(fM);
    fStop = true;
  }
  fCv.notify_all();
  if (fThread.joinable()) fThread.join();
}

void Scanner::run(Job j) {
#ifdef __EMSCRIPTEN__
  j();  // no threads in the browser build
  return;
#else
  {
    std::lock_guard<std::mutex> g(fM);
    fJobs.push_back(std::move(j));
    if (!fThread.joinable()) fThread = std::thread([this] { loop(); });
  }
  fCv.notify_one();
#endif
}

void Scanner::post(Job j) {
  {
    std::lock_guard<std::mutex> g(fM);
    fDone.push_back(std::move(j));
  }
  if (fWake) fWake();
}

void Scanner::loop() {
  std::unique_lock<std::mutex> g(fM);
  for (;;) {
    fCv.wait(g, [this] { return fStop || !fJobs.empty(); });
    if (fStop) return;
    Job j = std::move(fJobs.front());
    fJobs.pop_front();
    fWorking = true;
    g.unlock();
    j();
    g.lock();
    fWorking = false;
    fCv.notify_all();
  }
}

void Scanner::pump() {
  std::deque<Job> d;
  {
    std::lock_guard<std::mutex> g(fM);
    d.swap(fDone);
  }
  for (auto& j : d) j();
}

bool Scanner::busy() const {
  std::lock_guard<std::mutex> g(fM);
  return fWorking || !fJobs.empty() || !fDone.empty();
}

void Scanner::finish() {
  for (;;) {
    {
      std::unique_lock<std::mutex> g(fM);
      fCv.wait(g, [this] { return !fWorking && fJobs.empty(); });
      if (fDone.empty()) return;
    }
    pump();  // an answer may ask for more
  }
}

void Scanner::list(const std::string& dir, Alive alive, std::function<void(Listing)> done) {
  run([this, dir, alive, done] {
    if (!alive->load()) return;
    auto L = std::make_shared<Listing>(listFolder(dir));
    post([alive, done, L] { if (alive->load()) done(std::move(*L)); });
  });
}

void Scanner::peek(const std::string& path, Alive alive, std::function<void(SongPeek)> done) {
  run([this, path, alive, done] {
    if (!alive->load()) return;
    auto P = std::make_shared<SongPeek>(peekSong(path));
    post([alive, done, P] { if (alive->load()) done(std::move(*P)); });
  });
}

void Scanner::sound(const std::string& path, Alive alive, std::function<void(SoundPeek)> done) {
  run([this, path, alive, done] {
    if (!alive->load()) return;
    auto P = std::make_shared<SoundPeek>(peekSound(path));
    post([alive, done, P] { if (alive->load()) done(std::move(*P)); });
  });
}

void Scanner::picture(const std::string& path, int width, Alive alive, std::function<void(sk_sp<SkImage>)> done) {
  run([this, path, width, alive, done] {
    if (!alive->load()) return;
    sk_sp<SkImage> im = files::songPicture(path, width);
    post([alive, done, im] { if (alive->load()) done(im); });
  });
}

void Scanner::endSearch() {
  if (fSearch) fSearch->store(false);
  fSearch.reset();
}

void Scanner::search(const std::string& root, const std::string& query, Alive alive, std::function<void(std::vector<Entry>, bool)> got) {
  endSearch();
  auto go = fSearch = std::make_shared<std::atomic<bool>>(true);
  std::vector<std::string> words;
  for (size_t i = 0; i < query.size();) {
    while (i < query.size() && query[i] == ' ') ++i;
    size_t e = i;
    while (e < query.size() && query[e] != ' ') ++e;
    if (e > i) words.push_back(lower(query.substr(i, e - i)));
    i = e;
  }
  run([this, root, words, alive, got, go] {
    constexpr size_t kHits = 2000, kLooked = 200000;
    constexpr int kDeep = 10;
    std::vector<Entry> batch;
    size_t hits = 0, looked = 0;
    auto send = [&](bool last) {
      if (!last && batch.empty()) return;
      auto b = std::make_shared<std::vector<Entry>>(std::move(batch));
      batch.clear();
      post([alive, got, go, b, last] { if (alive->load() && go->load()) got(std::move(*b), last); });
    };
    std::vector<std::pair<std::string, int>> todo = {{root, 0}};  // breadth first: what lies near is found first
    for (size_t at = 0; at < todo.size() && go->load() && alive->load() && hits < kHits && looked < kLooked; ++at) {
      const std::string dir = todo[at].first;
      const int deep = todo[at].second;
      Listing L = listFolder(dir);
      looked += L.items.size() + 1;
      for (Entry& e : L.items) {
        if (e.kind == Entry::Folder && deep < kDeep) todo.push_back({e.path, deep + 1});
        const std::string n = lower(e.name);
        bool fits = true;
        for (auto& w : words) fits = fits && n.find(w) != std::string::npos;
        if (!fits || hits >= kHits) continue;
        ++hits;
        std::error_code ec;
        e.where = str(fs::relative(u8(dir), u8(root), ec));
        if (ec || e.where == ".") e.where.clear();
        batch.push_back(std::move(e));
      }
      if (batch.size() >= 40) send(false);
    }
    send(true);
  });
}

}  // namespace fn::places
