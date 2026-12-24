// The movement of actors against the original: chains of moves of random actors at random places, everything they
// change compared after each.
#include "original.h"

#include "game/actors/actors.h"

#include <cstdio>
#include <cstdlib>
#include <format>
#include <map>
#include <random>

using namespace blasto;

namespace {

constexpr std::array kLevels = {"SPORT1", "CITY1", "DESERT1", "SPIRE1",  "FORT1",
                                "SPORT3", "CITY3", "FORT7",   "DESRTANT"};

std::mt19937 generator(4711);
s32 pick(s32 low, s32 high) { return std::uniform_int_distribution<s32>(low, high)(generator); }
bool chance(int percent) { return pick(0, 99) < percent; }

// Who pushes whom is the business of the weapons and the player; here every second actor is solid.
int calls = 0;
bool is_solid(const Actor& other) { return (other.self.index() & 1) != 0; }
bool answer(World&, Actor&, Actor& other, bool asking) {
    calls = calls * 31 + static_cast<int>(other.self.index() * 2) + (asking ? 1 : 0);
    return is_solid(other);
}

// A field of an actor in both worlds.
struct Field {
    s32 offset;
    int size;
};

class Moves {
public:
    explicit Moves(const char* level) : o(level), snapshot(o.m.save()), system(collision(o.world)) {
        for (Actor* a = o.world.actor(o.world.game().all_actors); a; a = o.world.actor(a->next_actor)) {
            all.push_back(a);
            addresses.push_back(o.mirror.address(a->self));
            before.push_back(*a);
        }
        for (const test::Mirror::Number& n : o.mirror.numbers()) values.push_back(test::Mirror::ported(n));
        motion_before = read_motion();
        for (LevelInstance* level = o.world.level(o.world.first_level()); level; level = o.world.level(level->next)) {
            const LevelData& data = *levels(o.world).data(level->self);
            for (s32 z = 0; z < data.rows(); ++z) {
                for (s32 x = 0; x < data.columns(); ++x) {
                    const LoadedCell* cell = data.cell(x, z);
                    if (cell == nullptr) continue;
                    for (const CollisionTriangle& t : cell->triangles) {
                        if (t.normal.y > 2000 && (t.flags & 0x100) == 0)
                            floors.push_back(world_position(*level, data, x, z, t));
                    }
                }
            }
        }
    }

    int cases = 0, wrong = 0;
    std::map<s32, int> results;

    void run(int count) {
        hook = o.m.on_call(o.m.relocate(0x8004B634), [this](oracle::Machine& m) {
            const Actor* other = o.world.actor(o.mirror.ref(m.arg(1)));
            their_calls = their_calls * 31 + static_cast<int>(other->self.index() * 2) + (m.arg(2) != 0 ? 1 : 0);
            m.set_result(is_solid(*other));
            return true;
        });
        for (int i = 0; i < count; ++i) one();
        o.m.remove_hook(hook);
        std::string text;
        for (const auto& [result, n] : results) text += std::format(" {}:{}", result, n);
        std::printf("  %d moves, results%s, %d broken numbers of the original, %d wrong\n", cases, text.c_str(),
                    o.broken_numbers, wrong);
    }

private:
    static Vec3i world_position(const LevelInstance& level, const LevelData& data, s32 x, s32 z,
                                const CollisionTriangle& t) {
        const fmt::Level& file = data.geometry->file;
        const auto block = [](s32 corner) { return ((corner + 0x100000) & ~0x3FFF) - 0x100000; };
        const auto& v = t.vertices;
        return {block(file.origin.x + x * file.cell_width) + (v[0].x + v[1].x + v[2].x) / 3 - level.offset.x,
                (v[0].y + v[1].y + v[2].y) / 3 - level.offset.y,
                block(file.origin.z + z * file.cell_depth) + (v[0].z + v[1].z + v[2].z) / 3 - level.offset.z};
    }

    PlayerMotion read_motion() {
        PlayerMotion motion;
        motion.carried = o.vector(o.m.relocate(0x800CE048));
        motion.floor_normal = o.vector(o.m.relocate(0x801F4210));
        for (u32 i = 0; i < 7; ++i) {
            const u32 at = o.m.relocate(0x801F7260) + i * 16;
            motion.places[i] = {o.vector(at), o.m.rs32(at + 12)};
        }
        motion.next_place = o.number(0x800CCD50);
        motion.stuck_frames = o.number(0x800CCD54);
        motion.level_id = o.number(0x800CCFA4);
        return motion;
    }

