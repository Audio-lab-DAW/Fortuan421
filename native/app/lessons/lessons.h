// Fortuan Native (task NGP4): Lessons, the page's lesson runner (lane M, LM_LESSONS) in C++.
// Four short lessons on the open song (a rolling bass, sidechain kick and bass, a build with a filter sweep, mixing a drop).
// Each step checks the song while you work (every 0.15 s on the window's frame clock, no timer of its own), shows a live
// line with the numbers it looks at, and can do the step for you ("Do it for me", one undo step). Progress is kept in the
// settings (lessons.progress). Commands: help.lessons (the list), lm.<id> (start one).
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
  const char* body;
  bool fix = true;     // has "Do it for me"
  bool mustAct = false;  // already true at the start does not count: the step wants a change
};

struct LessonDef {
  const char* id;  // "lm.rollingBass"
  const char* title;
  int minutes;
  const char* skill;
  std::vector<StepDef> steps;
};

const std::vector<LessonDef>& all();

// the runner (one per app); tests drive it through these
class Runner;
Runner* install(AppCore& app);
Runner* runner();

bool start(const std::string& id, int at = 0);
void end();
bool running();
std::string current();   // lesson id ("" = none)
int stepIndex();
bool stepOk();           // the current step's check passed
std::string liveLine();  // the current step's live line
bool doIt();             // "Do it for me" for the current step
void next();             // skip / go on
void back();
void tick();             // one check pass now (the card does it every 0.15 s)
int progress(const std::string& id);  // steps done (steps.size() = done)
int doneCount();
void notePeak(double dbfs);           // a master peak reading (the arrangement's meters feed it)

}  // namespace fn::lessons
