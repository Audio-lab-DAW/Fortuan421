// Fortuan Native: clips as audio. Bounce in place, Consolidate, Join on audio and Paste as audio render the picked clips
// track by track (renderPart), then lay everything down as one undo step (placeAudio). Bounce (bounceSelected) is the one
// command that picks the right one for what is selected; whole tracks and groups go through cmds::bounceTrack.
#include <algorithm>
#include <memory>

#include "arrange/arrange.h"
#include "cmds/track_menu.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "rest/clip_menu.h"
#include "rest/rest.h"
#include "rest/rest_util.h"

namespace fn::rest {
namespace {

struct Span {  // the picked clips of one track
  std::string track, name, clipName;
  double a = 1e300, b = -1e300;
  std::vector<std::string> ids;    // all of them
  std::vector<std::string> heard;  // Join: without the muted ones, whose place stays silent
  files::Pcm pcm;
};
using Spans = std::vector<Span>;

enum Kind { kAudio = 1, kMidi = 2 };
Spans spansOf(const song::Song& S, const std::vector<std::string>& ids, int kinds) {  // in the order of the tracks
  Spans out;
  for (const song::Track& t : S.tracks) {
    Span s;
    s.track = t.id;
    s.name = t.name;
    for (const song::Clip& c : t.clips) {
      if (!(kinds & (c.midi ? kMidi : kAudio)) || std::find(ids.begin(), ids.end(), c.id) == ids.end()) continue;
      if (c.start < s.a) s.clipName = c.name.empty() ? t.name : c.name;
      s.a = std::min(s.a, c.start);
      s.b = std::max(s.b, c.start + c.len);
      s.ids.push_back(c.id);
    }
    if (!s.ids.empty()) out.push_back(std::move(s));
  }
  return out;
}

double tailOf(const song::Song& S, const std::string& track) {  // seconds: echoes and reverbs ring on
  const fm::Value F = S.trackValue(S.trackIndex(track)).get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    const std::string ty(F.at(i).get("type").str());
    for (const char* k : {"reverb", "hall", "conv", "blur", "clouds", "bhole", "delay", "echo", "dly"}) if (ty.find(k) != std::string::npos) return 6;
  }
  return 1;
}

bool gBusy = false;
void over(AppCore& app) {
  gBusy = false;
  if (app.arrangement()) app.arrangement()->making("");
}

// renders each span, then `land` for each and one undo step of all of it; nothing is changed when one fails
void renderAll(AppCore& app, std::shared_ptr<Spans> L, size_t i, bool fx, bool level, const char* label, std::function<bool(const Span&)> land, std::function<void(int)> done,
               std::function<bool()> also = {}) {  // also: an edit that belongs to the same undo step
  AppCore* ap = &app;
  song::Song* S = songOf(app);
  if (!S) { over(app); return; }
  if (i == L->size()) {
    over(app);
    ui::ArrangeScreen* A = app.arrangement();
    const size_t steps = S->history().undoSteps().size();
    std::vector<std::string> made;
    int n = 0;
    for (const Span& s : *L)
      if (land(s)) { ++n; for (auto& id : A->selected()) made.push_back(id); }
    if (n && also && also()) for (auto& id : A->selected()) if (std::find(made.begin(), made.end(), id) == made.end()) made.push_back(id);
    if (n && S->history().undoSteps().size() > steps + 1) S->squashSince(steps, label);
    if (n) A->select(made, false);
    if (n) done(n);
    return;
  }
  gBusy = true;
  Span& s = (*L)[i];
  if (S->trackIndex(s.track) < 0) { over(app); return; }  // deleted meanwhile
  app.arrangement()->making(s.track, ui::Sign::Press);
  song::Song::BouncePart part;
  part.tracks = {s.track};
  part.clips = s.heard.empty() ? s.ids : s.heard;
  part.fx = fx;
  part.level = level;
  renderPart(app, part, s.a, s.b, fx ? tailOf(*S, s.track) : 0, [=](files::Pcm a) {
    (*L)[i].pcm = std::move(a);
    renderAll(*ap, L, i + 1, fx, level, label, land, done, also);
  }, [ap] { over(*ap); });
}

bool start(AppCore& app, Spans L, bool fx, bool level, const char* label, std::function<bool(const Span&)> land, std::function<void(int)> done, std::function<bool()> also = {}) {
  if (gBusy) { app.ui().notify("A bounce is still running", 0); return false; }
  app.ui().notify("Bouncing…", 0);
  renderAll(app, std::make_shared<Spans>(std::move(L)), 0, fx, level, label, std::move(land), std::move(done), std::move(also));
  return true;
}

}  // namespace

