// A number 0..1 that belongs to two whole numbers (a branch and a beat, a piece and a hit): the same in every render, on every
// machine. What a device leaves to chance is drawn from this and the song's place, so an export is what was heard.
#pragma once

namespace al {

inline double chance(unsigned a, unsigned b) {
    unsigned h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h / 4294967296.0;
}

}  // namespace al
