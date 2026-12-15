// for: task FWE (15 Dec 2026)
// The stiff string's all-pass table of Filament (native/instruments/fila.cpp aTable: Stiffness 0, 10 .. 100 % x f0/fs from
// 20/48000 in half octaves x the loop low pass c 0 .. 0.85), printed as the JavaScript constant FWE_ATAB that the web engine
// reads instead of fitting it in the audio thread. Re-run and paste into tools/edits/fwe/fwe_block.js when fila.cpp's fit changes.
//   g++ -O2 -std=c++17 -ffp-contract=off -DLIBC_NAMESPACE=__llvm_libc_al -Inative/engine/core -Inative/third_party/llvm-libc \
//       -Inative/third_party/llvm-libc/include tools/native-lab/fwe_atab_dump.cpp -lpthread -o /tmp/fwe_atab_dump && /tmp/fwe_atab_dump
#include "../../native/instruments/fila.cpp"
#include <cstdio>
int main() {
    const auto& T = al::inst::aTable();
    std::printf("const FWE_ATAB=new Float32Array([");
    for (int i = 0; i < al::inst::kTS; i++) for (int j = 0; j < al::inst::kTF; j++) for (int k = 0; k < al::inst::kTC; k++)
        std::printf("%s%.9g", (i | j | k) ? "," : "", (double)T.a[i][j][k]);
    std::printf("]);\n");
    return 0;
}
