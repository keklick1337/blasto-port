// play_level GAMEDATA LEVEL TICKS TRACE [INPUT|- [PLAN|- [POKES]]] [--full]: a trace of the port without the program around it.
#include "runner.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    lockstep::Run run;
    if (argc > 1 && std::strcmp(argv[argc - 1], "--full") == 0) {
        run.full = true;
        --argc;
    }
    if (argc < 5) {
        std::fprintf(stderr, "play_level GAMEDATA LEVEL TICKS TRACE [INPUT|- [PLAN|- [POKES]]] [--full]\n");
        return 2;
    }
    run.gamedata = argv[1];
    run.level = argv[2];
    run.ticks = std::atoi(argv[3]);
    if (argc > 5 && std::strcmp(argv[5], "-") != 0) run.input = argv[5];
    if (argc > 6 && std::strcmp(argv[6], "-") != 0) run.plan = argv[6];
    if (argc > 7) run.pokes = argv[7];
    std::FILE* out = std::fopen(argv[4], "wb");
    if (out == nullptr) return 2;
    const std::string error = lockstep::play(run, [&](blasto::World&, int, const std::string& line) {
        std::fprintf(out, "%s\n", line.c_str());
        return true;
    });
    std::fclose(out);
    if (!error.empty()) std::fprintf(stderr, "%s\n", error.c_str());
    return error.empty() ? 0 : 1;
}
