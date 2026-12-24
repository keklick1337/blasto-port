// The level part against the original's own functions, on random questions in real levels.
#include "original.h"

#include "game/actors/actors.h"

#include <cstdio>
#include <format>
#include <random>

using namespace blasto;

namespace {

constexpr std::array kLevels = {"SPORT1", "CITY1", "DESERT1", "SPIRE1", "FORT1", "SPORT3", "CITY3", "FORT7"};

std::mt19937 generator(20261223);
s32 pick(s32 low, s32 high) { return std::uniform_int_distribution<s32>(low, high)(generator); }
bool chance(int percent) { return pick(0, 99) < percent; }
std::string text(const Vec3i& v) { return std::format("({} {} {})", v.x, v.y, v.z); }

// A direction of any length: most are as long as a movement, some as a shot.
Vec3i direction() {
    const s32 length = chance(50) ? 300 : chance(60) ? 3000 : 12000;
    Vec3i d{pick(-length, length), pick(-length, length), pick(-length, length)};
    if (chance(20)) d.x = d.z = 0;
    if (chance(20)) d.y = 0;
    return d;
}

struct Place {
    LevelInstance* level;
    s32 cell_x, cell_z;
};
std::vector<Place> loaded_cells(World& world) {
    std::vector<Place> out;
    for (LevelInstance* level = world.level(world.first_level()); level; level = world.level(level->next)) {
        LevelData& data = *levels(world).data(level->self);
        for (s32 z = 0; z < data.rows(); ++z) {
            for (s32 x = 0; x < data.columns(); ++x) {
                if (data.cell(x, z) != nullptr && !data.cell(x, z)->triangles.empty()) out.push_back({level, x, z});
            }
        }
    }
    return out;
}

// Does the segment end in a row that no level has? What the original reads there is no cell.
bool ends_outside(World& world, const Vec3i& pos, const Vec3i& dir) {
    for (const LevelInstance* level = world.level(world.first_level()); level; level = world.level(level->next)) {
        const fmt::Level& file = levels(world).data(level->self)->geometry->file;
        const s32 x = (pos.x + dir.x + level->offset.x - file.origin.x) / file.cell_width;
        const s32 z = (pos.z + dir.z + level->offset.z - file.origin.z) / file.cell_depth;
        if (z * file.columns + x < 0 || z * file.columns + x >= file.columns * file.rows) return true;
    }
    return false;
}

// A point near a random polygon.
Vec3i near_polygon(World& world, const std::vector<Place>& cells) {
    const Place& place = cells[static_cast<std::size_t>(pick(0, static_cast<s32>(cells.size()) - 1))];
    const LevelData& data = *levels(world).data(place.level->self);
    const fmt::Level& file = data.geometry->file;
    const auto& triangles = data.cell(place.cell_x, place.cell_z)->triangles;
    const auto& v = triangles[static_cast<std::size_t>(pick(0, static_cast<s32>(triangles.size()) - 1))].vertices;
    const auto block = [](s32 corner) { return ((corner + 0x100000) & ~0x3FFF) - 0x100000; };
    const s32 a = pick(0, 4096), b = pick(0, 4096 - a), c = 4096 - a - b;
    const auto mix = [&](s32 x, s32 y, s32 z) { return (x * a + y * b + z * c) / 4096; };
    const s32 away = chance(50) ? 150 : 1500;
    return {block(file.origin.x + place.cell_x * file.cell_width) + mix(v[0].x, v[1].x, v[2].x) -
                place.level->offset.x + pick(-away, away),
            mix(v[0].y, v[1].y, v[2].y) - place.level->offset.y + pick(-away, away),
            block(file.origin.z + place.cell_z * file.cell_depth) + mix(v[0].z, v[1].z, v[2].z) -
                place.level->offset.z + pick(-away, away)};
}

struct Tally {
    const char* what;
    int count = 0, hits = 0, wrong = 0;
    void differ(const std::string& how) {
        if (++wrong <= 3) std::printf("  %s: %s\n", what, how.c_str());
    }
    ~Tally() { std::printf("  %-14s %6d cases, %6d hits, %d wrong\n", what, count, hits, wrong); }
};

template <class F>
void in_every_level(F&& test) {
    for (const char* name : kLevels) {
        std::printf("%s\n", name);
        test::Original original(name);
        test(original);
    }
}

}  // namespace

SH_TEST(level_original_polygons_after_loading) {
    in_every_level([](test::Original& o) {
        std::printf("  %d polygons, %d changed by scripts, %d wrong\n", o.polygons, o.changed_polygons,
                    o.wrong_polygons);
        SH_CHECK(o.polygons > 0 && o.wrong_polygons == 0);
    });
}

