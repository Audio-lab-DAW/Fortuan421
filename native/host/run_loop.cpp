// See run_loop.h.
#include "run_loop.h"

#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace al {
namespace {
using Clock = std::chrono::steady_clock;
struct Item { int fd = -1; short events = 0; std::function<void(short)> onFd; Clock::duration every{}; Clock::time_point next; std::function<void()> onTime; };
struct Loop {
    std::mutex m;
    std::map<int, Item> items;
    std::function<void(std::function<void()>)> post;
    int last = 0, wake = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    bool running = false, busy = false;   // busy: the main thread has not come to the last calls yet

    void poke() const { const uint64_t one = 1; const ssize_t n = write(wake, &one, sizeof one); (void)n; }
    void remove(int id) { std::lock_guard<std::mutex> g(m); items.erase(id); poke(); }   // POLLNVAL: closed without a word
    int add(Item it) {
        std::lock_guard<std::mutex> g(m);
        items[++last] = std::move(it);
        if (!running) { running = true; std::thread([this] { run(); }).detach(); }
        poke(); return last;
    }
    void run() {
        for (;;) {
            std::vector<pollfd> f{{wake, POLLIN, 0}}; std::vector<int> ids; int ms = -1;
            {
                std::lock_guard<std::mutex> g(m);
                if (items.empty()) { running = false; return; }
                if (!busy) {
                    const auto now = Clock::now();
                    for (auto& [id, it] : items) {
                        if (it.fd >= 0) { f.push_back({it.fd, it.events, 0}); ids.push_back(id); continue; }
                        const int left = (int)std::max<long long>(0, std::chrono::ceil<std::chrono::milliseconds>(it.next - now).count());
                        ms = ms < 0 ? left : std::min(ms, left);
                    }
                }
            }
            if (poll(f.data(), f.size(), ms) < 0) continue;
            if (f[0].revents) { uint64_t x; const ssize_t n = read(wake, &x, sizeof x); (void)n; }
            std::vector<std::pair<int, short>> due;
            for (size_t i = 1; i < f.size(); i++) if (f[i].revents) { if (f[i].revents & POLLNVAL) remove(ids[i - 1]); else due.push_back({ids[i - 1], f[i].revents}); }
            std::unique_lock<std::mutex> g(m);
            if (busy) continue;
            const auto now = Clock::now();
            for (auto& [id, it] : items) if (it.fd < 0 && now >= it.next) { it.next = now + it.every; due.push_back({id, 0}); }
            if (due.empty() || !post) continue;
            busy = true;
            const auto p = post; g.unlock();
            p([this, due] {
                for (auto& [id, ev] : due) {   // one may take another away while it is called
                    std::function<void(short)> onFd; std::function<void()> onTime;
                    { std::lock_guard<std::mutex> l(m); auto it = items.find(id); if (it == items.end()) continue; onFd = it->second.onFd; onTime = it->second.onTime; }
                    if (onFd) onFd(ev); else if (onTime) onTime();
                }
                std::lock_guard<std::mutex> l(m); busy = false; poke();
            });
        }
    }
};
Loop& loop() { static Loop* l = new Loop; return *l; }   // never destroyed: its thread may outlive main()
}  // namespace

void RunLoop::setPost(std::function<void(std::function<void()>)> post) { std::lock_guard<std::mutex> g(loop().m); loop().post = std::move(post); }
int RunLoop::addFd(int fd, short events, std::function<void(short)> f) { Item it; it.fd = fd; it.events = events; it.onFd = std::move(f); return loop().add(std::move(it)); }
bool RunLoop::setEvents(int id, short events) {
    std::lock_guard<std::mutex> g(loop().m); auto it = loop().items.find(id); if (it == loop().items.end()) return false;
    it->second.events = events; loop().poke(); return true;
}
int RunLoop::addTimer(uint64_t ms, std::function<void()> f) {
    Item it; it.every = std::chrono::milliseconds(std::max<uint64_t>(ms, 10)); it.next = Clock::now() + it.every; it.onTime = std::move(f); return loop().add(std::move(it));
}
void RunLoop::remove(int id) { loop().remove(id); }
}  // namespace al
