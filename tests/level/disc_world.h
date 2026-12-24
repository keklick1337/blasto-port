#pragma once

#include "framework/disc_data.h"
#include "framework/sh_test.h"
#include "game/level/level_system.h"
#include "game/world.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace blasto::test {

inline std::filesystem::path converted_data() {
    const std::filesystem::path root = imported_data(BL_WORK_DIR);
    if (root.empty()) SH_SKIP("no imported data (BLASTO_DATA)");
    return root;
}

inline DataSource disc_source() {
    const std::filesystem::path root = converted_data();
    const auto place = [root](const std::string& path) {
        return data_file(root, path);
    };
    DataSource source;
    source.read = [place](const std::string& path) -> std::optional<std::string> {
        std::ifstream file(place(path), std::ios::binary);
        if (!file) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    source.list = [place](const std::string& path) {
        std::vector<std::string> names;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(place(path), error)) {
            names.push_back(entry.path().filename().string());
        }
        std::sort(names.begin(), names.end());
        return names;
    };
    return source;
}

}  // namespace blasto::test
