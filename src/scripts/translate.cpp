#include "scripts/translate.h"

#include "scripts/translate_function.h"

#include <set>

namespace blasto::scripts {
namespace {

std::string file_name(std::string_view name) {
    std::string out;
    for (char c : name) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        const bool plain = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        out += plain ? c : '_';
    }
    return out.empty() ? "_" : out;
}

}  // namespace

sh::Result<std::vector<LuaFile>> translate_module(std::string_view name, std::span<const std::uint8_t> file,
                                                  std::vector<std::string>* notes) {
    using R = sh::Result<std::vector<LuaFile>>;
    const std::string module(name);
    const auto items = read_gp_module(file);
    if (!items) return R::fail(module + ": " + items.error());
    auto infos = analyse(items.value());
    if (!infos) return R::fail(module + ": " + infos.error());

    std::vector<LuaFile> files;
    std::string list =
        "-- The script module " + module +
        ": its items and their scripts: name, kind, where the code was in the original (first\n" +
        "-- word, number of words), file, and the addresses at which its code begins and goes on, in the order of "
        "the\n" +
        "-- file. Saved games hold these addresses. A script with more or fewer waits than numbers gets new ones.\n" +
        "module{name = " + quoted(module) + ", items = {\n";
    for (ItemInfo& info : infos.value()) {
        const GpItem& item = *info.item;
        std::vector<std::string> remarks = info.notes;
        std::set<std::string> used;
        list += "    {name = " + quoted(item.name) + ", scripts = {\n";
        for (const GpEntry& entry : item.entries) {
            std::string path, points;
            if (entry.size != 0) {
                path = file_name(item.name) + "/" + file_name(entry.name);
                // Names that differ only in capitals are one file on some systems.
                if (!used.insert(path).second) {
                    path += "_" + std::to_string(entry.start);
                    used.insert(path);
                }
                path += ".lua";
                std::string text = "-- Script " + entry.name + " (" + entry.kind + ") of the item " + item.name +
                                   " in " + module + ".\n";
                TranslatedScript script = translate_function(info, entry, remarks);
                text += script.text;
                for (int point : script.points) points += (points.empty() ? "" : ", ") + std::to_string(point);
                files.push_back({file_name(module) + "/" + path, std::move(text)});
            }
            list += "        {" + quoted(entry.name) + ", " + quoted(entry.kind) + ", " + std::to_string(entry.start) +
                    ", " + std::to_string(entry.size) + ", " + quoted(path) +
                    (points.empty() ? "" : ", {" + points + "}") + "},\n";
        }
        list += "    }},\n";
        if (notes != nullptr) {
            for (const std::string& remark : remarks) notes->push_back(module + "/" + item.name + ": " + remark);
        }
    }
    list += "}}\n";
    files.push_back({file_name(module) + "/module.lua", std::move(list)});
    return R::ok(std::move(files));
}

sh::Result<std::vector<LuaFile>> translate_modules(const std::map<std::string, std::span<const std::uint8_t>>& modules,
                                                   std::vector<std::string>* notes) {
    using R = sh::Result<std::vector<LuaFile>>;
    std::vector<LuaFile> all;
    for (const auto& [name, file] : modules) {
        auto files = translate_module(name, file, notes);
        if (!files) return R::fail(files.error());
        for (LuaFile& lua : files.value()) all.push_back(std::move(lua));
    }
    return R::ok(std::move(all));
}

}  // namespace blasto::scripts