    template <class T>
    void set(Actor& actor, T Actor::* field, u32 offset, T value) {
        actor.*field = value;
        const u32 at = o.mirror.address(actor.self) + offset;
        if constexpr (std::is_same_v<T, Vec3i>) {
            o.write(at, value);
        } else if constexpr (std::is_same_v<T, Vec3s>) {
            o.m.w16(at, static_cast<u32>(value.x));
            o.m.w16(at + 2, static_cast<u32>(value.y));
            o.m.w16(at + 4, static_cast<u32>(value.z));
        } else if constexpr (std::is_same_v<T, EntityRef>) {
            o.m.w32(at, value ? o.mirror.address(value) : 0);
        } else if constexpr (sizeof(T) == 2) {
            o.m.w16(at, static_cast<u32>(value));
        } else {
            o.m.w32(at, static_cast<u32>(value));
        }
    }

    Vec3i near(const Vec3i& pos, s32 away) {
        return {pos.x + pick(-away, away), pos.y + pick(-away, away), pos.z + pick(-away, away)};
    }

    void restore() {
        o.m.restore(snapshot);
        for (std::size_t i = 0; i < all.size(); ++i) *all[i] = before[i];
        std::size_t i = 0;
        for (const test::Mirror::Number& n : o.mirror.numbers()) test::Mirror::store(n, values[i++]);
        for (std::size_t k = 0; k < all.size(); ++k) *all[k] = before[k];  // the contacts again
        system.motion(0) = motion_before;
        system.last_level() = o.mirror.ref(o.global(0x800CCF98));
        if (++since_events == 200) {  // nobody runs the scripts that would take the events
            since_events = 0;
        }
    }

    void one() {
        restore();
        const PlayerState& player = o.world.player(0);
        Actor& actor = chance(50) ? *o.world.actor(player.actor)
                                  : *all[static_cast<std::size_t>(pick(0, static_cast<s32>(all.size()) - 1))];
        const bool is_player = actor.self == player.actor;
        const Vec3i floor = floors[static_cast<std::size_t>(pick(0, static_cast<s32>(floors.size()) - 1))];
        Vec3i pos = near(floor, chance(60) ? 200 : 1200);
        if (chance(15)) pos = near(all[static_cast<std::size_t>(pick(0, static_cast<s32>(all.size()) - 1))]->pos, 400);
        const s16 yaw = static_cast<s16>(pick(0, 4095));
        set(actor, &Actor::rot, 0x23C, Vec3s{static_cast<s16>(chance(20) ? pick(-600, 600) : 0), yaw, 0});
        if (actor.width == 0) {
            set(actor, &Actor::width, 0x204, static_cast<s16>(pick(50, 400)));
            set(actor, &Actor::height, 0x206, static_cast<s16>(pick(50, 500)));
            set(actor, &Actor::depth, 0x208, static_cast<s16>(pick(50, 400)));
        }
        const s32 frame = pick(0, 2000);
        o.world.game().frame = frame;
        o.m.w32(o.m.game() + 0x60, static_cast<u32>(frame));

        // Sometimes it rides on something that has moved since.
        std::vector<Actor*> rigid;
        for (Actor* a : all) {
            if (actors(o.world).data(*a).rigid != nullptr && a != &actor && !a->parent) rigid.push_back(a);
        }
        if (chance(20) && !rigid.empty()) {
            Actor& platform = *rigid[static_cast<std::size_t>(pick(0, static_cast<s32>(rigid.size()) - 1))];
            set(platform, &Actor::pos, 0x1F4, near(floor, 100));
            set(platform, &Actor::moved, 0x214, Vec3i{pick(-50, 50), pick(-50, 90), pick(-50, 50)});
            pos = near(platform.pos, 200);
            const bool ledge = chance(20);
            set(actor, ledge ? &Actor::ledge_actor : &Actor::ground_actor, ledge ? 0x150u : 0x148u, platform.self);
            set(actor, ledge ? &Actor::ground_actor : &Actor::ledge_actor, ledge ? 0x148u : 0x150u, EntityRef{});
            set(actor, &Actor::platform, 0x458, platform.self);
            set(actor, &Actor::platform_pos, 0x438, near(platform.pos, 40));
            set(actor, &Actor::platform_rot, 0x450,
                Vec3s{platform.rot.x, static_cast<s16>(platform.rot.y + pick(-60, 60)), platform.rot.z});
            set(actor, &Actor::platform_offset, 0x448,
                Vec3s{static_cast<s16>(pick(-300, 300)), static_cast<s16>(pick(-300, 300)),
                      static_cast<s16>(pick(-300, 300))});
        }
        set(actor, &Actor::pos, 0x1F4, pos);
        set(actor, &Actor::prev_pos, 0x1E4, near(pos, 60));
        if (chance(30)) set(actor, &Actor::damage, 0x3E6, static_cast<s16>(pick(0, 1) * 100));
        if (chance(10)) set(actor, &Actor::collision_kind, 0x110, actor.collision_kind | 0x400);
        if (chance(30))
            set(actor, &Actor::local_vel, 0x234,
                Vec3s{static_cast<s16>(pick(-90, 90)), 0, static_cast<s16>(pick(-90, 90))});
        if (chance(30)) set(actor, &Actor::forward_speed, 0x384, static_cast<s16>(pick(-100, 200)));
        if (chance(5)) set(actor, &Actor::collision_wait, 0x16C, pick(0, 3));
        if (is_player && chance(20)) {
            const s32 mode = pick(0, 6);
            o.world.player(0).movement_mode = mode;
            o.m.w32(o.m.game() + 0x90, static_cast<u32>(mode));
        }
        constexpr s32 kMasks[] = {0x3,    0x7,    0x83,   0x87, 0x8F, 0x287, 0x28F, 0x203,
                                  0x1007, 0x1087, 0x1000, 0x2,  0x81, 0x4,   0x9};
        const s32 mask = chance(30) ? actor.collision_mask : kMasks[pick(0, static_cast<s32>(std::size(kMasks)) - 1)];
        const bool with_answers = chance(70);

        const int steps = pick(2, 7);
        std::string log = std::format("{} at {} {} {} yaw {} frame {} mask {:x}",
                                      is_player ? "player" : actors(o.world).model_name(actor), pos.x, pos.y, pos.z,
                                      yaw, frame, mask);
        const s32 speed = chance(70) ? 120 : 400;
        for (int step = 0; step < steps; ++step) {
            set(actor, &Actor::vel, 0x224,
                Vec3i{pick(-speed, speed), chance(60) ? pick(0, 120) : pick(-speed, speed), pick(-speed, speed)});
            log += std::format(" vel {} {} {}", actor.vel.x, actor.vel.y, actor.vel.z);
            o.world.game().frame = frame + step;
            o.m.w32(o.m.game() + 0x60, static_cast<u32>(frame + step));
            o.call(0x80058D3C, {});
            system.build_lists();
            calls = their_calls = 0;
            const u32 theirs = o.call(0x8005B73C, {o.mirror.address(actor.self), static_cast<u32>(mask),
                                                   with_answers ? o.m.relocate(0x8004B634) : 0});
            const s32 ours = system.move(actor, mask, with_answers ? &answer : nullptr);
            ++cases;
            ++results[ours];
            std::string difference = compare();
            if (ours != static_cast<s32>(theirs))
                difference += std::format(" result {} not {}", ours, static_cast<s32>(theirs));
            if (calls != their_calls) difference += " other calls of the callback";
            if (!difference.empty()) {
                if (++wrong <= 6) std::printf("  %s step %d:%s\n", log.c_str(), step, difference.c_str());
                return;
            }
            o.call(0x80058E7C, {});
            system.store_previous_positions();
        }
    }

