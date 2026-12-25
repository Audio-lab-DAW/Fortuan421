// Fortuan Native: Settings > Mixer (Ilja, 22 Dec 2026: "a wall of text", the speed of the levels was not to be found;
// 23 Dec: too many squares). The channel picture, the pictures above the fader and the fader designs are pictures to click;
// every plain switch, choice and size is one line in a strip (settings_visual.cpp). The settings are the schema's, as everywhere: search still lists them as rows, and "Reset this page" knows them all.
// The controls are the ones of the Mixer's own ⚙ menu (mixer/mixer_look.h); a right-click on one puts it back to its default.
#include <cstdlib>

#include "frame/settings.h"
#include "frame/settings_look.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer_look.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;
namespace {

class MixerPage : public View {
 public:
  MixerPage(Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) : fP(p) {
    gap(14);
    MixBind b;
    b.get = [this, &p](const std::string& id) {
      if (id == "pic.on") {  // the small channel's Picture: None is the picture switched off
        const std::string v = p.text("mixer.picture");
        if (v != "0") fPic = v;
        return std::string(v == "0" ? "0" : "1");
      }
      const Json v = p.get(id);
      if (v.type == Json::Bool) return std::string(v.boolean() ? "1" : "0");
      return v.type == Json::Str ? v.str() : v.dump();
    };
    b.set = [this, &p](const std::string& id, const std::string& v) {
      if (id == "pic.on") { p.set("mixer.picture", Json(v == "1" ? fPic : std::string("0"))); return; }
      const Json was = p.get(id);
      p.set(id, was.type == Json::Bool ? Json(v == "1") : was.type == Json::Str ? Json(v) : Json(std::atof(v.c_str())));
    };
    b.changed = [&p](const std::string& id) { return id == "pic.on" ? p.text("mixer.picture") == "0" : !p.isDefault(id); };
    b.menu = [this](const std::string& part, SkPoint at) {
      const std::string id = part == "pic.on" ? "mixer.picture" : part;
      ui::MenuItem m;
      m.label = "Put back to the default";
      m.disabled = fP.isDefault(id);
      m.run = [&p = fP, id] { p.reset(id); };
      openMenu(*window(), {m}, at);
    };
    auto text = [&p](const char* id) { return p.text(id); };

    // The channel itself at the left: a click on a part shows or hides it. Beside it the plain switches and choices, one
    // line each with the Mixer's own small picture (Ilja, 23 Dec 2026: fewer squares; the channel and the fader designs stay).
    // The speed of the levels is the first line.
    View* two = add<View>();
    two->row().wrap().gap(18);
    View* left = two->add<View>();
    left->gap(14);
    View* c = card("A channel shows", {}, left);
    c->tip = "Click a part to show or hide it";
    c->add<ChannelMap>(b, false, 262.f);
    c = card("The Master shows", {}, left);
    c->add<ChannelMap>(b, true, 262.f);
    View* col = two->add<View>();
    col->gap(14).grow(1).shrink(1);
    YGNodeStyleSetFlexBasis(col->node(), 330);
    YGNodeStyleSetMinWidth(col->node(), 330);
    addStripSection(col, "mixer", "Levels", {"mixer.levelShows", "mixer.scaleNumbers", "mixer.meterBallistics", "mixer.peakHold", "mixer.levelWells"}, p, addRow);
    addStripSection(col, "mixer", "Channels",
                    {"mixer.pinMaster", "mixer.clipFlash", "mixer.groupBand", "mixer.names", "mixer.tileLook", "mixer.panControl", "mixer.panGhost", "mixer.stereoPicture", "mixer.compact", "mixer.stripPx", "mixer.masterPx", "mixer.faderPx"}, p, addRow);
    addStripSection(col, "mixer", "Sends", {"mixer.sendMode", "mixer.sendsOnOpen"}, p, addRow);
    c = card("Picture above the fader", [text] { return pictureName(text("mixer.picture")); }, col);
    addPictureTiles(c, b, "mixer.picture", 58);
    c->add<Label>("Right-click a channel's picture in the Mixer to give it its own", 1, Label::Mut)->lines(2);

    c = card("Fader design", [text] { return std::string(faderLook(std::atoi(text("mixer.fader").c_str())).name); });
    addFaderTiles(c, b, 48);

    fObs = p.observe([this](const std::string& id) { if (id.rfind("mixer.", 0) == 0) invalidate(); });
  }
  ~MixerPage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Mixer page"; }

 private:
  View* card(const std::string& title, std::function<std::string()> now = {}, View* to = nullptr) {
    Card* c = (to ? to : this)->add<Card>();
    c->padding(9, 10).gap(7);
    lookHead(c, title, std::move(now), true);
    return c;
  }
  Prefs& fP;
  int fObs = 0;
  std::string fPic = "2";  // the picture that comes back when the small channel's Picture is switched on again
};

}  // namespace

void addMixerPage(View* page, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) { page->add<MixerPage>(p, addRow); }

}  // namespace fn::frame
