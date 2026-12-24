// Fortuan song model (task NUI stage 2, T4): the .421 song file (docs/project-file-v2-spec.md) and old .audiolab files.
//
// Open: mimetype, manifest (with the page's refusal sentences for newer files), the song from its pieces in root.k
// order (each piece's SHA-256 checked, JSON read with the file rules of spec section 15), the view piece, the audio
// table as it is. A track piece that cannot be read is left out and named in `lost` (by root.tn), as the page does.
// Save: new pieces from the song (cached by node, so an untouched track is not written out again), every other entry of
// the old file copied raw (audio, peaks, cover, previews, history and its pieces, unknown parts), the manifest updated
// in place (unknown keys and `rest` kept; saveSeq + 1, saved, writer, root, view), written beside the target under the
// spec's temp name and swapped in after the previous file was copied to "<song> backups/" (last 3).
// Not here: audio encoding or decoding, preview pictures, history pruning (later stages).
#pragma once
#include "json.h"
#include "sha256.h"
#include "zip.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include <unordered_map>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fm {
namespace pf {

constexpr int kFormat = 2, kSongSchema = 1;
constexpr const char* kMime = "application/x-fortuan-song";
inline const std::vector<std::string>& known() { static const std::vector<std::string> k = {"flac", "links"}; return k; }
constexpr size_t kMaxJson = 64u << 20, kMaxManifest = 16u << 20;

struct Song {
    Value song;                       // S
    Value view;                       // the view piece, null when the file has none
    Value manifest;                   // as read (unknown keys included)
    std::vector<std::string> lost;    // tracks whose piece could not be read (their names)
    std::string newer;                // non-empty: the refusal sentence for a file from a newer Fortuan
    std::string bytes;                // the file (raw copies on save come from here)
    bool isAudiolab = false;
};

inline std::string jsonNum(double d) { std::string o; json::writeNumber(o, d); return o; }

// spec section 1: the exact sentences of the page's pfCheckVer
inline std::string checkVersion(const Value& m) {
    const Value* need = m.find("minReader");
    if (!need || need->isNull()) need = m.find("formatVersion");
    double n = need && need->isNum() ? need->num() : std::nan("");
    if (!(n <= kFormat)) return "This song was saved by a newer Fortuan (it needs file format " + (need && need->isNum() ? jsonNum(n) : std::string("NaN")) + "; this app reads up to " + std::to_string(kFormat) + "). Update the app to open it.";
    const Value* sch = m.find("songSchema");
    if (sch && sch->isNum() && sch->num() > kSongSchema) return "This song was saved by a newer Fortuan (it needs song version " + jsonNum(sch->num()) + "; this app reads up to " + std::to_string(kSongSchema) + "). Update the app to open it.";
    std::vector<std::string> unk;
    if (const Value* r = m.find("required")) if (r->isArr()) for (uint32_t i = 0; i < r->arr()->n; i++) {
        const Value& x = r->arr()->vals()[i];
        std::string s = x.isStr() ? std::string(x.str()) : json::toText(x);
        if (std::find(known().begin(), known().end(), s) == known().end()) unk.push_back(s);
    }
    if (!unk.empty()) { std::string j; for (size_t i = 0; i < unk.size(); i++) j += (i ? ", " : "") + unk[i]; return "This song was saved by a newer Fortuan (it needs " + j + ", which this app does not have). Update the app to open it."; }
    return "";
}

inline json::ReadOptions fileJson() { json::ReadOptions o = json::ReadOptions::file(); o.maxDepth = 64; return o; }

// a piece: the text, its SHA-256 checked against its name, read with the file rules
inline bool readPiece(const zip::Reader& z, const std::string& h, Value& out, std::string& err) {
    std::string name = "obj/" + h, text;
    if (!zip::nameOk(name)) { err = "bad piece name"; return false; }
    if (!z.get(name, kMaxJson, text, err)) return false;
    if (Sha256::hex(text) != h) { err = "checksum does not match: " + name; return false; }
    return json::read(text, out, err, fileJson());
}

inline bool open421(std::string bytes, Song& s, std::string& err) {
    s = Song(); s.bytes = std::move(bytes);
    zip::Reader z;
    if (!z.open(s.bytes, err)) return false;
    std::string mt, e2;
    if (!z.get("mimetype", 256, mt, e2) || mt != kMime) { err = "is not a Fortuan song"; return false; }
    std::string mtext;
    if (!z.get("manifest.json", kMaxManifest, mtext, err)) return false;
    if (!json::read(mtext, s.manifest, err, fileJson()) || !s.manifest.isObj()) { err = "has a damaged manifest.json"; return false; }
    const Value* fmt = s.manifest.find("format");
    if (!fmt || fmt->str() != "fortuan-song") { err = "is not a Fortuan song"; return false; }
    s.newer = checkVersion(s.manifest);
    if (!s.newer.empty()) { err = s.newer; return false; }
    Value root = s.manifest.get("root");
    const Value* m = root.find("m"); const Value* t = root.find("t");
    if (!m || !m->isStr() || !t || !t->isArr() || t->size() > 2000) { err = "song table damaged"; return false; }
    Value meta;
    if (!readPiece(z, std::string(m->str()), meta, err)) return false;
    if (!meta.isObj()) { err = "song settings damaged"; return false; }
    std::vector<Value> tracks;
    Value tn = root.get("tn");
    for (uint32_t i = 0; i < t->arr()->n; i++) {
        Value tr; std::string e;
        const Value& h = t->arr()->vals()[i];
        if (h.isStr() && readPiece(z, std::string(h.str()), tr, e)) tracks.push_back(tr);
        else { Value nm = tn.at(i); s.lost.push_back(nm.isStr() ? std::string(nm.str()) : "Track " + std::to_string(i + 1)); }
    }
    // {...meta, tracks} in root.k order (the page's assembly), then any meta key root.k does not name
    static const KeyId kTracks = key("tracks");
    ObjBuilder b(meta.size() + 1);
    Value ks = root.get("k");
    bool kOk = false;
    if (ks.isArr()) for (uint32_t i = 0; i < ks.arr()->n; i++) if (ks.arr()->vals()[i].str() == "tracks") kOk = true;
    if (kOk) {
        for (uint32_t i = 0; i < ks.arr()->n; i++) {
            const Value& k = ks.arr()->vals()[i];
            if (!k.isStr()) continue;
            KeyId id = key(k.str());
            if (id == kTracks) b.set(id, makeArr(std::move(tracks)));
            else if (const Value* v = meta.find(id)) b.set(id, *v);
        }
        for (uint32_t i = 0; i < meta.obj()->size(); i++) if (!b.has(meta.obj()->keyAt(i))) b.set(meta.obj()->keyAt(i), meta.obj()->valAt(i));
    } else {
        for (uint32_t i = 0; i < meta.obj()->size(); i++) b.set(meta.obj()->keyAt(i), meta.obj()->valAt(i));
        b.set(kTracks, makeArr(std::move(tracks)));
    }
    s.song = b.build();
    const Value* vw = s.manifest.find("view");
    if (vw && vw->isStr()) { std::string e; Value v; if (readPiece(z, std::string(vw->str()), v, e)) s.view = v; }
    return true;
}

// old .audiolab: gzip of "AUDIOLAB", u32 1, u32 jsonLen, JSON {format, formatVersion, app, saved, name, project, view, audio}, raw audio.
// The song is `project`; the audio table is kept in the manifest slot as it is (no decoding in this stage).
inline bool openAudiolab(const std::string& gz, Song& s, std::string& err) {
    s = Song(); s.isAudiolab = true;
    if (gz.size() < 18 || (uint8_t)gz[0] != 0x1f || (uint8_t)gz[1] != 0x8b || gz[2] != 8) { err = "is not an AudioLab project"; return false; }
    uint8_t flg = (uint8_t)gz[3]; size_t p = 10;
    if (flg & 4) { if (p + 2 > gz.size()) { err = "is damaged"; return false; } p += 2 + zip::rd16(gz.data() + p); }
    if (flg & 8) { while (p < gz.size() && gz[p]) p++; p++; }
    if (flg & 16) { while (p < gz.size() && gz[p]) p++; p++; }
    if (flg & 2) p += 2;
    if (p >= gz.size()) { err = "is damaged"; return false; }
    if (!zip::inflateRawAny(std::string_view(gz).substr(p), (size_t)16 << 30, s.bytes)) { err = "is damaged (gzip)"; return false; }
    if (s.bytes.size() < 16 || s.bytes.compare(0, 8, "AUDIOLAB") != 0 || zip::rd32(s.bytes.data() + 8) != 1) { err = "is not an AudioLab project"; return false; }
    uint32_t len = zip::rd32(s.bytes.data() + 12);
    if (16 + (size_t)len > s.bytes.size()) { err = "is cut off"; return false; }
    Value top;
    if (!json::read(std::string_view(s.bytes).substr(16, len), top, err, fileJson()) || !top.isObj()) { if (err.empty()) err = "is damaged"; return false; }
    s.song = top.get("project");
    if (!s.song.isObj()) { err = "has no song"; return false; }
    s.view = top.get("view");
    s.manifest = top;                  // the old header (name, audio table) for the caller
    return true;
}

inline bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf(); out = ss.str();
    return true;
}
inline bool open(const std::string& path, Song& s, std::string& err) {
    std::string b;
    if (!readFile(path, b)) { err = "cannot be read"; return false; }
    if (b.size() >= 2 && (uint8_t)b[0] == 0x1f && (uint8_t)b[1] == 0x8b) return openAudiolab(b, s, err);
    return open421(std::move(b), s, err);
}

