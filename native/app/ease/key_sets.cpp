// Fortuan Native: the shortcuts of other DAWs (key_sets.h). One table per DAW, as text:
//   area  command  keys ...      // a remark
//   area  ?  keys ... = what the key does in that DAW     (a quiet key: nothing here answers to it)
// area: * everywhere, a the arrangement, n the note editor, an both. Keys: Mod (Cmd on the Mac, Ctrl elsewhere), Ctl (the
// Mac's Control key: that key exists on the Mac only), Alt, Shift; Del = the key that deletes (Backspace on the Mac);
// Pad0 to PadPeriod = the number pad; mac: or win: in front = only there. "marker.go# Shift+# 1-9" is nine lines.
// The first key of a command is the one that menus and tooltips show.
#include "ease/key_sets.h"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "ease/ease.h"
#include "workshop/workshop.h"

namespace fn::ease {
using frame::CommandDef;
using frame::Registry;

namespace {

// Ableton Live: Fortuan's own table is made from Live's keys, this adds the ones Fortuan gave to something else
const char kLive[] = R"(
* track.mute#            F# 1-8
* rec.arm                C Shift+F9
* transport.playSel      mac:Alt+Space win:Mod+Space
* loop.setStart          Mod+F10
* loop.setEnd            Mod+F11
* view.clips             Tab
* view.devices           Shift+Tab F12 Mod+Alt+4 Mod+Alt+3
* view.browser           Mod+Alt+B Mod+Alt+5
* view.closeWindows      Mod+Alt+P
a clip.left              Left
a clip.right             Right
a clip.leftBig           Shift+Left
a clip.rightBig          Shift+Right
a tool.pencil            B
n note.chop              Mod+E
n note.glue              Mod+J
n note.legato            Mod+Alt+J
)";

const char kBitwig[] = R"(
* view.browser           B
* view.devices           D I
* view.noteEditor        E
* view.clips             L
* view.mixer             M
* view.arrangement       O
* view.nextArea          Tab
* auto.mode              A
* snap.toggle            S
* grid.narrow            Comma
* grid.widen             Period
* grid.adaptive          Slash
* app.palette            Mod+Enter
* file.export            Mod+Shift+B
* project.nextTab        mac:Ctl+Tab win:Mod+Tab
* track.newInstrument    Mod+T
* track.newAudio         Mod+Shift+T
* track.newReturn        Mod+Alt+T
* track.group            Mod+G Mod+Alt+G
* track.ungroup          Mod+Shift+G
* edit.rename            Mod+R
* ?                      T = Focus the track header
a tool.pointer           1
a tool.range             2
a tool.pencil            3
a tool.eraser            4
a tool.scissors          5
a view.zoomToggle        Z
a clip.loop              Mod+L
a clip.glue              Mod+J
a clip.split             Mod+E
a clip.duplicate         Mod+D
a clip.toDrumPads        Mod+Alt+D
a clip.bounce            Mod+B
a clip.quantize16        Q
a clip.fade              Mod+F
a clip.xfade             Mod+Shift+F
a clip.fadesOff          Mod+Alt+F
a clip.gainUp            Alt+Up
a clip.gainDown          Alt+Down
a clip.left              Left
a clip.right             Right
a clip.leftBig           Shift+Left
a clip.rightBig          Shift+Right
a ?                      Alt+Left Alt+Right = Slide the content inside the clip
a time.cut               Mod+Shift+X
a time.paste             Mod+Shift+V
a time.duplicate         Mod+Shift+D
a time.delete            Shift+Backspace
a time.insert            Mod+Shift+P
n note.tool1             1
n note.tool2             3
n note.tool5             4
n note.tool6             5
n note.zoomToggle        Z
n note.fold              F
n note.quantize          Q
n note.quantizeWindow    Alt+Q
n note.split             Mod+E
n note.glue              Mod+J
n note.duplicate         Mod+D
n note.up                Up Alt+Plus
n note.down              Down Alt+Minus
n note.octUp             Shift+Up Alt+Shift+Plus
n note.octDown           Shift+Down Alt+Shift+Minus
n note.left              Left Shift+Left
n note.right             Right Shift+Right
n note.shorter           Mod+Shift+Left
n note.longer            Mod+Shift+Right
n note.selPrev           Alt+Left
n note.selNext           Alt+Right
n note.selPrevAdd        Alt+Shift+Left
n note.selNextAdd        Alt+Shift+Right
)";