SH_TEST(level_original_segments_against_levels) {
    in_every_level([](test::Original& o) {
        Tally tally{"cast_level"};
        int touches = 0;
        const std::vector<Place> cells = loaded_cells(o.world);
        const u32 pos_at = o.m.scratch_alloc(16), dir_at = o.m.scratch_alloc(16);
        for (int i = 0; i < 20000; ++i) {
            // Half of them as the player asks: with the nearest polygon of a tagged object.
            const bool parts = chance(50);
            o.m.w32(o.m.relocate(0x800CDD64), parts);
            const Vec3i pos = near_polygon(o.world, cells);
            const Vec3i dir = direction();
            constexpr s32 kKinds[] = {1, 3, 4, 8, 16, 32};
            const s32 kind = kKinds[pick(0, 5)];
            o.write(pos_at, pos);
            o.write(dir_at, dir);
            o.m.w32(o.m.relocate(0x800CDD38), 0);
            o.m.w32(o.m.relocate(0x800CDD7C), 0xFFFFFF);
            const u32 key = o.call(0x80059A3C, {pos_at, dir_at, static_cast<u32>(kind), 0});
            const s32 x = o.number(0x800CDC24), z = o.number(0x800CDC28);
            const u32 level = o.global(0x800CDE04);
            const Vec3i cut = o.vector(dir_at);

            Vec3i ours = dir;
            TouchedPart touched;
            CastOptions options;
            if (parts) options.touched = &touched;
            const CastHit hit = collision(o.world).cast_level(pos, ours, kind, options);
            ++tally.count;
            tally.hits += key != 0;
            bool same = ours == cut && (key != 0) == static_cast<bool>(hit) &&
                        hit.soft_floor.value_or(0xFFFFFF) == o.number(0x800CDD7C) &&
                        (hit.off_level == (o.number(0x800CDD84) != 0) || ends_outside(o.world, pos, dir));
            if (same && key != 0) {
                same = hit.triangle == o.level_key(key, level, x, z) && hit.cell_x == x && hit.cell_z == z &&
                       hit.level == o.mirror.ref(level);
            }
            if (parts) {
                const s32 distance = o.number(0x801F43BC);
                same = same && touched.distance == distance;
                const TaggedObject* object = o.world.tagged_object(touched.object);
                if (same && distance < 0x3FFFFFFF) {
                    ++touches;
                    const u32 theirs = o.global(0x801F43B4);
                    same = object != nullptr && object->tag == o.m.rs32(theirs + 0x28) &&
                           object->id == o.m.rs32(theirs + 0x2C) && touched.part == o.number(0x801F43A0) &&
                           touched.pos == o.vector(o.m.relocate(0x801F43A4));
                    if (!same)
                        std::printf("  touched part %d %s, original %d %s\n", touched.part, text(touched.pos).c_str(),
                                    o.number(0x801F43A0), text(o.vector(o.m.relocate(0x801F43A4))).c_str());
                }
            }
            if (!same) {
                tally.differ(std::format(
                    "{} {} kind {}: {} {:x} soft {} off {}, original {} {:x} soft {} off {}", text(pos), text(dir),
                    kind, text(ours), hit.triangle, hit.soft_floor.value_or(0xFFFFFF), hit.off_level, text(cut),
                    key != 0 ? o.level_key(key, level, x, z) : 0, o.number(0x800CDD7C), o.number(0x800CDD84)));
            }
        }
        o.m.scratch_reset();
        std::printf("  %d of tagged objects\n", touches);
        SH_CHECK(tally.wrong == 0 && tally.hits > 500);
    });
}

SH_TEST(level_original_segments_against_objects) {
    in_every_level([](test::Original& o) {
        Tally tally{"cast_actor"};
        std::vector<Actor*> rigid;
        for (Actor* a = o.world.actor(o.world.game().all_actors); a; a = o.world.actor(a->next_actor)) {
            if (actors(o.world).data(*a).rigid != nullptr) rigid.push_back(a);
        }
        if (rigid.empty()) return;
        const u32 pos_at = o.m.scratch_alloc(16), dir_at = o.m.scratch_alloc(16);
        o.m.w32(o.m.relocate(0x800CDD64), 0);
        for (int i = 0; i < 6000; ++i) {
            Actor& target = *rigid[static_cast<std::size_t>(pick(0, static_cast<s32>(rigid.size()) - 1))];
            const u32 address = o.mirror.address(target.self);
            target.rot = chance(30) ? Vec3s{} : Vec3s{0, static_cast<s16>(pick(0, 4095)), 0};
            if (chance(30)) target.rot.x = static_cast<s16>(pick(0, 4095));
            o.m.w16(address + 0x23C, static_cast<u32>(target.rot.x));
            o.m.w16(address + 0x23E, static_cast<u32>(target.rot.y));
            o.m.w16(address + 0x240, static_cast<u32>(target.rot.z));
            const s32 around = std::max<s32>(target.radius, 100);
            const Vec3i pos{target.pos.x + pick(-around, around), target.pos.y + pick(-around, around),
                            target.pos.z + pick(-around, around)};
            const Vec3i dir{pick(-around, around), pick(-around, around), pick(-around, around)};
            constexpr s32 kKinds[] = {1, 3, 4, 8, 16, 32};
            const s32 kind = kKinds[pick(0, 5)];
            o.write(pos_at, pos);
            o.write(dir_at, dir);
            o.m.w32(o.m.relocate(0x800CDD38), 0);
            const u32 polygon = o.call(0x8005AD00, {address, pos_at, dir_at, static_cast<u32>(kind), 0});
            const Vec3i cut = o.vector(dir_at);
            Vec3i ours = dir;
            const CastHit hit = collision(o.world).cast_actor(target, pos, ours, kind);
            const s32 key = polygon != 0 ? o.object_key(polygon, address) : 0;
            ++tally.count;
            tally.hits += key != 0;
            if (ours != cut || hit.triangle != key) {
                tally.differ(std::format("{} rot {} {} {} {} {} kind {}: {} {:x}, original {} {:x}",
                                         actors(o.world).model_name(target), target.rot.x, target.rot.y, target.rot.z,
                                         text(pos), text(dir), kind, text(ours), hit.triangle, text(cut), key));
            }
        }
        o.m.scratch_reset();
        SH_CHECK(tally.wrong == 0);
    });
}