// ---------------------------------------------------------------- the undo history in the file
// history/index.json as the web app wrote it: {v:1, head, nodes:[{id,p,t,k,l,fav,st,r:{m,t}}], undo:[ids, oldest first, head
// last], redo:[ids, nearest first]}. A node is one state of the song; its pieces are obj/ parts, shared with the song's own.
struct History {
    struct State { Value root; std::string label; double time = 0; };   // label, time: the step that leads from (undo) or to (redo) it
    std::vector<State> undo, redo;                                       // undo: oldest first; redo: nearest first
    // The Time Machine's versions. allVersions: `versions` is the whole list, one that is not in it leaves the file; without
    // it the versions the old file holds stay as they are.
    struct Version {
        std::string id, parent, kind, label;                             // kind as in the file: save, auto, named, daily, before, open, undo, branch
        double time = 0, bpm = 0;                                        // unix seconds
        bool fav = false, now = false;                                   // now (reading): the same state as the song in the file
        int stars = 0, tracks = 0, clips = 0, notes = 0;
        Value root;                                                      // empty = it is in the old file under this id
    };
    std::vector<Version> versions;
    bool allVersions = false;
};
static constexpr const char* kHistory = "history/index.json";
static constexpr const char* kStepId = "nu-";                            // ids of the steps this app writes, made anew at every save
static constexpr size_t kMaxHistory = (size_t)16 << 20;