const char kCubase[] = R"(
* transport.play         Space
* transport.start        PadEnter
* transport.stopHome     Pad0
* transport.record       PadStar
* transport.capture      Shift+PadStar
* transport.barForward   PadPlus
* transport.barBack      PadMinus
* transport.barsForward  Shift+PadPlus
* transport.barsBack     Shift+PadMinus
* transport.loop         PadSlash
* transport.home         PadPeriod Comma
* transport.loopStart    Pad1
* transport.loopEnd      Pad2
* transport.metronome    C
* transport.goToBar      Shift+P
* loop.setStart          Mod+Pad1
* loop.setEnd            Mod+Pad2
* loop.locators          P
* loop.selection         Alt+P
* rec.punch              I
* ?                      O = Punch out on its own (I switches punch in and out)
* transport.playSel      mac:Alt+Space
* arr.marker             Insert
* marker.go#             Shift+# 1-9
* marker.set#            Mod+# 1-9
* transport.nextMark     Shift+N
* transport.prevMark     Shift+B
* ?                      T = Tempo track on or off
* ?                      Shift+T = Type in the tempo
* ?                      Shift+C = Type in the time signature
* ?                      F2 = Transport panel
* view.mixer             F3 Alt+F3
* settings.audio         F4
* view.browser           F5 Mod+Alt+R
* auto.mode              F6
* ?                      F8 = Video player
* view.instrumentBrowser F11
* view.cpu               F12
* view.devices           Mod+Alt+E
* view.fullScreen        mac:Ctl+Mod+F
* view.keyboard          Alt+K
* view.tempoLane         Mod+T
* view.sections          Mod+M
* view.samples           Mod+P
* view.overview          Alt+O
* view.chordMemory       Mod+Shift+C
* view.follow            F
* project.songInfo       Shift+S
* help.shortcuts         Shift+F4
* app.palette            Mod+F
* file.start             Mod+N
* file.open              Mod+O
* project.save           Mod+S
* file.saveAs            Mod+Shift+S
* project.saveCopy       Mod+Alt+S
* project.close          Mod+W
* edit.undo              Mod+Z
* edit.redo              Mod+Shift+Z
* track.mute             M
* track.solo             S
* rec.arm                R
* auto.write             W
* ?                      K = Group editing
* ?                      Mod+G = Group the selected events
* ?                      Mod+U = Ungroup the selected events
a tool.pointer           1
a tool.range             2
a tool.scissors          3
a tool.glue              4
a tool.eraser            5
a ?                      6 = Zoom tool
a tool.mute              7
a tool.pencil            8
a ?                      9 = Play tool
a ?                      0 = Drumstick tool
a tool.prev              F9
a tool.next              F10
a edit.copy              Mod+C
a edit.cut               Mod+X
a edit.paste             Mod+V
a edit.pasteOrigin       Alt+V
a edit.delete            Del
a edit.selectAll         Mod+A
a edit.selectNone        Mod+Shift+A
a edit.invertSel         Alt+F
a clip.duplicate         Mod+D Mod+K
a clip.split             Alt+X
a range.split            Shift+X
a clip.muteOn            Shift+M
a clip.muteOff           Shift+U
a clip.mute              Alt+M
a clip.fade              X A
a clip.quantize16        Q
a clip.toPlayhead        Mod+L
a transport.toSel        L
a nav.hitPrev            B Alt+B
a nav.hitNext            N Alt+N
a range.markIn           E
a range.markOut          D
a snap.toggle            J
a time.cut               Mod+Shift+X
a time.paste             Mod+Shift+V
a time.delete            Shift+Backspace
a time.insert            Mod+Shift+E
a track.delete           Shift+Delete
a view.noteEditor        Mod+E Enter
a view.zoomTimeOut       G
a view.zoomTimeIn        H
a track.lower            Shift+G Mod+Up
a track.taller           Shift+H Mod+Down
a view.zoomAll           Shift+F
a view.zoomSel           Alt+S Shift+E
a view.zoomToggle        Z
a clip.selPrev           Left
a clip.selNext           Right
a clip.selPrevAdd        Shift+Left
a clip.selNextAdd        Shift+Right
a track.selPrev          Up
a track.selNext          Down
a track.selPrevAdd       Shift+Up
a track.selNextAdd       Shift+Down
a track.first            Home
a track.last             End
a clip.left              Mod+Left
a clip.right             Mod+Right
a clip.startLeft         Alt+Left
a clip.startRight        Alt+Right
a clip.shorter           Alt+Shift+Left
a clip.longer            Alt+Shift+Right
n note.tool1             1
n note.tool6             3
n note.glue              4
n note.tool5             5
n note.tool9             6
n note.tool7             7
n note.tool2             8
n note.tool10            9
n note.tool3             0
n view.noteEditor        Mod+E Enter
n note.selectNone        Mod+Shift+A
n note.invert            Alt+F
n note.duplicate         Mod+D Mod+K
n note.split             Alt+X
n note.mute              Shift+M Alt+M
n note.quantize          Q
n note.snap              J
n note.zoomOut           G
n note.zoomIn            H
n note.fitWidth          Shift+F
n note.zoomSel           Alt+S Shift+E
n note.zoomToggle        Z
n note.selPrev           Left
n note.selNext           Right
n note.selPrevAdd        Shift+Left
n note.selNextAdd        Shift+Right
n note.up                Up
n note.down              Down
n note.octUp             Shift+Up
n note.octDown           Shift+Down
n note.left              Mod+Left
n note.right             Mod+Right
n note.shorter           Alt+Shift+Left
n note.longer            Alt+Shift+Right
)";

const char kFl[] = R"(
* transport.play         Space
* transport.playPause    Mod+Space
* transport.record       R
* transport.metronome    Mod+M
* transport.countIn      Mod+P
* transport.loop         L       // in FL Studio: pattern or song
* transport.panic        Mod+H
* transport.barForward   PadStar
* transport.barBack      PadSlash
* transport.barsForward  Pad0
* transport.home         Home
* keyboard.play          Mod+T
* ?                      Mod+I = Wait for input to start playing
* edit.undoToggle        Mod+Z
* edit.undo              Mod+Alt+Z
* project.saveCopy       Mod+N
* file.open              Mod+O
* project.save           Mod+S
* file.saveAs            Mod+Shift+S
* file.export            Mod+R Mod+Shift+R
* project.exportMidi     Mod+Shift+M
* app.quit               mac:Mod+Q
* help.tutorial          F1
* edit.rename            F2
* ?                      F4 = Next empty pattern
* view.arrangement       F5
* view.devices           F6
* view.noteEditor        F7
* view.instrumentBrowser F8 Alt+P
* view.mixer             F9
* ctl.mappings           F10
* project.songInfo       F11
* view.closeWindows      F12
* view.browser           Alt+F8
* browser.search         Mod+F
* view.nextArea          Tab
* ?                      PadPlus = Next pattern
* ?                      PadMinus = Previous pattern
* view.fullScreen        mac:Ctl+Mod+F
a tool.pencil            P B
a tool.scissors          C
a tool.eraser            D
a tool.pointer           E
a ?                      S = Slip tool
a tool.mute              T
a ?                      Y = Playback tool
a view.zoomSel           Z Shift+5 Shift+Z 5
a snap.toggle            win:Backspace
a edit.delete            Del
a edit.copy              Mod+C
a edit.cut               Mod+X
a edit.paste             Mod+V
a edit.selectAll         Mod+A
a edit.selectNone        Mod+D
a edit.invertSel         Shift+I
a clip.duplicate         Mod+B
a clip.glue              Mod+G
a ?                      Shift+G = Group the selected clips
a ?                      Alt+G = Ungroup the selected clips
a ?                      Shift+C = Select by source
a ?                      Insert = Slice at the pointer
a clip.quantize16        Shift+Q
a wz.tool                Shift+M
a clip.muteOn            Alt+M
a clip.muteOff           Alt+Shift+M
a clip.semiDown          7
a clip.semiUp            8
a clip.reverse           9
a clip.left              Shift+Left
a clip.right             Shift+Right
a clip.trackUp           Shift+Up
a clip.trackDown         Shift+Down
a arr.marker             Alt+T
a ?                      Alt+Shift+T = Add a time signature
a transport.nextMark     Alt+PadStar
a transport.prevMark     Alt+PadSlash
a time.delete            Mod+Delete mac:Mod+Backspace
a time.insert            Mod+Insert
a range.prevLen          Mod+Left
a range.nextLen          Mod+Right
a range.fromClips        Mod+Enter
a track.selPrev          Mod+Up Up
a track.selNext          Mod+Down Down
a clip.consolidate       Mod+Alt+C
a track.duplicate        Mod+Shift+B
a clip.unique            Mod+Shift+V
a view.zoomTimeIn        PageUp
a view.zoomTimeOut       PageDown
a view.playheadCentre    Shift+0
a view.zoom#             Shift+# 1-3
a view.zoomAll           Shift+4
n note.tool2             P
n note.tool3             B N
n note.tool6             C
n note.tool5             D
n note.tool1             E
n note.tool11            S
n ?                      O = Portamento notes
n note.tool7             T
n note.tool10            Y
n note.tool9             Z
n note.snap              win:Backspace
n note.quantizeWindow    Alt+Q
n note.quantize          mac:Mod+Alt+Q win:Mod+Q Shift+Q
n note.legato            Mod+L Alt+L
n note.chop              Mod+U Alt+U
n note.strum             Alt+S
n note.humanize          Alt+R
n note.flip              Alt+Y
n note.chords            Alt+P
n note.generate          Alt+E
n note.stepIn            Mod+E
n ?                      Alt+A = Arpeggiator window
n ?                      Alt+K = Limiter window
n ?                      Alt+O = LFO window
n ?                      Alt+F = Flam window
n ?                      Alt+X = Scale levels window
n ?                      Alt+V = Ghost channels
n ?                      Shift+D = Discard the note lengths
n ?                      Shift+G = Group the selected notes
n ?                      Alt+G = Ungroup the selected notes
n note.selectNone        Mod+D
n note.invert            Shift+I
n note.duplicate         Mod+B
n note.glue              Mod+G
n note.mute              Alt+M Alt+Shift+M
n note.left              Shift+Left
n note.right             Shift+Right
n note.up                Shift+Up Up
n note.down              Shift+Down Down
n note.octUp             Mod+Up
n note.octDown           Mod+Down
n note.leftFine          Alt+Left
n note.rightFine         Alt+Right
n file.importMidi        Mod+M
n note.zoomIn            PageUp
n note.zoomOut           PageDown
n note.fitWidth          Shift+4
n note.zoomSel           Shift+5 5
)";

