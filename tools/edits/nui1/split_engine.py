#!/usr/bin/env python3
"""task NUI1 (C++ stage 1, 21 Dec 2026): 421Thalamus as a library (libthalamus).

Splits native/engine/engine_main.cpp (one file, ~3,900 lines) into
  native/engine/thalamus/engine.cpp      the library's one translation unit: the protocol notes, the includes, the parts
                                         below in their old order, then the API of thalamus.h (start, command, shutdown...)
  native/engine/thalamus/parts/*.inc     the engine's code, cut at its own section comments, word for word
  native/engine/alengine_main.cpp        alengine: the program over the library (stdin reader with the 'ping' fast path,
                                         stdout writer, parent watch, the 1.5 s shutdown guard, main)
The parts stay one translation unit on purpose: the same code in the same order compiles to the same machine code, so
alengine stays bit-identical (stage 1's rule: no behaviour change). Later stage 1 tasks turn parts into their own files.

Every anchor must occur exactly once; run from the repository root on a main that still has engine_main.cpp.
"""
import os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SRC = os.path.join(ROOT, 'native', 'engine', 'engine_main.cpp')
s = open(SRC).read()


def once(text, a, where='engine_main.cpp'):
    n = text.count(a)
    if n != 1:
        sys.exit('anchor found %d times in %s: %r' % (n, where, a[:90]))
    return text.index(a)


# ---- the cuts: (part file, first line's anchor). Each part runs to the next anchor. -------------------------------
INC = '#include "../common/json.h"\n'
CUTS = [
    ('out.inc', '// Task NB-R4b (review C9): what the engine says goes into a queue'),
    ('selftest.inc', '// ---- checks that need no sound card (also run on Linux)'),
    ('state.inc', '// The engine itself. Runs on the Mac with Core Audio'),
    ('values.inc', '// ---- task VE3 (alengine 1.42): the parameter table.'),
    ('clips_live.inc', '// task NB launch (alengine 0.56): the waiting clips'),
    ('render.inc', "// task NB, the bridge: the project on the device's thread, quantum by quantum"),
    ('meters.inc', "// task NB FX run 47: the analysis devices' part of a meter line."),
    ('twobuf.inc', "// task NB H26: the playback path's thread."),
    ('modgraph.inc', '// ---- task VE7 (alengine 1.45): the modulation graph'),
    ('scene.inc', '// ---- task SM (the user, 8 Dec 2026'),
    ('bounce.inc', "// task NB, export (alengine 0.11): see 'bounce' at the top."),
    ('socket.inc', '#ifdef _WIN32\n// task NB W1b: on Windows the sound arrives through a local named pipe'),
    ('device_args.inc', 'static std::string formatsJson(uint32_t dev) {'),
    ('record.inc', '// ---- task NB, recording (alengine 0.12) ---'),
    ('status.inc', '// task NB H26: the two paths for the page'),
    ('device.inc', 'static void closeDeviceLocked(bool releaseHog);\nstatic void closeDevice('),
    ('commands.inc', '// task OVS (14 Dec 2026): the line reader.'),
]
MAIN_AT = 'int main(int argc, char** argv) {'

i_inc = once(s, INC)
doc = s[:i_inc]
pos = [once(s, a) for _, a in CUTS]
assert pos == sorted(pos), 'cuts out of order'
i_main = once(s, MAIN_AT)
includes = s[i_inc:pos[0]]
parts = {}
for k, (name, _) in enumerate(CUTS):
    parts[name] = s[pos[k]:(pos[k + 1] if k + 1 < len(CUTS) else i_main)]
main_src = s[i_main:]


def rep(name, a, b, n=1):
    t = parts[name]
    c = t.count(a)
    if c != n:
        sys.exit('%s: anchor found %d times (want %d): %r' % (name, c, n, a[:90]))
    parts[name] = t.replace(a, b)


