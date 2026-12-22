// Fortuan Native (task NGP clipfx): what the clip devices need from the song, as a small interface (frame/panels.h
// pattern). SongModel (song_model.cpp) is the adapter over today's song::Song + the arrangement; tests use their own.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/settings.h"
#include "value.h"

namespace fn::song { class Song; }

namespace fn::clipfx {

using KeyEdits = std::vector<std::pair<std::string, fm::Value>>;  // clip keys to set (a null Value removes the key)

class ClipModel {
 public:
  virtual ~ClipModel() = default;
  virtual double bpm() const = 0;
  virtual const song::TempoMap* tempo() const { return nullptr; }  // the song's tempo changes and bars (null: none, 4/4)
  virtual const song::SigMap* sigs() const { return nullptr; }
  virtual std::vector<fm::Value> plainWarp(const std::string& id) const { (void)id; return {}; }  // warp markers {s,b} that change nothing
  ClipJob job(const fm::Value& clip) const { return parseClip(clip, bpm(), tempo(), sigs()); }
  virtual std::vector<std::string> audioClips() const = 0;            // every audio clip id, track order
  virtual fm::Value clip(const std::string& id) const = 0;            // null when gone
  virtual std::string trackColor(const std::string& clipId) const { (void)clipId; return ""; }
  virtual std::vector<std::string> selection() const = 0;             // selected clip ids
  // one undo step (live = part of a drag: merged into one step until endGesture)
  virtual bool setClip(const std::string& id, const KeyEdits& keys, const char* label, bool live = false) = 0;
  virtual void endGesture() = 0;
  // replaces clips by others on the same track (Strip silence, Consolidate); one undo step
  virtual bool replaceClips(const std::vector<std::string>& ids, const std::vector<fm::Value>& with, const char* label) = 0;
  // of each clip only these parts stay (beats from its start), with their envelopes and outer fades; one undo step
  virtual bool keepParts(const std::vector<std::pair<std::string, std::vector<std::pair<double, double>>>>& parts, const char* label) { (void)parts; (void)label; return false; }
  virtual bool addTrack(const fm::Value& track, const char* label) = 0;  // after the clip's track ("To drum pads")
  // the WAV file of a buffer's recording ("" = unknown); source() decodes it once (shared cache, any thread)
  virtual std::string sourcePath(const std::string& buf) const = 0;
  std::shared_ptr<const Buf> source(const std::string& buf) const;
  // new audio (Commit, Bounce, Consolidate): a WAV file the song plays as buffer `buf` from now on
  virtual bool addAudio(const std::string& buf, const std::string& wavFile, const Buf& audio) = 0;
  // the cached render a clip plays instead of its recording ("" = its recording again); played() reloads the engine once
  virtual void setPlayAs(const std::string& clipId, const std::string& wavFile) = 0;
  virtual void played() = 0;
  virtual void notify(const std::string& text, int kind) { (void)text; (void)kind; }
};

std::shared_ptr<const Buf> loadSource(const std::string& wavPath);  // decoded once, kept (a few files)

// the adapter over the arrangement's song: song() is asked each time (a newly opened song replaces the old one)
struct SongHooks {
  std::function<song::Song*()> song;
  std::function<std::vector<std::string>()> selection;
  std::function<void(bool reload)> edited;  // the song changed (rows, drawing, the engine when reload)
  std::function<void(const std::string&, int)> notify;
};
std::unique_ptr<ClipModel> makeSongModel(SongHooks h);

}  // namespace fn::clipfx
