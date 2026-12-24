#include "framework/sh_test.h"

#include "engine/config/config.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using sh::config::Config;

namespace {

struct TempFile {
    std::filesystem::path path = std::filesystem::temp_directory_path() / "blasto_config_test.cfg";
    explicit TempFile(const char* text) { std::ofstream(path) << text; }
    ~TempFile() { std::filesystem::remove(path); }
    std::string text() const {
        std::ifstream in(path);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
};

}  // namespace

SH_TEST(config_reads_clamps_and_reports) {
    TempFile file("# a comment\nmsaa = 99\nvsync = maybe\nname =  two words \nscale = 0.5\n");
    Config c;
    auto& msaa = c.add_int("msaa", 4, 0, 8, "");
    auto& vsync = c.add_bool("vsync", true, "");
    std::vector<std::string> warnings;
    SH_CHECK(static_cast<bool>(c.load(file.path, &warnings)));
    // Registered after the file was read: takes the file's value all the same.
    auto& scale = c.add_float("scale", 1.f, 0.f, 2.f, "");
    auto& name = c.add_string("name", "", "");
    SH_CHECK(msaa.get() == 8 && vsync.get() && scale.get() == 0.5f && name.get() == "two words");
    SH_CHECK(!warnings.empty());
}

SH_TEST(config_save_keeps_comments_and_unknown_lines) {
    TempFile file("# mine\nother_program = 5\nmsaa = 2   # my choice\n");
    Config c;
    c.add_int("msaa", 4, 0, 8, "Samples.");
    c.add_bool("fresh", false, "A new one.");
    SH_CHECK(static_cast<bool>(c.load(file.path)));
    SH_CHECK(!c.dirty());
    SH_CHECK(static_cast<bool>(c.set("msaa", "8")));
    SH_CHECK(c.dirty());
    SH_CHECK(static_cast<bool>(c.save()));
    const std::string text = file.text();
    SH_CHECK(text.find("# mine") != std::string::npos);
    SH_CHECK(text.find("other_program = 5") != std::string::npos);
    SH_CHECK(text.find("msaa = 8") != std::string::npos && text.find("msaa = 2") == std::string::npos);
    Config again;
    auto& msaa = again.add_int("msaa", 4, 0, 8, "");
    SH_CHECK(static_cast<bool>(again.load(file.path)));
    SH_CHECK(msaa.get() == 8);
}

SH_TEST(config_choices_and_listeners) {
    Config c;
    auto& look = c.add_string("look", "none", "", {"none", "crt"});
    int calls = 0;
    c.on_change(look, [&calls] { ++calls; });
    SH_CHECK(static_cast<bool>(c.set("look", "crt")) && calls == 1);
    SH_CHECK(!c.set("look", "blurry") && look.get() == "crt" && calls == 1);
    SH_CHECK(!c.set("nothing", "1"));
    look.reset();
    SH_CHECK(look.get() == "none" && calls == 2);
}