bool bounceInPlace(AppCore& app, const std::vector<std::string>& ids) {
  song::Song* S = songOf(app);
  if (!S) return false;
  Spans L = spansOf(*S, ids, kAudio | kMidi);
  if (L.empty()) return false;
  AppCore* ap = &app;
  const std::string to = L[0].name + " (bounced)";
  return start(app, std::move(L), true, false, "Bounce in place", [ap](const Span& s) {
    Placed p;
    p.name = s.clipName + " bounce";
    p.src = s.track;
    p.trackName = s.name + " (bounced)";
    p.at = s.a;
    p.keepLevel = true;
    p.mute = s.ids;
    return placeAudio(*ap, s.pcm, p, "Bounce in place");
  }, [ap, to](int n) {
    ap->ui().notify(n == 1 ? "Bounced with the track's devices onto \"" + to + "\". The original is muted." : "Bounced the clips of " + std::to_string(n) + " tracks, each onto a new track below. The originals are muted.", 1);
  });
}

bool consolidateClips(AppCore& app, const std::vector<std::string>& ids) {
  song::Song* S = songOf(app);
  if (!S) return false;
  Spans L = spansOf(*S, ids, kAudio);
  L.erase(std::remove_if(L.begin(), L.end(), [](const Span& s) { return s.ids.size() < 2; }), L.end());
  if (L.empty()) { app.ui().notify("Select two or more audio clips on one track to consolidate", 0); return false; }
  size_t clips = 0;
  for (auto& s : L) clips += s.ids.size();
  AppCore* ap = &app;
  return start(app, std::move(L), false, true, "Consolidate", [ap](const Span& s) {
    Placed p;
    p.name = s.clipName + " (consolidated)";
    p.src = p.dst = s.track;
    p.at = s.a;
    p.len = s.b - s.a;
    p.remove = s.ids;
    return placeAudio(*ap, s.pcm, p, "Consolidate");
  }, [ap, clips](int n) { ap->ui().notify("Consolidated " + std::to_string(clips) + " clips into " + (n == 1 ? "one" : "one on each of " + std::to_string(n) + " tracks"), 1); });
}

// Join (ArrangeScreen::glueIds): the audio in `render` becomes one new recording per track, the gaps and muted clips silent;
// the notes and uncut recordings among `all` are joined in the same undo step
bool joinAudio(AppCore& app, const std::vector<std::string>& render, const std::vector<std::string>& all) {
  song::Song* S = songOf(app);
  if (!S) return false;
  Spans L = spansOf(*S, render, kAudio);
  if (L.empty()) return false;
  for (Span& s : L)
    for (const std::string& id : s.ids) if (int t, c; S->findClip(id, t, c) && !S->tracks[t].clips[c].mute) s.heard.push_back(id);
  AppCore* ap = &app;
  std::vector<std::string> rest;
  for (const std::string& id : all) if (std::find(render.begin(), render.end(), id) == render.end()) rest.push_back(id);
  return start(app, std::move(L), false, true, "Join clips", [ap](const Span& s) {
    Placed p;
    p.name = s.clipName;
    p.src = p.dst = s.track;
    p.at = s.a;
    p.len = s.b - s.a;
    p.remove = s.ids;
    if (!placeAudio(*ap, s.pcm, p, "Join clips")) return false;
    if (s.heard.empty() && songOf(*ap)->muteClips(ap->arrangement()->selected())) ap->arrangement()->edited();  // they were all muted
    return true;
  }, [ap, clips = all.size()](int) { ap->ui().notify("Joined " + std::to_string(clips) + " clips", 1); }, [ap, rest] {
    song::Song* S = songOf(*ap);
    if (rest.size() < 2 || !S->glueClips(rest)) return false;
    std::vector<std::string> left;
    int t, c;
    for (auto& id : rest) if (S->findClip(id, t, c)) left.push_back(id);
    ap->arrangement()->select(left, false);
    ap->arrangement()->edited();
    return true;
  });
}

