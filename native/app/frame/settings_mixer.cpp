// Fortuan Native: Settings > Mixer as pictures (Ilja, 22 Dec 2026: "a wall of text", the speed of the levels was not to be
// found). The settings are the schema's, as everywhere: search still lists them as rows, and "Reset this page" knows them all.
// The controls are the ones of the Mixer's own ⚙ menu (mixer/mixer_look.h); a right-click on one puts it back to its default.
#include <cstdlib>

#include "frame/settings.h"
#include "frame/settings_look.h"
#include "mixer/fader_looks.h"
#include "mixer/mixer_look.h"

namespace fn::frame {
using namespace ui;
namespace {

class MixerPage : public View {
 public:
  MixerPage(Prefs& p, const std::function<void(View*, const char*)>& addRow) : fP(p) {
    gap(12);
    MixBind b;
    b.get = [&p](const std::string& id) {
      const Json v = p.get(id);
      if (v.type == Json::Bool) return std::string(v.boolean() ? "1" : "0");
      return v.type == Json::Str ? v.str() : v.dump();
    };
    b.set = [&p](const std::string& id, const std::string& v) {
      const Json was = p.get(id);
      p.set(id, was.type == Json::Bool ? Json(v == "1") : was.type == Json::Str ? Json(v) : Json(std::atof(v.c_str())));
    };
    b.changed = [&p](const std::string& id) { return !p.isDefault(id); };
    b.menu = [this](const std::string& id, SkPoint at) {
      ui::MenuItem m;
      m.label = "Put back to the default";
      m.disabled = fP.isDefault(id);
      m.run = [&p = fP, id] { p.reset(id); };
      openMenu(*window(), {m}, at);
    };
    auto text = [&p](const char* id) { return p.text(id); };

    View* c = card("Level speed", [text] { return speedName(text("mixer.meterBallistics")); });
    addLevelTiles(c, b);
    addRow(c, "performance.meterRate");

    // the channel and the Master, side by side when there is room
    View* two = add<View>();
    two->row().wrap().gap(12);
    c = card("A channel shows", {}, two);
    c->tip = "Click a part to show or hide it";
    c->add<ChannelMap>(b, false, 250.f);
    View* col = two->add<View>();
    col->gap(12);
    c = card("The Master shows", {}, col);
    c->add<ChannelMap>(b, true, 270.f);
    c = card("More", {}, col);
    View* r = tileRow(c);
    r->width(270);
    addSwitch(r, b, "mixer.pinMaster", "pinMaster", "Master in view", "Keep the Master in view while the channels scroll. It lets go by itself in a narrow Mixer", 86);
    addSwitch(r, b, "mixer.clipFlash", "clipFlash", "Flash on clip", "A channel flashes red when it clips", 86);
    addSwitch(r, b, "mixer.groupBand", "groupBand", "Group colours", "A second colour band on channels that belong to a group", 86);

    c = card("Picture above the fader", [text] { return pictureName(text("mixer.picture")); });
    addPictureTiles(c, b, "mixer.picture", 58);
    c->add<Label>("Right-click a channel's picture in the Mixer to give it its own", 1, Label::Mut)->lines(2);

    c = card("Fader design", [text] { return std::string(faderLook(std::atoi(text("mixer.fader").c_str())).name); });
    addFaderTiles(c, b, 48);

    two = add<View>();
    two->row().wrap().gap(12);
    c = card("Pan control", {}, two);
    r = tileRow(c);
    for (auto [v, name, tip] : {std::tuple{"slider", "Slider", "A slider under the fader"}, {"half", "Half dial", "A half dial under the fader"},
                                {"full", "Full dial", "A full dial under the fader"}, {"auto", "Automatic", "A slider, a half dial on thin channels"}})
      addChoice(r, b, "mixer.panControl", v, std::string("pan.") + v, name, tip, 66);
    c = card("New sends", {}, two);
    r = tileRow(c);
    addChoice(r, b, "mixer.sendMode", "pre", "send.pre", "Before fader", "New sends leave before the fader (pre-fader): the fader does not change them", 66);
    addChoice(r, b, "mixer.sendMode", "post", "send.post", "After fader", "New sends leave after the fader (post-fader): they follow it", 66);
    addSwitch(r, b, "mixer.sendsOnOpen", "sendsOnOpen", "Open with sends", "Show the sends each time the Mixer opens", 86);

    c = card("Size", [&p] { return std::string(p.flag("mixer.compact") ? "Compact" : ""); });
    r = tileRow(c);
    for (auto [v, name] : {std::pair{"64", "Narrow"}, {"84", "Normal"}, {"120", "Wide"}})
      addChoice(r, b, "mixer.stripPx", v, std::string("width.") + v, name, "How wide each channel is", 70);
    addSwitch(r, b, "mixer.compact", "width.compact", "Compact", "Narrow strips, all the same width", 70);
    for (const char* id : {"mixer.stripPx", "mixer.masterPx", "mixer.faderPx"}) addRow(c, id);

    fObs = p.observe([this](const std::string& id) { if (id.rfind("mixer.", 0) == 0) invalidate(); });
  }
  ~MixerPage() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Mixer page"; }

 private:
  View* card(const std::string& title, std::function<std::string()> now = {}, View* to = nullptr) {
    Card* c = (to ? to : this)->add<Card>();
    c->padding(9, 10).gap(7);
    lookHead(c, title, std::move(now));
    return c;
  }
  Prefs& fP;
  int fObs = 0;
};

}  // namespace

void addMixerPage(View* page, Prefs& p, const std::function<void(View*, const char*)>& addRow) { page->add<MixerPage>(p, addRow); }

}  // namespace fn::frame