# ---- out.inc: the writer writes through the sink the host set (alengine: stdout, as before) ------------------------
rep('out.inc', 'namespace out {\n', 'namespace out {\n'
    '// task NUI1: where the lines go. alengine keeps stdout (write a line + flush once per batch, as before); a host that links\n'
    '// the library sets its own sink with thal::setSink before thal::start.\n'
    'static void stdWrite(const std::string& l) { fputs(l.c_str(), stdout); fputc(\'\\n\', stdout); }\n'
    'static void stdFlush() { fflush(stdout); }\n'
    'std::function<void(const std::string&)> wr = stdWrite; std::function<void()> fl = stdFlush;\n')
rep('out.inc', "        for (auto& l : batch) { fputs(l.c_str(), stdout); fputc('\\n', stdout); }\n        fflush(stdout);",
    '        for (auto& l : batch) wr(l);\n        fl();')
rep('out.inc', "    if (!out::started) { fputs(line.c_str(), stdout); fputc('\\n', stdout); fflush(stdout); return; }",
    '    if (!out::started) { out::wr(line); out::fl(); return; }')

# ---- commands.inc: run() becomes start / command / shutdown; the line reader moves to alengine_main.cpp ------------
c = parts['commands.inc']
i_ns = once(c, 'namespace rdq {', 'commands.inc')
i_ping = once(c, 'static std::string pingJson(const std::string& rq) {', 'commands.inc')
i_reader = once(c, 'static void reader() {', 'commands.inc')
i_run = once(c, 'static int run() {', 'commands.inc')
ping_fn = c[i_ping:i_reader]
run_src = c[i_run:]
lead = c[:i_ns]   # the comment about the line reader

i_line = once(run_src, '    std::string line;\n    std::thread(rdq::reader).detach();', 'run()')
i_loop = once(run_src, '    while (rdq::next(line)) {\n', 'run()')
i_end = once(run_src, '    std::thread([] { std::this_thread::sleep_for(std::chrono::milliseconds(1500)); _exit(0); }).detach();   // task NB: a shutdown never hangs\n', 'run()')
start_body = run_src[len('static int run() {\n'):i_line]
loop_body = run_src[i_loop + len('    while (rdq::next(line)) {\n'):i_end]
tail = run_src[i_end:]

# start: the parent watch is the program's (alengine_main.cpp), not the library's
pw = ('#ifdef _WIN32\n    alwin::exitWithParent();   // task NB W1b: Windows waits on the parent process itself\n#else\n'
      '    {\n        const pid_t parent = getppid();\n        std::thread([parent] { for (;;) { std::this_thread::sleep_for(std::chrono::milliseconds(250)); if (getppid() != parent) _exit(0); } }).detach();\n    }\n#endif\n')
once(start_body, pw, 'run() start')
start_body = start_body.replace(pw, '    // (task NUI1: the watch on the parent process is alengine\'s, alengine_main.cpp)\n')
tie = ('    // task NB-R4b: std::cin is tied to std::cout, so every getline flushed stdout and the command thread waited on the\n'
       "    // stdio lock whenever the writer was stuck on a full pipe (found by engine_null_test.py's unread-pipe case)\n"
       '    std::cin.tie(nullptr);\n')
once(start_body, tie, 'run() start')
start_body = start_body.replace(tie, "    // (task NUI1: std::cin.tie(nullptr) is alengine's, alengine_main.cpp)\n")

# the loop body: one line per call. 'continue' ends the command; 'quit' answers and returns false.
lb = loop_body
assert lb.endswith('    }\n'), 'loop end'
lb = lb[:-len('    }\n')]
quit_a = 'else if (c == "quit") { say(re + "\\"ok\\":true}"); break; }'
once(lb, quit_a, 'loop')
lb = lb.replace(quit_a, 'else if (c == "quit") { say(re + "\\"ok\\":true}"); return false; }')
assert lb.count('break;') == 1, 'one break left (the volume ramp\'s own loop)'
lb = lb.replace('continue;', 'return true;')
lb = lb.replace('say(rdq::pingJson(rq))', 'say(pingJson(rq))')
# un-indent one level (the loop's)
lb = '\n'.join(l[4:] if l.startswith('    ') else l for l in lb.split('\n'))

