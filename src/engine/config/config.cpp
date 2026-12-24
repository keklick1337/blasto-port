#include "engine/config/config.h"

#include "formats/common/real_number.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>
#include <type_traits>

namespace sh::config {

namespace {

std::string_view trim(std::string_view s) {
    constexpr std::string_view kSpace = " \t\r\n";
    const std::size_t from = s.find_first_not_of(kSpace);
    if (from == std::string_view::npos) return {};
    return s.substr(from, s.find_last_not_of(kSpace) - from + 1);
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

template <class T>
bool number(std::string_view s, T& out) {
    if (!s.empty() && s.front() == '+') s.remove_prefix(1);
    if constexpr (std::is_floating_point_v<T>) {
        T value = std::numeric_limits<T>::quiet_NaN();  // stays when the number is too large
        if (!parse_real(s, value) || std::isnan(value)) return false;
        out = value;
        return true;
    } else {
        const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
        return r.ec == std::errc() && r.ptr == s.data() + s.size() && !s.empty();
    }
}

std::string float_text(float v) {
    char buffer[32];
    const auto r = std::to_chars(buffer, buffer + sizeof buffer, v);
    return {buffer, r.ptr};
}

// The key and the value of a line; false for a comment, an empty line or one without '='.
bool split(std::string_view line, std::string_view& key, std::string_view& value) {
    const std::string_view t = trim(line);
    if (t.empty() || t.front() == '#') return false;
    const std::size_t eq = t.find('=');
    if (eq == std::string_view::npos) return false;
    key = trim(t.substr(0, eq));
    value = t.substr(eq + 1);
    // " #" starts a comment behind a value.
    if (const std::size_t hash = value.find(" #"); hash != std::string_view::npos) value = value.substr(0, hash);
    value = trim(value);
    return !key.empty();
}

}  // namespace

void Variable::changed() {
    dirty_ = true;
    for (const auto& l : listeners_) l();
    if (owner_ && owner_->any_) owner_->any_();
}

void BoolVar::set(bool v) {
    if (v == value_) return;
    value_ = v;
    changed();
}
Result<void> BoolVar::parse(std::string_view text) {
    const std::string t = lower(trim(text));
    if (t == "1" || t == "on" || t == "true" || t == "yes") return set(true), Result<void>::ok();
    if (t == "0" || t == "off" || t == "false" || t == "no") return set(false), Result<void>::ok();
    return Result<void>::fail("'" + std::string(text) + "' is not 0 or 1");
}

void IntVar::set(int v) {
    v = std::clamp(v, min_, max_);
    if (v == value_) return;
    value_ = v;
    changed();
}
Result<void> IntVar::parse(std::string_view text) {
    long long v = 0;
    if (!number(trim(text), v)) return Result<void>::fail("'" + std::string(text) + "' is not a whole number");
    set(static_cast<int>(std::clamp<long long>(v, min_, max_)));
    return Result<void>::ok();
}

void FloatVar::set(float v) {
    if (!std::isfinite(v)) return;
    v = std::clamp(v, min_, max_);
    if (v == value_) return;
    value_ = v;
    changed();
}
Result<void> FloatVar::parse(std::string_view text) {
    float v = 0;
    if (!number(trim(text), v) || !std::isfinite(v)) return Result<void>::fail("'" + std::string(text) + "' is not a number");
    set(v);
    return Result<void>::ok();
}
std::string FloatVar::text() const { return float_text(value_); }
std::string FloatVar::default_text() const { return float_text(default_); }
std::string FloatVar::range_text() const { return float_text(min_) + ".." + float_text(max_); }

std::string StringVar::range_text() const {
    std::string out;
    for (const std::string& c : choices_) out += (out.empty() ? "" : " | ") + c;
    return out;
}
Result<void> StringVar::parse(std::string_view text) {
    std::string v(trim(text));
    if (v.find_first_of("\r\n") != std::string::npos) return Result<void>::fail("a value is one line");
    if (!choices_.empty()) {
        const auto it = std::find_if(choices_.begin(), choices_.end(), [&](const std::string& c) { return lower(c) == lower(v); });
        if (it == choices_.end()) return Result<void>::fail("'" + v + "' is not one of " + range_text());
        v = *it;
    }
    if (v == value_) return Result<void>::ok();
    value_ = std::move(v);
    changed();
    return Result<void>::ok();
}

template <class T>
T& Config::add(std::string name, std::string help, T fresh) {
    if (const auto it = variables_.find(name); it != variables_.end()) {
        if (auto* same = dynamic_cast<T*>(it->second.get())) return *same;
        std::fprintf(stderr, "config: '%s' registered with two types\n", name.c_str());
        std::abort();
    }
    fresh.name_ = name;
    fresh.help_ = std::move(help);
    fresh.owner_ = this;
    auto made = std::make_unique<T>(std::move(fresh));
    T& out = *made;
    variables_.emplace(name, std::move(made));
    if (const auto raw = raw_.find(name); raw != raw_.end()) {
        if (const auto r = out.parse(raw->second); !r && late_warning_) late_warning_(name + ": " + r.error());
        out.dirty_ = false;
    }
    return out;
}

BoolVar& Config::add_bool(std::string name, bool value, std::string help) {
    BoolVar v;
    v.value_ = v.default_ = value;
    return add(std::move(name), std::move(help), std::move(v));
}
IntVar& Config::add_int(std::string name, int value, int minimum, int maximum, std::string help) {
    IntVar v;
    v.value_ = v.default_ = value;
    v.min_ = minimum;
    v.max_ = maximum;
    return add(std::move(name), std::move(help), std::move(v));
}
FloatVar& Config::add_float(std::string name, float value, float minimum, float maximum, std::string help) {
    FloatVar v;
    v.value_ = v.default_ = value;
    v.min_ = minimum;
    v.max_ = maximum;
    return add(std::move(name), std::move(help), std::move(v));
}
StringVar& Config::add_string(std::string name, std::string value, std::string help, std::vector<std::string> choices) {
    StringVar v;
    v.value_ = v.default_ = std::move(value);
    v.choices_ = std::move(choices);
    return add(std::move(name), std::move(help), std::move(v));
}

Variable* Config::find(std::string_view name) {
    const auto it = variables_.find(name);
    return it == variables_.end() ? nullptr : it->second.get();
}

std::vector<Variable*> Config::variables() {
    std::vector<Variable*> out;
    for (auto& [name, v] : variables_) out.push_back(v.get());
    return out;
}

Result<void> Config::set(std::string_view name, std::string_view value) {
    Variable* v = find(name);
    if (!v) return Result<void>::fail("no setting '" + std::string(name) + "'");
    return v->parse(value);
}

void Config::on_change(Variable& variable, std::function<void()> listener) {
    variable.listeners_.push_back(std::move(listener));
}

void Config::load_text(std::string_view text, std::vector<std::string>* warnings) {
    lines_.clear();
    raw_.clear();
    for (std::size_t from = 0; from < text.size();) {
        const std::size_t end = std::min(text.find('\n', from), text.size());
        std::string_view line = text.substr(from, end - from);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (lines_.empty() && line.starts_with("\xEF\xBB\xBF")) line.remove_prefix(3);
        lines_.emplace_back(line);
        std::string_view key, value;
        if (split(line, key, value)) raw_[std::string(key)] = value;
        from = end + 1;
    }
    for (auto& [key, value] : raw_) {
        Variable* v = find(key);
        if (!v) continue;
        if (const auto r = v->parse(value); !r && warnings) warnings->push_back(key + ": " + r.error());
        v->dirty_ = false;
    }
}

Result<void> Config::load(const std::filesystem::path& file, std::vector<std::string>* warnings) {
    file_ = file;
    if (std::error_code ec; std::filesystem::is_directory(file, ec))
        return Result<void>::fail(file.string() + " is a folder: the settings cannot be kept");
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        std::error_code ec;
        if (!std::filesystem::exists(file, ec)) return Result<void>::ok();
        return Result<void>::fail("cannot read " + file.string());
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    load_text(text, warnings);
    return Result<void>::ok();
}

std::string Config::file_text() const {
    std::string out;
    std::map<std::string, bool, std::less<>> written;
    for (const std::string& line : lines_) {
        std::string_view key, value;
        const auto it = split(line, key, value) ? variables_.find(key) : variables_.end();
        if (it != variables_.end()) {
            written[it->first] = true;
            if (it->second->dirty_) {
                out += it->first + " = " + it->second->text() + "\n";
                continue;
            }
        }
        out += line + "\n";
    }
    // Settings the file does not have yet, with their explanation.
    for (const auto& [name, v] : variables_) {
        if (written.contains(name)) continue;
        const std::string range = v->range_text();
        out += (out.empty() ? "# " : "\n# ") + v->help() + (range.empty() ? "" : " (" + range + ")") + "\n";
        out += name + " = " + v->text() + "\n";
    }
    return out;
}

bool Config::dirty() const {
    return std::any_of(variables_.begin(), variables_.end(), [](const auto& v) { return v.second->dirty_; });
}

Result<void> Config::save() {
    if (file_.empty()) return Result<void>::fail("no config file");
    const std::string text = file_text();
    // Beside the file and renamed over it: a full disk or a crash leaves the old one.
    std::filesystem::path fresh = file_;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << text;
        if (!out.flush()) return Result<void>::fail("cannot write " + fresh.string());
    }
    std::error_code ec;
    std::filesystem::rename(fresh, file_, ec);
    if (ec) return Result<void>::fail("cannot replace " + file_.string() + ": " + ec.message());
    for (auto& [name, v] : variables_) v->dirty_ = false;
    lines_.clear();
    for (std::size_t from = 0; from < text.size();) {
        const std::size_t end = std::min(text.find('\n', from), text.size());
        lines_.push_back(text.substr(from, end - from));
        from = end + 1;
    }
    return Result<void>::ok();
}

}  // namespace sh::config
