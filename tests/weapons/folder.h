// The imported data for a World without the program: a folder "gamedata".
#pragma once

#include "game/world.h"

#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace blasto::test {

// As the program does: names with and without the leading "convert/".
inline DataSource folder(const std::filesystem::path& root) {
    DataSource source;
    source.read = [root](const std::string& path) -> std::optional<std::string> {
        for (const std::filesystem::path& place : {root / path, BL_GAMEDATA / std::filesystem::path(path), root / "convert" / path}) {
            std::ifstream file(place, std::ios::binary);
            std::error_code error;
            const auto size = std::filesystem::file_size(place, error);
            if (!file || error) continue;
            std::string bytes(size, '\0');
            file.read(bytes.data(), static_cast<std::streamsize>(size));
            return bytes;
        }
        return std::nullopt;
    };
    source.list = [root](const std::string& directory) {
        std::set<std::string> names;
        for (const std::filesystem::path& place : {root / directory, BL_GAMEDATA / std::filesystem::path(directory), root / "convert" / directory}) {
            std::error_code error;
            for (const auto& entry : std::filesystem::directory_iterator(place, error)) {
                names.insert(entry.path().filename().string());
            }
        }
        return std::vector<std::string>(names.begin(), names.end());
    };
    return source;
}

}  // namespace blasto::test