SH_TEST(level_original_vectors_and_angles) {
    test::Original o("SPORT1");
    Tally tally{"numbers"};
    const u32 a_at = o.m.scratch_alloc(16), b_at = o.m.scratch_alloc(16), c_at = o.m.scratch_alloc(16);
    const auto same = [&](const char* name, s32 ours, u32 theirs) {
        ++tally.count;
        if (ours != static_cast<s32>(theirs))
            tally.differ(std::format("{}: {} not {}", name, ours, static_cast<s32>(theirs)));
    };
    const auto number = [] {
        constexpr s32 kSizes[] = {20, 4096, 40000, 2000000};
        const s32 size = kSizes[pick(0, 3)];
        return pick(-size, size);
    };
    const auto angle = [] { return static_cast<s16>(chance(90) ? pick(-4096, 8191) : pick(-32768, 32767)); };
    const auto u = [](s32 value) { return static_cast<u32>(value); };
    const auto write16 = [&](u32 at, const Vec3s& v) {
        o.m.w16(at, u(v.x)), o.m.w16(at + 2, u(v.y)), o.m.w16(at + 4, u(v.z));
    };
    for (int i = 0; i < 5000; ++i) {
        const s32 x = number(), y = number(), t = pick(0, 4096);
        const s32 range = chance(80) ? 4096 : pick(2, 9000);
        same("angle_difference", angle_difference(x, y, range), o.call(0x80041810, {u(x), u(y), u(range)}));
        same("heading_of", heading_of(x, y), o.call(0x80041C48, {u(x), u(y)}));
        same("lerp_fixed", lerp_fixed(x, y, t), o.call(0x80041D04, {u(x), u(y), u(t)}));
        const Vec3i a{number(), number(), number()};
        // The distances have a limit for each axis.
        const s32 edge = (chance(50) ? 0x684C : 0x7FFF) + pick(-2, 2);
        const Vec3i b = chance(10) ? Vec3i{a.x + (chance(50) ? edge : -edge), a.y, a.z + pick(-9, 9)}
                        : chance(50)
                            ? Vec3i{a.x + pick(-30000, 30000), a.y + pick(-30000, 30000), a.z + pick(-30000, 30000)}
                            : Vec3i{number(), number(), number()};
        o.write(a_at, a);
        o.write(b_at, b);
        same("distance_squared", distance_squared(a, b), o.call(0x80041AA4, {a_at, b_at}));
        same("distance_squared_flat", distance_squared_flat(a, b), o.call(0x80041B8C, {a_at, b_at}));

        const Vec3s rot{angle(), angle(), angle()};
        const s16 from = angle(), to = angle();
        same("lerp_angle", lerp_angle(from, to, t), o.call(0x80041D28, {u(from), u(to), u(t)}));
        const s32 length = number() / 8;
        Vec3i ours = a;
        o.write(c_at, a);
        o.call(0x8005B520, {u(rot.x), u(rot.y), u(rot.z), u(length), c_at});
        add_rotated_forward(ours, rot, length);
        const Vec3i forward = o.vector(c_at);
        same("forward x", ours.x, u(forward.x));
        same("forward y", ours.y, u(forward.y));
        same("forward z", ours.z, u(forward.z));
        ours = a;
        const Vec3s offset{static_cast<s16>(pick(-3000, 3000)), static_cast<s16>(pick(-3000, 3000)),
                           static_cast<s16>(pick(-3000, 3000))};
        o.write(c_at, a);
        write16(a_at, offset);
        write16(b_at, rot);
        o.call(0x8005B63C, {c_at, a_at, b_at});
        add_rotated(ours, offset, rot);
        const Vec3i moved = o.vector(c_at);
        same("add_rotated x", ours.x, u(moved.x));
        same("add_rotated y", ours.y, u(moved.y));
        same("add_rotated z", ours.z, u(moved.z));
    }
    o.m.scratch_reset();
    SH_CHECK(tally.wrong == 0);
}
