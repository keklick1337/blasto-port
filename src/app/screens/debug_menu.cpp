#include "app/screens/debug_menu.h"

#include "app/game/saves.h"
#include "game/level/level_system.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"
#include "game/weapons/weapon_table.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

namespace blasto::app {

using debug::ThingKind;

namespace {

// Ticks that go by behind the menu for something to be seen of what was asked for.
constexpr int kShortly = 2, kTillItIsThere = 12;

constexpr std::array<const char*, 8> kWeaponKeys{"debug.weapon.none",   "debug.weapon.rapid",  "debug.weapon.flame",
                                                 "debug.weapon.seeker", "debug.weapon.aliens", "debug.weapon.ice",
                                                 "debug.weapon.nuke",   "debug.weapon.mega"};
constexpr std::array<s32, 8> kWeapons8{
    0, kWeaponRapid, kWeaponFlame, kWeaponHeatSeeker, kWeaponXenomatic, kWeaponFreezer, kWeaponNuke, kWeaponMegaBlast};

std::string at_text(const Vec3i& pos) {
    return std::to_string(pos.x) + "  " + std::to_string(pos.y) + "  " + std::to_string(pos.z);
}

std::string number(double value, const char* format = "%.4g") {
    char text[32];
    std::snprintf(text, sizeof text, format, value);
    return text;
}

// The value before or after `now` in a row of them.
template <class T, std::size_t N>
T next_of(const std::array<T, N>& values, T now, int way) {
    std::size_t nearest = 0;
    for (std::size_t i = 1; i < N; ++i)
        if (std::abs(static_cast<double>(values[i] - now)) < std::abs(static_cast<double>(values[nearest] - now)))
            nearest = i;
    return values[(nearest + N + static_cast<std::size_t>(way + static_cast<int>(N))) % N];
}

// By itself: music has a list of its own.
bool can_play(auto kind) {
    return static_cast<SoundKind>(kind) != SoundKind::Unused && static_cast<SoundKind>(kind) != SoundKind::Sequence;
}

// "... scripts/a/b.lua:3: message": the message in the list, the place below it.
MenuLine complaint(const std::string& said) {
    constexpr std::string_view kFile = ".lua:", kFolder = "scripts/";
    const std::size_t file = said.find(kFile);
    const std::size_t end = file != std::string::npos ? said.find(": ", file + kFile.size()) : std::string::npos;
    if (end == std::string::npos) return {.label = said};
    std::size_t begin = said.rfind(' ', file) + 1;  // 0 when there is none
    if (said.compare(begin, kFolder.size(), kFolder) == 0) begin += kFolder.size();
    return {.label = said.substr(end + 2), .help = said.substr(begin, end - begin)};
}

std::string upper(std::string text) {
    for (char& c : text)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return text;
}

}  // namespace

std::span<const std::string_view> DebugMenu::page_names() {
    static constexpr std::array<std::string_view, 8> kNames{"player",  "level", "world",  "spawn",
                                                            "picture", "sound", "actors", "scripts"};
    return kNames;
}

// ---- Around the pages -----------------------------------------------------------------------------------------------

void DebugMenu::open(std::string_view page) {
    if (world() == nullptr) return;
    menu_.open([this] { return main_page(); });
    const auto show = [&](MenuPage (DebugMenu::*make)()) { menu_.enter([this, make] { return (this->*make)(); }); };
    if (page == "player") show(&DebugMenu::player_page);
    if (page == "level") show(&DebugMenu::level_page);
    if (page == "world") show(&DebugMenu::world_page);
    if (page == "spawn") show(&DebugMenu::spawn_page);
    if (page == "picture") show(&DebugMenu::picture_page);
    if (page == "sound") show(&DebugMenu::sound_page);
    if (page == "actors") show(&DebugMenu::actors_page);
    if (page == "scripts") show(&DebugMenu::scripts_page);
}

void DebugMenu::close() {
    menu_.close();
    ticks_ = 0;
}

void DebugMenu::step(const MenuInput& input) {
    if (!is_open()) return;
    if (world() == nullptr) return close();
    menu_.step(shell_, input);
}

void DebugMenu::draw(view::Scene& scene) {
    if (!is_open() || world() == nullptr) return;
    menu_.rebuild();
    menu_.draw(shell_, scene, 0);
}

bool DebugMenu::lets_tick() {
    if (!is_open() || runs_) return true;
    if (ticks_ == 0) return aids_.asked();  // by the console
    --ticks_;
    return true;
}

void DebugMenu::let_run(int ticks) {
    ticks_ = std::max(ticks_, ticks);
    const ProgramAids& program = shell_.services.aids;
    if (program.paused()) program.step(ticks);
}

std::string DebugMenu::text(std::string_view key) const { return std::string(shell_.services.strings(key)); }
std::string DebugMenu::on_off(bool on) const { return shell_.tr(on ? "ON" : "OFF"); }

std::string DebugMenu::level_label(s32 level) const {
    const std::string name(world()->level_table().name(level));
    const std::string_view place = place_name(name);
    if (place != name) return shell_.tr(place);
    const open::LevelEntry* entry = world()->level_table().find(level);
    return entry != nullptr && !entry->title.empty() ? upper(entry->title.front()) : name;
}

MenuPage DebugMenu::page(std::string_view title) const { return {.title = text(title), .lines = {}, .form = true}; }

MenuLine DebugMenu::line(std::string_view key) const {
    const std::string tip = std::string(key) + ".tip";
    return {.label = text(key), .help = shell_.services.strings.has(tip) ? text(tip) : std::string{}};
}

MenuLine DebugMenu::enter(std::string_view key, std::function<MenuPage()> make) {
    MenuLine entry = line(key);
    entry.choose = [this, make = std::move(make)] { menu_.enter(make); };
    return entry;
}

MenuLine DebugMenu::toggle(std::string_view key, std::function<bool()> get, std::function<void(bool)> set) {
    MenuLine entry = line(key);
    entry.value = [this, get] { return on_off(get()); };
    entry.change = [this, get, set = std::move(set)](int) { set(!get()); };
    return entry;
}

MenuLine DebugMenu::flag(std::string_view key, bool& value) {
    return toggle(
        key, [&value] { return value; },
        [this, &value](bool on) {
            value = on;
            let_run(kShortly);
        });
}

MenuLine DebugMenu::fact(std::string_view key, std::function<std::string()> value) const {
    MenuLine entry = line(key);
    entry.value = std::move(value);
    return entry;
}

void DebugMenu::ask(std::string what, std::function<void(World&)> action) {
    aids_.ask(std::move(what), std::move(action));
    let_run(kShortly);
}

MenuLine DebugMenu::deed(std::string_view key, std::function<void(World&)> what) {
    MenuLine entry = line(key);
    entry.choose = [this, key = std::string(key), what = std::move(what)] {
        ask(key, what);
        menu_.say(text("debug.done"));
    };
    return entry;
}

MenuPage DebugMenu::main_page() {
    MenuPage p = page("debug.title");
    p.lines = {enter("debug.player", [this] { return player_page(); }),
               enter("debug.level", [this] { return level_page(); }),
               enter("debug.world", [this] { return world_page(); }),
               enter("debug.spawn", [this] { return spawn_page(); }),
               enter("debug.picture", [this] { return picture_page(); }),
               enter("debug.sound", [this] { return sound_page(); }),
               enter("debug.actors", [this] { return actors_page(); }),
               enter("debug.scripts", [this] { return scripts_page(); })};
    return p;
}

// ---- The player -----------------------------------------------------------------------------------------------------

MenuPage DebugMenu::player_page() {
    MenuPage p = page("debug.player");
    p.lines.push_back(toggle(
        "debug.god", [this] { return aids_.cheats.god; },
        [this](bool on) {
            if (!on) aids_.release(*world());
            aids_.cheats.god = on;
            let_run(kShortly);
        }));
    p.lines.push_back(flag("debug.endless", aids_.endless));
    p.lines.push_back(flag("debug.unseen", aids_.unseen));
    p.lines.push_back(flag("debug.noclip", aids_.cheats.noclip));
    p.lines.push_back(deed("debug.refill", [](World& w) { debug::refill(w, 0); }));
    MenuLine weapon = enter("debug.weapon", [this] { return weapons_page(); });
    weapon.value = [this] {
        const s16 held = world()->system<Weapons>().player(0).special_weapon;
        for (std::size_t i = 0; i < kWeapons8.size(); ++i)
            if (kWeapons8[i] == held) return text(kWeaponKeys[i]);
        return std::to_string(held);
    };
    p.lines.push_back(std::move(weapon));
    p.lines.push_back(toggle(
        "debug.jetpack", [this] { return debug::has_jetpack(*world(), 0); },
        [this](bool on) {
            ask(on ? "jet pack" : "no jet pack",
                [on](World& w) { on ? debug::give_jetpack(w, 0) : debug::take_jetpack(w, 0); });
            let_run(kTillItIsThere);
        }));
    MenuLine lives = line("debug.lives");
    lives.value = [this] { return std::to_string(world()->player(0).lives); };
    lives.change = [this](int way) {
        ask("lives", [way](World& w) {
            s16& count = w.player(0).lives;
            count = static_cast<s16>(std::clamp(count + way, 0, 99));
        });
    };
    p.lines.push_back(std::move(lives));
    MenuLine continues = line("debug.continues");
    continues.value = [this] { return std::to_string(world()->game().continues); };
    continues.change = [this](int way) {
        ask("continues", [way](World& w) { w.game().continues = std::clamp(w.game().continues + way, 0, 99); });
    };
    p.lines.push_back(std::move(continues));
    p.lines.push_back(deed("debug.checkpoint", [](World& w) { debug::to_checkpoint(w, 0); }));
    MenuLine here = line("debug.to_camera");
    here.choose = [this] {
        const ProgramAids& program = shell_.services.aids;
        if (!program.flying()) return menu_.say(text("debug.to_camera.not"));
        const sh::gfx::Vec3 at = program.fly_pose().position;
        const Vec3i pos{static_cast<s32>(std::lround(at.x)), static_cast<s32>(std::lround(-at.y)),
                        static_cast<s32>(std::lround(-at.z))};
        ask("the player goes to " + at_text(pos), [pos](World& w) { debug::place_player(w, 0, pos); });
        program.fly(false);
        let_run(kTillItIsThere);
        menu_.say(text("debug.done"));
    };
    p.lines.push_back(std::move(here));
    return p;
}

MenuPage DebugMenu::weapons_page() {
    MenuPage p = page("debug.weapon");
    for (std::size_t i = 0; i < kWeapons8.size(); ++i) {
        const s32 weapon = kWeapons8[i];
        MenuLine entry = deed(kWeaponKeys[i], [weapon](World& w) {
            if (weapon == 0)
                debug::drop_weapon(w, 0);
            else
                w.system<Weapons>().give(0, weapon, 0, 0);
        });
        entry.value = [this, weapon]() -> std::string {
            const PlayerWeapons& held = world()->system<Weapons>().player(0);
            if (held.special_weapon != weapon) return "";
            return weapon == 0 ? shell_.tr("ON") : std::to_string(held.ammo);
        };
        p.lines.push_back(std::move(entry));
    }
    MenuLine pistol = line("debug.pistol");
    pistol.value = [this] { return std::to_string(world()->system<Weapons>().player(0).pistol_level + 1); };
    pistol.change = [this](int way) {
        ask("pistol", [way](World& w) {
            s16& level = w.system<Weapons>().player(0).pistol_level;
            level = static_cast<s16>((level + way + 3) % 3);
        });
    };
    p.lines.push_back(std::move(pistol));
    return p;
}

// ---- The level ------------------------------------------------------------------------------------------------------

MenuPage DebugMenu::level_page() {
    MenuPage p = page("debug.level");
    p.note = level_label(world()->game().level_id) + "  (" +
             std::string(world()->level_table().name(world()->game().level_id)) + ")";
    p.lines.push_back(enter("debug.go", [this] { return levels_page(); }));
    MenuLine again = line("debug.again");
    again.choose = [this] {
        if (!doors_.may_leave()) return menu_.say(text("debug.go.not"));
        go(world()->game().level_id);
    };
    p.lines.push_back(std::move(again));
    const auto count = [](s32 done, s32 left) { return std::to_string(done) + " / " + std::to_string(done + left); };
    p.lines.push_back(fact("debug.babes", [this, count] {
        const auto now = levels(*world()).objectives();
        return count(now.babes_saved, now.babes_remaining);
    }));
    p.lines.push_back(fact("debug.enemies", [this, count] {
        const auto now = levels(*world()).objectives();
        return count(now.enemies_killed, now.enemies_remaining);
    }));
    p.lines.push_back(enter("debug.flags", [this] { return flags_page(); }));
    p.lines.push_back(flag("debug.hidden", aids_.show_hidden));
    p.lines.push_back(flag("debug.original", aids_.original_cheats));
    return p;
}

void DebugMenu::go(s32 level, s32 start) {
    // Else nothing would be seen there.
    shell_.services.aids.pause(false);
    shell_.services.aids.fly(false);
    doors_.go(level, start);
}

MenuPage DebugMenu::levels_page() {
    MenuPage p = page("debug.go");
    for (const debug::LevelStart& level : debug::playable_levels(*world())) {
        MenuLine entry{.label = level_label(level.level_id), .value = [name = level.name] { return name; }};
        entry.help = text(level.starts > 1 ? "debug.go.starts" : "debug.go.tip");
        entry.choose = [this, level] {
            if (!doors_.may_leave()) return menu_.say(text("debug.go.not"));
            if (level.starts > 1) return menu_.enter([this, level] { return starts_page(level); });
            go(level.level_id);
        };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

MenuPage DebugMenu::starts_page(debug::LevelStart level) {
    MenuPage p = page("debug.go");
    p.title = level_label(level.level_id);
    const auto file = levels(*world()).files().placement(level.level_id);
    for (int i = 0; i < level.starts; ++i)
        p.lines.push_back({.label = text("debug.start") + " " + std::to_string(i + 1),
                           .value =
                               [file, i] {
                                   const fmt::Vec3i& at = file->starts[static_cast<std::size_t>(i)].position;
                                   return at_text({at.x, at.y, at.z});
                               },
                           .choose = [this, level, i] { go(level.level_id, i); }});
    return p;
}

MenuPage DebugMenu::flags_page() {
    MenuPage p = page("debug.flags");
    for (const debug::LevelFlag& flag : debug::level_flags(*world())) {
        MenuLine entry{.label = text("debug.flag") + " " + std::to_string(flag.number)};
        entry.value = [this, n = flag.number] { return on_off(debug::flag_is_set(*world(), n)); };
        entry.change = [this, n = flag.number](int) {
            const bool on = !debug::flag_is_set(*world(), n);
            ask("flag " + std::to_string(n) + (on ? " is set" : " is cleared"),
                [n, on](World& w) { debug::set_flag(w, n, on); });
        };
        entry.help = flag.things.empty() ? text("debug.flag.nobody") : flag.things;
        p.lines.push_back(std::move(entry));
    }
    if (p.lines.empty()) p.note = text("debug.flags.none");
    return p;
}

// ---- The world ------------------------------------------------------------------------------------------------------

MenuPage DebugMenu::world_page() {
    MenuPage p = page("debug.world");
    MenuLine speed = line("debug.speed");
    speed.value = [this] { return number(shell_.services.clock.speed() * 100.0, "%.0f%%"); };
    speed.change = [this](int way) {
        constexpr std::array<double, 7> kSpeeds{0.1, 0.25, 0.5, 0.75, 1.0, 2.0, 4.0};
        shell_.services.clock.set_speed(next_of(kSpeeds, shell_.services.clock.speed(), way));
    };
    p.lines.push_back(std::move(speed));
    p.lines.push_back(toggle(
        "debug.pause", [this] { return shell_.services.aids.paused(); },
        [this](bool on) { shell_.services.aids.pause(on); }));
    MenuLine tick = line("debug.tick");
    tick.value = [this] { return std::to_string(world()->game().frame); };
    tick.choose = [this] { let_run(1); };
    p.lines.push_back(std::move(tick));
    p.lines.push_back(toggle("debug.runs", [this] { return runs_; }, [this](bool on) { runs_ = on; }));
    p.lines.push_back(flag("debug.freeze", aids_.freeze_enemies));
    MenuLine radius = line("debug.radius");
    radius.value = [this] { return radius_ == 0 ? text("debug.radius.all") : std::to_string(radius_); };
    radius.change = [this](int way) {
        constexpr std::array<s32, 5> kRadii{2000, 5000, 10000, 20000, 0};
        const auto at = std::ranges::find(kRadii, radius_) - kRadii.begin();
        radius_ = kRadii[static_cast<std::size_t>((at + way + 5) % 5)];
    };
    p.lines.push_back(std::move(radius));
    const auto near = [this] { return std::to_string(debug::enemies_near(*world(), 0, radius_).size()); };
    const auto all_near = [this](void (*what)(World&, Actor&)) {
        return [this, what](World& w) {
            for (const EntityRef enemy : debug::enemies_near(w, 0, radius_))
                if (Actor* actor = w.actor(enemy)) what(w, *actor);
        };
    };
    MenuLine kill = deed("debug.kill", all_near([](World& w, Actor& a) { debug::kill(w, 0, a); }));
    kill.value = near;
    p.lines.push_back(std::move(kill));
    MenuLine remove = deed("debug.remove", all_near([](World& w, Actor& a) { debug::remove(w, a); }));
    remove.value = near;
    p.lines.push_back(std::move(remove));
    return p;
}

// ---- Something new --------------------------------------------------------------------------------------------------

const std::vector<debug::Thing>& DebugMenu::things() {
    const s32 level = world()->game().level_id;
    if (std::exchange(things_level_, level) != level || things_.empty()) things_ = debug::known_things(*world());
    return things_;
}

MenuPage DebugMenu::spawn_page() {
    MenuPage p = page("debug.spawn");
    MenuLine distance = line("debug.distance");
    distance.value = [this] { return std::to_string(distance_); };
    distance.change = [this](int way) {
        constexpr std::array<s32, 6> kDistances{700, 1000, 1500, 2500, 4000, 6000};
        distance_ = next_of(kDistances, distance_, way);
    };
    p.lines.push_back(std::move(distance));
    for (const auto& [key, kind] :
         {std::pair{"debug.spawn.enemies", ThingKind::Enemy}, std::pair{"debug.spawn.pickups", ThingKind::Pickup},
          std::pair{"debug.spawn.babes", ThingKind::Babe}, std::pair{"debug.spawn.traps", ThingKind::Trap}}) {
        MenuLine entry = enter(key, [this, kind = kind] { return things_page(kind); });
        entry.value = [n = std::ranges::count(things(), kind, &debug::Thing::kind)] { return std::to_string(n); };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

MenuPage DebugMenu::things_page(ThingKind kind) {
    constexpr std::array<const char*, 4> kTitles{"debug.spawn.enemies", "debug.spawn.babes", "debug.spawn.pickups",
                                                 "debug.spawn.traps"};
    MenuPage p = page(kTitles[static_cast<std::size_t>(kind)]);
    for (const debug::Thing& thing : things()) {
        if (thing.kind != kind) continue;
        const std::string model = thing.model.str(), known = "debug.thing." + model;
        MenuLine entry{.label = model};
        // The pickups have one script between them and say nothing by it.
        entry.value = [shown = shell_.services.strings.has(known) ? text(known) : thing.script.str()] { return shown; };
        entry.help = text("debug.thing.from") + " " + level_label(thing.level_id);
        entry.choose = [this, thing, model] {
            ask("makes " + model + " with the script " + thing.script.str(), [this, thing](World& w) {
                menu_.say(text(debug::make_thing(w, 0, thing, distance_) != nullptr ? "debug.made" : "debug.made.not"));
            });
            let_run(kTillItIsThere);
        };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

// ---- The picture ----------------------------------------------------------------------------------------------------

MenuPage DebugMenu::picture_page() {
    MenuPage p = page("debug.picture");
    p.lines.push_back(toggle(
        "debug.fly", [this] { return shell_.services.aids.flying(); },
        [this](bool on) {
            shell_.services.aids.fly(on);
            if (on) close();  // it takes the keys
        }));
    auto& meshes = shell_.services.renderer.meshes();
    p.lines.push_back(toggle(
        "debug.wireframe", [&meshes] { return meshes.wireframe(); }, [&meshes](bool on) { meshes.set_wireframe(on); }));
    p.lines.push_back(
        toggle("debug.collision", [this] { return picture_.collision; }, [this](bool on) { picture_.collision = on; }));
    p.lines.push_back(
        toggle("debug.boxes", [this] { return picture_.actors; }, [this](bool on) { picture_.actors = on; }));
    p.lines.push_back(
        toggle("debug.position", [this] { return picture_.position; }, [this](bool on) { picture_.position = on; }));
    p.lines.push_back(
        toggle("debug.hide_hud", [this] { return picture_.hide_hud; }, [this](bool on) { picture_.hide_hud = on; }));
    MenuLine frames = line("debug.frames");
    frames.value = [this] {
        constexpr std::array<const char*, 4> kLevels{"OFF", "ON", "TIMES", "PROFILER"};
        return shell_.tr(kLevels[static_cast<std::size_t>(std::clamp(shell_.number("show_fps"), 0, 3))]);
    };
    frames.change = [this](int way) { shell_.set("show_fps", (shell_.number("show_fps") + way + 4) % 4); };
    p.lines.push_back(std::move(frames));
    return p;
}

// ---- The sound ------------------------------------------------------------------------------------------------------

MenuPage DebugMenu::sound_page() {
    MenuPage p = page("debug.sound");
    p.lines = {enter("debug.music", [this] { return music_page(); }),
               enter("debug.speech", [this] { return speech_page(kSpeechDialog); }),
               enter("debug.speech.scenes", [this] { return speech_page(kSpeechCanned); }),
               enter("debug.sounds", [this] { return banks_page(); }),
               enter("debug.movies", [this] { return movies_page(); }),
               deed("debug.silence", [](World& w) {
                   SoundSystem& sounds = w.system<SoundSystem>();
                   sounds.stop_music();
                   sounds.stop_speech();
                   sounds.stop_all_voices();
               })};
    return p;
}

MenuPage DebugMenu::music_page() {
    MenuPage p = page("debug.music");
    for (const LevelSounds& level : world()->system<SoundSystem>().levels()) {
        if (level.music.empty()) continue;
        MenuLine entry{.label = shell_.tr(place_name(level.level)), .value = [name = level.music] { return name; }};
        entry.choose = [this, name = level.level] {
            ask("music of " + name, [name](World& w) { w.system<SoundSystem>().play_music(name); });
        };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

MenuPage DebugMenu::speech_page(u32 file) {
    MenuPage p = page(file == kSpeechDialog ? "debug.speech" : "debug.speech.scenes");
    const SoundSystem& sounds = world()->system<SoundSystem>();
    for (s32 n = 0; const SpeechLine* said = sounds.speech_line(file, n); ++n) {
        MenuLine entry{.label = text("debug.speech.line") + " " + std::to_string(n)};
        entry.value = [seconds = said->sectors / 150.0] { return number(seconds, "%.1f"); };
        entry.help = said->file;
        entry.choose = [this, file, n] {
            ask("speech " + std::to_string(n), [file, n](World& w) {
                w.system<SoundSystem>().stop_speech();
                w.system<SoundSystem>().play_speech(file, n);
            });
        };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

MenuPage DebugMenu::banks_page() {
    MenuPage p = page("debug.sounds");
    const SoundSystem& sounds = world()->system<SoundSystem>();
    for (int slot = 0; slot < SoundSystem::kBankSlots; ++slot) {
        const LoadedBank& bank = sounds.banks()[static_cast<std::size_t>(slot)];
        const auto count = std::ranges::count_if(bank.sounds, [](const auto& s) { return can_play(s.kind); });
        if (bank.id == 0 || count == 0) continue;
        MenuLine entry{.label = id4_text(bank.id)};
        entry.value = [count] { return std::to_string(count); };
        entry.help = text("debug.bank.tip");
        entry.choose = [this, slot] { menu_.enter([this, slot] { return bank_page(slot); }); };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

MenuPage DebugMenu::bank_page(int slot) {
    MenuPage p = page("debug.sounds");
    const LoadedBank& bank = world()->system<SoundSystem>().banks()[static_cast<std::size_t>(slot)];
    p.title = id4_text(bank.id);
    for (std::size_t i = 0; i < bank.sounds.size(); ++i) {
        if (!can_play(bank.sounds[i].kind)) continue;
        const auto kind = static_cast<SoundKind>(bank.sounds[i].kind);
        const s32 n = static_cast<s32>(i);
        MenuLine entry{.label = text("debug.sounds.one") + " " + std::to_string(n)};
        const bool stays = kind == SoundKind::Tracked || kind == SoundKind::Tracked3;
        entry.value = [shown = stays ? text("debug.sounds.stays") : std::string{}] { return shown; };
        entry.help = text(stays ? "debug.sounds.stays.tip" : "debug.sounds.one.tip");
        entry.choose = [this, id = bank.id, n, stays] {
            ask("sound " + id4_text(id) + " " + std::to_string(n), [id, n, stays](World& w) {
                SoundSystem& sounds = w.system<SoundSystem>();
                if (stays) sounds.stop(id, n);
                sounds.play(id, n, kSoundDefault, 0);
            });
        };
        entry.clear = [this, id = bank.id, n] {
            ask("sound off", [id, n](World& w) { w.system<SoundSystem>().stop(id, n); });
        };
        p.lines.push_back(std::move(entry));
    }
    return p;
}

MenuPage DebugMenu::movies_page() {
    MenuPage p = page("debug.movies");
    for (const std::string& file : shell_.services.files.list("convert/movies")) {
        if (!file.ends_with(".STR")) continue;
        const std::string name = file.substr(0, file.size() - 4);
        p.lines.push_back({.label = name, .choose = [this, name] { doors_.movie(name); }});
    }
    if (p.lines.empty()) p.note = text("debug.movies.none");
    return p;
}

// ---- Actors and scripts ---------------------------------------------------------------------------------------------

MenuPage DebugMenu::actors_page() {
    constexpr std::size_t kMost = 100;
    MenuPage p = page("debug.actors");
    for (const EntityRef ref : debug::actors_by_distance(*world(), 0)) {
        if (p.lines.size() == kMost) break;
        const Actor& actor = *world()->actor(ref);
        MenuLine entry{.label = std::string(debug::model_name(*world(), actor))};
        entry.value = [this, ref] {
            const Actor* a = world()->actor(ref);
            return a != nullptr ? std::to_string(debug::distance(*world(), 0, *a)) : text("debug.actor.gone");
        };
        const auto scripts = debug::scripts_of(*world(), ref);
        for (const debug::RunningScript& script : scripts) entry.help += (entry.help.empty() ? "" : ", ") + script.name;
        entry.choose = [this, ref] { menu_.enter([this, ref] { return actor_page(ref); }); };
        p.lines.push_back(std::move(entry));
    }
    if (p.lines.empty()) p.note = text("debug.actors.none");
    return p;
}

MenuPage DebugMenu::actor_page(EntityRef ref) {
    MenuPage p = page("debug.actors");
    const Actor* actor = world()->actor(ref);
    if (actor == nullptr) {
        p.note = text("debug.actor.gone");
        return p;
    }
    p.title = std::string(debug::model_name(*world(), *actor));
    const auto of_actor = [this, ref](auto what) {
        return [this, ref, what]() -> std::string {
            const Actor* a = world()->actor(ref);
            return a != nullptr ? what(*a) : text("debug.actor.gone");
        };
    };
    p.lines.push_back(fact("debug.actor.place", of_actor([](const Actor& a) { return at_text(a.pos); })));
    p.lines.push_back(fact("debug.actor.health", of_actor([](const Actor& a) { return std::to_string(a.health); })));
    p.lines.push_back(fact("debug.actor.placement", of_actor([](const Actor& a) {
                               return a.placement != 0 ? std::to_string(a.placement - 1) : std::string("-");
                           })));
    const auto to_actor = [this, ref](std::string_view key, void (*what)(World&, Actor&)) {
        return deed(key, [ref, what](World& w) {
            if (Actor* a = w.actor(ref)) what(w, *a);
        });
    };
    p.lines.push_back(to_actor("debug.actor.visit", [](World& w, Actor& a) {
        constexpr s32 kAbove = 600;
        debug::place_player(w, 0, {a.pos.x, a.pos.y - kAbove, a.pos.z});
    }));
    p.lines.push_back(to_actor("debug.actor.kill", [](World& w, Actor& a) { debug::kill(w, 0, a); }));
    p.lines.push_back(to_actor("debug.actor.remove", [](World& w, Actor& a) { debug::remove(w, a); }));
    add_scripts(p, ref);
    return p;
}

// One line for each: its name and the code that runs, ticks until it goes on.
void DebugMenu::add_scripts(MenuPage& p, EntityRef owner) const {
    for (const debug::RunningScript& script : debug::scripts_of(*world(), owner)) {
        std::string label(static_cast<std::size_t>(script.depth) * 2, ' ');
        label += script.name;
        if (const std::string code = script.code(); script.name != code) label += "  (" + code + ")";
        std::string value;
        if (script.paused)
            value = text("debug.script.stopped");
        else if (script.wait_frames > 0)
            value = text("debug.script.waits") + " " + std::to_string(script.wait_frames);
        p.lines.push_back({.label = label, .value = [value] { return value; }, .help = script.file});
    }
}

MenuPage DebugMenu::owner_page(EntityRef owner, std::string title) {
    MenuPage p{.title = std::move(title), .lines = {}, .form = true};
    add_scripts(p, owner);
    if (p.lines.empty()) p.note = text("debug.scripts.none");
    return p;
}

MenuPage DebugMenu::scripts_page() {
    MenuPage p = page("debug.scripts");
    const auto owner = [this](std::string_view key, std::function<EntityRef()> who) {
        MenuLine entry = enter(key, [this, title = text(key), who] { return owner_page(who(), title); });
        entry.value = [this, who] { return std::to_string(debug::scripts_of(*world(), who()).size()); };
        return entry;
    };
    p.lines.push_back(
        fact("debug.scripts.running", [this] { return std::to_string(debug::running_scripts(*world())); }));
    p.lines.push_back(owner("debug.scripts.player", [this] { return world()->player(0).actor; }));
    p.lines.push_back(owner("debug.scripts.game", [this] { return world()->game().self; }));
    p.lines.push_back(owner("debug.scripts.level", [this] { return world()->first_level(); }));
    MenuLine errors = enter("debug.scripts.errors", [this] { return complaints_page(); });
    errors.value = [this] {
        const ScriptSystem& scripts = world()->scripts();
        return std::to_string(static_cast<std::size_t>(scripts.errors()) + scripts.missing_scripts().size());
    };
    p.lines.push_back(std::move(errors));
    return p;
}

MenuPage DebugMenu::complaints_page() {
    constexpr std::size_t kMost = 40;
    MenuPage p = page("debug.scripts.errors");
    for (const std::string& name : world()->scripts().missing_scripts())
        p.lines.push_back({.label = text("debug.scripts.missing") + " " + name});
    for (const std::string& said : shell_.services.aids.complaints("SCRIPT", kMost)) p.lines.push_back(complaint(said));
    if (p.lines.empty()) p.note = text("debug.scripts.no_errors");
    return p;
}

}  // namespace blasto::app
