// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone.
// Lowest latency by itself (alengine 1.76, Ilja, 24 Dec 2026): while a track is armed, monitored or played from keys, the sound card runs
// with a small buffer; afterwards it gets its usual one back. Only when the buffer is on Automatic ("open" without "buffer") and 'played'
// said "on"; never on Bluetooth or AirPlay (there a big buffer keeps the sound whole). The size changes only while the song stands, and
// then when nothing has sounded for a moment, or at once when a track starts to listen. A card that drops out with the small buffer gets
// the next larger one at the next stop, and keeps it until Fortuan is closed. All on the command side (cmdM is held), never on the
// device's thread.
struct LowBuffer {
    static constexpr uint32_t SMALL = 128;
    static constexpr int64_t SEC = 1000000000LL, PLAYED = 600 * SEC, QUIET = SEC / 4, GRACE = SEC;   // keys count as in use for ten minutes
    uint32_t dev = 0, normal = 0, inDev = 0, inNormal = 0, inSeen = 0, set = 0;   // the output and the input that were changed, and their usual sizes
    int64_t since = 0; uint64_t drops = 0, unders = 0; bool counting = false;
    int extra = 0;                                       // frames more in hand for the input, after a gap in it
    std::map<std::string, uint32_t> floor;               // the smallest size that a card (its uid) held
} gLowB;
static bool lowCard(const DeviceInfo& d) { return d.bufferSettable && d.transport.rfind("Bluetooth", 0) != 0 && d.transport != "AirPlay"; }
// how many frames of input stay in hand: a quantum and the larger of the two cards' chunks
static void lowMargin(uint32_t outBuf) {
    const double k = E.input.rate > 0 && E.rate.load() > 0 ? E.rate.load() / E.input.rate : 1;
    const uint32_t inBuf = E.inOn.load() && gInUid != "computer" ? (uint32_t)std::lround(deviceBuffer(E.input.dev) * k) : 0;
    const int most = 128 + (int)std::max<uint32_t>({256, outBuf, inBuf});
    E.monMargin = gLowB.set ? std::min(most, 128 + (int)std::max(outBuf, inBuf) + gLowB.extra) : most;
}
// the size a device gets; the running streams follow (WASAPI and ALSA take a size only at a start; the input reads its delay at its start)
static bool lowPut(uint32_t dev, uint32_t frames) {
    uint32_t now = 0; std::string e; setDeviceBuffer(dev, frames, now, e);
    return now == frames;
}
static void lowStreams(bool outToo) {
    std::string e;
#if defined(_WIN32) || defined(AL_ALSA)
    if (outToo && E.isOpen) { const bool d16 = E.stream.dither16; E.stream.stop(); E.stream.dither16 = d16; E.isOpen = E.stream.start(E.dev, render, nullptr, e); }
#else
    (void)outToo;
#endif
    if (E.inOn.load() && gInUid != "computer" && !E.recRun.load()) { const uint32_t d = E.input.dev; if (!E.input.start(d, onInput, nullptr, e)) E.inOn = false; }
}
static bool lowUsed(int64_t now) {
    if (E.monWant.load() || E.recArmed.load()) return true;
    if (E.liveLastNs.load() > 0 && now - E.liveLastNs.load() < LowBuffer::PLAYED) return true;
    std::lock_guard<std::mutex> l(E.plM); return E.plNow.size() > 2;
}
// back = the usual sizes again. Called with the device lock held.
static void lowSet(uint32_t want) {
    LowBuffer& B = gLowB; bool out = false;
    if (B.set == want) return;
    if (want) {
        if (!B.set) { B.dev = E.dev; B.normal = deviceBuffer(E.dev); }
        out = lowPut(E.dev, want);
        const uint32_t in = E.inOn.load() && gInUid != "computer" ? E.input.dev : 0;
        if (in && in != E.dev) { const DeviceInfo d = deviceInfo(in); if (lowCard(d) && (d.buffer > want || B.inDev == in)) { if (!B.inDev) { B.inDev = in; B.inNormal = d.buffer; } lowPut(in, want); } }
        B.set = want;
    } else {
        if (B.dev == E.dev && B.normal) out = lowPut(B.dev, B.normal);
        if (B.inDev && deviceThere(B.inDev)) lowPut(B.inDev, B.inNormal);
        B.dev = B.normal = B.inDev = B.inNormal = B.inSeen = B.set = 0;
    }
    lowStreams(out);
    B.since = steadyNs(); B.counting = false; B.extra = 0;
    const DeviceInfo d = deviceInfo(E.dev);
    E.outLat = (double)(d.latency + d.safetyOffset + d.streamLatency + d.buffer);
    lowMargin(d.buffer);
}
// a device is opened: the usual sizes come back first, so that nothing small is taken for the usual. Called with the device lock held.
static void lowForget() {
    LowBuffer& B = gLowB; if (!B.set) return;
    if (B.normal && deviceThere(B.dev)) lowPut(B.dev, B.normal);
    if (B.inDev && deviceThere(B.inDev)) lowPut(B.inDev, B.inNormal);
    B.dev = B.normal = B.inDev = B.inNormal = B.inSeen = B.set = 0; B.extra = 0;
}
// four times a second, and at once when a track is armed or starts to listen (soon)
static void lowTick(bool soon) {
    LowBuffer& B = gLowB; const int64_t now = steadyNs();
    std::unique_lock<std::mutex> g(E.devLock, std::try_to_lock);
    if (!g.owns_lock() || !E.isOpen.load() || !E.dev || E.devGone.load()) return;
    const uint64_t drops = E.stream.overloads.load(), un = E.monUnder.load();
    if (B.set && !B.counting && now - B.since > LowBuffer::GRACE) { B.counting = true; B.drops = drops; B.unders = un; }   // the change itself does not count
    if (B.set && B.counting) {
        if (drops < B.drops) B.drops = drops;   // the counters were set back
        if (un > B.unders) { B.unders = un; B.extra += 128; lowMargin(deviceBuffer(E.dev)); }
    }
    if (E.playing.load() || E.recRun.load() || E.bouncing.load() || E.ramping.load()) return;
    const bool may = E.steady.load() && E.lowWay.load() && lowUsed(now);
    if (!may && !B.set) return;
    if (!soon && !E.monLive.load() && now - E.loudNs.load() < LowBuffer::QUIET) return;
    if (!may) { lowSet(0); return; }
    if (B.set && !(B.counting && drops - B.drops >= 3)) {
        if (!E.inOn.load() || B.inDev || gInUid == "computer" || E.input.dev == E.dev || E.input.dev == B.inSeen) return;   // an input that came later gets its small buffer too
        B.inSeen = E.input.dev;
        const DeviceInfo d = deviceInfo(E.input.dev); if (!lowCard(d) || d.buffer <= B.set) return;
        B.inDev = E.input.dev; B.inNormal = d.buffer; lowPut(B.inDev, B.set); lowStreams(false); lowMargin(deviceBuffer(E.dev)); return;
    }
    const DeviceInfo d = deviceInfo(E.dev);
    if (!lowCard(d)) return;
    uint32_t& fl = B.floor[d.uid];
    if (B.set) fl = B.set * 2;
    const uint32_t normal = B.set ? B.normal : d.buffer, want = std::max({LowBuffer::SMALL, d.bufferMin, fl});
    if (want >= normal) { if (B.set) lowSet(0); return; }
    lowSet(want);
}
