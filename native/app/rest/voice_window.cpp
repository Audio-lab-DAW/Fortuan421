// Fortuan Native: Split into tracks (number 41 of the shortcuts list, 24 Dec 2026). The selected MIDI clips go apart, chords by
// voice, a drum clip by drum; the small window asks how, and what becomes of the first clips (it remembers that).
#include <algorithm>
#include <memory>

#include "arrange/arrange.h"
#include "rest/key_voice_windows.h"
#include "song/voice_split.h"

namespace fn::rest {
using ui::Label;

namespace {
constexpr const char* kPref = "clip.splitVoices.first";

class VoiceSheet : public Sheet {
 public:
  VoiceSheet(ui::ArrangeScreen* a, std::vector<std::string> ids, VoiceHooks h) : Sheet("Split into tracks", 380), fA(a), fHooks(std::move(h)), fIds(std::move(ids)) {
    song::Song* S = a->song();
    fHow.drums = song::drumClips(*S, fIds);
    fHow.remove = fHooks.remove;
    View* o = line("One track");
    fVoice = o->add<ui::Button>("Per voice", [this] { fHow.drums = false; show(); });
    fDrum = o->add<ui::Button>("Per drum", [this] { fHow.drums = true; show(); });
    fVoice->tip = "The highest note of each chord on the first track, the lowest on the last";
    fDrum->tip = "Every key on a track of its own";
    song::VoiceSplit v;
    fMost = song::voicePlan(*S, fIds, v).most;
    fCount = line("Voices");
    for (int n = 2; n <= fMost; ++n) fN.push_back(fCount->add<ui::Button>(std::to_string(n), [this, n] { fHow.voices = n; show(); }));
    fHow.voices = std::max(2, fMost);
    View* c = line("The first clip");
    fMute = c->add<ui::Button>("Muted", [this] { first(false); });
    fRemove = c->add<ui::Button>("Removed", [this] { first(true); });
    fText = body->add<Label>("", 1, Label::Lab);
    fText->lines(4);
    View* e = body->add<View>();
    e->row().gap(6);
    e->add<View>()->grow();
    e->add<ui::Button>("Cancel", [this] { close(); });
    fGo = e->add<ui::Button>("Split", [this] { go(); });
    show();
  }
  std::string describe() const override { return "Split into tracks window"; }

 private:
  View* line(const char* name) {
    View* r = body->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<Label>(name, 1, Label::Lab)->oneLine().width(84).shrink(0);
    return r;
  }
  void first(bool remove) {
    fHow.remove = remove;
    if (fHooks.remember) fHooks.remember(remove);
    show();
  }
  void show() {
    song::Song* S = fA->song();
    if (!S) return;
    const song::VoicePlan P = song::voicePlan(*S, fIds, fHow);
    fVoice->setOn(!fHow.drums);
    fDrum->setOn(fHow.drums);
    fMute->setOn(!fHow.remove);
    fRemove->setOn(fHow.remove);
    fCount->setHidden(fHow.drums || fMost < 3);
    for (size_t i = 0; i < fN.size(); ++i) fN[i]->setOn((int)i + 2 == fHow.voices);
    std::string s;
    if (P.of.empty()) s = P.many ? "There are too many different notes for one track each." : fHow.drums ? "These clips play one drum only." : "These clips play one note at a time.";
    else {
      s = std::to_string(P.tracks) + " new tracks with the same instrument: ";
      size_t n = 0;
      for (auto& o : P.of) for (auto& nm : o.names) {
        if (n == 8) { s += " …"; ++n; break; }
        if (n > 8) break;
        s += (n++ ? ", " : "") + S->tracks[(size_t)o.track].name + " " + nm;
      }
    }
    if (P.frozen) s += (s.back() == '.' ? " " : ". ") + std::string("Clips on frozen tracks stay as they are.");
    fText->setText(s);
    fGo->setEnabled(!P.of.empty());
    relayout();
  }
  void go() {
    ui::ArrangeScreen* A = fA;
    song::Song* S = A->song();
    if (!S) return;
    const auto say = fHooks.say;
    const song::VoiceSplit how = fHow;
    const song::VoicePlan P = song::voicePlan(*S, fIds, how);
    const auto made = S->splitVoices(fIds, how);
    close();
    if (made.empty()) return;
    A->edited(true);
    A->select(made, false);
    if (say) say("Split into " + std::to_string(P.tracks) + " tracks" + (how.remove ? "" : P.clips == 1 ? ". The first clip is muted." : ". The first clips are muted."));
  }
  ui::ArrangeScreen* fA;
  VoiceHooks fHooks;
  std::vector<std::string> fIds;
  song::VoiceSplit fHow;
  int fMost = 1;
  ui::Button *fVoice, *fDrum, *fMute, *fRemove, *fGo;
  std::vector<ui::Button*> fN;
  View* fCount;
  Label* fText;
};
}  // namespace

std::unique_ptr<Sheet> voiceWindow(ui::ArrangeScreen* a, std::vector<std::string> ids, VoiceHooks h) { return std::make_unique<VoiceSheet>(a, std::move(ids), std::move(h)); }

void installVoices(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  app.frame().prefs.define(kPref, frame::Json(std::string("mute")));
  C("clip.splitVoices", "Split the selected clips into tracks, by voice or by drum…", "Edit", "split tracks voice voices chord high middle low drum explode separate", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) { needSong(*ap); return; }
    std::vector<std::string> ids;
    bool frozen = false;
    for (const auto& id : ap->arrangement()->selected()) {
      int t, c;
      if (!S->findClip(id, t, c) || !S->tracks[(size_t)t].clips[(size_t)c].midi) continue;
      if (S->tracks[(size_t)t].frozen) frozen = true;
      else ids.push_back(id);
    }
    if (ids.empty()) { ap->ui().notify(frozen ? "Unfreeze the track first" : "Select one or more MIDI clips first", 0); return; }
    ids = S->freeOf(ids);  // a locked clip stays whole (its note says so)
    if (ids.empty()) return;
    VoiceHooks h;
    h.remove = ap->frame().prefs.text(kPref) == "remove";
    h.remember = [ap](bool remove) { ap->frame().prefs.set(kPref, frame::Json(std::string(remove ? "remove" : "mute"))); };
    h.say = [ap](const std::string& text) { ap->ui().notify(text, 1); };
    openSheet(*ap, "split-voices", voiceWindow(ap->arrangement(), std::move(ids), std::move(h)));
  });
}

}  // namespace fn::rest
