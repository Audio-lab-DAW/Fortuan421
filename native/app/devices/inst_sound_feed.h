// Fortuan Native: hands a device's values to a copy of its instrument (see inst_sound.h). Included after instrument.h,
// inside the file's own copy of the engine's namespace.
#pragma once
#include <cstdlib>

#include "devices/inst_sound.h"

namespace fn::dev::sound {

inline void feed(fn_pic_al::inst::Instrument& I, const Vals& v, const Texts& s) {
  for (auto& [k, x] : v) I.set(k, x);
  for (auto& [k, x] : s) {
    I.setText(k, x);
    if (x == "true" || x == "false") { I.set(k, x == "true"); continue; }
    char* end = nullptr;
    const double n = std::strtod(x.c_str(), &end);
    if (!x.empty() && end && !*end) I.set(k, n);  // switches and lists the song keeps as a number
  }
}
inline void press(fn_pic_al::inst::Instrument& I) {  // C3 begins
  float l = 0, r = 0;
  I.noteOn(0, 60, .9);
  I.process(&l, &r, 1);
}

}  // namespace fn::dev::sound
