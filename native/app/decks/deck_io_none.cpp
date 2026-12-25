// Fortuan Native: no macro devices on this platform (Linux, the browser build); the tests have a pretend system.
#include "decks/link.h"

namespace fn::decks {
std::unique_ptr<DeckSystem> makeDeckSystem() { return nullptr; }
}  // namespace fn::decks
