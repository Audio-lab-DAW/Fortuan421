// Fortuan Native: Tutorials (they began as the page's lessons, LM_LESSONS). Short courses on the open song. Each step checks the
// song while you work (every 0.15 s on the window's frame clock, no timer of its own) and shows a live line with what it looks at.
// A box stands beside the thing the step is about, with a ring and the result in green; a hand can show it ("Show me": done, then
// put back) or do it ("Do it for me", one undo step). Ilja's picks of 26 Dec 2026: docs/native-ui/tutorials.md. Progress is kept
// in the settings (lessons.progress). Commands: help.menu (the ? menu), help.lessons (the list), lm.<id> (start one).
#pragma once
#include <string>
#include <vector>

namespace fn {
class AppCore;
}

namespace fn::lessons {

struct StepDef {
  const char* check;   // the check / live line / fix key
  const char* title;
  const char* body;    // one line: how. {file.export} = that command's key
  bool fix = true;     // has "Show me" and "Do it for me"
  bool mustAct = false;  // already true at the start does not count: the step wants a change
};

struct LessonDef {
  const char* id;  // "lm.rollingBass"
  const char* title;
  int minutes;
  const char* goal;  // what for: one of goals()
  std::vector<StepDef> steps;
};

const std::vector<LessonDef>& all();
const std::vector<const char*>& goals();         // the headings of the list, in their order
std::vector<const LessonDef*> ordered();         // all, as the list shows them
const LessonDef* find(const std::string& id);
const LessonDef* nextOf(const std::string& id);  // what to go on with; null = all are done

// the runner (one per app); tests drive it through these
class Runner;
Runner* install(AppCore& app);
Runner* runner();
extern bool quick;       // tests: the hand does everything at once

bool start(const std::string& id, int at = 0);
void close();            // the X: asks first when tracks were added
void end();              // at once
bool running();
bool atEnd();            // the last step is done: the box shows the end
void keep(bool yes);     // there: the tracks it added stay, or go (one undo step)
std::string current();   // tutorial id ("" = none)
int stepIndex();
bool stepOk();           // the current step's check passed
std::string liveLine();  // the current step's live line
bool doIt();             // "Do it for me" for the current step
bool showMe();           // "Show me"
bool handBusy();         // the hand is at it
void next();             // skip / go on
void back();
void jump(int step);
void tick();             // one check pass now (the box does it every 0.15 s)
int progress(const std::string& id);  // steps done (steps.size() = done)
int doneCount();
void notePeak(double dbfs);           // a master peak reading (the arrangement's meters feed it)

// help_menu.cpp
void openHelpMenu(AppCore& app);      // under the ? button: search, Point at things, Tutorials, Keys, What is new
void openList(AppCore& app);          // Tutorials by goal, and the short films

}  // namespace fn::lessons
