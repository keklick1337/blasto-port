#include "i18n/strings.h"

#include "i18n/mini_json.h"

namespace sh::i18n {

Result<void> Strings::merge(Table& table, std::string_view text) {
    const auto parsed = json::parse(text);
    if (!parsed) return Result<void>::fail(parsed.error());
    const json::Value& root = parsed.value();
    if (root.kind != json::Value::Kind::Object) return Result<void>::fail("not a JSON object");
    for (std::size_t i = 0; i < root.keys.size(); ++i) {
        if (root.items[i].kind != json::Value::Kind::String) return Result<void>::fail(root.keys[i] + ": not a text");
        table[root.keys[i]] = root.items[i].string;
    }
    return Result<void>::ok();
}

std::string_view Strings::operator()(std::string_view key) const {
    if (const auto it = language_.find(key); it != language_.end()) return it->second;
    if (const auto it = base_.find(key); it != base_.end()) return it->second;
    return key;
}

std::string Strings::format(std::string_view key, std::initializer_list<std::string_view> values) const {
    const std::string_view text = (*this)(key);
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '{' && i + 2 < text.size() && text[i + 2] == '}' && text[i + 1] >= '0' && text[i + 1] <= '9') {
            const auto n = static_cast<std::size_t>(text[i + 1] - '0');
            if (n < values.size()) out += *(values.begin() + n);
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

}  // namespace sh::i18n
