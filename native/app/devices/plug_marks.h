// Fortuan Native: what a plug-in of another maker does, and the mark that says so (Ilja, 24 Dec 2026: every VST gets "an
// actual logo or anything that is related to what the VST does", graphics of our own, never an empty place).
//   - the kind ("reverb", "eq", "drums", ...): from the list of well-known plug-ins (plugins/plug_catalog.txt, compiled in;
//     a newer one may come from GitHub), else from its name ("...Verb", "...Comp"), else from its category (VST3
//     sub-categories, CLAP features), else "fx" or "inst". Every plug-in has one.
//   - the mark of a kind: a few paths made by tools/native-app/make_plug_marks.py (plug_marks.inc), parsed once.
//   - its maker: the tile's colour (the list's, else one of fourteen by the maker's name) and the maker's web site.
// Nothing here reads a file or goes online, and no logo of another maker is in the app. UI thread.
#pragma once
#include <string>
#include <vector>

#include "include/core/SkColor.h"
#include "include/core/SkRect.h"

class SkCanvas;

namespace fn::dev {

// the kind of a plug-in; never empty. cats: what the scan says ("Fx|Reverb", "Instrument|Synth", CLAP features)
std::string plugKind(const std::string& name, const std::string& maker, const std::string& cats, bool inst);
// the parts of it, for the tests: "" = this source does not know
std::string plugKindListed(const std::string& name, const std::string& maker);
std::string plugKindByName(const std::string& name, bool inst);
std::string plugKindByCats(const std::string& cats);

struct PlugMaker {
  std::string name, site, key;  // key: small letters and digits of the list's name ("" = not in the list)
  SkColor color = 0;            // 0 = the list has none
};
PlugMaker plugMakerOf(const std::string& maker, const std::string& plugName = "");

// the list. setPlugCatalogue takes a text only when its number is higher than the one in use; plugCatalogueNumber: of the one in use
bool setPlugCatalogue(const std::string& text);
int plugCatalogueNumber();
int plugCatalogueNumberOf(const std::string& text);  // 0 = not a list
uint64_t plugCatalogueVersion();                     // goes up when another list came

// the marks
bool hasPlugMark(const std::string& kind);
std::vector<std::string> plugMarkKinds(bool inst);
const char* plugKindName(const std::string& kind);   // "Reverb", "Equaliser": for tooltips
struct MarkInk { SkColor top, bottom, accent, cut; };  // the mark's light ink runs from top to bottom
// the mark of `kind` as large as fits in `box`, in its middle; false = no such kind
bool drawPlugMark(SkCanvas* c, const SkRect& box, const std::string& kind, const MarkInk& ink);

}  // namespace fn::dev