// the versions in the file, without their songs (the steps this app writes for Undo are not among them)
inline bool readVersions(const Song& s, std::vector<History::Version>& to) {
    to.clear();
    zip::Reader z; std::string text, err; Value I;
    if (s.isAudiolab || !z.open(s.bytes, err) || !z.find(kHistory) || !z.get(kHistory, kMaxHistory, text, err)) return false;
    if (!json::read(text, I, err, fileJson()) || I.get("v").num() != 1) return false;
    Value N = I.get("nodes"), root = s.manifest.get("root"), rt = root.get("t");
    auto sameAsSong = [&](const Value& r) {
        Value t = r.get("t");
        if (r.get("m").str() != root.get("m").str() || t.size() != rt.size()) return false;
        for (uint32_t i = 0; i < t.size(); i++) if (t.at(i).str() != rt.at(i).str()) return false;
        return true;
    };
    for (uint32_t i = 0; i < N.size() && i < 3000; i++) {
        Value n = N.at(i), r = n.get("r"), t = r.get("t"), st = n.get("st"), f = n.get("fav");
        History::Version v;
        v.id = std::string(n.get("id").str());
        bool ok = !v.id.empty() && v.id.size() <= 48 && v.id.rfind(kStepId, 0) != 0 && r.get("m").isStr() && t.isArr() && t.size() <= 2000 && z.find("obj/" + std::string(r.get("m").str()));
        for (uint32_t k = 0; ok && k < t.size(); k++) ok = t.at(k).isStr() && z.find("obj/" + std::string(t.at(k).str()));
        if (!ok) continue;
        v.parent = std::string(n.get("p").str());
        v.kind = std::string(n.get("k").str());
        v.label = std::string(n.get("l").str());
        v.time = n.get("t").num() / 1000;
        v.fav = (f.isBool() && f.boolean()) || f.num() != 0;
        v.stars = (int)std::min(5.0, std::max(0.0, n.get("sr").num()));
        v.tracks = (int)st.get("tr").num(); v.clips = (int)st.get("cl").num(); v.notes = (int)st.get("no").num(); v.bpm = st.get("bpm").num();
        v.now = sameAsSong(r);
        to.push_back(std::move(v));
    }
    return true;
}

// one version's song, joined from its pieces
inline bool readVersion(const Song& s, const std::string& id, Value& song) {
    zip::Reader z; std::string text, err; Value I;
    if (s.isAudiolab || !z.open(s.bytes, err) || !z.find(kHistory) || !z.get(kHistory, kMaxHistory, text, err) || !json::read(text, I, err, fileJson())) return false;
    Value N = I.get("nodes");
    for (uint32_t i = 0; i < N.size(); i++) {
        if (N.at(i).get("id").str() != id) continue;
        Value r = N.at(i).get("r"), t = r.get("t"), meta;
        if (!r.get("m").isStr() || !readPiece(z, std::string(r.get("m").str()), meta, err) || !meta.isObj() || !t.isArr() || t.size() > 2000) return false;
        std::vector<Value> tracks(t.size());
        for (uint32_t k = 0; k < t.size(); k++) if (!t.at(k).isStr() || !readPiece(z, std::string(t.at(k).str()), tracks[k], err)) return false;
        song = objWith(meta, key("tracks"), makeArr(std::move(tracks)));
        return true;
    }
    return false;
}

inline bool readHistory(const Song& s, History& h) {
    h = History();
    zip::Reader z; std::string text, err; Value I;
    if (s.isAudiolab || !z.open(s.bytes, err) || !z.find(kHistory) || !z.get(kHistory, kMaxHistory, text, err)) return false;
    if (!json::read(text, I, err, fileJson()) || I.get("v").num() != 1) return false;
    // what the open song already holds is shared, not read again
    std::unordered_map<std::string, Value> have;
    Value th = s.manifest.get("root").get("t"), tr = s.song.get("tracks");
    if (th.size() == tr.size()) for (uint32_t i = 0; i < th.size(); i++) have[std::string(th.at(i).str())] = tr.at(i);
    auto piece = [&](const Value& n, Value& out) {
        if (!n.isStr()) return false;
        std::string k(n.str());
        auto it = have.find(k);
        if (it == have.end()) { std::string e; Value v; if (!readPiece(z, k, v, e)) return false; it = have.emplace(k, v).first; }
        out = it->second;
        return true;
    };
    std::unordered_map<std::string, Value> nodes;
    Value N = I.get("nodes");
    for (uint32_t i = 0; i < N.size(); i++) nodes[std::string(N.at(i).get("id").str())] = N.at(i);
    std::string head(I.get("head").str());
    auto list = [&](const char* name, std::vector<History::State>& to) {
        Value L = I.get(name);
        for (uint32_t i = 0; i < L.size(); i++) {
            if (!L.at(i).isStr()) continue;
            std::string id(L.at(i).str());
            auto it = nodes.find(id);
            if (id == head || it == nodes.end()) continue;
            Value R = it->second.get("r"), t = R.get("t"), meta;
            if (!piece(R.get("m"), meta) || !meta.isObj() || !t.isArr() || t.size() > 2000) continue;
            std::vector<Value> tracks(t.size());
            bool ok = true;
            for (uint32_t k = 0; ok && k < t.size(); k++) ok = piece(t.at(k), tracks[k]);
            if (!ok) continue;                                           // a damaged step is left out, the others still work
            to.push_back({objWith(meta, key("tracks"), makeArr(std::move(tracks))), std::string(it->second.get("l").str()), it->second.get("t").num() / 1000});
        }
    };
    list("undo", h.undo);
    list("redo", h.redo);
    return true;
}

