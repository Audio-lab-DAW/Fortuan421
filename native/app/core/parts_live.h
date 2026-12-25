// Fortuan Native: the new Live, which plays the parts of the song (Ilja, 25 Dec 2026; docs/native-ui/live-engine.md). Its engine,
// its song model and its commands are here; the screen is still being built. Until that is in, this is false: no command, no key and
// no line in a menu leads there, and a song's old scenes, Live pages and docked loops stay as they are. Set it to true and all
// of it is there. A test sets it first thing in main(), before the app is built (the commands read it once, while they are made).
// It has nothing to do with fn::liveParts (core/live_parts.h), the old Live that was put away.
#pragma once

namespace fn {
inline bool partsLive = false;
}  // namespace fn
