#include "sh_test.h"
#include "test_world.h"

#include "game/script/script_form.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace blasto;
using namespace blasto::test;

namespace {

Actor& connect_player(World& world, int slot, Vec3i pos) {
    Actor& body = world.create_actor();
    body.pos = pos;
    world.player(slot).connected = 1;
    world.player(slot).actor = body.self;
    return body;
}

}  // namespace

SH_TEST(fields_by_name) {
    World world(with_scripts(R"(
        script("a", "OBJ", function(self, s)
            self.pos_x = self.pos_x + 5
            self.health = 70000                      -- 16 bits
            game.babes_saved = 3
            game.lives = 7                           -- of the player
            self.waypoint_ids_2 = 300
            self.object_a = self
            self.object_a.vel_y = -4
            self.creator.vel_y = 9                   -- null: nothing happens
            self.script_int_a = self.creator.vel_y
            self.script_int_b = 0x7FFFFFFF + 1
            self.vel_z = nil                         -- keeps its value
            return s:finish()
        end)
    )")
                    .source());
    connect_player(world, 0, {});
    Actor& actor = world.create_actor();
    actor.pos.x = 10;
    actor.script_int_a = 1;
    actor.vel.z = 8;
    SH_CHECK(world.scripts().start(actor.self, "a") != 0);
    world.scripts().run();
    SH_CHECK(actor.pos.x == 15);
    SH_CHECK(actor.health == static_cast<s16>(70000));
    SH_CHECK(world.game().babes_saved == 3);
    SH_CHECK(world.player(0).lives == 7);
    SH_CHECK(actor.waypoint_ids[2] == static_cast<u8>(300));
    SH_CHECK(actor.object_a == actor.self);
    SH_CHECK(actor.vel.y == -4);
    SH_CHECK(actor.vel.z == 8);
    SH_CHECK(actor.script_int_a == 0);
    SH_CHECK(actor.script_int_b == static_cast<s32>(0x80000000));
    SH_CHECK(actor.first_script == 0);
    SH_CHECK(world.scripts().scripts().count() == 0);
}

