// Fortuan Native (task NUI stage 15): the axolotl assistant without the page. One shared skills registry (the page's AIS):
// every skill brings chips, a local answer (works with no AI at all) and tools the AI may call; the app's command
// registry is a skill too, so the assistant can run anything a menu can. Providers as in desktop/as-assistant.js: the
// Claude API, or any OpenAI-compatible service (Gemini, Groq, OpenRouter, Ollama on this computer, ChatGPT, your own);
// keys live in the platform key store, never in a file. Spend: tokens per answer, a month total and a monthly stop.
// The network runs on a job thread; tools always run on the UI thread (they change the song).
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ai/net.h"
#include "frame/json.h"

namespace fn::ai {

using frame::Json;

struct Provider {
  std::string id, name, kind, base, model, hint, site;  // kind "anthropic" | "openai"
  int key = 1;                                          // 0 none, 1 needed, 2 optional
  bool free = false;
  std::vector<std::string> models;
};
const std::vector<Provider>& providers();
const Provider* provider(const std::string& id);
double costUsd(const std::string& model, double inTok, double outTok);
std::string redact(const std::string& s, const std::string& key = "");

struct ToolDef {
  std::string name, description;
  Json schema;                                      // JSON Schema of the input
  std::function<std::string(const Json&)> run;      // UI thread; returns text for the AI (and the card)
};

struct MenuLine { std::string tab, section, phrase; };  // a sentence offered in the assistant's Mix / Dynamics / ... lists

struct Skill {
  std::string id, title;
  std::vector<std::string> chips;                   // suggestions under the chat
  std::function<std::string(const std::string&)> local;  // answer without the AI ("" = not mine)
  std::vector<ToolDef> tools;
  std::function<std::string()> sys;                 // extra system prompt lines (may be null)
  std::vector<MenuLine> menu;                       // every phrase here is answered by `local`
};

class Skills {
 public:
  void add(Skill s, bool front = false);            // same id replaces
  const std::vector<Skill>& list() const { return fList; }
  const ToolDef* tool(const std::string& name) const;
  std::vector<std::string> chips(size_t max = 8) const;
  std::string localAnswer(const std::string& text, std::string* id = nullptr) const;  // the first skill that answers
  std::string owner(const std::string& tool) const;  // the skill a tool belongs to
  std::string systemPrompt() const;

 private:
  std::vector<Skill> fList;
};

struct ChatMsg {
  std::string role;                 // "user" | "assistant" | "tool" (a card: what a tool did) | "error"
  std::string text;
  std::string tool;                 // for cards: the tool's name
  bool undoable = false;            // the answer changed the song (one undo per answer)
  double usd = 0;
};

struct AssistantSettings {
  std::string provider = "claude", model;   // model "" = the provider's default
  std::string customBase;
  int maxTokens = 2048;
  double stopUsd = 200;                      // monthly stop
  bool simple = false;                       // Mode: Advanced (default) / Simple
};

class Assistant {
 public:
  Assistant(Http* http, KeyStore* keys, Jobs& jobs, Skills& skills) : fHttp(http), fKeys(keys), fJobs(jobs), fSkills(skills) {}
  AssistantSettings settings;
  std::string usagePath;                     // month totals (no key in it); "" = not kept

  bool hasKey() const;
  bool setKey(const std::string& key);       // checks the shape first
  std::string keyWhere() const { return fKeys ? fKeys->where() : "nowhere"; }

  // Sends a message. Without a key (or with a skill that answers locally) the answer comes at once.
  void send(const std::string& text);
  bool busy() const { return fBusy; }
  void stop();                               // also ends an answer that is still listening
  void clear();
  const std::vector<ChatMsg>& messages() const { return fMsgs; }
  std::function<void()> changed;             // UI thread: the conversation changed
  std::function<bool()> undo;                // the song's undo (per answer)
  // the song's undo steps now, and joining all steps since a count into one: an answer is one undo step
  std::function<size_t()> undoSteps;
  std::function<void(size_t since)> joinSteps;
  std::function<void(const std::string& skill)> answered;  // which skill did something just now
  bool undoLast();
  bool canUndo() const;                      // an answer changed the song and that is not undone yet
  double monthUsd() const { return fMonthUsd; }

  // An answer that takes time (listening to the song). A rule or tool calls later() while it runs and returns what to show
  // meanwhile; the Answer is called once on the UI thread with what to do then (change the song) and say. It does nothing
  // when the conversation was stopped or cleared in the meantime.
  using Answer = std::function<void(const std::function<std::string()>&)>;
  Answer later();
  bool waiting() const { return fWait != nullptr; }
  void progress(const std::string& text);    // what the waiting answer shows now
  std::function<void()> stopped;             // the user pressed Stop or Clear while an answer was waiting

  // For tests: the request body the provider would get, and feeding a response by hand.
  Json requestBody() const;
  bool handleResponse(int status, const std::string& body, std::string& err);  // true = done (no more tool calls)

 private:
  void request();
  void beginChange();
  void endChange();                          // joins the answer's steps into one and marks it undoable
  void refuseTools(const Json& calls, const std::string& why);  // answers the calls without running them
  bool stepTools();                          // runs the open calls; false = one of them answers later
  void toolDone(const std::string& out);
  void closeTools();                         // the calls' answers go into the conversation
  void localDone(const std::string& text);
  void dropWait();
  void loadUsage();
  void addUsage(double usd);
  std::string currentModel() const;
  Http* fHttp;
  KeyStore* fKeys;
  Jobs& fJobs;
  Skills& fSkills;
  std::vector<ChatMsg> fMsgs;
  std::vector<Json> fConv;                   // the conversation in the Claude format (content blocks)
  std::string fSystem, fSysNow;              // the system text this conversation started with, and the newest one
  std::string fLocal;                        // what happened without the AI since its last answer
  size_t fSteps = 0, fAfter = 0;             // undo steps when the answer began, and after its newest change
  bool fOpen = false;
  std::shared_ptr<int> fWait;                // an answer that comes later: where its message stands
  Json fCalls, fRes;                         // the tool calls being answered, and the answers so far
  size_t fAt = 0;
  bool fTools = false;                       // fCalls are open
  std::string fSkill, fAsked;                // a waiting answer of a skill: which one, and the question
  bool fBusy = false, fStopped = false, fUsageRead = false;
  int fRounds = 0;
  double fMonthUsd = 0;
  std::string fMonth;
};

}  // namespace fn::ai
