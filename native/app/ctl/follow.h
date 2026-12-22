// Fortuan Native: targets that follow the app instead of naming one knob, shared by controller templates, mixing surfaces and grids:
//   @dev:<0-7>  the 8 knobs in reach on the selected track's device     @vol:<0-7> @pan:<0-7>  a bank of 8 tracks
//   @ms         the master level     @pad:<0-15>  the drum kit's pads   @cmd:<name>  a button (play, devNext, tbNext...)
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "ctl/model.h"

namespace fn::ctl {

class Follow {
 public:
  explicit Follow(Model& m) : fM(m) {}
  // the selected track's device on the knobs, and which 8 of its parameters
  struct Dev {
    std::vector<CDevice> all;
    int i = -1, bank = 0, banks = 0;
    std::vector<std::string> ids;  // up to 8
    std::string name() const { return i >= 0 ? all[i].name : ""; }
  };
  Dev device();
  std::string resolve(const std::string& target);  // a parameter id, "" = nothing there now
  void command(const std::string& name);
  int firstTrack();                // of the bank of 8 (steps of 8)
  static bool follows(const std::string& target) { return !target.empty() && target[0] == '@'; }
  static std::string label(const std::string& target);
  std::function<void(const std::string&)> say;

 private:
  Model& fM;
  std::map<std::string, int> fDev, fBank;  // by track id, by track id + device
  int fFirst = 0;
};

}  // namespace fn::ctl
