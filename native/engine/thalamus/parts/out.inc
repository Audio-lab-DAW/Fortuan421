// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// Task NB-R4b (review C9): what the engine says goes into a queue and one writer thread writes it, so no thread that
// says something (the socket thread on connect, the system's listener, the volume ramp) ever waits on a full output
// pipe: if the shell stops reading, the sound keeps flowing. Order is kept (one queue, one writer). Answers are never
// dropped; events are dropped and counted only beyond OUT_MAX lines waiting. Before run() starts the writer (the
// selftest from the command line) lines are written directly.
namespace out {
// task NUI1: where the lines go. alengine keeps stdout (write a line + flush once per batch, as before); a host that links
// the library sets its own sink with thal::setSink before thal::start.
static void stdWrite(const std::string& l) { fputs(l.c_str(), stdout); fputc('\n', stdout); }
static void stdFlush() { fflush(stdout); }
std::function<void(const std::string&)> wr = stdWrite; std::function<void()> fl = stdFlush;
std::mutex m; std::condition_variable cv; std::deque<std::string> q; bool run = false, started = false; std::thread t;
std::atomic<uint64_t> dropped{0}; std::atomic<size_t> waiting{0}, waitingMax{0};
const size_t OUT_MAX = 4096;
void writer() {
    std::unique_lock<std::mutex> lk(m);
    for (;;) {
        cv.wait(lk, [] { return !run || !q.empty(); });
        if (q.empty() && !run) break;
        std::deque<std::string> batch; batch.swap(q); waiting = 0;
        lk.unlock();
        for (auto& l : batch) wr(l);
        fl();   // may block while the shell does not read: only this thread waits
        lk.lock();
    }
}
void start() { std::lock_guard<std::mutex> g(m); if (started) return; run = true; started = true; t = std::thread(writer); }
void stop() { { std::lock_guard<std::mutex> g(m); if (!started) return; run = false; cv.notify_all(); } if (t.joinable()) t.join(); std::lock_guard<std::mutex> g(m); started = false; }
}  // namespace out
static void say(const std::string& line0) {
    std::string line = line0;                       // one answer is one line: text inside strings is escaped, so any line break here is layout only
    for (auto& c : line) if (c == '\n' || c == '\r') c = ' ';
    std::lock_guard<std::mutex> g(out::m);
    if (!out::started) { out::wr(line); out::fl(); return; }
    if (out::q.size() >= out::OUT_MAX && line.compare(0, 6, "{\"ev\":") == 0 && line.compare(0, 13, "{\"ev\":\"key\"") != 0) { out::dropped++; return; }   // task NB N1: a key's up is never dropped
    out::q.push_back(std::move(line));
    size_t n = out::q.size(); out::waiting = n; if (n > out::waitingMax.load()) out::waitingMax = n;
    out::cv.notify_one();
}
static const char* tf(bool b) { return b ? "true" : "false"; }

