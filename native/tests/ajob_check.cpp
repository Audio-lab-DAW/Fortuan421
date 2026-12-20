// task CPP: runs one 421Thalamus job from the command line, as the engine's 'ajob' command does, for the same-bits check
// (tools/native-lab/ajob_same_check.js runs the page's own functions on the same audio and compares every float).
//   alajob '{"kind":"wave","in":"x.wav","out":"x.f32","bands":true,"n":4000}'
#include <cstdio>
#include "../engine/jobs/ajob.h"
int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: alajob '<json>'\n"); return 2; }
    al::Msg m; if (!al::parseMsg(argv[1], m)) { fprintf(stderr, "not JSON\n"); return 2; }
    const std::string r = al::aj::run(m);
    printf("{%s}\n", r.c_str());
    return r.compare(0, 9, "\"ok\":true") == 0 ? 0 : 1;
}
