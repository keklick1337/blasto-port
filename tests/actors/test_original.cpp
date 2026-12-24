#include "actor_bench.h"
#include "framework/sh_test.h"
#include "game/actors/draw_state.h"
#include "game/actors/skeleton.h"
#include "game/state/fields.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>
#include <random>

namespace blasto::test {
namespace {

std::mt19937 generator(19981106);
s32 pick(s32 low, s32 high) { return std::uniform_int_distribution<s32>(low, high)(generator); }

constexpr u32 kArguments = 0x1F800008, kArgumentSize = 28;  // of a script command

constexpr u32 kUp = 0x1000, kRight = 0x2000, kDown = 0x4000, kLeft = 0x8000, kJump = 0x40, kShoot = 0x80;

// Runs the original with somebody who walks about, jumps and shoots; `look` sees every moment.
void play(ActorBench& bench, int ticks, int step, const std::function<void()>& look) {
    for (int tick = 0; tick < ticks; tick += step) {
        const u32 way[] = {kUp, kUp | kRight, kUp | kJump, kRight, kUp | kShoot, kDown, kLeft, kShoot};
        bench.m.set_input({static_cast<u16>(way[(tick / 25) % 8])});
        bench.m.run_ticks(static_cast<u32>(step));
        bench.refresh();
        look();
    }
}

void finish(const ActorBench& bench, const char* what, int at_least) {
    std::string seen;
    for (const auto& [name, count] : bench.seen) seen += std::format(" {} {}", name, count);
    std::printf("  %s: %d compared, %d different;%s\n", what, bench.compared, bench.different, seen.c_str());
    SH_CHECK(bench.compared >= at_least);
    SH_CHECK(bench.different == 0);
}

u32 number(s32 value) { return static_cast<u32>(value); }

// The kinds of characters that the script chardef makes.
SH_TEST(characters_equal_the_original) {
    ActorBench bench("SPORT1");
    const ActorSystem& system = actors(bench.o.world);
    const u32 table = bench.m.relocate(0x800C1CB0);
    int count = 0;
    for (u32 at = table; bench.m.r8(at) != 0; at += 100, ++count) {
        if (static_cast<std::size_t>(count) >= system.characters().size()) break;
        const CharacterDef& c = system.characters()[static_cast<std::size_t>(count)];
        const auto check = [&](const char* what, s32 own, s32 theirs) {
            ++bench.compared;
            if (own != theirs)
                bench.difference(std::format("{} {} = {} instead of {}", c.name.view(), what, own, theirs));
        };
        if (bench.m.string_at(at, 8) != c.name.view()) bench.difference("other name: " + bench.m.string_at(at, 8));
        for (u32 w = 0; w < 2; ++w) {
            check("muzzle x", c.weapons[w].muzzle.x, bench.m.rs32(at + 8 + w * 16));
            check("muzzle y", c.weapons[w].muzzle.y, bench.m.rs32(at + 12 + w * 16));
            check("muzzle z", c.weapons[w].muzzle.z, bench.m.rs32(at + 16 + w * 16));
            check("weapon", c.weapons[w].kind, bench.m.rs32(at + 20 + w * 16));
        }
        for (u32 i = 0; i < 8; ++i) check("attack frame", c.attack_frames[i], bench.m.rs16(at + 0x28 + i * 2));
        const std::pair<const char*, std::pair<s32, s32>> rest[] = {
            {"width", {c.size.x, bench.m.rs16(at + 0x38)}},     {"height", {c.size.y, bench.m.rs16(at + 0x3A)}},
            {"depth", {c.size.z, bench.m.rs16(at + 0x3C)}},     {"drag x", {c.drag.x, bench.m.rs16(at + 0x40)}},
            {"drag y", {c.drag.y, bench.m.rs16(at + 0x42)}},    {"drag z", {c.drag.z, bench.m.rs16(at + 0x44)}},
            {"health", {c.health, bench.m.rs16(at + 0x4C)}},    {"touch", {c.touch_damage, bench.m.rs16(at + 0x4E)}},
            {"shot", {c.shot_damage, bench.m.rs16(at + 0x50)}}, {"spread", {c.shot_spread, bench.m.r8(at + 0x58)}},
            {"gravity", {c.gravity, bench.m.r8(at + 0x59)}},
        };
        for (const auto& [what, pair] : rest) check(what, pair.first, pair.second);
        for (s32 anim = 0; anim < 0x60; ++anim) {
            const u32 a[] = {number(count), number(anim)};
            check(std::format("first frame of {:X}", anim).c_str(), c.first_frame(anim),
                  static_cast<s32>(bench.o.call(0x80079934, {a[0], a[1]})) - 1);
            check(std::format("last frame of {:X}", anim).c_str(), c.last_frame(anim),
                  static_cast<s32>(bench.o.call(0x80079974, {a[0], a[1]})) - 1);
        }
    }
    SH_CHECK(static_cast<std::size_t>(count) == system.characters().size());
    finish(bench, "numbers of characters", 1000);
}

// All functions of an animation on the actors of a level, with animations and speeds they never have as well.
SH_TEST(animations_equal_the_original) {
    ActorBench bench("SPORT2");
    World& w = bench.o.world;
    using F = s32 (*)(World&, Actor&, s32);
    using G = std::function<s32(World&, Actor&, s32, s32, s32)>;
    const std::pair<u32, F> starts[] = {{0x8007A8A4, anim_set},           {0x8007A98C, anim_set_now},
                                        {0x8007A814, anim_restart},       {0x8007A838, anim_restart_now},
                                        {0x8007AD84, upper_anim_set},     {0x8007AE04, upper_anim_set_now},
                                        {0x8007A85C, upper_anim_restart}, {0x8007A880, upper_anim_restart_now}};
    const auto no_result = [](auto f) {
        return [f](World& world, Actor& a, s32 anim, s32 speed, s32 blend) {
            f(world, a, anim, speed, blend);
            return 0;
        };
    };
    const std::pair<u32, G> steps[] = {{0x8007AB54, no_result(anim_loop)},
                                       {0x8007AC6C, no_result(anim_once)},
                                       {0x8007AE74, upper_anim_loop},
                                       {0x8007AEEC, upper_anim_once}};
    play(bench, 600, 10, [&] {
        for (const u32 address : bench.found()) {
            if (bench.skin(address) == nullptr || bench.get(address, "character_id") < 0) continue;
            const s32 kind = bench.get(address, "character_id");
            const u32 player = bench.m.player();
            if (address == player) {  // carries somebody, or nobody
                const u32 other =
                    bench.found()[static_cast<std::size_t>(pick(0, static_cast<s32>(bench.found().size()) - 1))];
                const bool can =
                    other != player && bench.skin(other) != nullptr && bench.get(other, "character_id") >= 0;
                bench.set(player, "mount", can ? static_cast<s32>(other) : 0);
            }
            bench.set(address, "upper_character_id", kind);
            for (int round = 0; round < 12; ++round) {
                const auto& ranges = actors(w).character(kind)->animations;
                const s32 anim =
                    ranges.empty() || pick(0, 9) == 0
                        ? pick(0, 60)
                        : ranges[static_cast<std::size_t>(pick(0, static_cast<s32>(ranges.size()) - 1))].anim;
                const auto& [start, begin] = starts[static_cast<std::size_t>(pick(0, 7))];
                bench.compare(
                    std::format("start {:X} {:X}", start, anim), address,
                    [&, start = start] { return static_cast<s32>(bench.o.call(start, {address, number(anim)})); },
                    [&, begin = begin](Actor& a) { return begin(w, a, anim); }, false);
                const auto& [step, go] = steps[static_cast<std::size_t>(pick(0, 3))];
                const bool upper = step >= 0x8007AE74;
                const s32 speed = pick(0, 3) == 0 ? pick(0, 0x100) : 0x100,
                          blend = pick(0, 1) == 0 ? 0x55 : pick(1, 0x180);
                const s32 current = bench.get(address, upper ? "upper_anim_id" : "anim_id");
                if (actors(w).character(kind)->first_frame(current) < 0) continue;
                for (int i = 0; i < 5; ++i) {
                    bench.compare(
                        std::format("step {:X} {:X} speed {} {}", step, current, speed, blend), address,
                        [&, step = step] {
                            return static_cast<s32>(
                                bench.o.call(step, {address, number(current), number(speed), number(blend)}));
                        },
                        [&, go = go](Actor& a) { return go(w, a, current, speed, blend); }, upper);
                    const Actor* mount = w.actor(bench.ported(address).mount);
                    if (mount != nullptr && (mount->anim_frame < 0 || mount->anim_next_frame < 0)) {
                        bench.set(address, "mount", 0);  // it does not have this animation
                        bench.refresh();
                    }
                }
            }
        }
    });
    finish(bench, "animation steps", 3000);
}

void compare_bones(ActorBench& bench, u32 address, const std::string& how) {
    const u32 out = bench.m.scratch_alloc(0x20);
    const fmt::SkinModel* skin = bench.skin(address);
    Actor& actor = bench.ported(address);
    for (s32 bone = 0; bone <= static_cast<s32>(skin->bones.size()) + 1; ++bone) {
        Matrix ours;
        bench.m.w32(out + 20, 0x7FFFFFFF);
        bench.o.call(0x8004FD0C, {address, out, number(bone)});
        const bool found = bench.m.rs32(out + 20) != 0x7FFFFFFF;
        ++bench.compared;
        if (actor_bone_matrix(bench.o.world, actor, bone, ours) != found) {
            bench.difference(std::format("bone {} of {} exists only once", bone, how));
            continue;
        }
        if (!found) continue;
        Matrix theirs;
        for (u32 i = 0; i < 9; ++i) theirs.m[i / 3][i % 3] = bench.m.rs16(out + i * 2);
        theirs.t = {bench.m.rs32(out + 20), bench.m.rs32(out + 24), bench.m.rs32(out + 28)};
        if (!(ours == theirs)) {
            bench.difference(std::format("tick {} {} bone {} of {}: at {} {} {} instead of {} {} {}", bench.m.ticks(),
                                         how, bone, actors(bench.o.world).model_name(actor), ours.t.x, ours.t.y,
                                         ours.t.z, theirs.t.x, theirs.t.y, theirs.t.z));
        }
    }
    bench.m.scratch_reset();
}

// The animations of the player that are loaded on demand: asking, waiting, using, and the frames themselves.
SH_TEST(animation_sets_equal_the_original) {
    ActorBench bench("SPORT2");
    World& w = bench.o.world;
    ActorSystem& system = actors(w);
    bool ours = false;
    // The game asks for sets of its own meanwhile.
    const int hook = bench.m.on_call(bench.m.relocate(0x8007A3B4), [&](oracle::Machine&) { return !ours; });
    const u32 table = bench.m.relocate(0x801F4130);
    const auto banks = [&](const std::string& when) {
        for (const u32 set : {0u, 1u, 2u, 3u, 4u, 10u, 11u, 13u}) {
            const AnimBank& bank = system.anim_sets(0).banks[set];
            const std::array<s32, 3> own{bank.character, bank.variant, bank.locked};
            for (u32 i = 0; i < 3; ++i) {
                ++bench.compared;
                const s32 theirs = bench.m.rs32(table + set * 16 + 4 + i * 4);
                if (own[i] != theirs) {
                    bench.difference(
                        std::format("{}: number {} of set {} = {} instead of {}", when, i, set, own[i], theirs));
                }
            }
        }
    };
    const u32 player = bench.m.player();
    ours = true;
    bench.o.call(0x80079E88, {});
    ours = false;
    anim_sets_reset(w, 0);
    std::map<int, int> waits;
    const std::pair<s32, s32> requests[] = {{2, 0},  {1, 0},  {3, 0},  {4, 0},  {4, 1}, {4, 2},  {4, 3},
                                            {4, 4},  {4, 5},  {4, 6},  {2, 0},  {2, 0}, {10, 0}, {10, 3},
                                            {11, 0}, {11, 7}, {13, 0}, {13, 6}, {4, 9}};
    for (const auto& [set, variant] : requests) {
        const std::string name = std::format("set {} {}", set, variant);
        ours = true;
        bench.compare(
            "select " + name, player,
            [&, set = set, variant = variant] {
                bench.o.call(0x8007A3B4, {number(set), number(variant)});
                return 0;
            },
            [&, set = set, variant = variant](Actor&) {
                anim_set_request(w, 0, set, variant);
                return 0;
            });
        ours = false;
        banks(name + " asked for");
        const u32 state = table + number(set) * 16 + 8;
        int ticks = 0;
        for (; ticks < 60 && bench.m.rs32(state) < 0 && bench.m.r32(state) != 0xFFFF0001; ++ticks) bench.m.run_ticks(1);
        ++waits[ticks];
        bench.m.run_ticks(3);
        for (int i = 0; i < 5; ++i) system.tick();
        const s32 asked = bench.m.rs32(player + 0x2B8);
        bench.refresh();
        SH_CHECK(asked == bench.get(player, "requested_anim_set"));
        banks(name + " loaded");
        bench.compare(
            "use " + name, player,
            [&, set = set, variant = variant] {
                return static_cast<s32>(bench.o.call(0x8007A5EC, {player, number(set), number(variant)}));
            },
            [&, set = set, variant = variant](Actor& a) { return anim_set_use(w, a, set, variant); });
        if (bench.m.r32(state) == 0xFFFF0001) continue;
        const auto& ranges = system.character(bench.get(player, "character_id"))->animations;
        for (const AnimRange& range : ranges) {
            for (int i = 0; i < 4; ++i) {
                const s32 frame = pick(range.first * 0x100, range.last * 0x100);
                for (const char* field : {"anim_frame", "upper_anim_frame"}) bench.set(player, field, frame);
                for (const char* field : {"anim_next_frame", "upper_anim_next_frame"}) {
                    bench.set(player, field, std::min((frame | 0xFF) + 1, range.last * 0x100));
                }
                compare_bones(bench, player, std::format("{} anim {} frame {}", name, range.anim, frame));
            }
        }
    }
    bench.m.remove_hook(hook);
    std::string text;
    for (const auto& [ticks, count] : waits) text += std::format(" {} times {} ticks,", count, ticks);
    std::printf("  the original waited%s\n", text.c_str());
    finish(bench, "animation sets", 3000);
}

// The matrices of all bones, of everybody in several levels and with random fields.
SH_TEST(bones_equal_the_original) {
    int compared = 0, different = 0;
    for (const char* level : {"SPORT1", "SPORT2", "DESERT1", "CITY1", "FORT1"}) {
        ActorBench bench(level);
        play(bench, 800, 8, [&] {
            for (const u32 address : bench.found()) {
                if (bench.skin(address) == nullptr) continue;
                compare_bones(bench, address, std::string(level) + " as it is");
                if (pick(0, 3) != 0) continue;
                for (const char* field : {"look_bone", "second_look_bone", "torso_bone", "scaled_bone", "root_bone"}) {
                    bench.set(address, field, pick(0, 12));
                }
                bench.set(address, "upper_body_bone_limit", pick(0, 10));
                bench.set(address, "no_frame_blend", pick(0, 3) == 0 ? 1 : 0);
                bench.set(address, "vertical_root_motion", pick(0, 1));
                const auto turn = [&](u32 offset, s32 low, s32 high) {
                    for (u32 i = 0; i < 6; i += 2) bench.m.w16(address + offset + i, number(pick(low, high)));
                };
                turn(0x2F0, -4096, 4096);                                    // look_rot
                turn(0x2F8, -4096, 4096);                                    // second_look_rot
                turn(0x308, -4096, 4096);                                    // torso_rot
                turn(0x350, 0, 8192);                                        // bone_scale
                // The upper body: some frame up to that of the whole.
                const s32 whole = bench.m.rs32(address + 0x2A4) >> 8;
                bench.m.w32(address + 0x2AC, number(pick(0, std::max(whole, 0)) * 0x100 + pick(0, 0xFF)));
                bench.m.w32(address + 0x2B0, number(pick(0, std::max(whole, 0)) * 0x100));
                bench.refresh();
                compare_bones(bench, address, std::string(level) + " with random fields");
            }
        });
        std::printf("  %s: %d bones, %d different\n", level, bench.compared, bench.different);
        compared += bench.compared;
        different += bench.different;
    }
    SH_CHECK(compared > 10000);
    SH_CHECK(different == 0);
}

// What hangs on another actor lets go: place and rotation in the world, the lists of children.
SH_TEST(detach_equals_the_original) {
    int compared = 0;
    for (const char* level : {"SPORT2", "DESERT1", "CITY1", "FORT1"}) {
        ActorBench bench(level);
        play(bench, 400, 4, [&] {
            const std::vector<u8> memory = bench.m.save();
            const std::vector<u32> found = bench.found();
            for (const u32 address : found) {
                const u32 parent = bench.m.r32(address + 0x24);
                if (parent == 0) continue;
                for (u32 i = 0; i < 6; i += 2) bench.m.w16(parent + 0x23C + i, number(pick(-4096, 4096)));
                bench.refresh();
                bench.compare(
                    level, address,
                    [&] {
                        bench.m.w32(bench.m.relocate(0x800CDC64), address + 0x10);
                        bench.o.call(0x80066300, {});
                        return 0;
                    },
                    [&](Actor& a) {
                        actors(bench.o.world).detach(a);
                        return 0;
                    });
                bench.m.restore(memory);
                bench.refresh();
            }
        });
        finish(bench, level, 80);
        compared += bench.compared;
    }
    SH_CHECK(compared > 400);
}

// Senses, turning, looking, animation, shots and sounds of everybody who has the generic update.
SH_TEST(generic_update_equals_the_original) {
    int compared = 0, different = 0;
    for (const char* level : {"SPORT1", "SPORT2", "DESERT1", "DESRTANT", "CITY1", "SPIRE1", "FORT1"}) {
        ActorBench bench(level);
        play(bench, 600, 3, [&] {
            const std::vector<u8> memory = bench.m.save();
            const auto all = [&](const char* how) {
                for (const u32 address : bench.found()) {
                    const u32 update = bench.m.r32(address + 0xA0);
                    if (update != bench.m.relocate(0x8004BE8C) && update != bench.m.relocate(0x8004BE64)) continue;
                    if (bench.get(address, "being_removed") != 0) continue;
                    bench.compare(
                        std::string(level) + how, address,
                        [&] {
                            bench.o.call(0x8004BE8C, {address});
                            return 0;
                        },
                        [&](Actor& a) {
                            update_generic_actor(bench.o.world, a);
                            return 0;
                        });
                }
            };
            all("");
            // Again with senses and targets they do not have now.
            const std::vector<u32> found = bench.found();
            for (const u32 address : found) {
                bench.m.w32(address + 0x37C, number(pick(0, 0xFF) | (pick(0, 1) == 0 ? 0 : pick(0, 0xFF) << 16)));
                for (const u32 target : {0x1A8u, 0x1BCu, 0x1D0u}) {
                    const u32 other = found[static_cast<std::size_t>(pick(0, static_cast<s32>(found.size()) - 1))];
                    const s32 way = pick(0, 2);
                    bench.m.w32(address + target, way == 2 ? other : number(way));
                    for (u32 i = 4; i < 16; i += 4) {
                        bench.m.w32(address + target + i, number(way == 1 ? pick(-4096, 4096) : pick(-20000, 20000)));
                    }
                    bench.m.w32(address + target + 16, number(pick(0, 12)));
                }
                bench.m.w16(address + 0x23E, number(pick(0, 4095)));
            }
            bench.refresh();
            all(" with random senses");
            bench.m.restore(memory);
        });
        finish(bench, level, 100);
        compared += bench.compared;
        different += bench.different;
    }
    SH_CHECK(different == 0);
    SH_CHECK(compared > 2000);
}

// The polygons of an own mesh or a rigid model as the original has them.
std::vector<OwnMesh::Triangle> original_mesh(oracle::Machine& m, u32 model) {
    std::vector<OwnMesh::Triangle> out;
    u32 at = model + m.r32(model + 0x74);
    for (const u32 type : {1u, 3u}) {
        const u32 stride = type == 1 ? 0x2C : 0x38;
        for (s32 n = m.rs32(model + 0x1C + type * 4); n > 0; --n, at += stride) {
            OwnMesh::Triangle& piece = out.emplace_back();
            for (u32 i = 0; i < 3; ++i) {
                piece.corners[i] = {m.rs16(at + 8 + i * 8), m.rs16(at + 10 + i * 8), m.rs16(at + 12 + i * 8)};
                piece.colors[i] = m.r32(at + 0x20 + i * 4) & 0xFFFFFF;
                if (type == 1) continue;
                piece.uv[i * 2] = m.r8(at + 0x2C + i * 4);
                piece.uv[i * 2 + 1] = m.r8(at + 0x2D + i * 4);
            }
        }
    }
    return out;
}

// Breaking apart and tint: of the frozen pose of a body with bones and of rigid models.
SH_TEST(own_meshes_equal_the_original) {
    int compared = 0, different = 0;
    for (const char* level : {"SPORT2", "DESERT1", "CITY1", "FORT1"}) {
        ActorBench bench(level);
        ActorSystem& system = actors(bench.o.world);
        const std::vector<u8> memory = bench.m.save();
        bool colors = true;
        const auto compare = [&](Actor& actor, u32 model, const std::string& what) {
            const std::vector<OwnMesh::Triangle> theirs = original_mesh(bench.m, model);
            const OwnMesh* mesh = system.editable_mesh(actor);
            const std::string name = std::format("{} {} {}", level, system.model_name(actor), what);
            ++bench.compared;
            if (mesh == nullptr || mesh->triangles.size() != theirs.size()) {
                bench.difference(std::format("{}: {} polygons instead of {}", name,
                                             mesh != nullptr ? static_cast<int>(mesh->triangles.size()) : -1,
                                             theirs.size()));
                return;
            }
            // Scripts may have changed the colours of a model's polygons; the port keeps those apart (LevelParts).
            if (what == "at first") {
                colors = true;
                for (std::size_t i = 0; i < theirs.size(); ++i) {
                    colors = colors && mesh->triangles[i].colors == theirs[i].colors;
                }
            }
            for (std::size_t i = 0; i < theirs.size(); ++i) {
                const OwnMesh::Triangle &a = mesh->triangles[i], &b = theirs[i];
                if (a.corners == b.corners && (!colors || a.colors == b.colors)) continue;
                bench.difference(std::format("{}: polygon {} of {}: {} {} {} {:06X} instead of {} {} {} {:06X}", name,
                                             i, theirs.size(), a.corners[0].x, a.corners[0].y, a.corners[0].z,
                                             a.colors[0], b.corners[0].x, b.corners[0].y, b.corners[0].z, b.colors[0]));
                return;
            }
        };
        const std::vector<u32> found = bench.found();
        for (const u32 address : found) {
            Actor& actor = bench.ported(address);
            const bool has_bones = bench.skin(address) != nullptr;
            if (!has_bones && system.data(actor).rigid == nullptr) continue;
            for (s32 mode = 0; mode < 4; ++mode) {
                bench.m.restore(memory);
                bench.refresh();
                bench.m.scratch_reset();
                system.restore_mesh(actor);
                if (has_bones) {
                    bench.o.call(0x8005045C, {address, 0});
                    system.freeze_pose(actor);
                }
                u32 model = has_bones ? bench.m.r32(address + 0x74) : bench.m.r32(bench.m.r32(address + 0x64) + 0x58);
                compare(actor, model, "at first");
                bench.m.w32(bench.m.relocate(0x800CDC64), address + 0x10);
                bench.m.cpu.r[23] = bench.m.scratch_alloc(0x100);  // the script that calls
                const std::array<s32, 4> args{mode, pick(-10, 60), mode == 1 ? pick(-100, 300) : pick(-60, 60),
                                              pick(-60, 60)};
                for (int step = 0; step < 4; ++step) {
                    for (u32 i = 0; i < 4; ++i) bench.m.w32(kArguments + i * kArgumentSize, number(args[i]));
                    bench.o.call(0x80085E34, {});
                    system.shatter(actor, args[0], args[1], args[2], args[3]);
                    compare(actor, model, std::format("way {} step {}", mode, step));
                }
                const std::array<s32, 4> tint{pick(0, 255), pick(0, 255), pick(0, 255), pick(0, 2)};
                for (u32 i = 0; i < 4; ++i) bench.m.w32(kArguments + i * kArgumentSize, number(tint[i]));
                bench.m.w32(bench.m.relocate(0x800CDEFC), 4);
                bench.o.call(0x80085CE4, {});
                system.tint_mesh(actor, tint[0], tint[1], tint[2], tint[3]);
                compare(actor, model, "tinted");
                if (!has_bones) system.forget_mesh(actor.model);
            }
        }
        bench.m.restore(memory);
        std::printf("  %s: %d meshes, %d different\n", level, bench.compared, bench.different);
        compared += bench.compared;
        different += bench.different;
    }
    SH_CHECK(compared > 500);
    SH_CHECK(different == 0);
}

// Who is drawn, in the order of the drawing: each time after the original has drawn.
SH_TEST(visibility_equals_the_original) {
    int compared = 0, different = 0;
    for (const char* level : {"SPORT1", "SPORT2", "DESERT1", "DESRTSWM", "CITY1", "FORT1"}) {
        ActorBench bench(level);
        const u32 view = bench.m.relocate(0x801F4788);
        // Building the matrix of the view also reads the pad.
        bool quiet = false;
        std::vector<int> hooks;
        for (const u32 pad : {0x800618E0u, 0x8003B468u}) {
            hooks.push_back(bench.m.on_call(bench.m.relocate(pad), [&](oracle::Machine&) { return quiet; }));
        }
        play(bench, 300, 3, [&] {
            if (bench.o.number(0x800CCD0C) != 0) return;  // the game does not draw while it puts the player back
            const std::vector<u8> memory = bench.m.save();
            // Some look elsewhere, some are hidden.
            for (const u32 address : bench.found()) {
                if (pick(0, 5) == 0) bench.m.w16(address + 0x484, 1);
                if (pick(0, 5) == 0) bench.m.w16(address + 0x482, number(pick(0, 3)));
            }
            bench.refresh();
            const u32 game = bench.m.game();
            quiet = true;
            bench.o.call(0x8003AC8C, {0, 0, view});
            quiet = false;
            for (const char* load : {"SetRotMatrix", "SetTransMatrix"}) bench.m.call(bench.m.address_of(load), {view});
            bench.o.call(0x8003F114, {view, bench.m.r32(game + 0x44)});
            actors(bench.o.world).tick();
            for (const u32 address : bench.found()) {
                ++bench.compared;
                const s32 own = bench.get(address, "on_screen"), theirs = bench.m.rs16(address + 0x47E);
                if (own == theirs && bench.get(address, "new_flags") == bench.m.rs16(address + 0x482)) continue;
                const Actor& a = bench.ported(address);
                bench.difference(std::format("{} tick {} {:08X} {} on screen {} instead of {}, at {} {} {}, parent {}",
                                             level, bench.m.ticks(), address, actors(bench.o.world).model_name(a), own,
                                             theirs, a.pos.x, a.pos.y, a.pos.z, a.parent ? 1 : 0));
            }
            bench.m.restore(memory);
        });
        for (const int hook : hooks) bench.m.remove_hook(hook);
        finish(bench, level, 200);
        compared += bench.compared;
        different += bench.different;
    }
    SH_CHECK(compared > 4000);
    SH_CHECK(different == 0);
}

// Where the original draws each actor, and the gun and the jetpack in the hands of a body: the matrices its drawing gets
// against the list for the view.
SH_TEST(draw_list_equals_the_original) {
    int compared = 0, different = 0;
    for (const char* level : {"SPORT1", "SPORT2", "DESERT1", "DESRTSWM", "CITY1", "CITY3", "FORT1", "FORT5"}) {
        ActorBench bench(level);
        const u32 view = bench.m.relocate(0x801F4788);
        std::unique_ptr<ActorDrawList> list;
        const auto check = [&](oracle::Machine& m) {
            const u32 address = m.arg(0), matrix = m.arg(1);
            if (list == nullptr) {
                bench.refresh();
                for (const u32 a : bench.found()) bench.ported(a).not_drawn = 0;
                list = std::make_unique<ActorDrawList>();
                list->capture(bench.o.world);
            }
            const Actor& actor = bench.ported(address);
            const DrawnActor* drawn = list->find(actor.self);
            ++bench.compared;
            if (drawn == nullptr) {
                bench.difference(std::format("{} is not in the list", actors(bench.o.world).model_name(actor)));
                return false;
            }
            const auto rotation = [&](u32 at, std::size_t r, std::size_t c) {
                return static_cast<float>(m.rs16(at + static_cast<u32>(r * 3 + c) * 2)) / 4096.f;
            };
            const u32 camera = m.game() + 0x14;
            float turned = 0, moved = 0;
            for (std::size_t r = 0; r < 3; ++r) {
                float at = 0;
                for (std::size_t i = 0; i < 3; ++i) {
                    const float eye = drawn->screen_space ? 0.f : static_cast<float>(m.rs32(camera + static_cast<u32>(i) * 4));
                    const float turn = drawn->screen_space ? (r == i ? 1.f : 0.f) : rotation(view, r, i);
                    at += turn * (drawn->now.translation[i] - eye);
                    float value = 0;
                    for (std::size_t k = 0; k < 3; ++k) {
                        const float turn_k = drawn->screen_space ? (r == k ? 1.f : 0.f) : rotation(view, r, k);
                        value += turn_k * drawn->now.rotation[k][i];
                    }
                    turned = std::max(turned, std::abs(value - rotation(matrix, r, i)));
                }
                moved = std::max(moved, std::abs(at - static_cast<float>(m.rs32(matrix + 0x14 + static_cast<u32>(r) * 4))));
            }
            if (turned > 0.02f || moved > 12.f) {
                bench.difference(std::format("{} tick {} {}: turned by {:.3f}, {:.1f} away", level, m.ticks(),
                                             actors(bench.o.world).model_name(actor), turned, moved));
            }
            return false;
        };
        std::vector<int> hooks;
        for (const u32 draw : {0x8004FE88u, 0x80085AE4u}) hooks.push_back(bench.m.on_call(bench.m.relocate(draw), check));
        // The walk of docs/ORACLE.md: it swims in some of these levels.
        std::map<u32, u16> buttons;
        std::ifstream recorded(std::string(BL_WORK_DIR "/reference/") + level + "/walk.txt");
        for (std::string line; std::getline(recorded, line);) {
            u32 tick = 0, held = 0;
            if (std::sscanf(line.c_str(), "%u %x", &tick, &held) == 2) buttons[tick] = static_cast<u16>(held);
        }
        for (u32 tick = bench.m.ticks(); tick < 700; tick = bench.m.ticks()) {
            const auto next = buttons.upper_bound(tick);
            if (next != buttons.begin()) bench.m.set_input({std::prev(next)->second});
            bench.m.run_ticks(1);
            list.reset();
        }
        for (const int hook : hooks) bench.m.remove_hook(hook);
        finish(bench, level, 500);
        compared += bench.compared;
        different += bench.different;
    }
    SH_CHECK(compared > 10000);
    SH_CHECK(different == 0);
}

// New actors of every model that is loaded in some levels: sizes, character, standard values.
SH_TEST(new_actors_equal_the_original) {
    int compared = 0, different = 0;
    for (const char* level : {"SPORT1", "SPORT2", "SPORT3", "DESERT1", "DESRTANT", "DESRTSWM", "CITY1", "CITY3",
                              "SPIRE1", "FORT1", "FORT5", "FORT7", "FORT8"}) {
        ActorBench bench(level);
        ActorSystem& system = actors(bench.o.world);
        std::map<std::string, int> names{{"", 0}};
        for (const u32 address : bench.found()) {
            if (const u32 model = bench.m.r32(address + 0x64); model != 0) ++names[bench.m.string_at(model + 0x1C, 8)];
        }
        for (const auto& [name, count] : names) {
            for (const u32 parent : {0u, bench.m.player()}) {
                const u32 text = bench.m.scratch_alloc(16);
                bench.m.write_block(text, name.data(), name.size());
                const u32 theirs = bench.o.call(0x8003F728, {parent, text});
                Actor& ours = system.create(name, parent != 0 ? &bench.ported(parent) : nullptr);
                std::string problems;
                for (const FieldInfo& field : fields_of(StructId::Actor)) {
                    if (field.original_offset < 0 || field.type == FieldType::Ref || field.type == FieldType::Name)
                        continue;
                    if (field.name == "first_script" || field.name == "home_pos_x" || field.name == "home_pos_z")
                        continue;
                    const s32 wanted = bench.original_value(field, theirs), own = read_field(&ours, field);
                    ++bench.compared;
                    if (own != wanted) problems += std::format(" {} = {} instead of {}", field.name, own, wanted);
                }
                if (!problems.empty()) bench.difference(std::format("{} {}:{}", level, name, problems));
            }
        }
        std::printf("  %s: %d models, %d values, %d different\n", level, static_cast<int>(names.size()) - 1,
                    bench.compared, bench.different);
        compared += bench.compared;
        different += bench.different;
    }
    SH_CHECK(compared > 10000);
    SH_CHECK(different == 0);
}

}  // namespace
}  // namespace blasto::test
