// Fortuan Native: the colour schemes of the Mixer's pictures (the old app's MXMODES), shared by the scrolling pictures
// (HistoryView) and mixer/pic_view. A colour comes from a value 0..1, for some schemes also from the sound's bands.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "include/core/SkColor.h"

namespace fn::ui {

enum class PicScheme : uint8_t { Default, Heat, Tri, Bass, Fire, Ice, Spectral, White, Track, Zones, Rainbow, Logo };

struct PicBands { float lo = 0, mid = 0, hi = 0; };  // bass, mids and treble, 0..1

PicScheme picScheme(const std::string& id);  // "heat", "tri", ... ("" or unknown = Default)
const char* picSchemeId(PicScheme s);
const char* picSchemeName(PicScheme s);

// a value's colour; track = the channel's colour
SkColor picColor(PicScheme s, float v, SkColor track, const PicBands& b);
// the same along the frequency axis: pos 0 = bass .. 1 = treble (spectrum bars, spectrogram)
SkColor picPosColor(PicScheme s, float pos, float v, SkColor track);

// a meter line's last frames (interleaved L R, scaled to their peak) as kPicBands levels 0..1, spaced like the ear hears
constexpr int kPicBands = 24;
void picSpectrum(const std::vector<int8_t>& scope, float peak, float out[kPicBands]);
PicBands picThree(const float bands[kPicBands]);
// the same frames as three parts of the sound: low (below about 450 Hz), middle, high (above about 4 kHz), each the
// level of all that is in it, 0..1 on the meters' scale (-54 dB .. 0 dB)
void picTone(const std::vector<int8_t>& scope, float peak, float out[3]);
// a spectrogram's column: kPicFine levels 0..1 from about 120 Hz to 20 kHz, spaced like the ear hears. A meter line holds
// 256 frames (5 ms): that tells pitches apart from about 400 Hz up; what lies under it shows as one soft band at the bottom.
constexpr int kPicFine = 64;
void picFine(const std::vector<int8_t>& scope, float peak, float out[kPicFine]);
// the stereo picture by pitch: n bands from low to high: how loud (0..1), how wide (0 = the same on both sides .. 1 = only
// the difference), and where it leans (-1 left .. 1 right)
void picStereoBands(const std::vector<int8_t>& scope, float peak, int n, float* level, float* wide, float* lean);

}  // namespace fn::ui
