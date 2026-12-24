#include "game/script/script_system.h"
#include "game/world.h"
#include "scripts/translate.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int usage() {
    std::fputs(
        "blasto-scripts translate <directory with *.GP> <output directory>\n"
        "    writes scripts/<module>/<item>/<script>.lua and remarks on odd code\n"
        "blasto-scripts check <directory above scripts/>\n"
        "    compiles every script the game would find there\n"
        "blasto-scripts --stubs [<directory above scripts/>]\n"
        "    lists the commands without a C++ function; with the scripts at hand, how often they are used\n",
        stderr);
    return 2;
}

std::vector<std::uint8_t> read_bytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

blasto::DataSource directory_source(const fs::path& root) {
    blasto::DataSource data;
    data.read = [root](const std::string& path) -> std::optional<std::string> {
        std::ifstream in(root / path, std::ios::binary);
        if (!in) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    data.list = [root](const std::string& directory) {
        std::vector<std::string> names;
        std::error_code error;
        for (const auto& entry : fs::directory_iterator(root / directory, error)) {
            if (entry.is_regular_file()) names.push_back(entry.path().filename().string());
        }
        std::sort(names.begin(), names.end());
        return names;
    };
    return data;
}

int translate(const fs::path& input, const fs::path& output) {
    std::vector<fs::path> modules;
    for (const auto& entry : fs::directory_iterator(input)) {
        if (entry.path().extension() == ".GP") modules.push_back(entry.path());
    }
    std::sort(modules.begin(), modules.end());
    std::size_t files = 0;
    std::vector<std::string> notes;
    for (const fs::path& path : modules) {
        const std::vector<std::uint8_t> bytes = read_bytes(path);
        const auto result = blasto::scripts::translate_module(path.stem().string(), bytes, &notes);
        if (!result) {
            std::fprintf(stderr, "%s\n", result.error().c_str());
            return 1;
        }
        for (const blasto::scripts::LuaFile& file : result.value()) {
            const fs::path target = output / "scripts" / file.path;
            fs::create_directories(target.parent_path());
            std::ofstream(target, std::ios::binary) << file.text;
            ++files;
        }
    }
    for (const std::string& note : notes) std::printf("%s\n", note.c_str());
    std::printf("%zu modules, %zu files\n", modules.size(), files);
    return modules.empty() ? 1 : 0;
}

int check(const fs::path& root) {
    blasto::World world(directory_source(root));
    const std::vector<std::string> errors = world.scripts().compile_all();
    for (const std::string& error : errors) std::printf("%s\n", error.c_str());
    std::printf("%d items, %zu scripts with errors\n", world.scripts().library().item_count(), errors.size());
    return errors.empty() ? 0 : 1;
}

int stubs(const fs::path& root) {
    const blasto::World world(blasto::DataSource{});
    std::vector<std::pair<int, std::string>> names;
    for (std::string_view name : world.scripts().commands().stubs()) names.emplace_back(0, name);
    if (!root.empty()) {
        for (const auto& entry : fs::recursive_directory_iterator(root / "scripts")) {
            if (entry.path().extension() != ".lua") continue;
            const std::vector<std::uint8_t> bytes = read_bytes(entry.path());
            const std::string text(bytes.begin(), bytes.end());
            for (auto& [uses, name] : names) {
                for (std::size_t at = 0; (at = text.find(name + "(", at)) != std::string::npos; ++at) {
                    if (at > 0 && (text[at - 1] == ':' || text[at - 1] == '.')) ++uses;
                }
            }
        }
        std::stable_sort(names.begin(), names.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    }
    for (const auto& [uses, name] : names) {
        const blasto::CommandInfo& info = *blasto::find_command(name);
        std::printf("%-34s %5d  %3d  %08X\n", name.c_str(), uses, info.number, info.address);
    }
    std::printf("%zu commands have no function yet\n", names.size());
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    if (mode == "translate" && argc == 4) return translate(argv[2], argv[3]);
    if (mode == "check" && argc == 3) return check(argv[2]);
    if (mode == "--stubs" && argc <= 3) return stubs(argc == 3 ? argv[2] : "");
    return usage();
}
