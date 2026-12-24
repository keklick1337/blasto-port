// The settings of the program: typed variables registered by the modules that read them, kept in config.cfg.
//
//   auto& msaa = config.add_int("msaa", 4, 0, 8, "Samples of the 3D picture: 0, 2, 4 or 8.");
//   config.load("config.cfg");        // values of the file, clamped; unknown keys are kept as they are
//   if (msaa.get() > 0) ...
//   config.set("msaa", "8");          // from the console or a menu
//   config.save();                    // only lines of changed values are rewritten; comments stay
//
// The file is `key = value` lines; `#` starts a comment. Main thread only.
#pragma once

#include "formats/common/status.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sh::config {

class Config;

class Variable {
public:
    virtual ~Variable() = default;
    const std::string& name() const { return name_; }
    const std::string& help() const { return help_; }
    // As written in the file.
    virtual std::string text() const = 0;
    virtual std::string default_text() const = 0;
    virtual std::string range_text() const { return {}; }           // "0..8", "a | b"; "" = anything
    virtual std::vector<std::string> choices() const { return {}; }  // for completion and menus
    // A value outside the range is clamped; an unreadable one is refused and nothing changes.
    virtual Result<void> parse(std::string_view text) = 0;
    void reset() { (void)parse(default_text()); }

protected:
    void changed();

private:
    friend class Config;
    std::string name_, help_;
    Config* owner_ = nullptr;
    std::vector<std::function<void()>> listeners_;
    bool dirty_ = false;
};

class BoolVar final : public Variable {
public:
    bool get() const { return value_; }
    void set(bool v);
    std::string text() const override { return value_ ? "1" : "0"; }
    std::string default_text() const override { return default_ ? "1" : "0"; }
    std::vector<std::string> choices() const override { return {"0", "1"}; }
    Result<void> parse(std::string_view text) override;

private:
    friend class Config;
    bool value_ = false, default_ = false;
};

class IntVar final : public Variable {
public:
    int get() const { return value_; }
    void set(int v);
    int minimum() const { return min_; }
    int maximum() const { return max_; }
    std::string text() const override { return std::to_string(value_); }
    std::string default_text() const override { return std::to_string(default_); }
    std::string range_text() const override { return std::to_string(min_) + ".." + std::to_string(max_); }
    Result<void> parse(std::string_view text) override;

private:
    friend class Config;
    int value_ = 0, default_ = 0, min_ = 0, max_ = 0;
};

class FloatVar final : public Variable {
public:
    float get() const { return value_; }
    void set(float v);
    float minimum() const { return min_; }
    float maximum() const { return max_; }
    std::string text() const override;
    std::string default_text() const override;
    std::string range_text() const override;
    Result<void> parse(std::string_view text) override;

private:
    friend class Config;
    float value_ = 0, default_ = 0, min_ = 0, max_ = 0;
};

class StringVar final : public Variable {
public:
    const std::string& get() const { return value_; }
    void set(std::string_view v) { (void)parse(v); }
    std::string text() const override { return value_; }
    std::string default_text() const override { return default_; }
    std::string range_text() const override;
    std::vector<std::string> choices() const override { return choices_; }
    Result<void> parse(std::string_view text) override;

private:
    friend class Config;
    std::string value_, default_;
    std::vector<std::string> choices_;  // empty: any text
};

class Config {
public:
    Config() = default;
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;

    // Registering a name twice returns the first variable (its type must be the same). A value the file already gave for
    // the name is taken over, so modules may register after load().
    BoolVar& add_bool(std::string name, bool value, std::string help);
    IntVar& add_int(std::string name, int value, int minimum, int maximum, std::string help);
    FloatVar& add_float(std::string name, float value, float minimum, float maximum, std::string help);
    StringVar& add_string(std::string name, std::string value, std::string help, std::vector<std::string> choices = {});

    Variable* find(std::string_view name);
    std::vector<Variable*> variables();  // sorted by name
    Result<void> set(std::string_view name, std::string_view value);
    // Called after every change of the variable (set, console, reload).
    void on_change(Variable& variable, std::function<void()> listener);
    // Called after a change of any variable, those included that are added later.
    void on_any_change(std::function<void()> listener) { any_ = std::move(listener); }
    // Told of an unreadable value of the file whose variable was added after load().
    void on_late_warning(std::function<void(const std::string&)> listener) { late_warning_ = std::move(listener); }

    // Unreadable values are reported in `warnings` and leave the default. A missing file is not an error: save() makes it.
    Result<void> load(const std::filesystem::path& file, std::vector<std::string>* warnings = nullptr);
    // Reads values without a file (tests, defaults from an asset).
    void load_text(std::string_view text, std::vector<std::string>* warnings = nullptr);
    Result<void> save();
    // The whole file as save() writes it.
    std::string file_text() const;
    bool dirty() const;
    const std::filesystem::path& file() const { return file_; }

private:
    template <class T>
    T& add(std::string name, std::string help, T fresh);

    std::map<std::string, std::unique_ptr<Variable>, std::less<>> variables_;
    std::vector<std::string> lines_;                       // of the file, as read
    std::map<std::string, std::string, std::less<>> raw_;  // values of the file by key
    std::filesystem::path file_;
    std::function<void()> any_;
    std::function<void(const std::string&)> late_warning_;
    friend class Variable;
};

}  // namespace sh::config
