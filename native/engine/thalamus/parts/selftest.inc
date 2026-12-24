// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// ---- checks that need no sound card (also run on Linux) ------------------------------------------------
// task NB N1 part 1: one key from a plug-in window as the page's line
static std::string plugKeyLine(const PlugKey& k) {
    return std::string("{\"ev\":\"key\",\"down\":") + (k.down ? "true" : "false") + ",\"code\":" + jstr(plugKeyCode(k.vk)) + ",\"key\":" +
           jstr(plugKeyName(k.vk, k.chars)) + ",\"mods\":" + std::to_string(k.mods) + ",\"rep\":" + (k.rep ? "true" : "false") + "}";
}
static int selftest() {
    int bad = 0; std::string notes, notesInfo;
    auto check = [&](bool ok, const char* what) { if (!ok) { bad++; notes += std::string(notes.empty() ? "" : "; ") + what; } };
    // 24-bit: every 24-bit value survives float and back
    { SampleFormat f; f.isFloat = false; f.bits = 24; f.bytes = 3; uint8_t out[3]; bool ok = true;
      for (int32_t v = -8388608; v <= 8388607; v += 4099) { float x = (float)v / 8388608.0f; writeChannel(&x, 1, out, 3, f, nullptr); int32_t got = (int32_t)((uint32_t)out[0] | ((uint32_t)out[1] << 8) | ((uint32_t)out[2] << 16)); if (got & 0x800000) got |= ~0xffffff; if (got != v) ok = false; }
      check(ok, "24-bit packed round trip"); }
    // 24 in a 32-bit container, valid bits at the top
    { SampleFormat f; f.isFloat = false; f.bits = 24; f.bytes = 4; f.alignedHigh = true; uint8_t out[4]; float x = 0.5f; writeChannel(&x, 1, out, 4, f, nullptr);
      uint32_t u; memcpy(&u, out, 4); check(u == 0x40000000u, "24 in 32, aligned high"); }
    { SampleFormat f; f.isFloat = false; f.bits = 32; f.bytes = 4; uint8_t out[4]; float x = -1.0f; writeChannel(&x, 1, out, 4, f, nullptr); uint32_t u; memcpy(&u, out, 4); check(u == 0x80000000u, "32-bit full scale negative");
      x = 1.0f; writeChannel(&x, 1, out, 4, f, nullptr); memcpy(&u, out, 4); check(u == 0x7fffffffu, "32-bit clamps at full scale positive"); }
    { SampleFormat f; f.isFloat = false; f.bits = 16; f.bytes = 2; uint8_t out[2]; float x = 0.25f; writeChannel(&x, 1, out, 2, f, nullptr); check(out[0] == 0x00 && out[1] == 0x20, "16-bit without dither");
      Dither d1, d2; uint8_t a[2], b[2]; float y = 0.1234567f; writeChannel(&y, 1, a, 2, f, &d1); writeChannel(&y, 1, b, 2, f, &d2); check(a[0] == b[0] && a[1] == b[1], "16-bit dither is the same twice"); }
    { SampleFormat f; uint8_t out[4]; float x = 0.3f, y; writeChannel(&x, 1, out, 4, f, nullptr); memcpy(&y, out, 4); check(y == x, "float passes untouched"); }
    // the ring: what goes in comes out, in order, untouched; too little gives silence and counts; too much is dropped once
    { Ring r; r.init(48000, 480, 4800); std::vector<float> in(2000 * 2), L(256), R(256); for (size_t i = 0; i < in.size(); i++) in[i] = (float)i;
      r.read(L.data(), R.data(), 256); check(L[0] == 0 && r.silentFrames.load() == 256, "ring is silent until filled");
      r.write(in.data(), 2000); bool ok = true; size_t got = 0;
      for (int k = 0; k < 7; k++) { r.read(L.data(), R.data(), 256); for (int i = 0; i < 256; i++, got++) if (L[i] != in[2 * got] || R[i] != in[2 * got + 1]) ok = false; }
      check(ok, "ring hands samples over in order");
      r.read(L.data(), R.data(), 256); check(r.underruns.load() == 1, "ring counts running empty");
      std::vector<float> big(6000 * 2, 1.f); r.write(big.data(), 6000); r.read(L.data(), R.data(), 256); check(r.skips.load() == 1 && r.fill() == 480 - 256, "ring drops back to its target when too full"); }
    // task NB-N2b, NB-R5 (review C3, C4): the follower. (1) at speed 1 it hands every sample over untouched, -0.0 too;
    // (2) between the samples it is flat and clean to 20 kHz at 44.1 kHz; (3) at the production target (40 ms) against
    // a sender that sends in bursts (pauses of 25 ms about each second, 4 ms of jitter) whose clock is off by up to
    // 1000 parts per million it never runs empty or drops and steers to the sender's clock; (4) what it costs.
    { Ring r; r.init(48000, 480, 24000); r.follow = true; r.rate = 48000; r.steer.fixed = true; r.steer.fixedU = 0;
      std::vector<float> in(4000 * 2), L(256), R(256); for (size_t i = 0; i < in.size(); i++) in[i] = (float)std::sin(0.001 * (double)i * (double)i) * 0.7f;
      in[2 * 700] = -0.0f; in[2 * 701 + 1] = -0.0f;   // the bypass keeps the sign of zero (a sum would make it +0)
      r.write(in.data(), 4000); bool ok = true; size_t got = 0;
      for (int k = 0; k < 10; k++) { r.read(L.data(), R.data(), 256); for (int i = 0; i < 256; i++, got++) if (memcmp(&L[i], &in[2 * got], 4) || memcmp(&R[i], &in[2 * got + 1], 4)) ok = false; }
      check(ok && r.underruns.load() == 0, "follower at speed 1 is bit for bit (-0.0 kept)"); }
    {   // the response at 44.1 kHz, the hardest common rate, read 100 parts per million fast
        const double SR = 44100; std::string tab;
        for (double f : {997.0, 10000.0, 15000.0, 18000.0, 19000.0, 20000.0, 21000.0}) {
            Ring r; r.init(96000, 480, 90000); r.follow = true; r.rate = SR; r.steer.fixed = true; r.steer.fixedU = 100e-6;
            size_t N = 60000; std::vector<float> in(N * 2); for (size_t i = 0; i < N; i++) in[2 * i] = in[2 * i + 1] = (float)(0.5 * std::sin(2 * M_PI * f * (double)i / SR));
            r.write(in.data(), N); std::vector<float> L(44100), R(44100); r.read(L.data(), R.data(), 44100);
            double worst = 0, so = 0, sw = 0;
            for (size_t i = 300; i < 44100; i++) { double want = 0.5 * std::sin(2 * M_PI * f * (double)i * (1 + 100e-6) / SR); double e = std::fabs(L[i] - want); if (e > worst) worst = e; so += (double)L[i] * L[i]; sw += want * want; }
            double lvl = 10 * std::log10(so / sw), err = 20 * std::log10(worst / 0.5 + 1e-30);
            tab += std::string(tab.empty() ? "" : "; ") + jnum(f / 1000) + " kHz " + jnum(std::round(lvl * 1000) / 1000) + " dB (error " + jnum(std::round(err)) + " dB)";
            if (f <= 20000) { char w[96]; snprintf(w, sizeof w, "follower at 44.1 kHz: %g Hz flat (within 0.01 dB) and clean (error below -100 dB)", f); check(std::fabs(lvl) < 0.01 && err < -100, w); }
            else check(std::fabs(lvl) < 0.1, "follower at 44.1 kHz: 21 kHz within 0.1 dB");
        }
        notesInfo += std::string(notesInfo.empty() ? "" : ", ") + "follower response at 44.1 kHz: " + tab;
    }
    for (double d : {50e-6, -250e-6, 1000e-6, -1000e-6}) {
        const double SR = 48000, TG = 0.040; Ring r; r.init((size_t)SR * 2, (size_t)(SR * TG), (size_t)(SR * (TG + 0.09))); r.follow = true; r.rate = SR;
        std::vector<float> blk(128 * 2), L(128), R(128); double tp = 0, tc = 0, ph = 0, hold = 0, nextPause = 1.0; std::vector<double> pend;
        uint32_t rs = 12345; auto rnd = [&rs]() { rs = rs * 1664525u + 1013904223u; return (double)(rs >> 8) / 16777216.0; };
        size_t fmin = (size_t)-1, fmax = 0; double sumPpm = 0; int nPpm = 0; const double total = 240;
        while (tc < total) {
            while (tp <= tc) { pend.push_back(tp + rnd() * 0.004); tp += 128 / (SR * (1 + d)); }   // made on the page's clock, handed over with jitter
            if (tc >= nextPause) { hold = tc + 0.025; nextPause += 0.7 + rnd() * 0.6; }        // the sender stalls 25 ms about once a second
            if (tc >= hold) { size_t k = 0; while (k < pend.size() && pend[k] <= tc) {
                for (int i = 0; i < 128; i++) { float v = (float)(0.3 * std::sin(ph)); ph += 2 * M_PI * 440 / SR; blk[2 * i] = blk[2 * i + 1] = v; }
                r.write(blk.data(), 128); k++; } pend.erase(pend.begin(), pend.begin() + k); }
            r.read(L.data(), R.data(), 128); tc += 128 / SR;
            if (tc > 60) { size_t fl = r.fill(); if (fl < fmin) fmin = fl; if (fl > fmax) fmax = fl; }
            if (tc > total - 60) { sumPpm += r.ppmMilli.load() / 1000.0; nPpm++; }
        }
        double endPpm = nPpm ? sumPpm / nPpm : 0, tgt = SR * TG;
        bool ok = r.underruns.load() == 0 && r.skips.load() == 0 && std::fabs(endPpm - d * 1e6) < 2 + 0.005 * std::fabs(d * 1e6) && fmin > SR * 0.004 && fmax < tgt + SR * 0.008;
        notesInfo += ", bursty sender off by " + jnum(d * 1e6) + " ppm at the 40 ms target: steered to " + jnum(std::round(endPpm * 10) / 10) + " ppm (mean of the last minute), fill " + jnum(std::round(fmin / 4.8) / 10) + " to " + jnum(std::round(fmax / 4.8) / 10) + " ms after the first minute, ran empty " + std::to_string(r.underruns.load()) + ", dropped " + std::to_string(r.skips.load());
        check(ok, "follower keeps up with a bursty sender whose clock is off (40 ms target)");
    }
    {   // the cost: one 128-frame block at 48 kHz while following
        Ring r; r.init(480000, 4800, 400000); r.follow = true; r.rate = 48000; r.steer.fixed = true; r.steer.fixedU = 37e-6;
        std::vector<float> in(240000 * 2, 0.25f), L(128), R(128); r.write(in.data(), 240000);
        auto t0 = std::chrono::steady_clock::now(); int blocks = 0;
        while (r.fill() > 4800) { r.read(L.data(), R.data(), 128); blocks++; }
        double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / blocks;
        notesInfo += ", follower cost " + jnum(std::round(us * 10) / 10) + " us per 128-frame block at 48 kHz (" + jnum(std::round(us / 2666.7 * 1000) / 10) + " % of the block's time)";
    }
    { Msg m; check(parseMsg("{\"cmd\":\"open\",\"rate\":96000,\"exclusive\":true,\"uid\":\"a b\\\"c\"}", m) && m.str("cmd") == "open" && m.num("rate") == 96000 && m.flag("exclusive") && m.str("uid") == "a b\"c", "message reader"); }
    {   // task NB N1 part 1: keys from a plug-in window
        PlugKey z; z.vk = 0x06; z.chars = "z"; PlugKey sh; sh.vk = 0x31; sh.chars = " "; sh.down = false; PlugKey up; up.vk = 0x7E; up.chars = "\xef\x9c\x80";
        PlugKey de; de.vk = 0x06; de.chars = "y"; de.mods = 1; PlugKey f; f.vk = 0x37; f.mods = 8;
        check(plugKeyLine(z) == "{\"ev\":\"key\",\"down\":true,\"code\":\"KeyZ\",\"key\":\"z\",\"mods\":0,\"rep\":false}" && plugKeyLine(sh).find("\"code\":\"Space\",\"key\":\" \"") != std::string::npos &&
              plugKeyName(0x7E, up.chars) == "ArrowUp" && plugKeyName(0x06, de.chars) == "y" && plugKeyCode(0x06) == std::string("KeyZ") && plugKeyName(0x37, "") == "Meta" &&
              plugKeyName(0x24, "\r") == "Enter" && plugKeyName(0x7A, "\xef\x9c\x84") == "F1" && plugKeyName(0x33, "\x7f") == "Backspace" && plugKeyCode(0x12) == std::string("Digit1"),
              "keys from a plug-in window: Mac key numbers to the page's code and key (task NB N1)");
    }
    {   // task NB N3 W4 part 2: Windows keys (scan codes) to the same code names as the Mac's (the key's place, not its letter)
        auto c = [](int sc, bool e) { const int v = plugKeyFromWinScan(sc, e); return std::string(v < 0 ? "" : plugKeyCode(v)); };
        bool all = true;   // every key the table knows has a code name
        for (int sc = 0; sc < 0x59; sc++) if (plugKeyFromWinScan(sc, false) >= 0 && c(sc, false).empty()) all = false;
        check(all && c(0x1E, false) == "KeyA" && c(0x10, false) == "KeyQ" && c(0x2C, false) == "KeyZ" && c(0x02, false) == "Digit1" && c(0x0B, false) == "Digit0" &&
              c(0x39, false) == "Space" && c(0x1C, false) == "Enter" && c(0x1C, true) == "NumpadEnter" && c(0x48, true) == "ArrowUp" && c(0x48, false) == "Numpad8" &&
              c(0x1D, false) == "ControlLeft" && c(0x1D, true) == "ControlRight" && c(0x5B, true) == "MetaLeft" && c(0x56, false) == "IntlBackslash" &&
              c(0x3B, false) == "F1" && c(0x58, false) == "F12" && c(0x53, true) == "Delete" && plugKeyFromWinScan(0x52, true) == -1 && plugKeyFromWinScan(0x200, false) == -1,
              "keys from a plug-in window on Windows: scan codes to the page's code (task NB N3 W4)");
    }
    {   // task NB N1 part 2: the in-app panel's frame
        std::string e1, e2, e3, e4; PlugFrame ok; ok.x = -1440; ok.y = 120.5; ok.w = 800; ok.h = 600; PlugFrame nan = ok; nan.x = NAN;
        PlugFrame tiny = ok; tiny.w = 0; PlugFrame offScr = ok; offScr.y = 2e5;   // not 'far': a Windows header macro (windef.h)
        check(plugFrameOk(ok, e1) && !plugFrameOk(nan, e2) && !plugFrameOk(tiny, e3) && !plugFrameOk(offScr, e4) && !e2.empty() && !e3.empty() && !e4.empty() &&
              plugFrameTopMac(0, 1117) == 1117 && plugFrameTopMac(120.5, 1117) == 996.5 && plugFrameTopMac(-300, 1117) == 1417,
              "the in-app plug-in panel's frame: checked, and Electron's top-left y to the Mac's (task NB N1 part 2)");
    }
    {   // task NB P1F: a plug-in's pitch bend and mod wheel parameters by title when IMidiMapping gives none (Serum 2)
        using al::ctlTitleScore;
        check(ctlTitleScore(129, "MIDI CC 1|129") == 100 && ctlTitleScore(129, "MIDI CC 3|129") == 90 && ctlTitleScore(129, "MIDI CC 1|1") == 0 && ctlTitleScore(1, "MIDI CC 1|1") == 100 &&
              ctlTitleScore(129, "Pitch Bend") == 80 && ctlTitleScore(129, "PitchWheel") == 80 && ctlTitleScore(129, "Pitch Bend Range") == 0 && ctlTitleScore(129, "Bend Up") == 0 &&
              ctlTitleScore(129, "Osc A Pitch") == 0 && ctlTitleScore(1, "Mod Wheel") == 80 && ctlTitleScore(1, "Modulation") == 80 && ctlTitleScore(1, "Mod Wheel Amount") == 0 &&
              ctlTitleScore(1, "LFO 1 Mod Depth") == 0 && ctlTitleScore(128, "Aftertouch") == 80 && ctlTitleScore(129, "") == 0,
              "live pitch bend and mod wheel to a VST3 by the parameter's title when it maps none (task NB P1F)");
    }
    {   // task NGP2: one-shot previews: half-rate sound read at twice the length, gain, stop fades, finished sounds come back
        al::pv::Preview P; std::vector<float> L(256, 0.f), R(256, 0.f);
        auto* S = new al::pv::Sound(); S->L.assign(100, 0.5f); S->rate = 24000; S->gain = 0.5f;
        const uint64_t id = P.play(S);
        P.mix(L.data(), R.data(), 256, 48000);
        int n = 0; for (int i = 0; i < 256; i++) if (std::fabs(L[i] - 0.25f) < 1e-6f && R[i] == L[i]) n++;
        P.collect();
        const bool first = id == 1 && n >= 196 && n <= 199 && L[255] == 0.f && P.finished.load() == 1 && !P.playing();
        auto* T = new al::pv::Sound(); T->L.assign(48000, 1.f); T->R.assign(48000, -1.f); T->rate = 48000;
        P.play(T); std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        P.mix(L.data(), R.data(), 64, 48000); P.stop();
        P.mix(L.data() + 64, R.data() + 64, 192, 48000);
        const bool faded = L[63] == 1.f && R[63] == -1.f && L[66] < 1.f && L[66] > 0.9f && L[255] < 0.5f && P.active.load() == 1;
        P.mix(L.data(), R.data(), 256, 48000); P.collect();
        check(first && faded && P.finished.load() == 2 && !P.playing() && P.play(nullptr) == 0, "one-shot previews: rate, gain, stop fade, hand-back (task NGP2)");
    }
    {   // scrubbing: silent at rest, the sound under the hand forwards and backwards, silent again, and another stretch keeps the place
        const double sr = 48000; auto L = std::make_shared<std::vector<float>>(96000), R = std::make_shared<std::vector<float>>(96000);
        for (size_t i = 0; i < L->size(); i++) { (*L)[i] = (float)std::sin(i * 0.05); (*R)[i] = -(*L)[i]; }
        al::pv::Scrub P; std::vector<float> a(480), b(480);
        auto run = [&](int blocks) { double e = 0; bool other = true; for (int k = 0; k < blocks; k++) { std::fill(a.begin(), a.end(), 0.f); std::fill(b.begin(), b.end(), 0.f); P.mix(a.data(), b.data(), 480, sr); for (int i = 0; i < 480; i++) { e += a[i] * a[i]; other = other && std::fabs(a[i] + b[i]) < 1e-6f; } } return other ? e : -1.0; };
        P.sound(L, R, sr, 10); P.to(11); const double rest = run(20);
        double e1 = 0, e2 = 0; for (int k = 1; k <= 20; k++) { P.to(11 + k * 0.01); e1 += run(1); }
        const double p1 = P.where();
        for (int k = 1; k <= 20; k++) { P.to(11.2 - k * 0.01); e2 += run(1); }
        const double p2 = P.where(); P.sound(L, R, sr, 10.5); run(1); const double p3 = P.where(); run(100); const double still = run(20);
        P.stop(); run(20);
        check(rest == 0 && e1 > 100 && e2 > 100 && p1 > 11.1 && p2 < p1 - 0.05 && std::fabs(p3 - p2) < 0.03 && still < 1e-6 && !P.active(), "scrubbing: the sound under the hand, both ways, silent at rest");
    }
    { Msg m; check(parseMsg("{\"uid\":\"caf\\u00e9 \\ud83d\\ude00\\n\"}", m) && m.str("uid") == "caf\xc3\xa9 \xf0\x9f\x98\x80\n", "message reader: \\u escapes to UTF-8 (task NB-R4)"); }
    say(std::string("{\"re\":\"selftest\",\"ok\":") + tf(bad == 0) + ",\"failed\":" + std::to_string(bad) + ",\"notes\":" + jstr(notes) + ",\"measured\":" + jstr(notesInfo) + "}");
    return bad ? 1 : 0;
}