// Logic Pro runs on the Mac only: elsewhere Cmd is Ctrl, and the lines with the Control key are left out
const char kLogic[] = R"(
* transport.play         Space
* transport.playSel      Shift+Space
* transport.playView     Shift+PadEnter
* transport.start        PadEnter
* transport.stopHome     Pad0
* transport.pause        PadPeriod
* transport.home         Enter
* transport.toEnd        Alt+Enter
* transport.record       R PadStar
* transport.capture      Shift+R
* rec.discard            Mod+Period
* transport.barBack      Comma
* transport.barForward   Period
* transport.barsBack     Shift+Comma
* transport.barsForward  Shift+Period
* transport.loopStart    Ctl+Shift+Comma
* transport.loopEnd      Ctl+Shift+Period
* transport.goToBar      Slash
* ?                      PadSlash = Replace mode
* transport.loop         C
* loop.selBars           U
* loop.selection         Mod+U
* loop.earlier           Mod+Shift+Comma
* loop.later             Mod+Shift+Period
* loop.half              Mod+Alt+Shift+Comma
* loop.double            Mod+Alt+Shift+Period
* transport.metronome    K
* transport.countIn      Shift+K
* transport.prevMark     Alt+Comma
* transport.nextMark     Alt+Period
* arr.marker             Alt+Quote
* marker.rename          Shift+Quote
* marker.delete          Alt+Del
* marker.go#             Pad# 1-9
* rec.punch              Ctl+Alt+Mod+P
* track.clearSolos       Alt+S
* track.clearMutes       Ctl+Shift+M
* ses.stopAll            Mod+Enter
* view.arrangement       Mod+1
* view.mixer             X Mod+2
* view.noteEditor        P E Mod+4
* view.presets           Y
* view.devices           B I
* view.samples           O
* view.browser           F
* auto.mode              A
* view.sections          G Quote Mod+Shift+A Mod+Shift+K
* view.closeWindows      V Mod+W
* view.follow            Grave
* view.tempoLane         Mod+Shift+T
* chord.track            Mod+Shift+C
* view.nextArea          Tab
* view.prevArea          Shift+Tab
* view.fullScreen        mac:Ctl+Mod+F win:F11
* keyboard.play          Mod+K
* browser.search         Mod+F
* help.shortcuts         Alt+K
* help.tutorial          Shift+Slash F1
* project.songInfo       Alt+P
* track.colour           Alt+C
* file.start             Mod+N
* project.new            Mod+Shift+N
* file.open              Mod+O
* project.save           Mod+S
* file.saveAs            Mod+Shift+S
* project.close          Mod+Alt+W
* arr.placeAudio         Mod+Shift+I Mod+I
* file.export            Mod+B
* file.exportStems       Mod+Shift+E
* track.exportMidi       Mod+Alt+E
* ?                      Mod+E = Export one track as an audio file
* edit.undo              Mod+Z
* edit.redo              Mod+Shift+Z
* snap.toggle            Mod+G
* track.newAudio         Mod+Alt+A
* track.newInstrument    Mod+Alt+S Mod+Alt+N
* track.duplicate        Mod+Alt+Shift+D
* track.newLike          Mod+D
* track.delete           Mod+Del
* track.rename           Shift+Enter
* track.mute             M Alt+M
* track.solo             S
* track.monitor          Ctl+I
* rec.arm                Ctl+R
* track.group            Mod+Shift+D Mod+Shift+F Mod+Shift+G
* track.ungroup          Mod+Shift+U
* track.fold             Ctl+Mod+Right Ctl+Mod+Left
* track.bounce           Ctl+Mod+B
* similar.prev           LeftBracket
* similar.next           RightBracket
* ?                      H = Hide tracks
* ?                      N = Score editor
* ?                      W = Audio file editor
* ?                      D = List editors
* ?                      1 2 3 4 5 6 7 8 9 = Screensets
a edit.rename            Shift+N
a edit.copy              Mod+C
a edit.cut               Mod+X
a edit.paste             Mod+V
a ?                      Mod+Shift+V = Paste and replace
a edit.delete            Del
a edit.selectAll         Mod+A
a edit.selectNone        Shift+D
a edit.invertSel         Shift+I
a clip.selFollowing      Shift+F
a clip.selLoop           Shift+L
a clip.selMuted          Shift+M
a ?                      Shift+O = Select overlapped regions
a ?                      Shift+E = Select equal regions
a ?                      Shift+C = Select regions of the same colour
a clip.selPrev           Left
a clip.selNext           Right
a clip.selPrevAdd        Shift+Left
a clip.selNextAdd        Shift+Right
a track.selPrev          Up
a track.selNext          Down
a track.selPrevAdd       Shift+Up
a track.selNextAdd       Shift+Down
a clip.split             Mod+T
a clip.splitLoop         Mod+Alt+T
a clip.glue              Mod+J J
a clip.loop              L Ctl+L
a clip.duplicate         Mod+R
a clip.mute              Ctl+M
a clip.quantize16        Q
a clip.bounce            Ctl+B
a clip.toPlayhead        Semicolon
a clip.trimStart         Mod+LeftBracket
a clip.trimEnd           Mod+RightBracket
a clip.left              Alt+Left
a clip.right             Alt+Right
a clip.shorter           Alt+Shift+Left
a clip.longer            Alt+Shift+Right
a clip.semiUp            Alt+Up
a clip.semiDown          Alt+Down
a clip.octUp             Alt+Shift+Up
a clip.octDown           Alt+Shift+Down
a clip.reverse           Ctl+Shift+R
a clip.fade              Ctl+Alt+X
a clip.crop              Mod+Backslash
a ?                      Backslash = Remove overlaps
a ?                      Shift+Backslash = Trim to the next region
a ?                      Ctl+Alt+G = Normalize
a time.cut               Ctl+Mod+X
a time.insert            Ctl+Mod+I
a time.paste             Ctl+Mod+V
a time.duplicate         Ctl+Mod+R
a nav.hitPrev            Ctl+Comma
a nav.hitNext            Ctl+Period
a tools.letters          T
a view.zoomToggle        Z
a view.zoomBack          Alt+Z
a view.zoomLoop          Ctl+Shift+Z
a view.zoomTimeIn        Mod+Right
a view.zoomTimeOut       Mod+Left
a track.taller           Mod+Down
a track.lower            Mod+Up
a view.pageLeft          Home
a view.pageRight         End
n tools.letters          T
n note.selectNone        Shift+D
n note.invert            Shift+I
n note.selPrev           Left
n note.selNext           Right
n note.selPrevAdd        Shift+Left
n note.selNextAdd        Shift+Right
n note.selTop            Shift+Up
n note.selLow            Shift+Down
n note.up                Alt+Up
n note.down              Alt+Down
n note.octUp             Alt+Shift+Up
n note.octDown           Alt+Shift+Down
n note.left              Alt+Left
n note.right             Alt+Right
n note.shorter           Alt+Shift+Left
n note.longer            Alt+Shift+Right
n note.split             Mod+T
n note.glue              Mod+J J
n note.duplicate         Mod+R
n note.mute              Ctl+M
n note.quantize          Q
n note.unquantize        Mod+Alt+Q
n note.legato            Shift+Backslash
n ?                      Backslash = Trim overlapping notes
n note.stepIn            Alt+I
n note.zoomToggle        Z
n note.zoomBack          Alt+Z
n note.zoomIn            Mod+Right
n note.zoomOut           Mod+Left
n note.rowsTaller        Mod+Down
n note.rowsLower         Mod+Up
)";

