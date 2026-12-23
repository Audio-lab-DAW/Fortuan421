// Fortuan Native: the Train page of Cortex: recordings on the left, the new model on the right. Nothing here runs by itself:
// sync() is called when the training has something new to say, and only what changed is drawn again.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/train.h"

namespace fn::dev {

class TrainBox : public ui::View {
 public:
  struct Host {
    std::function<const TrainLive*()> live;
    std::function<void(TrainAsk, const std::string&)> ask;
    std::function<std::vector<std::pair<std::string, std::string>>()> song;  // the song's own audio: id, name
  };
  explicit TrainBox(Host h);
  void sync();
  void wake(double now) override;
  std::string describe() const override { return "train a model"; }
  ui::Button* go() const { return fGo; }
  ui::Button* hear() const { return fHear; }
  ui::Button* addButton() const { return fAdd; }
  ui::TextField* name() const { return fName; }
  const std::string& line() const { return fLine->text(); }
  int rows() const { return fRows; }
  float part() const;

 private:
  class Bar;
  void ask(TrainAsk what, const std::string& text = "") { if (fHost.ask) fHost.ask(what, text); }
  void addMenu();
  void fill();
  Host fHost;
  ui::ScrollView* fList;
  ui::Button *fAdd, *fMinutes, *fLike, *fGo, *fHear;
  ui::TextField* fName;
  Bar* fBar;
  ui::Label* fLine;
  std::string fTakes = "?";  // the list as it was last built
  int fRows = 0;
};

}  // namespace fn::dev
