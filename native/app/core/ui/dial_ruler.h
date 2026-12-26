// Fortuan Native: the ruler under a dial while it is turned (Ilja, 26 Dec 2026: the ticks line up with the numbers). Its marks
// stand at round values of what the dial says: long ones at 50 and 60, a shorter one at 55, on a lead one for each unit, too.
// The dial's own way of writing its value is asked, as typing a value does (type_value.h), so no control needs a table:
// a frequency gets the marks of a log ruler, a level those of its dB. Drawn by ui::Dial.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace fn::ui {

struct RulerMark {
  float t = 0;   // where on the travel 0..1
  double n = 0;  // the number it stands for (kHz as Hz, s as ms)
  int size = 0;  // 2 long, 1 middle, 0 short
};

// `points` = how long the whole travel is on the ruler; fine = a lead's ruler, with closer and more marks; samples = how often
// `format` may be asked. A dial that says names gets a mark for each of its steps, or for each twentieth of its travel.
std::vector<RulerMark> rulerMarks(const std::function<std::string(float)>& format, int steps, float points, bool fine, int samples);

}  // namespace fn::ui