// Pro Tools with Keyboard Focus on, as it starts
const char kProTools[] = R"(
* transport.play         Space Pad0
* transport.record       F12 Mod+Space Pad3
* rec.discard            Mod+Period
* ?                      Shift+Space = Play at half speed
* transport.loop         Mod+Shift+L Pad4
* rec.midiTakes          Alt+L Pad5
* rec.punch              Mod+Shift+P Pad6
* transport.barBack      Pad1
* transport.barForward   Pad2
* transport.metronome    Pad7
* transport.countIn      Pad8
* ?                      Pad9 = MIDI merge
* arr.marker             PadEnter
* transport.home         Enter
* transport.toEnd        Alt+Enter
* range.toStart          Shift+Enter
* range.toEnd            Alt+Shift+Enter
* transport.capture      Alt+Shift+Z
* view.mixer             Mod+Plus
* view.sections          Mod+Pad5
* ?                      Mod+Pad1 = Transport window
* app.palette            mac:Ctl+Shift+S Mod+K
* help.shortcuts         mac:Ctl+Shift+K Mod+Slash
* file.start             Mod+N
* file.open              Mod+O Mod+Shift+O
* project.close          Mod+Shift+W
* view.closeWindows      Mod+W
* project.save           Mod+S
* file.saveAs            Mod+Shift+S Ctl+Mod+S
* file.export            Mod+Alt+B
* arr.placeAudio         Mod+Shift+I
* file.importMidi        Mod+Alt+I
* edit.undo              Mod+Z
* edit.redo              Mod+Shift+Z
* track.newAudio         Mod+Shift+N
* track.duplicate        Alt+Shift+D
* track.group            Mod+G
* ?                      Mod+Shift+G = Suspend all groups
* track.freeze           Alt+Shift+C
* track.bounce           Mod+Alt+Shift+B
* track.solo             Shift+S
* track.mute             Shift+M
* rec.arm                Shift+R
* track.monitor          Shift+I
* mode.shuffle           F1 Alt+1
* mode.slip              F2 Alt+2
* ?                      F3 Alt+3 = Spot mode
* mode.grid              F4 Alt+4
* mode.next              Grave
* grid.widen             Ctl+Alt+PadPlus
* grid.narrow            Ctl+Alt+PadMinus
* ?                      Mod+Alt+PadPlus Mod+Alt+PadMinus = Change the nudge value
* ?                      Mod+Alt+G = Group the selected clips
* ?                      Mod+Alt+U = Ungroup the selected clips
* ?                      Mod+Alt+R = Regroup the clips
* ?                      Mod+L = Lock the selected clips
an edit.undo             Z
an edit.redo             Shift+Z
a ?                      F5 Mod+1 = Zoomer tool
a tool.pointer           Mod+7 F6 Mod+2 F8 Mod+4
a tool.range             F7 Mod+3
a ?                      F9 Mod+5 = Scrubber tool
a tool.pencil            F10 Mod+6
a edit.cut               Mod+X X
a edit.copy              Mod+C C
a edit.paste             Mod+V V
a edit.delete            Del Mod+B
a edit.selectAll         Mod+A
a clip.split             Mod+E B
a clip.glue              Mod+H
a clip.duplicate         Mod+D Alt+R
a clip.crop              Mod+T
a clip.mute              Mod+M
a clip.stripSilence      Mod+U
a clip.loop              Mod+Alt+L
a clip.rename            Mod+Alt+Shift+R
a clip.quantize16        Mod+0
a clip.consolidate       Alt+Shift+3
a clip.trimStart         A
a clip.trimEnd           S
a clip.fadeInHere        D Alt+D
a clip.fadeOutHere       G Alt+G
a clip.fade              F Mod+F
a clip.toPlayhead        H
a ?                      J = Snap the sync point to the playhead
a clip.endToPlayhead     K
a clip.left              Comma PadMinus
a clip.right             Period PadPlus
a clip.leftBig           M
a clip.rightBig          Slash
a time.insert            Mod+Shift+E
a nav.hitPrev            L mac:Alt+Tab win:Mod+Tab
a nav.hitNext            Quote Tab
a nav.hitPrevSel         mac:Alt+Shift+Tab win:Mod+Shift+Tab
a nav.hitNextSel         Shift+Tab
a track.selPrev          P
a track.selNext          Semicolon
a range.markIn           Down
a range.markOut          Up
a loop.locators          0
a loop.select            O
a transport.playSel      LeftBracket Alt+LeftBracket 7
a transport.playLoop     RightBracket
a transport.playSelEnd   9
a ?                      6 8 = Play up to the start or end of the selection
a view.zoom#             # 1-5
a ?                      Minus = Playlist view
a view.zoomToggle        E Ctl+E
a view.zoomTimeOut       R Mod+LeftBracket
a view.zoomTimeIn        T Mod+RightBracket
a view.toSelStart        Q
a view.toSelEnd          W
a ?                      Y U I = Snap to a time stamp
a ?                      N = Insertion follows playback
a view.zoomAll           Alt+A
a view.zoomSel           Alt+F
a ?                      Mod+Alt+RightBracket Mod+Alt+LeftBracket = Waveform height
a track.taller           Ctl+Down
a track.lower            Ctl+Up
n note.tool1             Mod+7 F6 Mod+2 F7 Mod+3 F8 Mod+4
n note.tool9             F5 Mod+1
n note.tool10            F9 Mod+5
n note.tool2             F10 Mod+6
n note.cut               X Mod+X
n note.copy              C Mod+C
n note.paste             V Mod+V
n note.split             B Mod+E
n note.glue              Mod+H
n note.duplicate         Mod+D Alt+R
n note.mute              Mod+M
n note.quantize          Mod+0
n note.up                Up
n note.down              Down
n note.octUp             Shift+Up
n note.octDown           Shift+Down
n note.velUp             Mod+Up
n note.velDown           Mod+Down
n note.selPrev           Left
n note.selNext           Right
n note.shorter           Alt+Left
n note.longer            Alt+Right
n note.left              PadMinus Comma
n note.right             PadPlus Period
n note.zoomOut           R Mod+LeftBracket
n note.zoomIn            T Mod+RightBracket
n note.zoomToggle        E Ctl+E
n note.fitWidth          Alt+A
n note.zoomSel           Alt+F
)";

