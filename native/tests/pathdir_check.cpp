// Windows-style scene paths: the audio files sit next to the scene, so the folder must come out right with '\' (task: Windows WAV open).
#include "../common/wav.h"
#include <cstdio>
using namespace al;
static int bad = 0;
#define EQ(a, b) do { std::string x = (a), y = (b); if (x != y) { printf("FAIL %s: got '%s' want '%s'\n", #a, x.c_str(), y.c_str()); bad++; } } while (0)
int main() {
    EQ(pathDir("C:\\Users\\Ilja\\AppData\\Local\\Temp\\audiolab-native-123\\scene.json"), "C:\\Users\\Ilja\\AppData\\Local\\Temp\\audiolab-native-123");
    EQ(pathDir("C:/Users/x/scene.json"), "C:/Users/x");
    EQ(pathDir("C:\\a/b\\scene.json"), "C:\\a/b");
    EQ(pathDir("/tmp/p/scene.json"), "/tmp/p");
    EQ(pathDir("scene.json"), ".");
    // round trip: write a WAV into a folder named with a backslash-style join on POSIX is not possible, so check the plain path
    Wav w; w.sr = 48000; w.ch = 1; w.data = {0.f, .5f, -.5f};
    std::string err, f = "/tmp/pathdir_check.wav";
    if (!wavWrite(f, w)) { puts("FAIL write"); bad++; }
    Wav r; if (!wavRead(pathDir(f) + "/" + "pathdir_check.wav", r, err) || r.data.size() != 3) { printf("FAIL read %s\n", err.c_str()); bad++; }
    remove(f.c_str());
    puts(bad ? "pathdir_check FAILED" : "pathdir_check ok");
    return bad ? 1 : 0;
}
