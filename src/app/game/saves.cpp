#include "app/game/saves.h"

#include "app/game/session.h"
#include "engine/log/sh_log.h"
#include "i18n/mini_json.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace blasto::app {

namespace fs = std::filesystem;
namespace json = sh::i18n::json;

namespace {

constexpr std::string_view kMagic = "BLASTO SAVE 1\n";
constexpr std::string_view kExtension = ".save";
constexpr std::size_t kMaxHeader = 64 * 1024;

std::string now_text() {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    char text[32];
    std::strftime(text, sizeof text, "%Y-%m-%d %H:%M", std::localtime(&now));
    return text;
}

// Tells a file that something damaged from a good one: a world made of damaged numbers could do anything.
u32 checksum(const std::vector<u8>& state) {
    u32 sum = 0x811C9DC5u;
    for (const u8 byte : state) sum = (sum ^ byte) * 0x01000193u;
    return sum;
}

// Reads the magic and the header line; the stream stands at the state then.
sh::Result<SaveInfo> read_header(std::ifstream& in, const fs::path& file) {
    using R = sh::Result<SaveInfo>;
    std::string magic(kMagic.size(), '\0');
    if (!in.read(magic.data(), static_cast<std::streamsize>(magic.size())) || magic != kMagic)
        return R::fail(file.filename().string() + " is not a saved game");
    std::string line;
    for (char c; line.size() < kMaxHeader && in.get(c) && c != '\n';) line += c;
    const auto parsed = json::parse(line);
    if (!parsed) return R::fail(file.filename().string() + " is damaged: " + parsed.error());
    const auto number = [&](const char* key) {
        const json::Value* v = parsed.value().find(key);
        return v ? static_cast<s32>(v->integer) : 0;
    };
    const auto text = [&](const char* key) {
        const json::Value* v = parsed.value().find(key);
        return v ? v->string : std::string{};
    };
    SaveInfo info;
    info.file = file;
    info.level_name = text("level");
    info.place = text("place");
    info.lives = number("lives");
    info.continues = number("continues");
    info.health = number("health");
    info.babes_saved = number("babes_saved");
    info.play_seconds = number("play_seconds");
    info.automatic = number("automatic") != 0;
    info.date = text("date");
    if (const json::Value* v = parsed.value().find("checksum")) info.checksum = static_cast<u32>(v->integer);
    return R::ok(std::move(info));
}

}  // namespace

std::string_view place_name(std::string_view level) {
    constexpr std::array<std::array<std::string_view, 2>, 13> kPlaces = {{{"SPORT1", "SPACE PORT 1"},
                                                                          {"SPORT2", "SPACE PORT 2"},
                                                                          {"SPORT3", "SPACE PORT 3"},
                                                                          {"DESERT1", "URANIAN DUNES"},
                                                                          {"DESRTANT", "URANIAN CAVES"},
                                                                          {"DESRTSWM", "URANIAN DEPTHS"},
                                                                          {"CITY1", "ALIENVILLE"},
                                                                          {"SPIRE1", "SPIRE MAZE"},
                                                                          {"FORT1", "BOSC'S FORTRESS"},
                                                                          {"FORT7", "ALIEN RUINS 1"},
                                                                          {"CITY3", "ALIEN SEWERS"},
                                                                          {"FORT8", "ALIEN RUINS 2"},
                                                                          {"FORT5", "BOSC'S THRONE"}}};
    for (const auto& [name, place] : kPlaces)
        if (name == level) return place;
    return level;
}

std::vector<SaveInfo> Saves::list() const {
    std::vector<SaveInfo> saves;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(directory_, ec)) {
        if (entry.path().extension() != kExtension) continue;
        if (auto info = read_info(entry.path())) saves.push_back(std::move(info.value()));
    }
    std::sort(saves.begin(), saves.end(), [](const SaveInfo& a, const SaveInfo& b) {
        if (a.automatic != b.automatic) return a.automatic;
        return a.date != b.date ? a.date > b.date : a.file > b.file;
    });
    return saves;
}

fs::path Saves::slot_file(int number) const {
    char name[16];
    std::snprintf(name, sizeof name, "%04d", number);
    return directory_ / (name + std::string(kExtension));
}