const char kReaper[] = R"(
* transport.play         Space
* transport.playPause    Enter
* transport.record       Mod+R
* transport.loop         R
* transport.home         Home W
* transport.toEnd        End
* transport.metronome    Mod+Shift+M
* project.new            Mod+N Mod+Alt+N
* file.open              Mod+O
* project.save           Mod+S
* file.saveAs            Mod+Alt+S
* project.saveCopy       Mod+Alt+Shift+S
* file.export            Mod+Alt+R
* project.songInfo       Alt+Enter
* project.close          Mod+W Mod+F4
* app.settings           mac:Mod+Comma Mod+P
* app.palette            Shift+Slash Mod+K
* edit.undo              Mod+Z
* edit.redo              Mod+Shift+Z
* arr.marker             M
* marker.addNamed        Shift+M
* arr.secAdd             Shift+R
* transport.prevMark     LeftBracket
* transport.nextMark     RightBracket
* marker.go#             # 1-9
* marker.set#            Mod+# 1-9
* track.newAudio         Mod+T
* track.louder           Mod+Up
* track.softer           Mod+Down
* track.mute             Alt+M
* view.automation        V
* ?                      P = Pan envelope
* ?                      T = Next take
* ?                      Shift+T = Previous take
* ?                      L = Lock
* view.mixer             Mod+M
* view.samples           Mod+Alt+X
* view.fullScreen        mac:Ctl+Mod+F win:F11 
* snap.menu              Alt+L
* mode.shuffle           Alt+P
* mode.xfade             Alt+X
a snap.toggle            Alt+S
a ?                      Alt+G = Show the grid lines
a transport.stepBack     Left
a transport.stepForward  Right
a transport.barBack      Mod+Left
a transport.barForward   Mod+Right
a range.stepBack         Shift+Left
a range.stepForward      Shift+Right
a edit.copy              Mod+C Mod+Shift+C
a edit.cut               Mod+X Mod+Shift+X Mod+Delete
a edit.paste             Mod+V
a edit.delete            Del
a edit.selectAll         Mod+A
a clip.duplicate         Mod+D Mod+Shift+D
a clip.split             S
a range.split            Shift+S
a clip.splitHits         D
a clip.glue              H Mod+Shift+G
a clip.fade              X
a ?                      Shift+X = Trim behind the items
a clip.rename            F2
a ?                      G = Group the selected items
a ?                      U = Ungroup the selected items
a ?                      Mod+Shift+N = Normalize
a ?                      N = Nudge window
a range.left             Comma
a range.right            Period
a range.prevLen          Shift+Comma
a range.nextLen          Shift+Period
a range.markIn           Shift+LeftBracket
a range.markOut          Shift+RightBracket
a transport.toSel        Mod+LeftBracket
a transport.toSelEnd     Mod+RightBracket
a nav.hitNext            Tab
a nav.hitPrev            Shift+Tab
a clip.left              Pad4
a clip.right             Pad6
a clip.trackUp           Pad8
a clip.trackDown         Pad2
a ?                      Pad1 Pad3 = Move the content inside the item
a track.selPrev          Mod+Alt+Up Up
a track.selNext          Mod+Alt+Down Down
a track.selPrevAdd       Mod+Alt+Shift+Up
a track.selNextAdd       Mod+Alt+Shift+Down
a view.tracksTall        Grave
a view.tracksSmall       Shift+Grave
a view.zoomTimeIn        Plus
a view.zoomTimeOut       Minus
a track.taller           PageUp
a track.lower            PageDown
a view.zoomSel           Mod+PageUp
a view.fitWidth          Mod+PageDown
a view.scrollLeft        Alt+Left
a view.scrollRight       Alt+Right
n note.quantize          Q
n note.split             S
n note.mute              Alt+M
n note.snap              Alt+S
n note.left              Mod+Left Pad4
n note.right             Mod+Right Pad6
n note.up                Mod+Up Pad8 Up
n note.down              Mod+Down Pad2 Down
n note.octUp             Alt+Pad8 Shift+Up
n note.octDown           Alt+Pad2 Shift+Down
)";

