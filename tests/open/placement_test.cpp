#include "formats/open/placement.h"
#include "framework/sh_test.h"

#include <cstdio>

namespace {

namespace fmt = blasto::fmt;
using namespace blasto::open;

fmt::LevelPlacement sample() {
    fmt::LevelPlacement level = new_placement();
    level.background = "DESERT";
    level.background_colour = {10, -20, 300};
    level.draw_distance = 9000;
    level.horizon = {true, -1200, {1, 2, 3}, true, fmt::BlendMode::Subtract, 5};
    level.underwater = {{9, 8, 7}, fmt::BlendMode::AddQuarter};
    level.unused_environment = {0, -4};
    level.visible_groups[3] = 7;
    level.values[51] = -32768;
    level.starts[1] = {{100, -200, 300}, 1024};
    level.waypoints[255] = {{5, 6, 7}, -8};
    level.waypoints[0] = {{0, 0, 0}, 1};

    fmt::Placement cop;
    cop.object = "COP";
    cop.script = "TSEQ \"x\"";
    cop.present = 0xFull | 1ull << 11 | 1ull << 23 | 1ull << 30 | 1ull << 31 | 1ull << 35 | 1ull << 4;
    cop.parameters = {1, -2, 3, 4, 0};  // parameter 4 is given, though it is 0
    cop.parameters[11] = 2;
    cop.parameters[31] = 5000;
    cop.parameters[35] = -2147483647 - 1;
    level.placements.push_back(cop);
    fmt::Placement half;  // a place without a height
    half.object = "DOOR";
    half.present = 0b101;
    half.parameters[2] = 9;
    level.placements.push_back(half);
    level.placements.push_back({"X", "", 0, {}});
    return level;
}

SH_TEST(placement_is_read_as_written) {
    const fmt::LevelPlacement level = sample();
    const auto read = read_placement(write_placement(level));
    if (!read) std::printf("    %s\n", read.error().c_str());
    SH_CHECK(read && read.value() == level);
}

SH_TEST(placement_by_hand) {
    const auto read = read_placement(R"({
        "note": "a level of ours",
        "starts": [{"position": [0, -100, 0]}],
        "placements": [{"object": "COP", "position": [1, 2, 3], "flags": [24], "_mine": 1}]
    })");
    SH_CHECK(read);
    if (!read) return;
    SH_CHECK(read.value().waypoints.size() == 256 && read.value().draw_distance == 3500);
    SH_CHECK(read.value().starts[0].position.y == -100);
    SH_CHECK(read.value().placements.size() == 1 && read.value().placements[0].present == (7ull | 1ull << 24));
}

SH_TEST(placement_names_the_mistake) {
    const auto message = [](std::string_view text) {
        const auto read = read_placement(text);
        return read ? std::string() : read.error();
    };
    SH_CHECK(message("{\n\"start\": []}").find("line 2: unknown field \"start\"") == 0);
    SH_CHECK(message("{\"placements\": [\n{\"script\": \"A\"}]}").find("line 2: the field \"object\"") == 0);
    SH_CHECK(message("{\"placements\": [{\"object\": \"LONGERTHAN8\"}]}").find("at most 8") != std::string::npos);
    SH_CHECK(message("{\"placements\": [{\"object\": \"A\", \"parameters\": {\"23\": 1}}]}").find("no number") !=
             std::string::npos);
    SH_CHECK(message("{\"placements\": [{\"object\": \"A\", \"flags\": [22]}]}") != "");
    SH_CHECK(message("{\"starts\": [{\"position\": [1, 2]}]}") != "");
    SH_CHECK(message("{\"starts\": [{\"position\": [1, 2.5, 3]}]}") != "");
    SH_CHECK(message("{\"values\": [40000]}") != "");
    SH_CHECK(message("{\"horizon\": {\"blend\": \"mix\"}}") != "");
    SH_CHECK(message("{\"waypoints\": [{\"number\": 256}]}") != "");
    SH_CHECK(message("{\"format\": \"other\"}") != "" && message("{\"version\": 2}") != "");
    SH_CHECK(message("[]") != "" && message("{") != "");
}

}  // namespace
