// Fortuan Native (task NGP7 part C): DAWproject 1.0 (the open exchange format of Bitwig, Studio One, Cubase and others):
// a ZIP with project.xml, metadata.xml and the audio files. Written and read back: tempo (changes too) and time signature,
// audio and instrument tracks, groups with the tracks inside them, returns and sends, volume, pan, mute, solo, colour, output,
// automation of volume, pan and sends, sections as markers, MIDI clips with their notes, audio clips (WAV, offset, warp
// markers, fades). Clips that loop become one clip per round. Instruments and effects are not carried: `left` says so in
// plain sentences, one per kind of thing that was left out.
#pragma once
#include <string>
#include <vector>

#include "value.h"

namespace fn::song {
class Song;
}

namespace fn::rest {

bool exportDawproject(const song::Song& s, const std::string& path, std::string& err, std::vector<std::string>* left = nullptr);

// what an import gives: the song value (tracks with MIDI clips and their notes) and the audio clips to add after
struct DawAudioClip {
  int track = 0;              // index in the song value's tracks
  std::string file;           // the WAV / FLAC bytes' temp path
  std::string name;
  double start = 0, len = 4, off = 0;  // beats; off = beats into the audio (of the first tempo when warp is empty)
  double fi = 0, fo = 0;               // fades, beats
  bool mute = false;
  std::vector<std::pair<double, double>> warp;  // seconds into the audio, beats; empty = plays at its own speed
};
bool readDawproject(const std::string& path, const std::string& tempDir, fm::Value& song, std::vector<DawAudioClip>& audio,
                    std::string& err, std::vector<std::string>* left = nullptr);

// a minimal XML reader (elements, attributes, text; comments, <?...?> and <!DOCTYPE> skipped), also for tests
struct XmlNode {
  std::string name, text;
  std::vector<std::pair<std::string, std::string>> attrs;
  std::vector<XmlNode> kids;
  std::string attr(const std::string& k, const std::string& def = "") const;
  double num(const std::string& k, double def = 0) const;
  const XmlNode* child(const std::string& n) const;
};
bool parseXml(const std::string& text, XmlNode& root, std::string& err);
std::string xmlEsc(const std::string& s);

}  // namespace fn::rest
