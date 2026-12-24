#pragma once

#include "framework/disc_data.h"
#include "framework/sh_test.h"
#include "game/sound/sound_system.h"
#include "game/world.h"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace blasto::test {

inline std::filesystem::path converted_files() { return imported_data(BL_WORK_DIR); }

// The converted sounds without the scripts, so that a test alone decides what happens.
inline DataSource sound_files() {
    if (!std::filesystem::exists(converted_files() / "tables/songs.json")) SH_SKIP("no imported data (BLASTO_DATA)");
    DataSource source;
    source.read = [](const std::string& path) -> std::optional<std::string> {
        if (path.starts_with("scripts/")) return std::nullopt;
        std::ifstream file(converted_files() / path, std::ios::binary);
        if (!file) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    source.list = [](const std::string&) { return std::vector<std::string>{}; };
    return source;
}

inline Actor& connect_player(World& world, int slot = 0, Vec3i pos = {}) {
    Actor& body = world.create_actor();
    body.pos = pos;
    body.health = 6000;
    PlayerState& player = world.player(slot);
    player.connected = 1;
    player.actor = body.self;
    player.camera_pos = pos;
    player.view_scale = {4096, 4096, 4096};
    world.game().next_level = -1;
    return body;
}

}  // namespace blasto::test
