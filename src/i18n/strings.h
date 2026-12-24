// The program's texts by key, for the player's language.
//
//   Strings::merge(strings.base(), english_json);        for every layer of text/en.json, the lowest first
//   Strings::merge(strings.language(), russian_json);
//   strings("menu.options")                       the language's text, else the base one, else the key itself
//   strings.format("hud.lives", {"3"})            "{0}" is replaced by the first value
//
// A file is one flat JSON object {"key": "text"}.
#pragma once

#include "formats/common/status.h"

#include <initializer_list>
#include <map>
#include <string>
#include <string_view>

namespace sh::i18n {

class Strings {
public:
    using Table = std::map<std::string, std::string, std::less<>>;
    static Result<void> merge(Table& table, std::string_view json);

    Table& base() { return base_; }
    Table& language() { return language_; }
    std::string_view operator()(std::string_view key) const;
    std::string format(std::string_view key, std::initializer_list<std::string_view> values) const;
    bool has(std::string_view key) const { return language_.contains(key) || base_.contains(key); }

private:
    Table base_, language_;
};

}  // namespace sh::i18n