const char kReason[] = R"(
* transport.play         Space
* transport.start        PadEnter
* transport.stopHome     Pad0 Shift+Enter
* transport.home         PadPeriod
* transport.record       Mod+Enter PadStar
* transport.barBack      Pad7
* transport.barForward   Pad8
* transport.barsBack     Pad4
* transport.barsForward  Pad5
* transport.loopStart    Pad1 Alt+Left
* transport.loopEnd      Pad2 Alt+Right
* tempo.up               PadPlus
* tempo.down             PadMinus
* transport.metronome    C Pad9
* transport.countIn      Mod+P
* transport.loop         L PadSlash
* loop.selection         Mod+L
* loop.selPlay           P
* loop.laterBar          Alt+Shift+Up
* loop.earlierBar        Alt+Shift+Down
* loop.later             Alt+Up
* loop.earlier           Alt+Down
* ?                      Comma Pad3 = New dub
* ?                      Period Pad6 = New alternative take
* view.spectrum          F2
* view.effectsBrowser    F3
* view.keyboard          F4
* view.mixer             F5
* view.devices           F6
* view.arrangement       F7
* view.noteEditor        F8 Shift+Tab Mod+E
* view.browser           F9
* ?                      Tab = Turn the rack around
* browser.search         Mod+F
* view.presets           Mod+B
* view.follow            F
* view.sections          B
* ?                      K = Show or hide the cables
* file.start             Mod+N
* file.open              Mod+O
* project.save           Mod+S
* file.saveAs            Mod+Shift+S
* project.close          Mod+W
* arr.placeAudio         mac:Mod+Alt+I win:Mod+Shift+I
* edit.undo              Mod+Z
* edit.redoAlt           Mod+Y
* track.newAudio         Mod+T
* track.newInstrument    Mod+I
* track.group            Mod+G
* ?                      Mod+Shift+M = New mix channel
a tool.pointer           Q
a tool.pencil            W
a tool.eraser            E
a tool.scissors          R
a tool.mute              T
a ?                      Y = Magnifying glass tool
a ?                      U = Hand tool
a ?                      I = Speaker tool
a view.noteEditor        Enter
a edit.copy              Mod+C
a edit.cut               Mod+X
a edit.paste             Mod+V
a edit.delete            Del
a edit.selectAll         Mod+A
a clip.duplicate         Mod+D
a clip.quantize16        Mod+K
a clip.glue              Mod+J
a clip.mute              M
a snap.toggle            S
a clip.fade              X
a clip.split             Alt+X
a clip.semiUp            Mod+Up
a clip.semiDown          Mod+Down
a clip.octUp             Mod+Shift+Up
a clip.octDown           Mod+Shift+Down
a view.zoomTimeIn        H Mod+Plus
a view.zoomTimeOut       G Mod+Minus
a track.taller           Mod+Alt+Plus
a track.lower            Mod+Alt+Minus
a view.zoomToggle        Z
a view.zoomAll           Shift+Z
a clip.selPrev           Left
a clip.selNext           Right
a clip.selPrevAdd        Shift+Left
a clip.selNextAdd        Shift+Right
a track.selPrev          Up
a track.selNext          Down
a clip.left              Mod+Left
a clip.right             Mod+Right
a clip.leftBeat          Mod+Shift+Left
a clip.rightBeat         Mod+Shift+Right
a clip.leftFine          Mod+Alt+Left
a clip.rightFine         Mod+Alt+Right
n note.tool1             Q
n note.tool2             W
n note.tool5             E
n note.tool6             R
n note.tool7             T
n note.tool9             Y
n note.tool8             U
n note.tool10            I
n note.quantize          Mod+K
n note.glue              Mod+J
n note.duplicate         Mod+D
n note.mute              M
n note.snap              S
n note.split             Alt+X
n note.up                Mod+Up
n note.down              Mod+Down
n note.octUp             Mod+Shift+Up
n note.octDown           Mod+Shift+Down
n note.zoomIn            H Mod+Plus
n note.zoomOut           G Mod+Minus
n note.zoomToggle        Z
n note.fitWidth          Shift+Z
n note.selPrev           Left
n note.selNext           Right
n note.selPrevAdd        Shift+Left
n note.selNextAdd        Shift+Right
n note.selUp             Up
n note.selDown           Down
n note.left              Mod+Left
n note.right             Mod+Right
n note.leftBeat          Mod+Shift+Left
n note.rightBeat         Mod+Shift+Right
n note.leftFine          Mod+Alt+Left
n note.rightFine         Mod+Alt+Right
)";

const char kStudioOne[] = R"(
* transport.play         Space
* transport.start        Enter PadEnter
* transport.stopHome     Pad0
* transport.record       PadStar
* transport.home         Comma PadPeriod
* transport.stepForward  PadPlus
* transport.stepBack     PadMinus
* transport.barForward   Shift+PadPlus
* transport.barBack      Shift+PadMinus
* transport.loopStart    Pad1
* transport.loopEnd      Pad2
* transport.loop         Slash PadSlash
* loop.selBars           P
* loop.selection         Shift+P
* ?                      O = Pre-roll
* rec.punch              I
* transport.metronome    C
* transport.goToBar      Mod+T
* ?                      Mod+Space = Playhead to the pointer
* nav.hitNext            Alt+Shift+N
* nav.hitPrev            Alt+Shift+B
* transport.nextMark     Shift+N
* transport.prevMark     Shift+B
* arr.marker             Insert
* marker.addNamed        Shift+Insert
* marker.go1             Pad3
* marker.go2             Pad4
* marker.go3             Pad5
* marker.go4             Pad6
* marker.go5             Pad7
* marker.go6             Pad8
* marker.go7             Pad9
* view.noteEditor        F2
* view.mixer             F3
* view.devices           F4 F11
* view.browser           F5
* view.instrumentBrowser F6
* view.effectsBrowser    F7
* view.samples           F8 F9
* ?                      F10 = Pool
* view.closeWindows      F12
* view.clips             B
* view.fullScreen        mac:Ctl+Mod+F
* view.follow            F
* app.palette            Mod+K
* browser.search         Mod+F
* file.start             Mod+N
* file.open              Mod+O
* project.save           Mod+S
* file.saveAs            Mod+Alt+S
* project.saveCopy       Mod+Alt+Shift+S
* project.close          Mod+W
* file.export            Mod+E
* file.exportStems       Mod+Shift+E
* arr.placeAudio         Mod+Shift+O
* edit.undo              Mod+Z
* edit.redo              Mod+Shift+Z
* edit.redoAlt           Mod+Y
* track.newAudio         T
* track.delete           Shift+T
* track.mute             M
* track.solo             S
* rec.arm                R
* track.monitor          U
* auto.mode              A
* auto.back              J
* auto.write             K
* ?                      H = Next parameter
* ?                      Shift+H = Previous parameter
* track.group            Mod+G
* track.ungroup          Mod+Shift+G
* track.clearMutes       Mod+Shift+M
* track.clearSolos       Mod+Shift+S
* mode.shuffle           Mod+Alt+R
a transport.toSel        L
a tool.pointer           1
a tool.range             2
a tool.scissors          3
a tool.eraser            4
a tool.pencil            5
a tool.mute              6
a wz.tool                7
a ?                      8 = Listen tool
a view.zoomTimeIn        E
a view.zoomTimeOut       W
a track.taller           Shift+E
a track.lower            Shift+W
a view.zoomToggle        Z
a view.zoomAll           Alt+Z
a view.zoomBack          Alt+W
a ?                      Alt+E = Redo zoom
a ?                      Shift+Z = Store the zoom
a view.zoomLoop          Shift+L
a view.zoomSel           Shift+S Alt+S
a edit.copy              Mod+C
a edit.cut               Mod+X
a edit.paste             Mod+V
a edit.pasteOrigin       Mod+Shift+V
a edit.delete            Del
a edit.selectAll         Mod+A
a edit.selectNone        Mod+D
a edit.invertSel         Mod+I
a clip.selTrack          Mod+Shift+A
a clip.selLoop           Alt+L
a clip.duplicate         D
a clip.linkedDup         Shift+D
a time.duplicate         Alt+D
a time.delete            Mod+Alt+D
a time.insert            Mod+Alt+I
a clip.selPrev           Left
a clip.selNext           Right
a clip.selPrevAdd        Shift+Left
a clip.selNextAdd        Shift+Right
a track.selPrev          Up LeftBracket
a track.selNext          Down RightBracket
a clip.left              Alt+Left
a clip.right             Alt+Right
a clip.leftBig           Mod+Alt+Left
a clip.rightBig          Mod+Alt+Right
a clip.trackUp           Alt+Up
a clip.trackDown         Alt+Down
a clip.split             Alt+X
a clip.splitLoop         Mod+Shift+X
a range.split            Mod+Alt+X
a clip.toPlayhead        Mod+L
a snap.toggle            N
a clip.fade              X
a ?                      Alt+N = Normalize
a clip.reverse           Mod+R
a clip.gainUp            Alt+PadPlus
a clip.gainDown          Alt+PadMinus
a clip.bounce            Mod+B
a edit.bounce            Mod+Alt+B
a clip.glue              G
a clip.quantize16        Q
a clip.mute              Shift+M
a clip.newMidi           Mod+P
a clip.newSteps          Mod+Shift+P
n note.tool1             1
n note.tool6             3
n note.tool5             4
n note.tool2             5
n note.tool7             6
n note.tool10            8
n note.zoomIn            E
n note.zoomOut           W
n note.rowsTaller        Shift+E
n note.rowsLower         Shift+W
n note.zoomToggle        Z
n note.fitWidth          Alt+Z
n note.zoomSel           Shift+S Alt+S
n note.duplicate         D
n note.selectNone        Mod+D
n note.invert            Mod+I
n note.snap              N
n note.glue              G
n note.split             Alt+X
n note.quantize          Q
n note.quantHalf         Alt+Q
n note.unquantize        Shift+Q
n note.mute              Shift+M
n note.left              Alt+Left
n note.right             Alt+Right
n note.leftBig           Mod+Alt+Left
n note.rightBig          Mod+Alt+Right
)";