std::vector<SaveSlot> Saves::slots(bool to_save) const {
    std::vector<SaveSlot> automatic, numbered, others;
    for (int n = 1; n <= kSlots; ++n) numbered.push_back({.number = n, .file = slot_file(n)});
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(directory_, ec)) {
        if (entry.path().extension() != kExtension) continue;
        SaveSlot slot{.file = entry.path()};
        if (auto info = read_info(entry.path())) slot.info = std::move(info.value());
        else slot.damaged = true;
        const std::string name = entry.path().stem().string();
        const bool number = name.size() == 4 && std::ranges::all_of(name, [](char c) { return c >= '0' && c <= '9'; });
        if (number) slot.number = std::stoi(name);
        if (slot.number >= 1 && slot.number <= kSlots) numbered[static_cast<std::size_t>(slot.number - 1)] = std::move(slot);
        else if (slot.number > 0) numbered.push_back(std::move(slot));
        else if (name == "auto" || name == "left") automatic.push_back(std::move(slot));
        else others.push_back(std::move(slot));
    }
    std::ranges::sort(numbered, {}, &SaveSlot::number);
    std::ranges::sort(automatic, {}, &SaveSlot::file);
    std::ranges::sort(others, {}, &SaveSlot::file);
    std::vector<SaveSlot> slots;
    if (!to_save) slots = std::move(automatic);
    slots.insert(slots.end(), numbered.begin(), numbered.end());
    if (!to_save) slots.insert(slots.end(), others.begin(), others.end());
    return slots;
}

fs::path Saves::picture_file(const fs::path& save) { return fs::path(save).replace_extension(".png"); }

void Saves::write_picture(const fs::path& save, const std::vector<u8>& png) {
    std::ofstream out(picture_file(save), std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    if (!out.flush()) SH_LOG_WARN(SAVE, "cannot write the picture of %s", save.filename().string().c_str());
}

sh::Result<fs::path> Saves::write(const World& world, bool automatic, const fs::path& given) const {
    using R = sh::Result<fs::path>;
    std::error_code ec;
    fs::create_directories(directory_, ec);
    fs::path file = given;
    if (automatic && file.empty()) file = directory_ / ("auto" + std::string(kExtension));
    for (int n = 1; file.empty() && n < 10000; ++n) {
        if (const fs::path free = slot_file(n); !fs::exists(free)) file = free;
    }
    const GameState& game = world.game();
    const PlayerState& player = world.player(0);
    const Actor* actor = world.actor(player.actor);
    const auto babes = std::count_if(std::begin(game.babe_states), std::end(game.babe_states), [](u8 s) { return s != 0; });
    std::string header = "{\"level\":" + json::quote(world.level_table().name(game.level_id));
    if (const open::LevelEntry* level = world.level_table().find(game.level_id);
        level != nullptr && !level->title.empty() && place_name(level->name) == level->name) {
        header += ",\"place\":" + json::quote(level->title.front());
    }
    const auto add = [&](const char* key, long long value) {
        header += std::string(",\"") + key + "\":" + std::to_string(value);
    };
    add("lives", player.lives);
    add("continues", game.continues);
    add("health", actor ? actor->health : 0);
    add("babes_saved", babes);
    add("play_seconds", game.game_time / 30);
    add("automatic", automatic ? 1 : 0);
    const std::vector<u8> state = world.save_state();
    add("checksum", static_cast<long long>(checksum(state)));
    header += ",\"date\":" + json::quote(now_text()) + "}\n";

    const fs::path part = file.string() + ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << kMagic << header;
        out.write(reinterpret_cast<const char*>(state.data()), static_cast<std::streamsize>(state.size()));
        out.flush();
        if (!out) {
            out.close();
            fs::remove(part, ec);
            return R::fail("cannot write " + file.string());
        }
    }
    fs::rename(part, file, ec);
    if (ec) return R::fail("cannot write " + file.string() + ": " + ec.message());
    fs::remove(picture_file(file), ec);  // of what was there before
    SH_LOG_INFO(SAVE, "saved in %s", file.filename().string().c_str());
    return R::ok(std::move(file));
}

sh::Result<SaveInfo> Saves::read_info(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return sh::Result<SaveInfo>::fail("cannot read " + file.string());
    return read_header(in, file);
}

sh::Result<std::vector<u8>> Saves::read_state(const fs::path& file) {
    using R = sh::Result<std::vector<u8>>;
    std::ifstream in(file, std::ios::binary);
    if (!in) return R::fail("cannot read " + file.string());
    const auto header = read_header(in, file);
    if (!header) return R::fail(header.error());
    std::vector<u8> state(std::istreambuf_iterator<char>(in), {});
    if (header.value().checksum && *header.value().checksum != checksum(state))
        return R::fail(file.filename().string() + " is damaged");
    return R::ok(std::move(state));
}

sh::Result<void> Saves::remove(const fs::path& file) {
    std::error_code ec;
    if (fs::remove(file, ec)) {
        fs::remove(picture_file(file), ec);
        SH_LOG_INFO(SAVE, "%s is deleted", file.filename().string().c_str());
        return sh::Result<void>::ok();
    }
    return sh::Result<void>::fail("cannot remove " + file.string());
}

}  // namespace blasto::app
