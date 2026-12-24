#include "app/game/input_script.h"
#include "app/game/session.h"
#include "app/game/trace.h"
#include "app/options.h"
#include "i18n/mini_json.h"
#include "sh_test.h"

using namespace blasto;
using namespace blasto::app;

namespace {

sh::Result<Options> parse(std::vector<const char*> words) {
    words.insert(words.begin(), "BlastoPC");
    return parse_options(static_cast<int>(words.size()), const_cast<char**>(words.data()));
}

DataSource no_files() {
    return {[](const std::string&) { return std::optional<std::string>{}; },
            [](const std::string&) { return std::vector<std::string>{}; }};
}

}  // namespace

SH_TEST(options_of_unattended_runs) {
    const auto o = parse({"--level", "SPORT1", "--ticks", "90", "--shot", "every:30", "out", "--trace=t.jsonl"});
    SH_CHECK(static_cast<bool>(o));
    if (!o) return;
    SH_CHECK(o.value().launch.level == "SPORT1");
    SH_CHECK(o.value().launch.ticks == 90);
    SH_CHECK(o.value().frames == 180);
    SH_CHECK(o.value().fixed_step);
    SH_CHECK(o.value().launch.shot_every == 30);
    SH_CHECK(o.value().launch.shot_dir == "out");
    SH_CHECK(o.value().launch.trace == "t.jsonl");
}

SH_TEST(options_refuse_nonsense) {
    SH_CHECK(!parse({"--ticks", "0"}));
    SH_CHECK(!parse({"--ticks", "ten"}));
    SH_CHECK(!parse({"--ticks"}));
    SH_CHECK(!parse({"--shot", "sometimes", "out"}));
    SH_CHECK(!parse({"--shot", "every:0", "out"}));
    SH_CHECK(!parse({"--shot", "every:5"}));
    SH_CHECK(!parse({"--import=yes"}));
    SH_CHECK(static_cast<bool>(parse({"game.cue"})) && parse({"game.cue"}).value().launch.image == "game.cue");
}

SH_TEST(input_file_holds_until_the_next_line) {
    const auto script = InputScript::parse("# comment\n2 1000 128 0 255 128\n\n5 0040\n");
    SH_CHECK(static_cast<bool>(script));
    if (!script) return;
    const InputScript& s = script.value();
    SH_CHECK(s.at(0).buttons == 0 && s.at(1).left_y == 0);
    SH_CHECK(s.at(2).buttons == kButtonUp && s.at(4).buttons == kButtonUp);
    SH_CHECK(s.at(3).left_x == 0 && s.at(3).left_y == 127 && s.at(3).right_x == 127);
    SH_CHECK(s.at(5).buttons == kButtonCross && s.at(5).left_y == 0 && s.at(500).buttons == kButtonCross);
    SH_CHECK(!InputScript::parse("1 0040 128\n") && !InputScript::parse("-1 0040\n") && !InputScript::parse("words\n"));
}

SH_TEST(recorded_input_reads_back) {
    InputRecorder recorder;
    std::vector<PlayerInput> inputs(6);
    inputs[1].buttons = inputs[2].buttons = kButtonSquare | kButtonLeft;
    inputs[3].left_x = -127;
    inputs[3].left_y = 64;
    inputs[4].right_y = -127;
    for (s32 i = 0; i < 6; ++i) recorder.add(i, inputs[static_cast<std::size_t>(i)]);
    const auto script = InputScript::parse(recorder.text());
    SH_CHECK(static_cast<bool>(script));
    if (!script) return;
    for (s32 i = 0; i < 6; ++i) {
        const PlayerInput a = inputs[static_cast<std::size_t>(i)], b = script.value().at(i);
        SH_CHECK(a.buttons == b.buttons && a.left_x == b.left_x && a.left_y == b.left_y && a.right_x == b.right_x &&
                 a.right_y == b.right_y);
    }
}

SH_TEST(levels_by_name_and_number) {
    const LevelTable levels(no_files());
    SH_CHECK(find_level(levels, "SPORT1") == 0 && find_level(levels, "sport2") == 1 &&
             find_level(levels, "FORT8") == 24);
    SH_CHECK(find_level(levels, "SWPTOEND") == 49 && find_level(levels, "49") == 49);
    SH_CHECK(!find_level(levels, "") && !find_level(levels, "NOPE") && !find_level(levels, "4") &&
             !find_level(levels, "50") && !find_level(levels, "-1"));
}

SH_TEST(trace_is_json_with_the_keys_of_the_oracle) {
    World world(no_files());
    Actor& actor = world.create_actor();
    actor.pos = {-5, 6, 7};
    world.player(0).actor = actor.self;
    world.tick({});
    const auto parsed = sh::i18n::json::parse(trace_line(world, 1));
    SH_CHECK(static_cast<bool>(parsed));
    if (!parsed) return;
    for (const char* key : {"tick", "rng", "frame", "game_time", "level_id", "next_level", "paused", "camera_pos", "camera_rot",
                            "buttons", "movement_mode", "lives", "player", "actors", "levels"})
        SH_CHECK(parsed.value().find(key) != nullptr);
    const std::string line = trace_line(world, 1);
    SH_CHECK(line.find("\"pos\":[-5,6,7]") != std::string::npos);
    SH_CHECK(line.find("null,") == std::string::npos || line.find("\"name\":null") != std::string::npos);
    // Every field that is asked for exists.
    SH_CHECK(line.find(":null") == line.find("\"name\":null") + 6);
    SH_CHECK(static_cast<bool>(sh::i18n::json::parse(trace_line(world, 1, true))));
}