struct Table { KeySet set; const char* text; };
const Table kTables[] = {
    {{"live", "Ableton Live"}, kLive}, {{"bitwig", "Bitwig Studio"}, kBitwig}, {{"cubase", "Cubase"}, kCubase},
    {{"fl", "FL Studio"}, kFl},        {{"logic", "Logic Pro"}, kLogic},       {{"protools", "Pro Tools"}, kProTools},
    {{"reaper", "REAPER"}, kReaper},   {{"reason", "Reason"}, kReason},        {{"studioone", "Studio One"}, kStudioOne}};

constexpr uint32_t kControl = kPrimary == kCmd ? kCtrl : kCmd;  // the Mac's Control key (key_sets.h, keySetLines)

// one key of a line: "mac:Ctl+Shift+K". 1 = read, 0 = not for this system, -1 = no key
int readKey(std::string t, bool mac, Key& key, uint32_t& mods) {
  if (t.rfind("mac:", 0) == 0) { if (!mac) return 0; t.erase(0, 4); }
  else if (t.rfind("win:", 0) == 0) { if (mac) return 0; t.erase(0, 4); }
  mods = 0;
  for (size_t p; (p = t.find('+')) != std::string::npos; t.erase(0, p + 1)) {
    const std::string m = t.substr(0, p);
    if (m == "Mod") mods |= kPrimary;
    else if (m == "Shift") mods |= kShift;
    else if (m == "Alt") mods |= kAlt;
    else if (m == "Ctl") { if (!mac) return 0; mods |= kControl; }
    else return -1;
  }
  static const std::map<std::string, Key> N = {
      {"Space", Key::Space}, {"Enter", Key::Enter}, {"Tab", Key::Tab}, {"Backspace", Key::Backspace}, {"Delete", Key::Delete}, {"Insert", Key::Insert},
      {"Left", Key::Left}, {"Right", Key::Right}, {"Up", Key::Up}, {"Down", Key::Down}, {"Home", Key::Home}, {"End", Key::End},
      {"PageUp", Key::PageUp}, {"PageDown", Key::PageDown}, {"Plus", Key::Plus}, {"Minus", Key::Minus}, {"Comma", Key::Comma}, {"Period", Key::Period},
      {"Slash", Key::Slash}, {"Grave", Key::Grave}, {"Semicolon", Key::Semicolon}, {"Quote", Key::Quote}, {"LeftBracket", Key::LeftBracket},
      {"RightBracket", Key::RightBracket}, {"Backslash", Key::Backslash}, {"F1", Key::F1}, {"F2", Key::F2}, {"F3", Key::F3}, {"F4", Key::F4},
      {"F5", Key::F5}, {"F6", Key::F6}, {"F7", Key::F7}, {"F8", Key::F8}, {"F9", Key::F9}, {"F10", Key::F10}, {"F11", Key::F11}, {"F12", Key::F12},
      {"PadEnter", Key::PadEnter}, {"PadPlus", Key::PadPlus}, {"PadMinus", Key::PadMinus}, {"PadStar", Key::PadStar}, {"PadSlash", Key::PadSlash},
      {"PadPeriod", Key::PadPeriod}};
  if (t == "Del") key = mac ? Key::Backspace : Key::Delete;
  else if (t.size() == 1) key = letterKey(t[0]);
  else if (t.size() == 4 && t.rfind("Pad", 0) == 0 && t[3] >= '0' && t[3] <= '9') key = Key(int(Key::Pad0) + (t[3] - '0'));
  else { auto it = N.find(t); key = it == N.end() ? Key::Unknown : it->second; }
  return key == Key::Unknown ? -1 : 1;
}

std::string withNumber(std::string s, char n) {
  std::replace(s.begin(), s.end(), '#', n);
  return s;
}

// both would answer to it somewhere: the same key, in the same area or one of them everywhere
bool meets(const SetKey& s, Key key, uint32_t mods, const std::string& where) {
  return s.key == key && s.mods == mods && (s.where == where || s.where.empty() || where.empty());
}

struct Home { Key key; uint32_t mods; std::string where; };
struct State {
  std::map<std::string, Home> home;         // Fortuan's own key of every command
  std::vector<frame::SecondKey> second;     // and its second keys
};
State& st() { static State s; return s; }

constexpr bool kMac = kPrimary == kCmd;

}  // namespace

const std::vector<KeySet>& keySets() {
  static const std::vector<KeySet> all = [] {
    std::vector<KeySet> v{{"fortuan", "Fortuan"}};
    for (const Table& t : kTables) v.push_back(t.set);
    return v;
  }();
  return all;
}

const char* keySetName(const std::string& id) {
  for (const KeySet& s : keySets()) if (id == s.id) return s.name;
  return "Fortuan";
}

