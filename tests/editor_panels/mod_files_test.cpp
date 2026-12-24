#include "editor/panels/mod_files.h"
#include "framework/sh_test.h"

#include <fstream>

using namespace blasto::editor;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
    const fs::path root = fs::temp_directory_path() / (std::string("blasto-panels-") + name);
    fs::remove_all(root);
    fs::create_directories(root);
    return root;
}

}  // namespace

SH_TEST(paths_a_mod_may_have) {
    for (const char* good : {"scripts/mods/a.lua", "convert/textures/LEVEL1/BLF/SPORT1/00.png", "a.b"})
        SH_CHECK(valid_mod_path(good));
    for (const char* bad :
         {"", "/a", "../a", "a/../b", "a//b", "a/", "./a", "C:/a", "a\\b", "mod.json", "con", "a/nul.txt"})
        SH_CHECK(!valid_mod_path(bad));
}

SH_TEST(files_are_written_whole) {
    const fs::path root = scratch("write");
    SH_CHECK(static_cast<bool>(write_mod_file(root, "scripts/mods/a.lua", bytes_of("one"))));
    SH_CHECK(static_cast<bool>(write_mod_file(root, "scripts/mods/a.lua", bytes_of("two"))));
    SH_CHECK(read_whole_file(root / "scripts/mods/a.lua").value() == "two");
    int files = 0;
    for (const auto& e : fs::recursive_directory_iterator(root)) files += e.is_regular_file();
    SH_CHECK(files == 1);  // nothing half written is left
    SH_CHECK(!write_mod_file(root, "../a.lua", bytes_of("x")));
    SH_CHECK(!fs::exists(root.parent_path() / "a.lua"));
    SH_CHECK(static_cast<bool>(remove_mod_file(root, "scripts/mods/a.lua")) &&
             !fs::exists(root / "scripts/mods/a.lua"));
    SH_CHECK(!write_mod_file(root / "not_there", "a.lua", bytes_of("x")));
#ifndef _WIN32
    const fs::path outside = scratch("outside");
    fs::create_directory_symlink(outside, root / "link");
    SH_CHECK(!write_mod_file(root, "link/a.lua", bytes_of("x")));
    SH_CHECK(fs::is_empty(outside));
    fs::remove_all(outside);
#endif
    fs::remove_all(root);
}

SH_TEST(scripts_are_allowed_in_the_manifest) {
    const auto changed = manifest_with_scripts(R"({"id": "x", "name": "X", "other": [1, 2]})");
    SH_CHECK(changed && changed.value().find("\"scripts\"") != std::string::npos &&
             changed.value().find("other") != std::string::npos);
    const std::string there = R"({"id":"x",   "scripts": true})";
    SH_CHECK(manifest_with_scripts(there).value() == there);
    SH_CHECK(!manifest_with_scripts("nonsense"));
    const fs::path root = scratch("manifest");
    std::ofstream(root / "mod.json") << R"({"id": "x", "scripts": false})";
    SH_CHECK(allow_scripts(root).value() && !allow_scripts(root).value());
    fs::remove_all(root);
}
