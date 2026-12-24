// From one main level through a connecting part into the next one, as LEVELS.LK joins them.
#include "disc_world.h"
#include "game/level/collision.h"

#include <cstdio>
#include <string>

using namespace blasto;

namespace {

bool leads(const fmt::LevelLink& line, std::string_view from, std::string_view to) {
    return (line.link_id != 2 && line.from == from && line.to == to) ||
           (line.link_id != 1 && line.to == from && line.from == to);
}

class Walker {
public:
    explicit Walker(const DataSource& source, s32 level) : world_(source) {
        levels(world_).begin_level(level);
        wait(200);  // the first hint stops the game for five seconds
    }

    void wait(int ticks) {
        for (int i = 0; i < ticks; ++i, ++tick_) {
            // Whoever falls too far or dies is put back: only the place counts here.
            const Vec3i& at = world_.actor(world_.player(0).actor)->pos;
            if (held_ && (std::abs(at.x - place_.x) > 1000 || std::abs(at.y - place_.y) > 1000 ||
                          std::abs(at.z - place_.z) > 1000)) {
                put(place_);
            }
            // Nothing is loaded or unloaded under a player who falls or dies, and some of these places have no floor.
            const PlayerMotionLinks& links = collision(world_).links(0);
            *links.in_air = 0;
            *links.death = 0;
            world_.tick({});
        }
    }
    // In steps: farther than 46340 the original's squares of distances overflow, and nothing is unloaded.
    void go(const Vec3i& place) {
        const Vec3i from = world_.actor(world_.player(0).actor)->pos;
        const Vec3i way{place.x - from.x, place.y - from.y, place.z - from.z};
        const s32 steps = std::max({std::abs(way.x), std::abs(way.y), std::abs(way.z)}) / 10000 + 1;
        held_ = true;
        for (s32 i = 1; i <= steps; ++i) {
            place_ = {from.x + way.x / steps * i, from.y + way.y / steps * i, from.z + way.z / steps * i};
            put(place_);
            wait(i < steps ? 15 : 90);
        }
    }
    std::string loaded() const {
        std::string names;
        for (const LevelInstance* l = world_.level(world_.first_level()); l != nullptr; l = world_.level(l->next)) {
            names += (names.empty() ? "" : " ") + std::string(level_name(l->level_id));
        }
        return names;
    }
    const LevelData& data(std::string_view name) { return *levels(world_).data(levels(world_).find_level(name)->self); }
    LevelInstance* find(std::string_view name) { return levels(world_).find_level(name); }
    World& world() { return world_; }

private:
    void put(const Vec3i& place) {
        Actor& body = *world_.actor(world_.player(0).actor);
        body.pos = body.prev_pos = place;
        body.vel = {};
        body.health = 6000;
    }

    World world_;
    Vec3i place_{};
    bool held_ = false;
    int tick_ = 0;
};

Vec3i approach(const LevelData& data, const fmt::LevelLink& line) {
    return data.link_points[static_cast<std::size_t>(line.number + 100)];
}

// true: the player went all the way.
bool pass(const DataSource& source, const std::string& from, const fmt::LevelLink& in, const std::string& part,
          const fmt::LevelLink& out, const std::string& to) {
    std::printf("%s - %s - %s\n", from.c_str(), part.c_str(), to.c_str());
    Walker walker(source, level_id_from_name(from));
    const std::size_t meet_in = static_cast<std::size_t>(in.number);
    const std::size_t meet_out = static_cast<std::size_t>(out.number);

    walker.go(approach(walker.data(from), in));
    if (walker.loaded() != from + " " + part)
        return std::printf("  at the way in: %s\n", walker.loaded().c_str()), false;
    SH_CHECK(walker.data(part).link_points[meet_in] == walker.data(from).link_points[meet_in]);

    // Deep in the connecting part the level behind goes, and its other end is near enough for the next level.
    walker.go(approach(walker.data(part), in));
    walker.go(approach(walker.data(part), out));
    if (walker.loaded() != part + " " + to)
        return std::printf("  at the way out: %s\n", walker.loaded().c_str()), false;
    SH_CHECK(walker.data(part).link_points[meet_out] == walker.data(to).link_points[meet_out]);

    // Into the next level, straight away from the passage, until that is far enough behind to go.
    const Vec3i door = approach(walker.data(to), out);
    const Vec3i before = approach(walker.data(part), out);
    walker.go(door);
    const Vec3i way{door.x - before.x, 0, door.z - before.z};
    const s32 length = std::max({std::abs(way.x), std::abs(way.z), 1});
    for (int i = 1; i <= 6 && walker.find(part) != nullptr && walker.find(to) != nullptr; ++i) {
        walker.go({door.x + way.x * 3000 / length * i, door.y, door.z + way.z * 3000 / length * i});
    }
    const bool left_behind = walker.find(part) == nullptr;
    if (walker.find(to) != nullptr) walker.go(walker.find(to)->start_pos);
    // Near the start a connecting part may begin, even the same one.
    if ((!left_behind && walker.find(part) != nullptr) || walker.find(to) == nullptr ||
        !walker.loaded().starts_with(to)) {
        return std::printf("  in the next level: %s\n", walker.loaded().c_str()), false;
    }
    World& world = walker.world();
    SH_CHECK(world.game().level_id == level_id_from_name(to));
    SH_CHECK(world.player(0).level == world.first_level());
    // The collision and the actors of the new level are there.
    const Vec3i start = walker.find(to)->start_pos;
    const LevelData& data = walker.data(to);
    const LevelInstance& level = *walker.find(to);
    const fmt::Level& file = data.geometry->file;
    SH_CHECK(data.cell((start.x + level.offset.x - file.origin.x) / file.cell_width,
                       (start.z + level.offset.z - file.origin.z) / file.cell_depth) != nullptr);
    return true;
}

}  // namespace

SH_TEST(level_passages_between_main_levels) {
    const DataSource source = test::disc_source();
    const LevelTable table(source);
    GeometryCache files(source, table);
    const std::vector<fmt::LevelLink> lines = table.links();
    const auto on_disc = [&](const std::string& name) {  // some lines name levels that are not
        const s32 id = level_id_from_name(name);
        return id >= 0 && files.level(id) != nullptr;
    };
    const auto main_level = [&](const std::string& name) { return level_id_from_name(name) < 25; };
    int passages = 0;
    for (const fmt::LevelLink& in : lines) {
        for (const fmt::LevelLink& out : lines) {
            if (&in == &out) continue;
            for (const std::string& part : {in.from, in.to}) {
                const std::string& from = part == in.from ? in.to : in.from;
                if (part != out.from && part != out.to) continue;
                const std::string& to = part == out.from ? out.to : out.from;
                if (!on_disc(from) || !on_disc(part) || !on_disc(to)) continue;
                if (main_level(part) || !main_level(from) || !main_level(to) || from == to) continue;
                if (!leads(in, from, part) || !leads(out, part, to)) continue;
                SH_CHECK(pass(source, from, in, part, out, to));
                ++passages;
            }
        }
    }
    std::printf("%d passages\n", passages);
    SH_CHECK(passages > 0);
}