SH_TEST(arithmetic) {
    World world(with_scripts(R"(
        script("a", "OBJ", function(self, s)
            local ok = i32(0x7FFFFFFF + 1) == -0x80000000 and idiv(-7, 2) == -3 and imod(-7, 2) == -1
                and sar(-8, 1) == -4 and shl(1, 31) == -0x80000000 and sign(-5) == -1 and b2i(true) == 1
                and idiv(-0x80000000, -1) == -0x80000000 and idiv(1, 0) == 0
            self.script_int_a = b2i(ok)
            return s:finish()
        end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    world.scripts().start(actor.self, "a");
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 1);
}

SH_TEST(wait_counts_frames) {
    World world(with_scripts(R"(
        script("a", "OBJ", function(self, s)
            if s.pc == 0 then
                self.script_int_a = 1
                s.pc = 1; if s:wait(3) then return end
            end
            self.script_int_a = 2
            s.pc = 2; if s:wait(0) then return end
            self.script_int_a = 3
            return s:finish()
        end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    world.scripts().start(actor.self, "a");
    for (int i = 0; i < 3; ++i) {
        world.scripts().run();
        SH_CHECK(actor.script_int_a == 1);
    }
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 3);
}

SH_TEST(scripts_run_in_the_order_they_were_started) {
    World world(with_scripts(R"(
        script("parent", "OBJ", function(self, s)
            self.script_int_a = self.script_int_a * 10 + 1
            self:spawn_child("child", 7)
            self:spawn("other")
            self.script_int_a = self.script_int_a * 10 + 2
            s:wait(2)
        end)
        script("child", "OBJ", function(self, s)
            self.script_int_a = self.script_int_a * 10 + s[-1]
            while true do
                self.script_int_b = self.script_int_b + 1
                s:wait(1)
            end
        end)
        script("other", "OBJ", function(self, s)
            self.script_int_a = self.script_int_a * 10 + 9
            return s:finish()
        end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    world.scripts().start(actor.self, "parent");
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 1279);
    SH_CHECK(actor.script_int_b == 1);
    SH_CHECK(world.scripts().scripts().count() == 2);
    world.scripts().run();
    SH_CHECK(actor.script_int_b == 2);
    world.scripts().run();  // the parent ends before the child has its turn, and takes it along
    SH_CHECK(actor.script_int_b == 2);
    SH_CHECK(world.scripts().scripts().count() == 0);
}

SH_TEST(events_start_scripts) {
    World world(with_scripts(R"(
        script("setup", "OBJ", function(self, s)
            self:on_event("hit", 5)            -- once
            self:on_event("always", 6, 1)
            self:on_event("all", 0x1002B, 1)
            self:on_event_while_running("always", 7, 1)
            return s:finish()
        end)
        script("hit", "OBJ", function(self, s) self.script_int_a = self.script_int_a + s[-1] return s:finish() end)
        script("always", "OBJ", function(self, s) self.script_int_b = self.script_int_b + 1 return s:finish() end)
        script("all", "OBJ", function(self, s) self.script_int_c = self.script_int_c + 1 return s:finish() end)
    )")
                    .source());
    Actor& a = world.create_actor();
    Actor& b = world.create_actor();
    ScriptSystem& scripts = world.scripts();
    scripts.start(a.self, "setup");
    scripts.start(b.self, "setup");
    scripts.run();
    scripts.raise_event(a.self, 5, 40);
    scripts.raise_event(a.self, 5, 40);
    scripts.raise_event(a.self, 6);
    scripts.raise_event(a.self, 6);
    scripts.raise_event(a.self, 7);  // its script has ended
    scripts.raise_event({}, 0x1002B);
    scripts.run();
    SH_CHECK(a.script_int_a == 40);
    SH_CHECK(a.script_int_b == 2);
    SH_CHECK(a.script_int_c == 1 && b.script_int_c == 1);
    SH_CHECK(b.script_int_a == 0);
    SH_CHECK(scripts.triggers().count() == 5);
    scripts.remove_object(a.self);
    SH_CHECK(scripts.triggers().count() == 3);
    scripts.raise_event({}, 0x1002B);
    scripts.run();
    SH_CHECK(a.script_int_c == 1 && b.script_int_c == 2);
}

SH_TEST(messages_oldest_first) {
    World world(with_scripts(R"(
        script("read", "OBJ", function(self, s)
            while true do
                s:wait_message()
                local got
                got, self.script_int_a, self.script_int_b = s:receive_message()
                self.script_int_c = self.script_int_c * 10 + self.script_int_a
                s:wait(1)
            end
        end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    ScriptSystem& scripts = world.scripts();
    scripts.start(actor.self, "read");
    scripts.run();
    SH_CHECK(actor.script_int_c == 0);
    const s32 args[] = {55};
    scripts.send_message(actor.self, {}, 1, args);
    scripts.send_message(actor.self, {}, 2, {});
    scripts.run();
    SH_CHECK(actor.script_int_a == 1 && actor.script_int_b == 55);
    scripts.run();
    SH_CHECK(actor.script_int_c == 12);
    SH_CHECK(actor.first_message == 0 && scripts.messages().count() == 0);
}

SH_TEST(calls_with_references) {
    World world(with_scripts(R"(
        script("a", "OBJ", function(self, s)
            if s.pc == 0 then
                s:push(4)
                s:push_ref(self, "script_short_a")
                s:push_ref(-2)
                return s:call(10, 3, 1)
            elseif s.pc == 1 then
                self.script_int_b = s.result
                self.script_int_c = s[-1]            -- nothing left
                return s:finish()
            end
            s:reserve(4)                             -- 3 arguments and a local
            s[-1] = 77
            s[-2] = 5                                -- through to the first argument
            s[-3] = 6                                -- through to the field
            self.script_int_a = s[-1] * 1000 + s[-2] * 100 + s[-3] * 10 + s[-4]
            return s:ret(s[-4] + self.script_short_a)
        end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    actor.script_short_a = 2;
    actor.script_int_c = 1;
    world.scripts().start(actor.self, "a");
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 77 * 1000 + 4 * 100 + 2 * 10 + 5);
    SH_CHECK(actor.script_short_a == 6);
    SH_CHECK(actor.script_int_b == 11);
    SH_CHECK(actor.script_int_c == 0);
}

SH_TEST(with_another_object) {
    World world(with_scripts(R"(
        script("a", "OBJ", function(self, s)
            local o = s.subject
            if s.pc == 0 then
                o = s:with(self.object_a)
                o.vel_x = 1
                s.pc = 1; if s:wait(1) then return end
            end
            o.vel_x = o.vel_x + 1
            o = s:end_with()
            o.vel_x = 5
            return s:finish()
        end)
    )")
                    .source());
    Actor& a = world.create_actor();
    Actor& b = world.create_actor();
    a.object_a = b.self;
    world.scripts().start(a.self, "a");
    world.scripts().run();
    SH_CHECK(b.vel.x == 1 && a.vel.x == 0);
    world.scripts().run();
    SH_CHECK(b.vel.x == 2 && a.vel.x == 5);
}

SH_TEST(a_broken_script_ends_alone) {
    World world(with_scripts(R"(
        script("bad", "OBJ", function(self, s) self.nonsense = 1 end)
        script("endless", "OBJ", function(self, s) return s:jump(0) end)
        script("good", "OBJ", function(self, s)
            while true do
                self.script_int_a = self.script_int_a + 1
                s:wait(1)
            end
        end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    for (const char* name : {"bad", "endless", "good"}) world.scripts().start(actor.self, name);
    world.scripts().run();
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 2);
    SH_CHECK(world.scripts().scripts().count() == 1);
}

SH_TEST(player_of_a_script) {
    World world(with_scripts(R"(
        script("who", "OBJ", function(self, s) self.object_c = game.player return s:finish() end)
        script("setup", "OBJ", function(self, s) self:on_event("who", 4) return s:finish() end)
    )")
                    .source());
    Actor& one = connect_player(world, 0, {0, 0, 0});
    Actor& two = connect_player(world, 1, {10000, 0, 0});
    Actor& door = world.create_actor();
    door.pos = {9000, 0, 0};
    world.scripts().start(door.self, "who");
    world.scripts().start(door.self, "setup");
    world.scripts().run();
    SH_CHECK(door.object_c == two.self);  // the nearest
    world.scripts().raise_event(door.self, 4, one.self.id);
    world.scripts().run();
    SH_CHECK(door.object_c == one.self);  // who touched it
}

SH_TEST(state_survives_saving) {
    const Files files = with_scripts(R"(
        script("walk", "OBJ", function(self, s)
            while true do
                self.pos_x = self.pos_x + game.random(100)
                self:on_event("walk", self.pos_x)
                s:push(self.pos_x)
                s:wait(1 + game.random(3))
            end
        end)
    )");
    World a(files.source());
    for (int i = 0; i < 5; ++i) a.scripts().start(a.create_actor().self, "walk");
    TickInput input;
    for (int i = 0; i < 20; ++i) a.tick(input);
    const std::vector<u8> saved = a.save_state();

    World b(files.source());
    SH_CHECK(b.hash() != a.hash());
    SH_CHECK(b.load_state(saved));
    SH_CHECK(b.hash() == a.hash());
    for (int i = 0; i < 20; ++i) {
        a.tick(input);
        b.tick(input);
        SH_CHECK(b.hash() == a.hash());
    }
    SH_CHECK(a.save_state() != saved);
    World c(files.source());
    SH_CHECK(!c.load_state(std::span(saved).first(saved.size() / 2)));
}

SH_TEST(removed_actors_become_null) {
    World world(Files{}.source());
    Actor& parent = world.create_actor();
    Actor& child = world.create_actor(&parent);
    const EntityRef parent_ref = parent.self;
    const EntityRef child_ref = child.self;
    world.remove_actor(parent);
    SH_CHECK(child.being_removed == 1);
    for (int pass = 0; pass < 3; ++pass) {
        for (EntityRef ref : {child_ref, parent_ref}) {
            if (Actor* actor = world.actor(ref)) world.advance_removal(*actor);
        }
    }
    SH_CHECK(world.actor(parent_ref) == nullptr && world.actor(child_ref) == nullptr);
    SH_CHECK(!world.game().all_actors && !world.game().root_actors);
    SH_CHECK(world.create_actor().self != parent_ref);
}

SH_TEST(command_names_do_not_hide_fields) {
    for (const CommandInfo& info : command_infos()) {
        if (info.scope != CommandScope::Object && info.scope != CommandScope::Game) continue;
        for (const FieldInfo& field : fields()) SH_CHECK(field.name != info.name);
    }
}

// The first example of docs/SCRIPTING.md.
SH_TEST(example_of_the_guide) {
    std::ifstream file(BL_GUIDE);
    const std::string guide(std::istreambuf_iterator<char>(file), {});
    const std::size_t begin = guide.find("```lua\n") + 7;
    const std::size_t end = guide.find("```", begin);
    SH_CHECK(end != std::string::npos);
    if (end == std::string::npos) return;
    World world(with_scripts(guide.substr(begin, end - begin)).source());
    Actor& lamp = world.create_actor();
    int sounds = 0;
    world.scripts().commands().bind("play_sound", CommandFunction([&](Call& call) {
                                        ++sounds;
                                        SH_CHECK(call.arg(0) == static_cast<s32>(id4("am01")) && call.arg(1) == 18);
                                    }));
    SH_CHECK(world.scripts().start(lamp.self, "MYLAMP", "OBJ") != 0);
    std::string blinks;
    for (int frame = 0; frame < 91; ++frame) {
        world.scripts().run();
        if (frame % 30 == 0) blinks += lamp.hidden != 0 ? '1' : '0';
    }
    SH_CHECK(blinks == "1010");
    SH_CHECK(sounds == 1);
}

SH_TEST(all_examples_of_the_guide_can_be_read) {
    std::ifstream file(BL_GUIDE);
    const std::string guide(std::istreambuf_iterator<char>(file), {});
    int examples = 0;
    for (std::size_t at = 0; (at = guide.find("```lua\n", at)) != std::string::npos;) {
        at += 7;
        const std::size_t end = guide.find("```", at);
        const std::string code = guide.substr(at, end - at);
        at = end + 3;
        if (code.find("script(\"") == std::string::npos) continue;
        World world(with_scripts(code).source());
        const auto errors = world.scripts().compile_all();
        for (const std::string& error : errors) std::printf("%s\n", error.c_str());
        SH_CHECK(errors.empty());
        ++examples;
    }
    SH_CHECK(examples >= 4);
}

// A mistake in a mod must not take the program along.
SH_TEST(scripts_that_multiply_without_end_are_held_back) {
    World world(with_scripts(R"(
        script("grow", "OBJ", function(self, s)
            while true do
                self:spawn("grow") self:spawn("grow")
                s:wait(1)
            end
        end)
        script("chain", "OBJ", function(self, s) self:spawn("chain") return s:finish() end)
        script("nested", "OBJ", function(self, s) self:spawn_child("nested") s:wait(9) end)
        script("talk", "OBJ", function(self, s) while true do game.send_message(self, 1) end end)
        script("good", "OBJ", function(self, s) self.script_int_a = self.script_int_a + 1 end)
    )")
                    .source());
    Actor& actor = world.create_actor();
    for (const char* name : {"chain", "talk", "nested", "grow"}) {
        world.scripts().start(actor.self, name);
        for (int i = 0; i < 3; ++i) world.scripts().run();
        SH_CHECK(world.scripts().scripts().count() <= 8192 && world.scripts().messages().count() <= 8192);
        world.scripts().remove_object(actor.self);
        SH_CHECK(world.scripts().scripts().count() == 0);
    }
    world.scripts().start(actor.self, "good");
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 1);
}

// examples/mods/long_breath: a third of the air is used, then the health.
SH_TEST(example_mod_long_breath) {
    std::ifstream file(BL_EXAMPLES "/long_breath/scripts/mods/dive.lua");
    World world(with_scripts(std::string(std::istreambuf_iterator<char>(file), {})).source());
    Actor& actor = world.create_actor();
    actor.health = 100;
    PlayerState& player = world.player(0);
    player.actor = actor.self;
    player.connected = 1;
    SH_CHECK(world.scripts().start(actor.self, "dive", "OBJ") != 0);
    for (int frame = 0; frame < 300; ++frame) world.scripts().run();
    SH_CHECK(player.air == 2000 - 100 && actor.health == 100);
    player.air = 1;
    for (int frame = 0; frame < 3 + 4; ++frame) world.scripts().run();
    SH_CHECK(player.air == 0 && actor.health == 0);
}

// A state from elsewhere must not make the pool give away a record that is in use.
SH_TEST(free_records_of_a_state_are_checked) {
    using Groups = EntityPool<Group, EntityKind::Group, StructId::Group>;
    Groups groups;
    const EntityRef gone = groups.create().self;
    const EntityRef kept = groups.create().self;
    groups.free(gone);
    std::vector<u8> state;
    StateIo out = StateIo::saving(state);
    groups.sync(out);
    const auto loads = [&](u8 free_number) {
        std::vector<u8> changed = state;
        changed[changed.size() - 4] = free_number;  // the last number stored: the only free record
        Groups other;
        StateIo in = StateIo::loading(changed);
        other.sync(in);
        return in.ok() && other.find(kept) != nullptr && other.find(gone) == nullptr;
    };
    SH_CHECK(loads(0));
    SH_CHECK(!loads(1) && !loads(2));
}

namespace {

// The value of script_int_a after each of the first `frames` frames, for a script "a" with this body.
std::vector<int> course(const std::string& body, int frames) {
    World world(with_scripts("script(\"a\", \"OBJ\", function(self, s)\n" + body).source());
    Actor& actor = world.create_actor();
    SH_CHECK(world.scripts().start(actor.self, "a") != 0);
    std::vector<int> values;
    for (int i = 0; i < frames; ++i) {
        world.scripts().run();
        values.push_back(world.scripts().scripts().count() == 0 ? -1 : actor.script_int_a);
    }
    return values;
}

std::string error_of(const std::string& text) {
    const auto file = ScriptFile::read(text);
    return file ? "" : file.error();
}

}  // namespace

// Waits may stand anywhere; -1: the script has ended.
SH_TEST(waits_in_every_statement) {
    using Values = std::vector<int>;
    SH_CHECK(course(R"(
            self.script_int_a = 1
            s:wait(2)
            self.script_int_a = 2
            s:wait(1)
        end))",
                    4) == (Values{1, 1, 2, -1}));
    SH_CHECK(course(R"(
            while self.script_int_a < 3 do
                self.script_int_a = self.script_int_a + 1
                s:wait(1)
            end
        end))",
                    4) == (Values{1, 2, 3, -1}));
    SH_CHECK(course(R"(
            repeat
                self.script_int_a = self.script_int_a + 2
                s:wait(1)
            until self.script_int_a >= 4
            self.script_int_a = 9
            s:wait(1)
        end))",
                    4) == (Values{2, 4, 9, -1}));
    SH_CHECK(course(R"(
            while true do
                self.script_int_a = self.script_int_a + 1
                if self.script_int_a == 1 then
                    s:wait(1)
                elseif self.script_int_a == 2 then
                    s:wait(2)
                    self.script_int_a = 5
                else
                    if self.script_int_a > 7 then break end
                    s:wait(1)
                end
            end
            self.script_int_a = 20
            s:wait(1)
        end))",
                    6) == (Values{1, 2, 2, 6, 7, 20}));
    SH_CHECK(course(R"(
            while true do
                while true do
                    self.script_int_a = self.script_int_a + 1
                    s:wait(1)
                    if self.script_int_a % 3 == 0 then break end
                end
                self.script_int_a = self.script_int_a + 10
            end
        end))",
                    5) == (Values{1, 2, 3, 14, 15}));
    SH_CHECK(course(R"(
            self.script_int_a = 1
            s:wait(1)
            if self.script_int_a == 1 then return end
            self.script_int_a = 2
            s:wait(1)
        end))",
                    2) == (Values{1, -1}));
}

