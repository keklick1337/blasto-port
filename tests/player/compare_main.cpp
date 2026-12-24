// bl_player_compare <snapshot file or level> <input file or -> [ticks] [reports] [file of changes]: compares the
// player's code with the original during a run.
#include "player_compare.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "bl_player_compare <snapshot or level> <input file or -> [ticks] [reports] [changes]\n");
        return 2;
    }
    oracle::Config config;
    config.draw = false;
    config.analog_pad = true;
    const std::filesystem::path root = BL_PROJECT_DIR;
    if (const char* env = std::getenv("BLASTO_DISC")) config.disc = env;
    for (const auto& p : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
        if (config.disc.empty() && std::filesystem::exists(p)) config.disc = p.string();
    }
    oracle::Machine machine(config);
    const std::string start = argv[1];
    if (std::filesystem::exists(start)) {
        machine.load_file(start);
    } else {
        machine.start_level(oracle::Machine::level_id(start));
    }
    if (std::string(argv[2]) != "-") machine.set_input_script(oracle::InputScript::load(argv[2]));
    blasto::test::PlayerCompare compare(machine);
    if (argc > 4) compare.max_reports = std::atoi(argv[4]);
    if (argc > 5) compare.load_changes(argv[5]);
    compare.report = [](const std::string& text) { std::printf("%s\n", text.c_str()); };
    try {
        machine.run_ticks(argc > 3 ? static_cast<oracle::u32>(std::atoi(argv[3])) : 600);
    } catch (const std::exception& e) {
        std::printf("stopped at tick %u: %s\n", machine.ticks(), e.what());
    }
    std::string seen;
    for (const std::string& anim : compare.anims_seen) seen += " " + anim;
    seen += "; calls:";
    for (const auto& [name, count] : compare.calls) seen += " " + name + " " + std::to_string(count);
    std::printf("%d calls compared, %d with differences; states:%s\n", compare.updates, compare.failures, seen.c_str());
    return compare.failures == 0 ? 0 : 1;
}
