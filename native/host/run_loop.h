// Linux: plug-ins have no window system that calls them. They give the host their own connection to it (a file descriptor) and
// timers, and the host calls them on the main thread when something came (VST3's Linux::IRunLoop, CLAP's posix-fd-support).
// One thread for all plug-ins sleeps on everything at once; without a descriptor or a timer there is no such thread.
#pragma once
#include <cstdint>
#include <functional>

namespace al {
class RunLoop {   // main thread only
public:
    // post hands a call to the main thread (any thread calls it)
    static void setPost(std::function<void(std::function<void()>)> post);
    static int addFd(int fd, short events, std::function<void(short happened)> f);   // events as poll() has them; returns its number
    static bool setEvents(int id, short events);
    static int addTimer(uint64_t ms, std::function<void()> f);
    static void remove(int id);
};
}  // namespace al
