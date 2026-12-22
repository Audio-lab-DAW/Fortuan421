// Fortuan Native (task NGP7 part C): DAWproject 1.0 (the open exchange format of Bitwig, Studio One, Cubase and others):
// a ZIP with project.xml, metadata.xml and the audio files. Written: tempo and time signature, tracks (instrument tracks
// as "notes", audio tracks as "audio"; volume, pan, mute, solo, colour), MIDI clips with their notes, audio clips (the
// WAV, its offset and length; tempo-synced through two warp points). Read back: the same, into a new song (instrument
// tracks get the Keys instrument; plug-ins, automation and devices are not carried).
#pragma once
#include <string>
#include <vector>

#include "value.h"

namespace fn::song {
class Song;
}

namespace fn::rest {

bool exportDawproject(const song::Song& s, const std::string& path, std::string& err);

// what an import gives: the song value (tracks with MIDI clips and their notes) and the audio clips to add after
struct DawAudioClip {
  int track = 0;              // index in the song value's tracks
  std::string file;           // the WAV / FLAC bytes' temp path
  std::string name;
  double start = 0, len = 4, off = 0;  // beats; off = beats into the audio
};
bool readDawproject(const std::string& path, const std::string& tempDir, fm::Value& song, std::vector<DawAudioClip>& audio,
                    std::string& err);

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
