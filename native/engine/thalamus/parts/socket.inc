// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
#ifdef _WIN32
// task NB W1b: on Windows the sound arrives through a local named pipe (plat_win.cpp); the same ring, the same events
static alwin::SoundPipe gPipe;
static void stopSocket() {
    E.sockRun = false;
    gPipe.stop();   // wakes a wait for a sender and a read that would never return
    if (E.sockThread.joinable()) E.sockThread.join();
    gPipe.close();
    E.sockPath.clear();
}
static bool startSocket(const std::string& path, std::string& err) {
    stopSocket();
    if (!gPipe.open(path, err)) return false;
    E.sockPath = gPipe.name; E.sockRun = true; E.sockFrames = 0;
    E.sockThread = std::thread([]() {
        std::vector<uint8_t> buf(65536); size_t carry = 0;
        while (E.sockRun.load()) {
            if (!gPipe.accept()) break;
            if (!E.sockRun.load()) break;
            E.sockClient = true; carry = 0;
            auto lastIn = std::chrono::steady_clock::time_point();   // task NB-R5: the longest wait between arrivals
            say("{\"ev\":\"sound-connected\"}");
            while (E.sockRun.load()) {
                long n = gPipe.read(buf.data() + carry, buf.size() - carry);
                if (n <= 0) break;
                { auto now = std::chrono::steady_clock::now();
                  if (lastIn.time_since_epoch().count()) { uint64_t us = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(now - lastIn).count(); if (us > E.worstGapUs.load()) E.worstGapUs = us; }
                  lastIn = now; }
                size_t have = carry + (size_t)n, frames = have / 8;
                size_t done = 0;
                while (done < frames && E.sockRun.load()) {          // if the ring is full, wait for the device to take some
                    size_t took = E.ring.write((const float*)(buf.data() + done * 8), frames - done);
                    done += took;
                    if (took == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                E.sockFrames += frames;
                carry = have - frames * 8;
                if (carry) memmove(buf.data(), buf.data() + frames * 8, carry);
            }
            gPipe.endClient();
            E.sockClient = false;
            say("{\"ev\":\"sound-disconnected\"}");
        }
    });
    return true;
}
#else
static void stopSocket() {
    E.sockRun = false;
    if (E.listenFd >= 0) { shutdown(E.listenFd, SHUT_RDWR); close(E.listenFd); E.listenFd = -1; }
    // a sender that stopped sending (frozen, hung) would keep the socket thread in read() and this join waiting
    { std::lock_guard<std::mutex> g(E.clientLock); if (E.clientFd >= 0) shutdown(E.clientFd, SHUT_RDWR); }
    if (E.sockThread.joinable()) E.sockThread.join();
    if (!E.sockPath.empty()) unlink(E.sockPath.c_str());
}
static bool startSocket(const std::string& path, std::string& err) {
    stopSocket();
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { err = "could not make a socket"; return false; }
    sockaddr_un a; memset(&a, 0, sizeof a); a.sun_family = AF_UNIX;
    if (path.size() >= sizeof a.sun_path) { err = "the socket path is too long"; close(fd); return false; }
    strncpy(a.sun_path, path.c_str(), sizeof a.sun_path - 1);
    unlink(path.c_str());
    if (bind(fd, (sockaddr*)&a, sizeof a) != 0 || listen(fd, 1) != 0) { err = "could not open the socket at " + path; close(fd); return false; }
    E.listenFd = fd; E.sockPath = path; E.sockRun = true; E.sockFrames = 0;
    E.sockThread = std::thread([fd]() {
        std::vector<uint8_t> buf(65536); size_t carry = 0;
        while (E.sockRun.load()) {
            int c = accept(fd, nullptr, nullptr);
            if (c < 0) break;
            { std::lock_guard<std::mutex> g(E.clientLock); if (!E.sockRun.load()) { close(c); break; } E.clientFd = c; }
            E.sockClient = true; carry = 0;
            auto lastIn = std::chrono::steady_clock::time_point();   // task NB-R5: the longest wait between arrivals
            say("{\"ev\":\"sound-connected\"}");
            while (E.sockRun.load()) {
                ssize_t n = read(c, buf.data() + carry, buf.size() - carry);
                if (n <= 0) break;
                { auto now = std::chrono::steady_clock::now();
                  if (lastIn.time_since_epoch().count()) { uint64_t us = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(now - lastIn).count(); if (us > E.worstGapUs.load()) E.worstGapUs = us; }
                  lastIn = now; }
                size_t have = carry + (size_t)n, frames = have / 8;
                size_t done = 0;
                while (done < frames && E.sockRun.load()) {          // if the ring is full, wait for the device to take some
                    size_t took = E.ring.write((const float*)(buf.data() + done * 8), frames - done);
                    done += took;
                    if (took == 0) usleep(1000);
                }
                E.sockFrames += frames;
                carry = have - frames * 8;
                if (carry) memmove(buf.data(), buf.data() + frames * 8, carry);
            }
            { std::lock_guard<std::mutex> g(E.clientLock); E.clientFd = -1; close(c); }
            E.sockClient = false;
            say("{\"ev\":\"sound-disconnected\"}");
        }
    });
    return true;
}
#endif  // _WIN32 (task NB W1b)