std::vector<SetKey> keySetLines(const std::string& set, bool mac, std::vector<std::string>* bad) {
  std::vector<SetKey> out;
  const char* text = "";
  for (const Table& t : kTables) if (set == t.set.id) text = t.text;
  std::istringstream in(text);
  for (std::string line; std::getline(in, line);) {
    if (const size_t h = line.find("  // "); h != std::string::npos) line.resize(h);  // a remark
    std::string what;
    if (const size_t q = line.find(" = "); q != std::string::npos) { what = line.substr(q + 3); line.resize(q); }
    std::istringstream words(line);
    std::string area, id;
    if (!(words >> area >> id)) continue;
    std::vector<std::string> keys;
    for (std::string w; words >> w;) keys.push_back(w);
    char lo = 0, hi = 0;
    if (id.find('#') != std::string::npos && !keys.empty() && keys.back().size() == 3 && keys.back()[1] == '-') {
      lo = keys.back()[0];
      hi = keys.back()[2];
      keys.pop_back();
    }
    const bool quiet = id == "?";
    if ((quiet && (what.empty() || keys.empty())) || (area != "*" && area != "a" && area != "n" && area != "an")) { if (bad) bad->push_back(line); continue; }
    for (char n = lo; n <= hi; ++n) {
      const std::string cmd = quiet ? "" : lo ? withNumber(id, n) : id;
      if (keys.empty()) out.push_back({cmd, "", "", Key::Unknown, 0});  // named without a key: it has none in this set
      for (const std::string& w : keys) {
        SetKey k;
        k.id = cmd;
        k.what = what;
        const int r = readKey(lo ? withNumber(w, n) : w, mac, k.key, k.mods);
        if (r < 0 && bad) bad->push_back(line + ": " + w);
        if (r <= 0) continue;
        if (area == "*") out.push_back(k);
        if (area[0] == 'a') { k.where = "arrange"; out.push_back(k); }
        if (area.back() == 'n') { k.where = "notes"; out.push_back(k); }
      }
    }
  }
  return out;
}

void applyKeySet(AppCore& app, const std::string& set, bool mac) {
  Registry& R = app.frame().cmds;
  State& S = st();
  for (const CommandDef& c : R.all()) S.home.emplace(c.id, Home{c.key, c.mods, c.where});  // one that came later (a macro)
  const std::vector<SetKey> lines = keySetLines(set, mac);
  std::map<std::string, std::vector<const SetKey*>> named;
  for (const SetKey& l : lines)
    if (!l.id.empty()) { auto& v = named[l.id]; if (l.key != Key::Unknown) v.push_back(&l); }
  auto taken = [&](Key key, uint32_t mods, const std::string& where) {
    return std::any_of(lines.begin(), lines.end(), [&](const SetKey& l) { return meets(l, key, mods, where); });
  };
  std::vector<frame::SecondKey> second;
  std::vector<std::string> ids;
  for (const CommandDef& c : R.all()) ids.push_back(c.id);
  for (const std::string& id : ids) {
    const Home& h = S.home.at(id);
    if (auto it = named.find(id); it != named.end()) {
      const auto& ks = it->second;
      if (ks.empty()) { R.setKey(id, Key::Unknown, 0, h.where); continue; }
      R.setKey(id, ks[0]->key, ks[0]->mods, ks[0]->where);
      for (size_t i = 1; i < ks.size(); ++i) second.push_back({id, ks[i]->key, ks[i]->mods, ks[i]->where});
      continue;
    }
    const bool keeps = h.key != Key::Unknown && !taken(h.key, h.mods, h.where);
    R.setKey(id, keeps ? h.key : Key::Unknown, keeps ? h.mods : 0, h.where);
    bool has = keeps || h.key == Key::Unknown;
    for (const frame::SecondKey& s : S.second) {
      if (s.id != id || taken(s.key, s.mods, s.where)) continue;
      if (has) { second.push_back({s.id, s.key, s.mods, s.where}); continue; }
      R.setKey(id, s.key, s.mods, s.where);  // its first key went to the set: the next one is shown now
      has = true;
    }
  }
  // the palette and the list of the keys are the way to everything else: they never go without a key
  static const std::map<std::string, std::vector<Home>> kAlways = {
      {"app.palette", {{Key::K, kPrimary | kAlt, ""}, {Key::K, kPrimary | kShift, ""}}},
      {"help.shortcuts", {{Key::Slash, kPrimary | kAlt, ""}, {Key::Slash, kPrimary | kShift, ""}}}};
  for (auto& [id, spare] : kAlways) {
    const CommandDef* c = R.find(id);
    if (!c || c->key != Key::Unknown) continue;
    for (const Home& h : spare) {
      CommandDef mine = *c;
      mine.key = h.key;
      mine.mods = h.mods;
      if (taken(h.key, h.mods, h.where) || std::any_of(R.all().begin(), R.all().end(), [&](const CommandDef& o) { return Registry::clash(o, mine); })) continue;
      R.setKey(id, h.key, h.mods, h.where);
      break;
    }
  }
  R.second = std::move(second);
  R.quiet.clear();
  for (const SetKey& l : lines) if (l.id.empty()) R.quiet.push_back({l.key, l.mods, l.where, l.what});
}

std::string keySetNow(AppCore& app) {
  const std::string id = app.frame().prefs.text("keys.set");
  for (const KeySet& s : keySets()) if (id == s.id) return id;
  return "fortuan";
}

bool keySetOn(AppCore& app) { return keySetNow(app) != "fortuan"; }

std::string homeWhere(const std::string& id) {
  auto it = st().home.find(id);
  return it == st().home.end() ? "" : it->second.where;
}

void installKeySets(AppCore& app) {
  AppCore* ap = &app;
  Registry& R = app.frame().cmds;
  State& S = st();
  S = State{};
  for (const CommandDef& c : R.all()) S.home[c.id] = {c.key, c.mods, c.where};
  S.second = R.second;
  R.keySets.clear();
  for (const KeySet& s : keySets()) R.keySets.push_back({s.id, s.name});
  R.keySet = [ap] { return keySetNow(*ap); };
  R.useKeySet = [ap](const std::string& id) { ap->frame().prefs.set("keys.set", frame::Json(id)); };
  R.onQuiet = [ap](const std::string& what) {
    ap->ui().notify(what + " (" + keySetName(keySetNow(*ap)) + "): Fortuan does not have this", 0);
  };
  app.frame().prefs.observe([ap](const std::string& id) {
    if (id != "keys.set") return;
    workshop::rebase([ap] { applyKeySet(*ap, keySetNow(*ap), kMac); });
    if (ap->frame().cmds.keysChanged) ap->frame().cmds.keysChanged();
    ap->ui().invalidateAll();
  });
  if (keySetOn(app)) applyKeySet(app, keySetNow(app), kMac);
}

}  // namespace fn::ease