# the typed calls of thalamus.h share the command's code: play, stop, loop
PLAY_OLD = '''        if (!E.graph) { say(re + "\\"ok\\":false,\\"error\\":\\"no project loaded\\"}"); return true; }
        if (E.bouncing.load()) { say(re + "\\"ok\\":false,\\"exporting\\":true,\\"error\\":\\"exporting\\"}"); return true; }   // task NB, export
        E.outPub = -1; E.stopReq = false; E.seekReq = (long long)std::llround(beat * framesPerBeat()); E.modQ = 0;   // task SLF: Free modulators start again
        { const long long wf = (long long)std::llround(inMs * E.rate.load() / 1000.0); NPC.play(wf, E.rate.load()); E.waitFrames = wf; }   // task NP 29: the count-in set first, then the head start
        E.playing = true;
        if (E.source.load() != 4) { stopSocket(); quiesce(); E.source = 4; }
        say(re + "\\"ok\\":true,\\"beat\\":" + jnum(beat) + "}");
'''
once(lb, PLAY_OLD, 'play')
lb = lb.replace(PLAY_OLD, '        say(re + playAt(beat, inMs) + "}");\n')
PLAY_FN = '''// task NUI1: 'play' (the command) and thal::play (the library) share this: the answer's body
static std::string playAt(double beat, double inMs) {
    if (!E.graph) return "\\"ok\\":false,\\"error\\":\\"no project loaded\\"";
    if (E.bouncing.load()) return "\\"ok\\":false,\\"exporting\\":true,\\"error\\":\\"exporting\\"";   // task NB, export
    E.outPub = -1; E.stopReq = false; E.seekReq = (long long)std::llround(beat * framesPerBeat()); E.modQ = 0;   // task SLF: Free modulators start again
    { const long long wf = (long long)std::llround(inMs * E.rate.load() / 1000.0); NPC.play(wf, E.rate.load()); E.waitFrames = wf; }   // task NP 29: the count-in set first, then the head start
    E.playing = true;
    if (E.source.load() != 4) { stopSocket(); quiesce(); E.source = 4; }
    return "\\"ok\\":true,\\"beat\\":" + jnum(beat);
}
static void stopNow(bool hush) { if (hush) E.hushReq = true; else if (E.playing.load()) E.stopReq = true; }   // task VKS: hush ends every sound now
// beats; a < b when on (the command checks its numbers first)
static void loopSet(bool on, double a, double b) {
    const double fpb = framesPerBeat();
    if (on) { E.loopB = -1; E.loopA = std::llround(a * fpb); E.loopB = std::llround(b * fpb); } else { E.loopA = -1; E.loopB = -1; }
}
'''
STOP_OLD = 'else if (c == "stop") { if (m.flag("hush", false)) E.hushReq = true; else if (E.playing.load()) E.stopReq = true; say(re + "\\"ok\\":true}"); }'
once(lb, STOP_OLD, 'stop')
lb = lb.replace(STOP_OLD, 'else if (c == "stop") { stopNow(m.flag("hush", false)); say(re + "\\"ok\\":true}"); }')
LOOP_OLD = '''        const double fpb = framesPerBeat();
        if (on) { E.loopB = -1; E.loopA = std::llround(a * fpb); E.loopB = std::llround(b * fpb); } else { E.loopA = -1; E.loopB = -1; }
'''
once(lb, LOOP_OLD, 'loop')
lb = lb.replace(LOOP_OLD, '        loopSet(on, a, b);\n')