    std::string compare() {
        std::string out;
        for (std::size_t i = 0; i < all.size(); ++i) {
            const std::string text = o.difference(*all[i], addresses[i]);
            if (!text.empty()) out += " [" + std::string(actors(o.world).model_name(*all[i])) + text + "]";
        }
        for (const test::Mirror::Number& n : o.mirror.numbers()) {
            // The actors are compared above; the levels are told apart by their number.
            if (!n.name.starts_with("body") && !n.name.starts_with("state") && !n.name.starts_with("game")) continue;
            const s32 ours = test::Mirror::ported(n), theirs = o.mirror.original(n);
            if (ours != theirs) out += std::format(" {}: {:x} not {:x};", n.name, ours, theirs);
        }
        const PlayerMotion a = system.motion(0), b = read_motion();
        if (a.carried != b.carried) out += " carried;";
        if (a.next_place != b.next_place || a.stuck_frames != b.stuck_frames || a.level_id != b.level_id)
            out += " motion;";
        for (std::size_t i = 0; i < 7; ++i) {
            if (a.places[i].pos != b.places[i].pos || a.places[i].yaw != b.places[i].yaw) out += " places;";
        }
        return out;
    }

    test::Original o;
    std::vector<u8> snapshot;
    CollisionSystem& system;
    std::vector<Actor*> all;
    std::vector<u32> addresses;
    std::vector<Actor> before;
    std::vector<s32> values;
    PlayerMotion motion_before;
    std::vector<Vec3i> floors;
    int their_calls = 0;
    int hook = 0;
    int since_events = 0;
};

}  // namespace

SH_TEST(level_original_movement) {
    const char* given = std::getenv("BL_MOVES");  // chains of moves in every level
    const int rounds = given != nullptr ? std::atoi(given) : 600;
    for (const char* name : kLevels) {
        std::printf("%s\n", name);
        Moves moves(name);
        moves.run(rounds);
        SH_CHECK(moves.wrong == 0);
    }
}
