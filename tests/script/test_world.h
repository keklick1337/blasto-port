#pragma once

#include "game/script/script_system.h"
#include "game/world.h"

#include <map>
#include <string>
#include <vector>

namespace blasto::test {

// A data source of texts in memory.
struct Files {
    std::map<std::string, std::string> texts;

    DataSource source() const {
        const auto shared = std::make_shared<std::map<std::string, std::string>>(texts);
        DataSource data;
        data.read = [shared](const std::string& path) -> std::optional<std::string> {
            const auto it = shared->find(path);
            return it == shared->end() ? std::nullopt : std::optional(it->second);
        };
        data.list = [shared](const std::string& directory) {
            std::vector<std::string> names;
            for (const auto& [path, text] : *shared) {
                if (path.starts_with(directory + "/") && path.find('/', directory.size() + 1) == std::string::npos) {
                    names.push_back(path.substr(directory.size() + 1));
                }
            }
            return names;
        };
        return data;
    }
};

// A world with these hand-written scripts.
inline Files with_scripts(std::string text) { return Files{{{"scripts/mods/test.lua", std::move(text)}}}; }

}  // namespace blasto::test
