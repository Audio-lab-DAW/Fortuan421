// Fortuan Native: what a recording is, for the windows that set themselves up for it (Remove silence; Ilja, 25 Dec 2026: "It
// should detect automatically what it is"): singing, speech, drums, or an instrument. Listened to on up to 32 seconds of the
// clip where it sounds: how much of it has a pitch, how steady that pitch stands, hisses between the tones (a voice's
// consonants), how fast a sound starts and dies away. The name of the clip or its track helps where it says what it is.
#pragma once
#include <array>
#include <string>

#include "clipfx/audio.h"

namespace fn::clipfx {

enum class Kind { Vocals, Drums, Speech, Instrument };
constexpr int kKinds = 4;
extern const char* const kKindName[kKinds];  // "Vocals", "Drums", "Speech", "Guitar and keys"

constexpr int kKindMarks = 20;
struct KindMarks { bool ok = false; std::array<double, kKindMarks> v{}; };  // what was heard, as plain numbers
KindMarks kindMarks(const Buf& a);

struct KindHeard { Kind kind = Kind::Vocals; std::array<double, kKinds> p{}; };  // p: how likely each one is
KindHeard kindOf(const Buf& a, const std::string& name = {});  // name: the clip's and the track's name

}  // namespace fn::clipfx