STATUS_OLD_HEAD = '    else if (c == "status") {\n        std::string pl;\n'
i_st = once(lb, STATUS_OLD_HEAD, 'status')
STATUS_SAY = '        say(re + statusJson() + pl + "}");\n    }'
j_st = lb.index(STATUS_SAY, i_st)
status_body = lb[i_st + len(STATUS_OLD_HEAD):j_st]
lb = lb[:i_st] + '    else if (c == "status") say(re + statusFull() + "}");' + lb[j_st + len(STATUS_SAY):]
STATUS_FN = ('// task NUI1: the status answer\'s body, for the command and thal::status\nstatic std::string statusFull() {\n    std::string pl;\n' +
             '\n'.join(l[4:] if l.startswith('    ') else l for l in status_body.split('\n')) + '    return statusJson() + pl;\n}\n')
PLAY_FN += STATUS_FN
command_fn = ('// task NUI1: one command line (protocol 1, docs/native-state-protocol.md), answered through say(). False after "quit".\n'
              'static bool commandLine(const std::string& line) {\n' + lb + '    return true;\n}\n')
start_fn = 'static void startEngine() {\n' + start_body.rstrip() + '\n}\n'
# shutdown: the 1.5 s guard is the program's (it ends the process)
tail_body = tail[tail.index('\n') + 1:]
assert tail_body.rstrip().endswith('return 0;\n}'), 'run() tail'
tail_body = tail_body.rstrip()[:-len('return 0;\n}')].rstrip() + '\n'
stop_fn = '// every thread the engine started ends, the device closes, every line said so far is written\nstatic void shutdownEngine() {\n' + tail_body + '}\n'

start_fn, nv = re.subn(r'(\\"engine\\":\\"alengine )(\d+)\.(\d+)', lambda m: m.group(1) + m.group(2) + '.' + str(int(m.group(3)) + 1), start_fn)
assert nv == 1, 'ready line version'
parts['commands.inc'] = (lead + '// (task NUI1: the reader is alengine\'s, alengine_main.cpp; pingJson stays here, it reads the engine)\n' +
                         ping_fn + PLAY_FN + start_fn + command_fn + stop_fn)

# ---- write -----------------------------------------------------------------------------------------------------------
OUT = os.path.join(ROOT, 'native', 'engine', 'thalamus')
os.makedirs(os.path.join(OUT, 'parts'), exist_ok=True)
for name, _ in CUTS:
    hdr = '// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).\n'
    open(os.path.join(OUT, 'parts', name), 'w').write(hdr + parts[name])

# includes: paths are now one folder deeper
inc = includes
inc = re.sub(r'#include "\.\./', '#include "../../', inc)
inc = re.sub(r'#include "(?!\.\./)([^"]+)"', r'#include "../\1"', inc)
inc = inc.replace('#include <thread>\n', '#include <thread>\n#include <functional>\n#include "thalamus.h"\n', 1)

doc_lines = doc.replace('// alengine: the AudioLab Engine, first part (task NB-N1). A native program that owns the audio output.\n',
                        '// libthalamus: 421Thalamus, the engine, as a library (task NUI1, 21 Dec 2026; before: alengine, engine_main.cpp).\n'
                        '// alengine (alengine_main.cpp) is the program over it for the Electron app; the native app links it in-process\n'
                        '// (thalamus.h). Below, the notes of the line protocol, which alengine speaks unchanged.\n'
                        '// alengine: the AudioLab Engine, first part (task NB-N1). A native program that owns the audio output.\n', 1)
assert doc_lines != doc, 'doc head'

api_cpp = open(os.path.join(os.path.dirname(__file__), 'api.inc.cpp')).read()
eng = doc_lines + inc + ''.join('#include "parts/%s"\n' % n for n, _ in CUTS) + api_cpp
open(os.path.join(OUT, 'engine.cpp'), 'w').write(eng)

open(os.path.join(OUT, 'thalamus.h'), 'w').write(open(os.path.join(os.path.dirname(__file__), 'thalamus.h')).read())
alm = open(os.path.join(os.path.dirname(__file__), 'alengine_main.cpp')).read()
open(os.path.join(ROOT, 'native', 'engine', 'alengine_main.cpp'), 'w').write(alm)
os.remove(SRC)
print('split: %d parts, engine.cpp %d lines' % (len(CUTS), eng.count('\n')))
