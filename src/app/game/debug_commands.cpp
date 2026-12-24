#include "app/game/debug_commands.h"

#include "app/screens/debug_menu.h"
#include "engine/log/sh_log.h"
#include "game/debug/debug_tools.h"
#include "game/script/script_system.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <utility>

namespace blasto::app {

using namespace sh::console;
using Status = sh::Result<void>;

namespace {

constexpr s32 kNear = 5000, kInFront = 1500;

Status no_game() { return Status::fail("no game is running"); }

std::string script_line(const debug::RunningScript& s) {
    std::string line(static_cast<std::size_t>(s.depth + 1) * 2, ' ');
    line += s.name;
    if (const std::string code = s.code(); code != s.name) line += " (" + code + ")";
    line += "  " + s.file + "  at " + std::to_string(s.address);
    if (s.paused) line += "  stopped";
    if (s.wait_frames > 0) line += "  waits " + std::to_string(s.wait_frames);
    return line;
}

void add_switches(const std::function<void(CommandSpec)>& add, const DebugDoors& doors) {
    const auto toggle = [&](const char* name, const char* help, const char* group, bool& value, bool shown = true) {
        add({.name = name,
             .help = help,
             .group = group,
             .args = {{.name = "on", .type = ArgType::Bool, .optional = true}},
             .run = [name, shown, &value](Context& c, const Args& a) {
                 const bool on = a.has(0) ? a.boolean(0) : (value == shown ? false : true);
                 value = on == shown;
                 c.out.info(std::string(name) + (on ? " on" : " off"));
                 return Status::ok();
             }});
    };
    DebugAids& aids = doors.aids;
    toggle("endless", "Ammunition, fuel of the jet pack and air do not run out.", "cheats", aids.endless);
    toggle("unseen", "Enemies do not notice the player until they are hit; turrets wake up all the same.", "cheats",
           aids.unseen);
    toggle("freeze", "Enemies stand still.", "cheats", aids.freeze_enemies);
    toggle("hidden", "What waits for a flag of the level is there at once.", "debug", aids.show_hidden);
    toggle("original_debug", "The original's own switch: L2 + R2 lifts the player.", "debug", aids.original_cheats);
    toggle("collision", "Shows the triangles the player stands on and walks against.", "debug",
           doors.picture.collision);
    toggle("boxes", "Shows names, boxes and health of the actors.", "debug", doors.picture.actors);
    toggle("position", "Shows the place of the player and the camera.", "debug", doors.picture.position);
    toggle("hud", "Bars, numbers and texts of the game.", "debug", doors.picture.hide_hud, false);
}

}  // namespace

void add_debug_commands(Registry& commands, DebugDoors doors) {
    const std::function<void(CommandSpec)> add = [&commands](CommandSpec spec) {
        const std::string name = spec.name;
        if (const auto added = commands.add(std::move(spec)); !added)
            SH_LOG_ERROR(CONSOLE, "%s: %s", name.c_str(), added.error().c_str());
    };
    std::vector<std::string> pages;
    for (const std::string_view page : DebugMenu::page_names()) pages.emplace_back(page);
    pages.emplace_back("off");
    add({.name = "debugmenu",
         .help = "The debug menu over the game (docs/DEBUG.md); with a word, one of its pages; off closes it.",
         .group = "debug",
         .args = {{.name = "page", .type = ArgType::Enum, .optional = true, .values = std::move(pages)}},
         .run = [doors](Context&, const Args& a) { return doors.open_menu(a.has(0) ? a.str(0) : ""); }});
    add_switches(add, doors);

    // Something that is done to the world within its next tick.
    const auto deed = [&](CommandSpec spec, std::function<std::function<void(World&)>(const Args&)> make) {
        spec.run = [doors, name = spec.name, make = std::move(make)](Context&, const Args& a) {
            if (doors.world() == nullptr) return no_game();
            doors.aids.ask(name + (a.size() != 0 ? " " + a.joined(0) : ""), make(a));
            return Status::ok();
        };
        add(std::move(spec));
    };
    deed({.name = "refill", .help = "Full health, ammunition and air.", .group = "cheats"},
         [](const Args&) { return [](World& w) { debug::refill(w, 0); }; });
    deed({.name = "checkpoint", .help = "Back to the start of the level or the last checkpoint.", .group = "cheats"},
         [](const Args&) { return [](World& w) { debug::to_checkpoint(w, 0); }; });
    deed({.name = "jetpack",
          .help = "Gives the player a jet pack or takes it.",
          .group = "cheats",
          .args = {{.name = "on", .type = ArgType::Bool, .optional = true}}},
         [](const Args& a) {
             return [on = !a.has(0) || a.boolean(0)](World& w) {
                 on ? debug::give_jetpack(w, 0) : debug::take_jetpack(w, 0);
             };
         });
    const auto count = [](const char* name, const char* help) {
        return CommandSpec{
            .name = name, .help = help, .group = "cheats", .args = {{.name = "number", .type = ArgType::Int}}};
    };
    const auto wanted = [](const Args& a) { return static_cast<s32>(std::clamp(a.integer(0), 0LL, 99LL)); };
    deed(count("lives", "Sets the number of lives."),
         [wanted](const Args& a) { return [n = wanted(a)](World& w) { w.player(0).lives = static_cast<s16>(n); }; });
    deed(count("continues", "Sets the number of continues."),
         [wanted](const Args& a) { return [n = wanted(a)](World& w) { w.game().continues = n; }; });
    const auto around = [&](const char* name, const char* help, void (*what)(World&, Actor&)) {
        deed({.name = name,
              .help = help,
              .group = "cheats",
              .args = {{.name = "radius", .type = ArgType::Int, .optional = true, .help = "5000; 0 = everywhere"}}},
             [what](const Args& a) {
                 return [what, radius = static_cast<s32>(std::clamp(a.integer(0, kNear), 0LL, 1000000LL))](World& w) {
                     for (const EntityRef enemy : debug::enemies_near(w, 0, radius))
                         if (Actor* actor = w.actor(enemy)) what(w, *actor);
                 };
             });
    };
    around("kill", "Kills the enemies near the player.", [](World& w, Actor& a) { debug::kill(w, 0, a); });
    around("vanish", "Takes the enemies near the player away for good.",
           [](World& w, Actor& a) { debug::remove(w, a); });

    add({.name = "spawn",
         .help = "Makes an enemy, a babe, a pickup or a trap in front of the player; without a name, lists them.",
         .group = "cheats",
         .args = {{.name = "model", .optional = true}, {.name = "distance", .type = ArgType::Int, .optional = true}},
         .run = [doors](Context& c, const Args& a) {
             World* world = doors.world();
             if (world == nullptr) return no_game();
             const auto things = debug::known_things(*world);
             if (!a.has(0)) {
                 std::string line;
                 for (const debug::Thing& thing : things) {
                     if (line.find(thing.model.str()) == std::string::npos) line += thing.model.str() + " ";
                     if (line.size() > 90) c.out.info(std::exchange(line, {}));
                 }
                 if (!line.empty()) c.out.info(line);
                 return Status::ok();
             }
             const Name8 model(a.str(0));
             const auto found = std::ranges::find(things, model, &debug::Thing::model);
             if (found == things.end()) return Status::fail("nothing is called " + a.str(0) + ": \"spawn\" lists them");
             const auto distance = static_cast<s32>(std::clamp(a.integer(1, kInFront), 0LL, 20000LL));
             doors.aids.ask("spawn " + a.joined(0),
                            [thing = *found, distance](World& w) { debug::make_thing(w, 0, thing, distance); });
             return Status::ok();
         }});
    add({.name = "flag",
         .help = "Sets or clears a flag of the level; without a number, lists those that things of the level wait for.",
         .group = "debug",
         .args = {{.name = "number", .type = ArgType::Int, .optional = true},
                  {.name = "on", .type = ArgType::Bool, .optional = true}},
         .run = [doors](Context& c, const Args& a) {
             World* world = doors.world();
             if (world == nullptr) return no_game();
             const auto flags = debug::level_flags(*world);
             const auto say = [&](const debug::LevelFlag& f) {
                 c.out.info(std::to_string(f.number) + (debug::flag_is_set(*world, f.number) ? " on   " : " off  ") +
                            f.things);
             };
             if (!a.has(0)) {
                 for (const debug::LevelFlag& f : flags) say(f);
                 return Status::ok();
             }
             const auto n = static_cast<s32>(std::clamp(a.integer(0), 0LL, 1000000LL));
             if (std::ranges::find(flags, n, &debug::LevelFlag::number) == flags.end())
                 return Status::fail("nothing of this level names the flag " + std::to_string(n));
             const bool on = a.has(1) ? a.boolean(1) : !debug::flag_is_set(*world, n);
             doors.aids.ask("flag " + std::to_string(n) + (on ? " is set" : " is cleared"),
                            [n, on](World& w) { debug::set_flag(w, n, on); });
             return Status::ok();
         }});
    add({.name = "actors",
         .help = "The actors nearest to the player, with the scripts that run on them.",
         .group = "debug",
         .args = {{.name = "number", .type = ArgType::Int, .optional = true, .help = "how many, 5"}},
         .run = [doors](Context& c, const Args& a) {
             const World* world = doors.world();
             if (world == nullptr) return no_game();
             long long left = a.integer(0, 5);
             for (const EntityRef ref : debug::actors_by_distance(*world, 0)) {
                 if (left-- <= 0) break;
                 const Actor& actor = *world->actor(ref);
                 c.out.info(std::string(debug::model_name(*world, actor)) + "  " +
                            std::to_string(debug::distance(*world, 0, actor)) + " away at " +
                            std::to_string(actor.pos.x) + " " + std::to_string(actor.pos.y) + " " +
                            std::to_string(actor.pos.z) + "  health " + std::to_string(actor.health));
                 for (const debug::RunningScript& s : debug::scripts_of(*world, ref)) c.out.info(script_line(s));
             }
             return Status::ok();
         }});
}

}  // namespace blasto::app