// ---------------------------------------------------------------- saving
// The pieces of a song: meta (S without tracks) and one per track, with their SHA-256 names. Cached by node: a track
// whose node did not change since the last save keeps its text and name.
struct PieceCache {
    std::unordered_map<const void*, std::pair<Value, std::string>> byNode;   // node -> (kept alive, hash)
    std::unordered_map<std::string, std::string> text;                       // hash -> text
    std::unordered_map<const void*, std::pair<Value, Value>> metaOf;         // song node -> (kept alive, its settings without the tracks)
    std::string scratch;
    Value meta(const Value& song) {
        auto it = metaOf.find(song.node());
        if (it == metaOf.end()) it = metaOf.emplace(song.node(), std::make_pair(song, objWithout(song, key("tracks")))).first;
        return it->second.second;
    }
    const std::string& put(const Value& v, std::string& h) {
        if (!v.node()) { scratch = json::toText(v); h = Sha256::hex(scratch); return text.emplace(h, scratch).first->second; }
        auto it = byNode.find(v.node());
        if (it != byNode.end()) { h = it->second.second; return text[h]; }
        std::string t = json::toText(v);
        h = Sha256::hex(t);
        byNode[v.node()] = {v, h};
        return text.emplace(h, std::move(t)).first->second;
    }
    void keepOnly(const std::vector<std::string>& hs) {
        std::unordered_map<std::string, bool> keep; for (auto& h : hs) keep[h] = true;
        for (auto it = byNode.begin(); it != byNode.end();) { if (!keep.count(it->second.second)) it = byNode.erase(it); else ++it; }
        for (auto it = metaOf.begin(); it != metaOf.end();) { if (!byNode.count(it->second.second.node())) it = metaOf.erase(it); else ++it; }
        for (auto it = text.begin(); it != text.end();) { if (!keep.count(it->first)) it = text.erase(it); else ++it; }
    }
};

struct SaveInfo {
    std::string name, platform, version = "native"; int64_t nowMs = 0;
    // new parts (task NUI16: recorded / imported audio as audio/<id>.flac, previews): written stored; an `audio` object
    // (id, part, enc, sr, ch, len) is added to the manifest's audio list when its id is not there yet
    struct Part { std::string name, bytes; Value audio; };
    std::vector<Part> parts;
    // the undo history: null = the old file's history stays as it is; with noHistory the file gets none
    const History* history = nullptr;
    bool noHistory = false;
    bool noPictures = false;  // the song's pictures are switched off: the old file's preview/ parts are left out
};

