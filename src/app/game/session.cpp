#include "app/game/session.h"

#include "app/game/trace.h"
#include "engine/log/sh_log.h"
#include "engine/mods/json_merge.h"
#include "engine/mods/registry.h"
#include "formats/common/json.h"
#include "game/level/level_system.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <set>

namespace blasto::app {

namespace {

constexpr s32 kGalleryLevel = 3;  // BABES
constexpr const char* kLevelList = "convert/levels.json";

char upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

// Patches of mods are merged into it: each can add a level.
std::optional<std::string> merged_level_list(const sh::vfs::Vfs& files) {
    using sh::json::Value;
    const auto parsed = [](const std::string& text, const std::string& where) -> std::optional<Value> {
        auto value = sh::json::parse(text);
        if (value && value.value().is_object()) return std::move(value.value());
        SH_LOG_ERROR(FS, "%s: %s", where.c_str(), value ? "not an object" : value.error().c_str());
        return std::nullopt;
    };
    const std::string path = kLevelList;
    const auto patches = sh::mods::registry().find_all(path);
    const auto own = files.read_all(path);  // of the import, then what the layer of the mods would give
    if (patches.empty() || own.size() < 2) return files.read_text(path);
    auto base = parsed({own.front().begin(), own.front().end()}, path);
    if (!base) return std::nullopt;
    sh::mods::MergeRules rules;
    rules.array_keys = {{"levels", "name"}, {"links", "number"}};
    for (const std::filesystem::path& file : patches) {
        std::ifstream in(file, std::ios::binary);
        const auto patch = parsed({std::istreambuf_iterator<char>(in), {}}, file.string());
        if (!patch) continue;
        sh::mods::MergeStats stats;
        std::vector<std::string> warnings;
        Value merged = *base;
        sh::mods::merge_patch(merged, *patch, rules, stats, warnings);
        for (const std::string& warning : warnings) SH_LOG_WARN(FS, "%s: %s", file.string().c_str(), warning.c_str());
        // One bad list must not take away the levels of all others.
        if (const auto list = open::read_level_list(sh::json::write(merged)); !list) {
            SH_LOG_ERROR(FS, "%s is left out: %s", file.string().c_str(), list.error().c_str());
            continue;
        }
        base = std::move(merged);
    }
    return sh::json::write(*base);
}

}  // namespace

std::optional<s32> find_level(const LevelTable& levels, std::string_view name) {
    s32 number = 0;
    const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
    const bool is_number = error == std::errc() && end == name.data() + name.size();
    const auto it = std::ranges::find_if(levels.levels(), [&](const open::LevelEntry& level) {
        if (is_number) return level.number == number;
        return std::ranges::equal(level.name, name, {}, upper, upper);
    });
    return it == levels.levels().end() ? std::nullopt : std::optional(it->number);
}

DataSource data_source(const sh::vfs::Vfs& files) {
    DataSource source;
    source.read = [&files](const std::string& path) {
        if (path == kLevelList) return merged_level_list(files);
        auto text = files.read_text(path);
        return text ? text : files.read_text("convert/" + path);
    };
    source.list = [&files](const std::string& directory) {
        std::set<std::string> names;
        for (const std::string& root : {directory, "convert/" + directory})
            for (std::string& name : files.list(root)) names.insert(std::move(name));
        return std::vector<std::string>(names.begin(), names.end());
    };
    source.from_mod = [&files](const std::string& path) {
        const sh::vfs::Layer* layer = files.find(path);
        return layer != nullptr && layer->name() == kModsLayer;
    };
    return source;
}

Session::Session(const sh::vfs::Vfs& files, s32 level, s32 start) : Session(data_source(files), level, start) {}

Session::Session(DataSource data, s32 level, s32 start) : world_(std::make_unique<World>(std::move(data))) {
    levels(*world_).begin_level(level, start);
}

void Session::tick(std::span<const PlayerInput> inputs) {
    TickInput in;
    std::ranges::copy(inputs.first(std::min(inputs.size(), in.players.size())), in.players.begin());
    // A stored game may have more or fewer of them. The gallery is for one.
    if (world_->game().level_id != kGalleryLevel) {
        for (std::size_t slot = 1; slot < in.players.size(); ++slot) {
            const bool there = world_->player(static_cast<int>(slot)).connected != 0, wanted = slot < inputs.size();
            if (wanted && !there) in.join = static_cast<u8>(in.join | 1 << slot);
            if (!wanted && there) in.leave = static_cast<u8>(in.leave | 1 << slot);
        }
    }
    world_->tick(in);
    ++ticks_;
}

TestRun::~TestRun() {
    if (trace_ && trace_ != stdout) std::fclose(trace_);
}

sh::Result<void> TestRun::open(const LaunchOptions& options) {
    using R = sh::Result<void>;
    options_ = options;
    active_ = !options.input.empty() || !options.trace.empty() || !options.shot_dir.empty() || options.ticks > 0;
    std::vector<std::filesystem::path> inputs = options.other_inputs;
    if (!options.input.empty()) inputs.insert(inputs.begin(), options.input);
    for (const std::filesystem::path& path : inputs) {
        std::ifstream file(path, std::ios::binary);
        if (!file) return R::fail("cannot read " + path.string());
        auto script = InputScript::parse(std::string(std::istreambuf_iterator<char>(file), {}));
        if (!script) return R::fail(script.error());
        scripts_.push_back(std::move(script.value()));
    }
    if (options.trace == "-") {
        trace_ = stdout;
    } else if (!options.trace.empty()) {
        trace_ = std::fopen(options.trace.string().c_str(), "wb");
        if (!trace_) return R::fail("cannot write " + options.trace.string());
    }
    if (!options.shot_dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(options.shot_dir, ec);
        if (ec) return R::fail("cannot make " + options.shot_dir.string() + ": " + ec.message());
    }
    return R::ok();
}

std::optional<PlayerInput> TestRun::input(s32 tick, int player) const {
    if (scripts_.empty()) return std::nullopt;
    const std::size_t index = static_cast<std::size_t>(player);
    return index < scripts_.size() ? scripts_[index].at(tick) : PlayerInput{};
}

void TestRun::after_tick(World& world, s32 tick) {
    if (trace_) std::fprintf(trace_, "%s\n", trace_line(world, tick, options_.trace_full).c_str());
}

std::filesystem::path TestRun::shot(s32 tick) {
    if (options_.shot_dir.empty() || tick == last_shot_ || tick == 0) return {};
    const bool wanted = tick == options_.shot_at || (options_.shot_every > 0 && tick % options_.shot_every == 0);
    if (!wanted) return {};
    last_shot_ = tick;
    char name[32];
    std::snprintf(name, sizeof name, "%05d.png", tick);
    return options_.shot_dir / name;
}

}  // namespace blasto::app
