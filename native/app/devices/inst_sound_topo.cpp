// Fortuan Native: Topograph's landscapes and orbits, for its picture (see inst_sound.h).
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>

#include "devices/inst_sound.h"

#define al fn_pic_al  // as in inst_sound.cpp
#include "../../instruments/instrument.h"
#undef REGISTER_AL_INSTRUMENT
#define REGISTER_AL_INSTRUMENT(preset, Type) static_assert(true, "")
#include "../../instruments/topo.cpp"

namespace fn::dev::sound {
namespace topo = fn_pic_al::inst;

std::vector<double> landscape(const std::string& name, double detail) {
  std::vector<double> o(topo::kT * topo::kT);
  topo::terrain(std::max(0, topo::nameIdx(topo::kTerr, name)), detail, o.data());
  return o;
}

std::vector<std::pair<double, double>> orbitPath(const std::string& shape, const std::string& ratio, double squash, double chaos) {
  std::vector<std::pair<double, double>> o;
  const int sh = std::max(0, topo::nameIdx(topo::kShapes, shape)), r = std::max(0, topo::nameIdx(topo::kRatios, ratio));
  if (sh == 4) {  // the Attractor: a short run of the voice's own equations (Roessler)
    const double c = 2.3 + 3.9 * chaos, size = 1 / (2.6 + 1.6 * c), h = .03;
    double x = -1, y = -3, z = 0;
    for (int n = 0; n < 9000; ++n) {
      const double ax = -y - z, ay = x + .2 * y, az = .2 + z * (x - c), mx = x + .5 * h * ax, my = y + .5 * h * ay, mz = z + .5 * h * az;
      x += h * (-my - mz);
      y += h * (mx + .2 * my);
      z += h * (.2 + mz * (mx - c));
      if (n >= 5000 && n % 10 == 0) o.push_back({x * size, y * size});
    }
    return o;
  }
  for (int n = 0; n <= 160; ++n) {
    double p[2];
    topo::orbit(sh, topo::RA[r], topo::RB[r], squash, n / 160., p);
    o.push_back({p[0], p[1]});
  }
  return o;
}

}  // namespace fn::dev::sound
