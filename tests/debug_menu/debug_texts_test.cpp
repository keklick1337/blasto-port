#include "app/screens/debug_menu.h"
#include "i18n/strings.h"
#include "sh_test.h"

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

namespace {

std::string read(const char* path) {
    std::ifstream in(std::filesystem::path(BL_SOURCE_DIR) / path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

sh::i18n::Strings::Table table(const char* path) {
    sh::i18n::Strings::Table out;
    SH_CHECK(static_cast<bool>(sh::i18n::Strings::merge(out, read(path))));
    return out;
}

}  // namespace

SH_TEST(the_menu_has_its_texts_in_both_languages) {
    const std::string source = read("src/app/screens/debug_menu.cpp");
    const auto english = table("gamedata/text/en.json"), russian = table("gamedata/text/ru.json");
    const std::regex key("\"(debug\\.[a-z_.]*[a-z])\"");
    std::set<std::string> used;
    for (std::sregex_iterator at(source.begin(), source.end(), key), end; at != end; ++at) used.insert((*at)[1]);
    SH_CHECK(used.size() > 90);
    for (const std::string& name : used) SH_CHECK(english.contains(name) && russian.contains(name));
    // And none that nobody asks for.
    for (const auto& [name, text] : english) {
        if (!name.starts_with("debug.") || name.starts_with("debug.thing.")) continue;
        const std::string without_tip = name.ends_with(".tip") ? name.substr(0, name.size() - 4) : name;
        SH_CHECK(used.contains(name) || used.contains(without_tip));
    }
}

SH_TEST(the_pages_have_names_for_the_console) {
    const std::string source = read("src/app/screens/debug_menu.cpp");
    for (const std::string_view page : blasto::app::DebugMenu::page_names())
        SH_CHECK(source.find("page == \"" + std::string(page) + "\"") != std::string::npos);
}
