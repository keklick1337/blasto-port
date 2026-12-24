#include "runner.h"

#include "app/game/input_script.h"
#include "app/game/trace.h"
#include "game/effects/effects.h"
#include "game/hud/menus.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"
#include "game/state/fields.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>

namespace lockstep {
namespace fs = std::filesystem;
using namespace blasto;

namespace {

std::optional<std::string> read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file || fs::is_directory(path)) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(file), {});
}

DataSource files_of(const fs::path& gamedata) {
    DataSource source;
    source.read = [gamedata](const std::string& path) {
        auto text = read(path.starts_with("scripts/") ? fs::path(BL_GAMEDATA) / path : gamedata / path);
        return text ? text : read(gamedata / "convert" / path);
    };
    source.list = [gamedata](const std::string& directory) {
        std::set<std::string> names;
        for (const fs::path& root : {gamedata / directory, BL_GAMEDATA / fs::path(directory), gamedata / "convert" / directory}) {
            std::error_code error;
            for (const auto& entry : fs::directory_iterator(root, error))
                names.insert(entry.path().filename().string());
        }
        return std::vector<std::string>(names.begin(), names.end());
    };
    return source;
}

// Lines "tick set WHAT.FIELD VALUE", WHAT = player, game or body, done before the tick after `tick`.
class Pokes {
public:
    std::string parse(const std::string& text) {
        std::istringstream lines(text);
        for (std::string line; std::getline(lines, line);) {
            std::istringstream words(line);
            Poke poke;
            std::string verb, where;
            if (!(words >> poke.tick >> verb >> where >> poke.value) || verb != "set")
                return "cannot read poke: " + line;
            const std::size_t dot = where.find('.');
            poke.what = where.substr(0, dot);
            poke.field = dot == std::string::npos ? "" : where.substr(dot + 1);
            pokes_.push_back(poke);
        }
        return "";
    }
    std::string apply(World& world, int tick) {
        for (; next_ < pokes_.size() && pokes_[next_].tick <= tick; ++next_) {
            const Poke& poke = pokes_[next_];
            if (!apply(world, poke)) return "cannot set " + poke.what + "." + poke.field;
        }
        return "";
    }

private:
    struct Poke {
        int tick = 0;
        std::string what, field;
        s32 value = 0;
    };

    static bool apply(World& world, const Poke& poke) {
        PlayerState& player = world.player(0);
        if (poke.what == "body") {
            s32* field = world.system<PlayerSystem>().body(0).find(poke.field);
            if (field != nullptr) *field = poke.value;
            return field != nullptr;
        }
        void* record = &world.game();
        StructId type = StructId::GameState;
        if (poke.what != "game") {
            record = world.actor(player.actor);
            type = StructId::Actor;
        } else if (find_field(type, poke.field) == nullptr) {
            record = &player;
            type = StructId::PlayerState;
        }
        const FieldInfo* field = find_field(type, poke.field);
        if (field == nullptr || record == nullptr) return false;
        write_field(record, *field, poke.value);
        return true;
    }

    std::vector<Poke> pokes_;
    std::size_t next_ = 0;
};

}  // namespace

std::string play(const Run& run, const std::function<bool(World&, int, const std::string&)>& line) {
    std::optional<app::InputScript> input;
    if (!run.input.empty()) {
        const auto text = read(run.input);
        if (!text) return "cannot read " + run.input.string();
        auto script = app::InputScript::parse(*text);
        if (!script) return script.error();
        input = std::move(script.value());
    }
    World world(files_of(run.gamedata));
    LevelSystem& system = levels(world);
    LoadPlan plan;
    if (!run.plan.empty()) {
        const auto text = read(run.plan);
        if (!text) return "cannot read " + run.plan.string();
        auto parsed = LoadPlan::parse(*text);
        if (!parsed) return parsed.error();
        plan = std::move(parsed.value());
        system.follow(plan);
    }
    Pokes pokes;
    if (!run.pokes.empty()) {
        const auto text = read(run.pokes);
        if (!text) return "cannot read " + run.pokes.string();
        if (const std::string wrong = pokes.parse(*text); !wrong.empty()) return wrong;
    }
    const s32 level = level_id_from_name(run.level);
    if (level < 0) return "no level " + run.level;
    system.begin_level(level);
    constexpr u32 kCross = 0x40, kUp = 0x1000, kDown = 0x4000;
    u32 before = 0;
    bool on_continue = true;
    for (int tick = 1; tick <= run.ticks; ++tick) {
        if (const std::string wrong = pokes.apply(world, tick - 1); !wrong.empty()) return wrong;
        if (plan.waits(tick)) continue;
        TickInput in;
        if (input) in.players[0] = input->at(tick - 1);
        // Who shows the menus asks for this. The original has a cursor on two lines there; the second leads to its
        // options, which are not played after it.
        const bool asked = world.system<Menus>().page() == Menus::Page::Continue;
        if (!asked) on_continue = true;
        if (asked || world.player(0).lives < 0) {  // or it comes in this tick
            const u32 pressed = in.players[0].buttons & ~before;
            on_continue ^= (pressed & kUp) != 0;
            on_continue ^= (pressed & kDown) != 0;
            if ((pressed & kCross) != 0) {
                if (!asked || !on_continue) return "";
                in.players[0].request = MenuRequest::Continue;
            }
        }
        before = in.players[0].buttons;
        world.system<SoundSystem>().open_speech(!plan.mute(tick));
        world.system<Menus>().hold_map(plan.late(tick), plan.map_stays(tick));
        world.scripts().mutable_library().hold(plan.unread(tick));
        world.system<Effects>().without_textures(plan.bare(tick));
        world.tick(in);
        if (!line(world, tick, app::trace_line(world, tick, run.full))) break;
    }
    return "";
}

}  // namespace lockstep
