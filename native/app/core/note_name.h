// What a note is called, in one place: every name the app shows or reads goes through here. Songs, engines and presets
// keep the note's number, so another octave for middle C below changes the words and never the sound.
#pragma once
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace fn {

inline constexpr int kMiddleC = 3;         // note 60 is C3, as in Ableton Live, unless Settings says C4 (scientific pitch)
inline int gMiddleC = kMiddleC;            // what the user picked ("midi.middleC", core/app_settings.cpp)
inline int middleC() { return gMiddleC; }
inline constexpr int kSampleMiddleC = 4;   // file names of samples: note 60 is C4, as most sample packs write it
inline constexpr int kEngineMiddleC = 3;   // the names the engines read ("knote" in songs and presets); never change it

inline const char* noteClass(int note) {  // "C#": without its octave
  static const char* const kName[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return kName[((note % 12) + 12) % 12];
}
inline int noteOctave(int note) { return (int)std::floor(note / 12.0) - 5 + middleC(); }
inline int noteInOctave(int cls, int octave) { return cls + 12 * (octave + 5 - middleC()); }  // cls 0 = C
inline std::string noteName(int note) { return noteClass(note) + std::to_string(noteOctave(note)); }
inline double noteOfHz(double hz) { return 69 + 12 * std::log2(hz / 440); }

// The note a name such as "C#3", "eb-1" at the start of s stands for, where middle C is C<middle>. used: how many
// characters it took, so that a name can stand inside a longer text. Nothing when there is none.
inline std::optional<int> readNote(std::string_view s, int middle = middleC(), size_t* used = nullptr) {
  static constexpr int kClass[7] = {9, 11, 0, 2, 4, 5, 7};  // A to G
  if (s.empty()) return {};
  const char c = s[0] >= 'a' ? (char)(s[0] - 32) : s[0];
  if (c < 'A' || c > 'G') return {};
  int cls = kClass[c - 'A'];
  size_t i = 1;
  if (i < s.size() && (s[i] == '#' || s[i] == 'b')) cls += s[i++] == '#' ? 1 : -1;
  const bool minus = i < s.size() && s[i] == '-';
  if (minus) ++i;
  if (i >= s.size() || s[i] < '0' || s[i] > '9') return {};
  const int octave = (s[i] - '0') * (minus ? -1 : 1);
  if (used) *used = i + 1;
  return cls + 12 * (octave + 5 - middle);
}

}  // namespace fn