SH_TEST(parts_of_a_script) {
    World world(with_scripts(R"(
        script("a", "OBJ", function(self, s)
            self:on_event(part.hit, event.hit)
            self:spawn(at("b", "count"))
            s:push(5)
            s:call(part.double, 1)
            self.script_int_a = s.result
            s:wait(2)
            return s:jump(part.rest)
        end)

        function part.double(self, s)
            s:wait(1)
            return s:ret(s[-1] * 2)
        end

        function part.hit(self, s)
            self.script_int_b = self.script_int_b + 1
        end

        function part.rest(self, s)
            self.script_int_a = 77
            s:wait(100)
        end

        script("b", "OBJ", function(self, s) return s:jump(at("a", "rest")) end)

        function part.count(self, s)
            while true do
                self.script_int_c = self.script_int_c + 1
                s:wait(1)
            end
        end
    )")
                    .source());
    Actor& actor = world.create_actor();
    Actor& other = world.create_actor();
    world.scripts().start(actor.self, "a");
    world.scripts().start(other.self, "b");
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 0 && other.script_int_a == 77);
    world.scripts().raise_event(actor.self, 5);
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 10 && actor.script_int_b == 1);
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 10);
    world.scripts().run();
    SH_CHECK(actor.script_int_a == 77 && actor.script_int_c >= 3);
}