inline std::string isoTime(int64_t ms) {
    time_t t = (time_t)(ms / 1000); struct tm g;
#ifdef _WIN32
    gmtime_s(&g, &t);
#else
    gmtime_r(&t, &g);
#endif
    char b[64]; snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec, (int)(ms % 1000));
    return b;
}
inline std::string uuid() {
    std::random_device rd; std::mt19937_64 g(((uint64_t)rd() << 32) ^ rd() ^ (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count());
    uint8_t b[16]; for (auto& x : b) x = (uint8_t)g();
    b[6] = (uint8_t)((b[6] & 0x0F) | 0x40); b[8] = (uint8_t)((b[8] & 0x3F) | 0x80);
    static const char* hx = "0123456789abcdef"; std::string o;
    for (int i = 0; i < 16; i++) { if (i == 4 || i == 6 || i == 8 || i == 10) o += '-'; o += hx[b[i] >> 4]; o += hx[b[i] & 15]; }
    return o;
}

// Builds the bytes of a .421. old: the file it replaces (raw copies), or nullptr for a new file.
inline bool pack(const Value& song, const Value& view, const Song* old, const SaveInfo& info, PieceCache& cache, std::string& out, std::string& err) {
    static const KeyId kTracks = key("tracks"), kName = key("name");
    if (!song.isObj()) { err = "the song is not an object"; return false; }
    int64_t now = info.nowMs ? info.nowMs : (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    time_t tt = (time_t)(now / 1000); struct tm lt;
#ifdef _WIN32
    localtime_s(&lt, &tt);
#else
    localtime_r(&tt, &lt);
#endif
    zip::Writer w(zip::Writer::dos(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec));
    zip::Reader oz; std::string e2;
    bool haveOld = old && !old->isAudiolab && oz.open(old->bytes, e2);
    // pieces
    std::vector<Value> keys;
    for (uint32_t i = 0; i < song.obj()->size(); i++) keys.push_back(Value::str(keyText(song.obj()->keyAt(i))));
    Value meta = cache.meta(song);
    std::vector<std::string> hs;
    std::string mh; const std::string& mtext = cache.put(meta, mh); hs.push_back(mh);
    std::vector<std::pair<std::string, const std::string*>> pieces{{mh, &mtext}};
    std::vector<Value> th, tn;
    Value tracks = song.get("tracks");
    for (uint32_t i = 0; i < tracks.size(); i++) {
        Value t = tracks.at(i); std::string h; const std::string& tx = cache.put(t, h);
        hs.push_back(h); pieces.push_back({h, &tx}); th.push_back(Value::str(h));
        Value nm = t.get("name"); tn.push_back(nm.isStr() ? nm : Value::str(""));
    }
    std::string vh; const std::string* vtext = nullptr;
    if (!view.isNull()) { vtext = &cache.put(view, vh); hs.push_back(vh); pieces.push_back({vh, vtext}); }
    // the undo steps, the nearest first until the room is used up: 15 % of the song's audio, 32 to 256 MB
    std::string hist, headId;
    std::unordered_map<std::string, bool> oldPieces;                     // pieces of the web app's versions, kept with them
    if (info.history && !info.noHistory) {
        std::unordered_map<std::string, bool> got;
        for (auto& p : pieces) got[p.first] = true;
        double audio = 0;
        if (haveOld) for (auto& e : oz.entries()) if (e.name.rfind("audio/", 0) == 0) audio += (double)e.csize;
        double room = std::min(256.0, std::max(32.0, audio * 0.15 / 1048576)) * 1048576;
        std::vector<Value> nodes, undo, redo;
        auto hashes = [&](const Value& root, std::vector<std::pair<std::string, const std::string*>>& ps, Value& r) {
            std::string h; const std::string& mt = cache.put(cache.meta(root), h);
            ps.push_back({h, &mt});
            ObjBuilder rb; rb.set(key("m"), Value::str(h));
            std::vector<Value> t; Value T = root.get("tracks");
            for (uint32_t i = 0; i < T.size(); i++) { const std::string& tx = cache.put(T.at(i), h); ps.push_back({h, &tx}); t.push_back(Value::str(h)); }
            rb.set(key("t"), makeArr(std::move(t)));
            r = rb.build();
        };
        // always: written even when the room is used up; fav, stars: the marks of a version
        auto add = [&](const std::string& id, const std::string& parent, const History::State& s, const char* kind, bool always = false, bool fav = false, int stars = 0) {
            std::vector<std::pair<std::string, const std::string*>> ps; Value r;
            hashes(s.root, ps, r);
            double need = 0; std::unordered_map<std::string, bool> fresh;
            for (auto& p : ps) if (!got.count(p.first) && fresh.emplace(p.first, true).second) need += (double)p.second->size();
            if (need > room && !always) return false;
            room -= need;
            for (auto& p : ps) if (got.emplace(p.first, true).second) { hs.push_back(p.first); pieces.push_back(p); }
            for (auto& p : ps) hs.push_back(p.first);
            Value T = s.root.get("tracks"); double cl = 0, no = 0;
            for (uint32_t i = 0; i < T.size(); i++) {
                Value C = T.at(i).get("clips"); cl += C.size();
                for (uint32_t k = 0; k < C.size(); k++) no += C.at(k).get("notes").size();
            }
            ObjBuilder st; st.set(key("tr"), Value::num(T.size())); st.set(key("cl"), Value::num(cl)); st.set(key("no"), Value::num(no)); st.set(key("bpm"), s.root.get("bpm"));
            ObjBuilder n; n.set(key("id"), Value::str(id)); n.set(key("p"), parent.empty() ? Value() : Value::str(parent));
            n.set(key("t"), Value::num(std::round(s.time * 1000))); n.set(key("k"), Value::str(kind)); n.set(key("l"), Value::str(s.label));
            n.set(key("fav"), Value::num(fav ? 1 : 0)); if (stars) n.set(key("sr"), Value::num(stars)); n.set(key("st"), st.build()); n.set(key("r"), r);
            nodes.push_back(n.build());
            return true;
        };
        const auto& U = info.history->undo; const auto& R = info.history->redo;
        headId = std::string(kStepId) + "0";
        auto uid = [&](size_t back) { return kStepId + std::string("u") + std::to_string(back); };   // 1 = the newest step
        add(headId, U.empty() ? "" : uid(1), {song, "", (double)now / 1000}, "save");
        size_t nu = 0, nr = 0;
        bool more = true;
        while (more && (nu < U.size() || nr < R.size())) {               // nearest first, both ways in turn
            more = false;
            if (nu < U.size() && add(uid(nu + 1), nu + 1 < U.size() ? uid(nu + 2) : "", U[U.size() - 1 - nu], "undo")) { nu++; more = true; }
            if (nr < R.size() && add(kStepId + std::string("r") + std::to_string(nr + 1), nr ? kStepId + std::string("r") + std::to_string(nr) : headId, R[nr], "undo")) { nr++; more = true; }
        }
        for (size_t i = nu; i-- > 0;) undo.push_back(Value::str(uid(i + 1)));
        undo.push_back(Value::str(headId));
        for (size_t i = 0; i < nr; i++) redo.push_back(Value::str(kStepId + std::string("r") + std::to_string(i + 1)));
        Value OI, N; std::string it, e3;
        if (haveOld && oz.find(kHistory) && oz.get(kHistory, kMaxHistory, it, e3) && json::read(it, OI, e3, fileJson())) N = OI.get("nodes");
        if (info.history->allVersions) {
            // the Time Machine's list: named ones and hearts always, then the daily ones, then the newest while there is room
            const auto& V = info.history->versions;
            std::unordered_map<std::string, Value> inOld;
            for (uint32_t i = 0; i < N.size(); i++) inOld[std::string(N.at(i).get("id").str())] = N.at(i);
            auto rank = [&](const History::Version& v) {
                if (v.kind == "named" || v.fav || v.stars) return 0;
                auto o = inOld.find(v.id);
                return o != inOld.end() && o->second.get("dy").isStr() ? 1 : 2;
            };
            std::vector<size_t> order(V.size());
            for (size_t i = 0; i < V.size(); i++) order[i] = i;
            std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { int x = rank(V[a]), y = rank(V[b]); return x != y ? x < y : V[a].time > V[b].time; });
            std::unordered_map<std::string, std::string> up;             // id -> parent, of every version
            std::unordered_map<std::string, bool> written;
            for (auto& v : V) up[v.id] = v.parent;
            const size_t first = nodes.size();
            for (size_t i : order) {
                const auto& v = V[i];
                if (v.id.empty() || v.id.rfind(kStepId, 0) == 0 || written.count(v.id)) continue;
                const bool always = rank(v) == 0;
                auto o = inOld.find(v.id);
                if (o == inOld.end()) {
                    if (v.root.isObj() && add(v.id, v.parent, {v.root, v.label, v.time}, v.kind.c_str(), always, v.fav, v.stars)) written[v.id] = true;
                    continue;
                }
                Value n = o->second, r = n.get("r"), t = r.get("t");     // its pieces are copied as they are
                std::vector<std::string> ps{std::string(r.get("m").str())};
                for (uint32_t j = 0; j < t.size(); j++) ps.push_back(std::string(t.at(j).str()));
                double need = 0; bool all = true; std::unordered_map<std::string, bool> fresh;
                for (auto& h : ps) {
                    if (got.count(h) || oldPieces.count("obj/" + h) || !fresh.emplace(h, true).second) continue;
                    const zip::Entry* e = oz.find("obj/" + h);
                    if (!e) all = false; else need += (double)e->csize;
                }
                if (!all || (need > room && !always)) continue;
                room -= need;
                for (auto& f : fresh) oldPieces["obj/" + f.first] = true;
                const std::string_view k = n.get("k").str();
                if (v.kind == "named") n = objWith(n, key("k"), Value::str("named"));
                else if (k == "undo" || k == "branch") n = objWith(n, key("k"), Value::str("auto"));   // the web app's steps: versions now
                n = objWith(n, key("l"), Value::str(v.label));
                n = objWith(n, key("fav"), Value::num(v.fav ? 1 : 0));
                n = v.stars ? objWith(n, key("sr"), Value::num(v.stars)) : objWithout(n, key("sr"));
                nodes.push_back(n);
                written[v.id] = true;
            }
            std::unordered_map<std::string, size_t> place;               // in the file as in the list, oldest first
            for (size_t i = 0; i < V.size(); i++) place[V[i].id] = i;
            std::sort(nodes.begin() + (std::ptrdiff_t)first, nodes.end(), [&](const Value& a, const Value& b) { return place[std::string(a.get("id").str())] < place[std::string(b.get("id").str())]; });
            // one whose parent has no place hangs from the nearest one above that has
            for (size_t i = first; i < nodes.size(); i++) {
                std::string p = up[std::string(nodes[i].get("id").str())];
                for (size_t k = 0; !p.empty() && !written.count(p) && k <= V.size(); k++) { auto q = up.find(p); p = q == up.end() ? std::string() : q->second; }
                nodes[i] = objWith(nodes[i], key("p"), p.empty() || !written.count(p) ? Value() : Value::str(p));
            }
        } else {                                                         // versions an earlier app kept in the file stay in it, with their pieces
            for (uint32_t i = 0; i < N.size(); i++) {
                Value n = N.at(i), r = n.get("r"), t = r.get("t"); std::string id(n.get("id").str()), k(n.get("k").str());
                if (id.empty() || id.rfind(kStepId, 0) == 0 || !r.get("m").isStr()) continue;
                nodes.push_back(k == "undo" || k == "branch" ? objWith(n, key("k"), Value::str("auto")) : n);
                oldPieces["obj/" + std::string(r.get("m").str())] = true;
                for (uint32_t j = 0; j < t.size(); j++) oldPieces["obj/" + std::string(t.at(j).str())] = true;
            }
        }
        ObjBuilder ib; ib.set(key("v"), Value::num(1)); ib.set(key("head"), Value::str(headId)); ib.set(key("nodes"), makeArr(std::move(nodes)));
        ib.set(key("undo"), makeArr(std::move(undo))); ib.set(key("redo"), makeArr(std::move(redo)));
        Value pa = OI.get("pa"); ib.set(key("pa"), pa.isObj() ? pa : emptyObj());
        hist = json::toText(ib.build());
    }
    const bool ownHistory = info.history || info.noHistory;
    // front group (stored): mimetype, previews, info.json, cover
    w.add("mimetype", kMime, false);
    auto renewed = [&](const std::string& n) { for (auto& p : info.parts) if (p.name == n) return true; return false; };
    for (auto& p : info.parts) if (p.name.rfind("preview/", 0) == 0) w.add(p.name, p.bytes, false);
    if (haveOld) for (auto& e : oz.entries()) if (!info.noPictures && e.name.rfind("preview/", 0) == 0 && !renewed(e.name)) w.addRaw(e, oz.raw(e));
    Value infoV;
    if (haveOld) { std::string it, e3; if (oz.get("info.json", 16384, it, e3)) json::read(it, infoV, e3, fileJson()); }
    if (!infoV.isObj()) infoV = emptyObj();
    infoV = objWith(infoV, kName, Value::str(info.name));
    infoV = objWith(infoV, key("bpm"), Value::num(std::round(song.get("bpm").num() * 1000) / 1000));
    infoV = objWith(infoV, kTracks, Value::num((double)tracks.size()));
    infoV = objWith(infoV, key("saved"), Value::str(isoTime(now)));
    infoV = objWith(infoV, key("app"), Value::str("Fortuan " + info.version));
    w.add("info.json", json::toText(infoV), false);
    // the cover: a new picture replaces the old one; a song whose info names no cover any more drops it
    bool newCover = false;
    for (auto& p : info.parts) if (p.name.rfind("cover/", 0) == 0) { w.add(p.name, p.bytes, false); newCover = true; }
    Value cid = song.get("info").get("coverId");
    if (haveOld && !newCover && cid.isStr() && !cid.str().empty())
        for (auto& e : oz.entries()) if (e.name.rfind("cover/", 0) == 0) w.addRaw(e, oz.raw(e));
    // the song's pieces, then every other old entry as it is
    for (auto& p : pieces) { std::string n = "obj/" + p.first; if (!w.has(n) && !w.add(n, *p.second, true)) { err = "cannot write " + n; return false; } }
    if (haveOld) for (auto& e : oz.entries()) {
        if (e.name == "mimetype" || e.name == "info.json" || e.name == "manifest.json" || e.name.rfind("cover/", 0) == 0 || (info.noPictures && e.name.rfind("preview/", 0) == 0) || w.has(e.name)) continue;
        if (ownHistory && (e.name.rfind("history/", 0) == 0 || (e.name.rfind("obj/", 0) == 0 && !oldPieces.count(e.name)))) continue;   // pieces nothing names any more
        if (!w.addRaw(e, oz.raw(e))) { err = "cannot copy " + e.name; return false; }
    }
    if (!hist.empty() && !w.add(kHistory, hist, true)) { err = "cannot write the undo history"; return false; }
    for (auto& p : info.parts) if (!w.has(p.name) && !w.add(p.name, p.bytes, false)) { err = "cannot write " + p.name; return false; }
    // manifest: the old one updated in place, or a new one
    ObjBuilder rb;
    rb.set(key("m"), Value::str(mh)); rb.set(key("t"), makeArr(std::move(th))); rb.set(key("k"), makeArr(std::move(keys))); rb.set(key("tn"), makeArr(std::move(tn)));
    Value rootV = rb.build();
    ObjBuilder wb; wb.set(key("app"), Value::str("Fortuan 4:2:1")); wb.set(key("version"), Value::str(info.version));
    wb.set(key("platform"), Value::str(info.platform.empty() ?
#ifdef __APPLE__
        "mac"
#elif defined(_WIN32)
        "win"
#else
        "linux"
#endif
        : info.platform));
    Value M = haveOld && old->manifest.isObj() ? old->manifest : Value();
    if (!M.isObj()) {
        ObjBuilder b;
        b.set(key("format"), Value::str("fortuan-song")); b.set(key("formatVersion"), Value::num(kFormat)); b.set(key("minReader"), Value::num(kFormat));
        b.set(key("songSchema"), Value::num(kSongSchema)); b.set(key("required"), emptyArr()); b.set(key("writer"), Value());
        b.set(key("fileId"), Value::str(uuid())); b.set(key("saveSeq"), Value::num(0)); b.set(key("created"), Value::str(isoTime(now)));
        b.set(key("saved"), Value()); b.set(key("name"), Value::str(info.name)); b.set(key("root"), Value()); b.set(key("view"), Value());
        b.set(key("head"), Value()); b.set(key("audio"), emptyArr()); b.set(key("counts"), emptyObj()); b.set(key("rest"), emptyObj());
        M = b.build();
    }
    M = objWith(M, key("writer"), wb.build());
    {
        Value A = M.get("audio"); std::vector<Value> al;
        for (uint32_t i = 0; i < A.size(); i++) al.push_back(A.at(i));
        bool grew = false;
        for (auto& p : info.parts) {
            if (!p.audio.isObj()) continue;
            std::string id(p.audio.get("id").str()); bool have = false;
            for (auto& a : al) if (std::string(a.get("id").str()) == id) have = true;
            if (!have) { al.push_back(p.audio); grew = true; }
        }
        if (grew) M = objWith(M, key("audio"), makeArr(std::move(al)));
    }
    M = objWith(M, key("saveSeq"), Value::num(M.get("saveSeq").num() + 1));
    M = objWith(M, key("saved"), Value::str(isoTime(now)));
    M = objWith(M, key("name"), Value::str(info.name));
    M = objWith(M, key("root"), rootV);
    M = objWith(M, key("view"), vtext ? Value::str(vh) : Value());
    if (ownHistory) M = objWith(M, key("head"), headId.empty() ? Value() : Value::str(headId));
    Value counts = M.get("counts"); if (!counts.isObj()) counts = emptyObj();
    counts = objWith(counts, kTracks, Value::num((double)tracks.size()));
    M = objWith(M, key("counts"), counts);
    w.add("manifest.json", json::toText(M), true);
    w.finish();
    cache.keepOnly(hs);
    out = std::move(w.bytes());
    return true;
}

// ---- writing the file without ever losing the last good copy (spec 7.1 with the Opus review items 2 to 4)
inline std::string dirOf(const std::string& p) { size_t i = p.find_last_of("/\\"); return i == std::string::npos ? std::string(".") : p.substr(0, i); }
inline std::string baseOf(const std::string& p) { size_t i = p.find_last_of("/\\"); return i == std::string::npos ? p : p.substr(i + 1); }
#ifdef _WIN32
inline std::wstring wpath(const std::string& u) {
    int n = MultiByteToWideChar(CP_UTF8, 0, u.data(), (int)u.size(), nullptr, 0);
    std::wstring w((size_t)(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, u.data(), (int)u.size(), &w[0], n);
    return w;
}
inline bool exists(const std::string& p) { return GetFileAttributesW(wpath(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
inline bool makeDir(const std::string& p) { return CreateDirectoryW(wpath(p).c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS; }
inline bool copyFile(const std::string& a, const std::string& b) { return CopyFileW(wpath(a).c_str(), wpath(b).c_str(), FALSE) != 0; }
inline bool removeFile(const std::string& p) { return DeleteFileW(wpath(p).c_str()) != 0; }
inline bool writeSync(const std::string& path, const std::string& data) {
    HANDLE h = CreateFileW(wpath(path).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = true; size_t off = 0;
    while (ok && off < data.size()) { DWORD wr = 0, want = (DWORD)std::min<size_t>(data.size() - off, 1u << 30); ok = WriteFile(h, data.data() + off, want, &wr, nullptr) && wr > 0; off += wr; }
    if (ok) ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    return ok;
}
inline bool replace(const std::string& tmp, const std::string& path) {
    for (int i = 0; i < 30; i++) {           // antivirus, sync clients and the indexer hold files for a moment: retry for 3 s
        if (MoveFileExW(wpath(tmp).c_str(), wpath(path).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        Sleep(100);
    }
    return false;
}
#else
inline bool exists(const std::string& p) { struct stat st; return ::stat(p.c_str(), &st) == 0; }
inline bool makeDir(const std::string& p) { return ::mkdir(p.c_str(), 0755) == 0 || errno == EEXIST; }
inline bool writeSync(const std::string& path, const std::string& data) {
    int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    size_t off = 0; bool ok = true;
    while (off < data.size()) { ssize_t n = ::write(fd, data.data() + off, data.size() - off); if (n < 0) { if (errno == EINTR) continue; ok = false; break; } off += (size_t)n; }
#ifdef __APPLE__
    if (ok) ok = fcntl(fd, F_FULLFSYNC) == 0 || fsync(fd) == 0;
#else
    if (ok) ok = fsync(fd) == 0;
#endif
    ::close(fd);
    return ok;
}
inline bool copyFile(const std::string& a, const std::string& b) { std::string d; return readFile(a, d) && writeSync(b, d); }
inline bool removeFile(const std::string& p) { return ::unlink(p.c_str()) == 0; }
inline bool replace(const std::string& tmp, const std::string& path) {
    if (::rename(tmp.c_str(), path.c_str()) != 0) return false;
    int dfd = ::open(dirOf(path).c_str(), O_RDONLY);
    if (dfd >= 0) { fsync(dfd); ::close(dfd); }
    return true;
}
#endif

// writes bytes to path: temp ".~<name>.<8 hex>.nosync" beside it, the previous file copied into "<song> backups/"
// (keeping `keep`), then the swap. A crash at any moment leaves the old file or the new one whole.
inline bool writeFile(const std::string& path, const std::string& bytes, int keep, std::string& err) {
    std::string dir = dirOf(path), name = baseOf(path);
    char hx[9]; std::random_device rd; snprintf(hx, sizeof hx, "%08x", (unsigned)rd());
    std::string tmp = dir + "/.~" + name + "." + hx + ".nosync";
    if (!writeSync(tmp, bytes)) { err = "cannot write " + tmp; removeFile(tmp); return false; }
    if (keep > 0 && exists(path)) {
        std::string stem = name.size() > 4 && name.compare(name.size() - 4, 4, ".421") == 0 ? name.substr(0, name.size() - 4) : name;
        std::string bdir = dir + "/" + stem + " backups";
        if (makeDir(bdir)) {
            for (int k = keep; k >= 2; k--) {
                std::string a = bdir + "/" + stem + " " + std::to_string(k - 1) + ".421", b = bdir + "/" + stem + " " + std::to_string(k) + ".421";
                if (exists(a)) { removeFile(b); copyFile(a, b); }
            }
            copyFile(path, bdir + "/" + stem + " 1.421");
        }
    }
    if (!replace(tmp, path)) { err = "cannot replace " + path; removeFile(tmp); return false; }
    return true;
}

inline bool save(const std::string& path, const Value& song, const Value& view, const Song* old, const SaveInfo& info, PieceCache& cache, std::string& err, int keepBackups = 3) {
    std::string bytes;
    if (!pack(song, view, old, info, cache, bytes, err)) return false;
    return writeFile(path, bytes, keepBackups, err);
}

}  // namespace pf
}  // namespace fm
