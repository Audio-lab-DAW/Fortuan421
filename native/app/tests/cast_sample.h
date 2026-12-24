// Tests: a recorded sound for Ballistic's picture, made up here (number 1: 64 cycles, 2.6 s, a 24 ms attack, a slide with a
// vibrato, a swell that dies away). Its cycles stand closer together at the start, as the ones of a real sound do.
#pragma once
#include <cmath>

#include "devices/inst_sound.h"

inline void giveTestCast() {
  fn::dev::sound::setOwnCasts([](long long number, fn::dev::sound::CastShape& o) {
    if (number != 1) return false;
    o.name = "Test voice";
    o.root = 57;
    o.attack = .024f;
    o.len = 2.6f;
    for (int i = 0; i < 64; ++i) {
      const float u = i / 63.f;
      o.pos.push_back(.004f + .99f * std::pow(u, 1.6f));
      std::vector<float> w(128);
      float top = 1e-6f;
      for (int k = 0; k < 128; ++k) {
        const float x = 6.2831853f * k / 128;
        for (int h = 1; h < 14; ++h) w[k] += std::sin(h * x + h * .7f * u) * std::exp(-std::fabs(h - 2 - 7 * u) * .55f);
        top = std::max(top, std::fabs(w[k]));
      }
      for (float& x : w) x /= top;
      o.w.push_back(std::move(w));
    }
    for (int i = 0; i < 64; ++i) {
      const float u = i / 63.f;
      o.pitch.push_back({u, -1.1f * std::exp(-u * 22) + .35f * u * std::sin(u * 70)});
    }
    o.level = {{0, -14}, {.12f, 0}, {.5f, -4}, {.85f, -11}, {1, -48}};
    return true;
  });
}