// A game saved in the middle of a loop goes on there.
SH_TEST(waiting_scripts_survive_saving) {
    const Files files = with_scripts(R"(
        script("a", "OBJ", function(self, s)
            while true do
                self.script_int_a = self.script_int_a + 1
                if self.script_int_a % 2 == 0 then
                    s:wait(3)
                    self.script_int_b = self.script_int_b + self.script_int_a
                else
                    s:call(part.pause)
                end
            end
        end)
        function part.pause(self, s)
            self.script_int_c = self.script_int_c + 1
            s:wait(1)
        end
    )");
    World a(files.source());
    a.scripts().start(a.create_actor().self, "a");
    for (int i = 0; i < 12; ++i) {
        const std::vector<u8> saved = a.save_state();
        World b(files.source());
        SH_CHECK(b.load_state(saved));
        World c(files.source());
        SH_CHECK(c.load_state(saved));
        for (int k = 0; k < 10; ++k) {
            b.tick({});
            c.tick({});
        }
        SH_CHECK(b.hash() == c.hash() && b.hash() != a.hash());
        for (int k = 0; k < 10; ++k) a.tick({});
        SH_CHECK(a.hash() == b.hash());
    }
}

SH_TEST(form_of_a_script_file) {
    const auto file = ScriptFile::read(R"lua(-- "s:wait(1)" in a comment is none
local text = "function(self, s) s:wait(1) end"
script("a", "OBJ", function(self, s)
    s:wait(1)
    while true do s:call(part.b) end
end)
function part.b(self, s)
    self:wait_anim_finished()
end
script("hand", "OBJ", function(self, s)
    if s.pc == 0 then s.pc = 1 if s:wait(4) then return end end
end)
)lua");
    SH_CHECK(static_cast<bool>(file));
    if (!file) return;
    const auto& scripts = file.value().scripts();
    SH_CHECK(scripts.size() == 2);
    SH_CHECK(scripts[0].name == "a" && scripts[0].points == 5 && !scripts[0].by_hand);
    SH_CHECK(scripts[0].parts == std::vector<std::string>{"b"});
    SH_CHECK(scripts[1].name == "hand" && scripts[1].by_hand);
    // Errors of Lua name the lines of the file.
    const std::vector<s32> numbers{0, 1, 2, 3, 4, 0};
    const std::string lua = file.value().text(numbers);
    const auto line_of = [](const std::string& text, std::string_view what) {
        return std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(text.find(what)), '\n');
    };
    SH_CHECK(line_of(lua, "wait_anim_finished") == 7);
    SH_CHECK(line_of(lua, "\"hand\"") == 9);

    SH_CHECK(error_of("script(\"a\", \"OBJ\", function(self, s)\n  for i = 1, 3 do\n    s:wait(1)\n  end\nend)\n")
                 .starts_with("3:") ||
             error_of("script(\"a\", \"OBJ\", function(self, s)\n  for i = 1, 3 do\n    s:wait(1)\n  end\nend)\n")
                 .starts_with("2:"));
    SH_CHECK(!error_of("script(\"a\", \"OBJ\", function(self, s)\n  while true do\n").empty());
    // A wait where the script could not stop is said, not passed over.
    for (const char* body :
         {"if s:wait(1) then return end", "local x = 1 + self:wait_anim_finished()", "self:set_anim(s:wait_message())",
          "local f = function() s:wait(1) end", "local a, b = 1, self:wait_anim_finished()"})
        SH_CHECK(
            error_of(std::string("script(\"a\", \"OBJ\", function(self, s)\n") + body + "\nend)\n").starts_with("2: "));
    for (const char* body :
         {"s:wait(1)", "local x = self:wait_anim_finished()", "self.script_int_a = self.creator:wait_anim_finished()",
          "if self.active then s:wait(1) end"})
        SH_CHECK(error_of(std::string("script(\"a\", \"OBJ\", function(self, s)\n") + body + "\nend)\n").empty());
}