bool pasteAsAudio(AppCore& app) {
  song::Song* S = songOf(app);
  ui::ArrangeScreen* A = app.arrangement();
  if (!S) { needSong(app); return false; }
  if (A->clipboard().empty()) { app.ui().notify("Copy one or more clips first", 0); return false; }
  std::vector<std::string> ids;
  for (const fm::Value& v : A->clipboard()) ids.push_back(std::string(v.get("id").str()));
  Spans L = spansOf(*S, ids, kAudio | kMidi);
  if (L.empty()) { app.ui().notify("The copied clips are no longer in the song. Copy them instead of cutting them, then paste as audio.", 2); return false; }
  double first = 1e300;
  for (auto& s : L) first = std::min(first, s.a);
  const double at = A->snapBeat(A->cursor(), false) - first;
  // one track's clips land on the selected audio track; else each on a new track below its own
  std::string dst;
  if (L.size() == 1 && A->selTrack >= 0 && A->selTrack < (int)S->tracks.size() && S->tracks[A->selTrack].kind == "audio" && !S->tracks[A->selTrack].frozen) dst = S->tracks[A->selTrack].id;
  if (dst == L[0].track) dst.clear();  // its own track's effects would run twice
  AppCore* ap = &app;
  return start(app, std::move(L), true, true, "Paste as audio", [ap, at, dst](const Span& s) {
    Placed p;
    p.name = s.clipName + " (audio)";
    p.src = s.track;
    p.dst = dst;
    p.trackName = s.name + " (audio)";
    p.at = s.a + at;
    return placeAudio(*ap, s.pcm, p, "Paste as audio");
  }, [ap](int) { ap->ui().notify("Pasted as audio", 1); });
}

bool bounceSelected(AppCore& app) {
  song::Song* S = songOf(app);
  ui::ArrangeScreen* A = app.arrangement();
  if (!S) { needSong(app); return false; }
  if (const auto sel = A->selected(); !sel.empty()) {
    int t, c;
    if (sel.size() == 1 && S->findClip(sel[0], t, c) && S->tracks[t].clips[c].midi) { openMidiBounce(app, sel[0]); return true; }
    return bounceInPlace(app, sel);
  }
  if (A->selTrack >= 0 && A->selTrack < (int)S->tracks.size()) {
    if (S->tracks[A->selTrack].frozen) { app.ui().notify("Unfreeze the track first", 0); return false; }
    return cmds::bounceTrack(app, A->selTrack);
  }
  app.ui().notify("Select clips, a track or a group to bounce", 0);
  return false;
}

void installBounce(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  C("edit.bounce", "Bounce", "Edit", "bounce render audio clips track group in place freeze", [ap] { bounceSelected(*ap); });
  C("edit.pasteAudio", "Paste as audio", "Edit", "paste bounce render midi audio copy", [ap] { pasteAsAudio(*ap); });
  app.arrangement()->glueAudio = [ap](const std::vector<std::string>& render, const std::vector<std::string>& all) { return joinAudio(*ap, render, all); };
}

}  // namespace fn::rest
