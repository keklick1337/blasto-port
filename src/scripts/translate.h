#pragma once

#include "formats/common/status.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

// The script modules of the disc (.GP) as Lua (docs/SCRIPTING.md, "Translated scripts").
namespace blasto::scripts {

struct LuaFile {
    std::string path;  // below scripts/: "matt/common/dome_door.lua"
    std::string text;
};

// Every script of a module becomes a file <module>/<item>/<script>.lua, and <module>/module.lua lists them. The same
// input gives the same files. `name` is the module's name on the disc ("MATT"); an error means a damaged or unknown
// module. `notes`, when given, takes remarks on code that looks odd.
sh::Result<std::vector<LuaFile>> translate_module(std::string_view name, std::span<const std::uint8_t> file,
                                                  std::vector<std::string>* notes = nullptr);

// All modules at once, by name.
sh::Result<std::vector<LuaFile>> translate_modules(const std::map<std::string, std::span<const std::uint8_t>>& modules,
                                                   std::vector<std::string>* notes = nullptr);

}  // namespace blasto::scripts
