// game/effects against the functions inside the player's BLASTO.EXE: both get the same random calls and the same
// camera, then every value they keep is compared after every frame.
#include "framework/sh_test.h"
#include "game/effects/effects.h"
#include "game/world.h"
#include "oracle.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <random>

namespace {

using namespace blasto;

constexpr u32 kSeed = 0x800CE680;
constexpr u32 kView = 0x801F4788;
constexpr u32 kEmitters = 0x801F4DA0, kEmitterMask = 0x800CD2E0;
constexpr u32 kBillboards = 0x800D2FD8, kBillboardMasks = 0x800CD3DC;
constexpr u32 kPrimitives = 0x800CDD98;

std::mt19937 generator(4711);
s32 random(s32 low, s32 high) { return std::uniform_int_distribution<s32>(low, high)(generator); }
bool chance(s32 percent) { return random(0, 99) < percent; }

// The original, standing in a level, and a world with nothing in it but a player and his camera.
class Pair {
public:
    Pair() : world(DataSource{[](const std::string&) { return std::nullopt; }, {}}) {
        oracle::Config config;
        config.draw = false;
        const std::filesystem::path root = BL_PROJECT_DIR;
        for (const auto& path : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
            if (std::filesystem::exists(path)) config.disc = path.string();
        }
        if (const char* env = std::getenv("BLASTO_DISC")) config.disc = env;
        if (config.disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
        m = std::make_unique<oracle::Machine>(config);
        m->start_level(0);
        m->run_ticks(30);
        const u32 texture = m->scratch_alloc(16);
        m->w8(texture, 32);
        m->w8(texture + 1, 64);
        m->on_call(0x8003ECC0, [texture](oracle::Machine& o) {
            o.set_result(texture);
            return true;
        });  // is there
        m->on_call(0x8003E738, [](oracle::Machine& o) {
            o.set_result(1);
            return true;
        });
        m->on_call(0x8003E638, [](oracle::Machine&) { return true; });
        m->on_call(0x8003E0F8, [](oracle::Machine&) { return true; });
        primitives = m->r32(kPrimitives);
        call(0x80083758);
        call(0x800875E0);
        // The generation of a slot outlives its billboards.
        for (u32 i = 0; i < 62 * 0x48; i += 4) m->w32(kBillboards + i, 0);
        point = m->scratch_alloc(16);

        Actor& body = world.create_actor();
        Actor& camera = world.create_actor();
        player().connected = 1;
        player().actor = body.self;
        player().camera = camera.self;
        world.game().next_level = -1;
        world.game().frame = 100;
        set_camera();
    }

    PlayerState& player() { return world.player(0); }
    Effects& effects() { return world.system<Effects>(); }
    u32 game() { return m->game(); }
    u32 body() { return m->player(); }
    u32 camera() { return m->r32(game() + 0x58); }
    s32 call(u32 address, std::initializer_list<u32> args = {}) { return static_cast<s32>(m->call(address, args)); }
    u32 at(const Vec3i& v) {
        m->w32(point, static_cast<u32>(v.x));
        m->w32(point + 4, static_cast<u32>(v.y));
        m->w32(point + 8, static_cast<u32>(v.z));
        return point;
    }

    void set_camera() {
        PlayerState& p = player();
        p.camera_pos = {random(-20000, 20000), random(-5000, 5000), random(-20000, 20000)};
        p.camera_rot = {static_cast<s16>(random(-600, 600)), static_cast<s16>(random(0, 4095)), 0};
        p.view_scale = {4096, chance(50) ? 4096 : 3500, 4096};
        for (u32 i = 0; i < 3; ++i) {
            m->w32(game() + 0x14 + i * 4, static_cast<u32>((&p.camera_pos.x)[i]));
            m->w32(game() + 0x24 + i * 4, static_cast<u32>((&p.view_scale.x)[i]));
            m->w16(game() + 0x3C + i * 2, static_cast<u16>((&p.camera_rot.x)[i]));
        }
        m->w32(game() + 0x60, 10);  // later the function moves the camera too
        call(0x8003AC8C, {0, 0, kView});
        set_water(false);
        set_frame();
    }
    void set_water(bool under) {
        Actor& camera_actor = *world.actor(player().camera);
        camera_actor.pos.y = 0;
        camera_actor.water_y = under ? -random(0, 1) : 1;
        m->w32(camera() + 0x1F8, 0);
        m->w32(camera() + 0x27C, static_cast<u32>(camera_actor.water_y));
    }
    void set_frame() { m->w32(game() + 0x60, static_cast<u32>(world.game().frame)); }
    void set_seed(u32 seed) {
        m->w32(kSeed, seed);
        world.random().seed(seed);
    }
    bool same_seed() { return m->r32(kSeed) == world.random().state(); }
    // In front of the camera or anywhere.
    Vec3i place() {
        const PlayerState& p = player();
        if (chance(15)) {
            return {p.camera_pos.x + random(-15000, 15000), p.camera_pos.y + random(-3000, 3000),
                    p.camera_pos.z + random(-15000, 15000)};
        }
        const s32 distance = random(50, 9000);
        const s32 yaw = p.camera_rot.y + random(-300, 300);
        return {p.camera_pos.x + fixed_mul(rsin(yaw), distance), p.camera_pos.y + random(-200, 200),
                p.camera_pos.z + fixed_mul(rcos(yaw), distance)};
    }

    std::unique_ptr<oracle::Machine> m;
    World world;
    u32 point = 0;
    u32 primitives = 0;
};

Pair& pair() {
    static std::unique_ptr<Pair> p;
    if (!p) p = std::make_unique<Pair>();
    return *p;
}

#define SAME(what, original, port)                                                                               \
    if ((original) != (port)) {                                                                                  \
        std::printf("    %s: original %d, port %d\n", what, static_cast<int>(original), static_cast<int>(port)); \
        same = false;                                                                                            \
    }

bool same_particle(Pair& p, u32 a, const Particle& particle, bool turned) {
    bool same = true;
    SAME("offset_x", p.m->rs16(a + 0x10), particle.offset_x);
    SAME("offset_y", p.m->rs16(a + 0x12), particle.offset_y);
    SAME("red", p.m->rs16(a + 0x18), particle.red);
    SAME("green", p.m->rs16(a + 0x1A), particle.green);
    SAME("blue", p.m->rs16(a + 0x1C), particle.blue);
    SAME("respawn_period", p.m->rs16(a + 0x1E), particle.respawn_period);
    SAME("next_respawn", p.m->rs16(a + 0x20), particle.next_respawn);
    SAME("vel_x", p.m->rs16(a + 0x22), particle.vel_x);
    SAME("vel_y", p.m->rs16(a + 0x24), particle.vel_y);
    SAME("width", p.m->rs16(a + 0x26), particle.width);
    SAME("height", p.m->rs16(a + 0x28), particle.height);
    SAME("start_delay", p.m->rs16(a + 0x2A), particle.start_delay);
    if (turned) SAME("angle_step", p.m->rs16(a + 0x8), particle.angle_step);
    return same;
}

bool same_emitters(Pair& p) {
    bool same = true;
    const u32 mask = p.m->r32(kEmitterMask);
    for (u32 i = 0; i < 32; ++i) {
        const Emitter& emitter = p.effects().emitters()[i];
        SAME("used", (mask >> i) & 1, emitter.used);
        if (!same) return false;
        if (emitter.used == 0) continue;
        const u32 a = kEmitters + i * 0x2C;
        SAME("type", p.m->rs16(a + 0x12), emitter.type);
        SAME("x", p.m->rs32(a), emitter.pos.x);
        SAME("z", p.m->rs32(a + 8), emitter.pos.z);
        SAME("age", p.m->rs16(a + 0x10), emitter.age);
        SAME("flags", p.m->r16(a + 0x18), emitter.flags);
        SAME("count", p.m->rs16(a + 0x1A), emitter.particle_count);
        SAME("frames_left", p.m->rs16(a + 0x28), emitter.frames_left);
        SAME("view_distance", p.m->rs16(a + 0x2A), emitter.view_distance);
        const bool turned = (emitter_def(emitter.type)->flags & kEmitterSpins) != 0;
        for (u32 n = 0; n < static_cast<u32>(emitter.particle_count) && same; ++n) {
            same &= same_particle(p, p.m->r32(a + 0x14) + n * 0x2C, emitter.particles[n], turned);
        }
        if (!same) std::printf("    emitter %u, type %d\n", i, emitter.type);
    }
    return same;
}

bool same_billboards(Pair& p) {
    bool same = true;
    for (u32 i = 0; i < 62; ++i) {
        const Billboard& billboard = p.effects().billboards()[i];
        SAME("used", (p.m->r32(kBillboardMasks + (i >> 5) * 4) >> (i & 31)) & 1, billboard.used);
        if (billboard.used == 0) continue;
        const u32 a = kBillboards + i * 0x48;
        SAME("x", p.m->rs32(a), billboard.pos.x);
        SAME("y", p.m->rs32(a + 4), billboard.pos.y);
        // 0x80 = far away: set and never read
        SAME("flags", p.m->rs32(a + 0xC) & ~0x80, billboard.flags);
        SAME("age", p.m->rs16(a + 0x10), billboard.age);
        SAME("size", p.m->rs16(a + 0x14), billboard.size);
        SAME("depth_bias", static_cast<s32>(p.m->r32(a + 0x14) << 6) >> 22, billboard.depth_bias);
        SAME("generation", (p.m->r32(a + 0x14) >> 26) & 3, billboard.generation);
        SAME("type", p.m->r8(a + 0x1C), billboard.type);
        SAME("row", p.m->r8(a + 0x1F), billboard.row);
        SAME("column", p.m->r8(a + 0x20), billboard.column);
        SAME("red", p.m->r8(a + 0x21), billboard.color.r);
        SAME("green", p.m->r8(a + 0x22), billboard.color.g);
        SAME("blue", p.m->r8(a + 0x23), billboard.color.b);
        SAME("width", p.m->rs16(a + 0x3E), billboard.width);
        SAME("height", p.m->rs16(a + 0x46), billboard.height);
        if (!same) {
            std::printf("    billboard %u, type %d\n", i, billboard.type);
            return false;
        }
    }
    return same;
}

}  // namespace

SH_TEST(emitters_equal_the_original) {
    Pair& p = pair();
    int alive = 0, shown = 0;
    for (int run = 0; run < 60; ++run) {
        p.call(0x80083758);
        p.call(0x800875E0);
        p.effects().clear_emitters();
        p.effects().clear_billboards();
        p.set_camera();
        p.set_water(chance(30));
        p.set_seed(static_cast<u32>(random(0, 0x7FFFFFFF)));
        for (int frame = 0; frame < 60; ++frame) {
            for (int i = 0; i < 2; ++i) {
                if (!chance(40)) continue;
                const s32 type = random(0, 28), count = random(1, 40), scale = chance(50) ? 0 : random(1, 400);
                const Vec3i pos = p.place();
                const s32 original = static_cast<s16>(p.call(
                    0x80083C44, {static_cast<u32>(type), p.at(pos), static_cast<u32>(count), static_cast<u32>(scale)}));
                SH_CHECK(original == p.effects().create_emitter(type, pos, count, scale));
                if (original == 0) continue;
                const u32 handle = static_cast<u32>(original);
                if (chance(30)) {
                    const s32 r = random(0, 255), g = random(0, 255), b = random(0, 255);
                    p.call(0x800844E4, {handle, static_cast<u32>(r), static_cast<u32>(g), static_cast<u32>(b)});
                    p.effects().set_emitter_color(original, r, g, b);
                }
                if (chance(20)) {
                    p.call(0x800844A0, {handle, 7});
                    p.effects().set_emitter_frames_left(original, 7);
                }
                if (chance(20)) {
                    const Vec3i other = p.place();
                    p.call(0x80084424, {handle, p.at(other)});
                    p.effects().set_emitter_pos(original, other);
                }
            }
            if (chance(2)) p.set_water(chance(50));
            ++p.world.game().frame;
            p.set_frame();
            p.m->w32(kPrimitives, p.primitives);
            p.call(0x80084794, {kView});
            p.effects().update();
            const bool same = same_emitters(p) && p.same_seed();
            SH_CHECK(same);
            if (!same) return;
            for (const Emitter& emitter : p.effects().emitters()) {
                alive += emitter.used;
                shown += emitter.used != 0 ? emitter.shown : 0;
            }
        }
    }
    // Most of them are seen and none of it is about nothing.
    std::printf("    %d emitters updated, %d in sight\n", alive, shown);
    SH_CHECK(shown > 3000);
}

SH_TEST(billboards_equal_the_original) {
    Pair& p = pair();
    Actor& owner = p.world.create_actor();
    const u32 owner_there = p.body();
    for (int run = 0; run < 40; ++run) {
        p.call(0x80083758);
        p.call(0x800875E0);
        p.effects().clear_emitters();
        p.effects().clear_billboards();
        p.set_camera();
        std::vector<s32> handles;
        for (int frame = 0; frame < 120; ++frame) {
            for (int i = 0; i < 3; ++i) {
                if (!chance(30)) continue;
                const s32 type = random(1, 39);  // 0: its texture is not on the disc
                const Vec3i pos = p.place();
                const bool owned = chance(20);
                const s32 original = p.call(0x8008810C, {static_cast<u32>(type), p.at(pos), owned ? owner_there : 0});
                const s32 port = p.effects().create_billboard(type, pos, owned ? owner.self : EntityRef{});
                SH_CHECK(original == port);
                if (original != port) return;
                handles.push_back(port);
            }
            for (int i = 0; i < 4 && !handles.empty(); ++i) {
                const s32 handle = handles[static_cast<std::size_t>(random(0, static_cast<s32>(handles.size()) - 1))];
                const u32 h = static_cast<u32>(handle);
                const s32 value = random(-300, 700);
                switch (random(0, 9)) {
                    case 0:
                        p.call(0x80087A90, {h, static_cast<u32>(value)});
                        p.effects().set_billboard_size(handle, value);
                        break;
                    case 1:
                        p.call(0x80087CB0, {h, static_cast<u32>(value), 20, 200});
                        p.effects().set_billboard_color(handle, value, 20, 200);
                        break;
                    case 2:
                        p.call(0x80087584, {h, static_cast<u32>(value)});
                        p.effects().set_billboard_depth_bias(handle, value);
                        break;
                    case 3:
                        p.call(0x800877C4, {static_cast<u32>(value & 1), h});
                        p.effects().set_billboard_hidden(handle, (value & 1) != 0);
                        break;
                    case 4:
                        p.call(0x80087D58, {h, static_cast<u32>(value & 1)});
                        p.effects().set_billboard_stopped(handle, (value & 1) != 0);
                        break;
                    case 5: {
                        const Vec3i pos = p.place();
                        p.call(0x800879F0, {h, p.at(pos)});
                        p.effects().set_billboard_pos(handle, pos);
                        break;
                    }
                    case 6: {
                        const Vec3i pos = p.place();
                        const u32 corner = static_cast<u32>(value & 3);
                        p.m->w32(0x801FFF00, 0);
                        p.call(0x80087910,
                               {h, corner, static_cast<u32>(pos.x), static_cast<u32>(pos.y), static_cast<u32>(pos.z)});
                        p.effects().set_billboard_corner(handle, corner, pos);
                        break;
                    }
                    case 7:
                        p.call(0x800878C0, {h});
                        p.effects().destroy_billboards(handle);
                        break;
                    default:
                        SH_CHECK(p.call(0x80087B2C, {h}) == p.effects().billboard_ending(handle));
                        SH_CHECK(p.call(0x80087A58, {h}) == p.effects().billboard_size(handle));
                        break;
                }
            }
            owner.on_screen = chance(70) ? 1 : 0;
            p.m->w16(owner_there + 0x47E, static_cast<u16>(owner.on_screen));
            ++p.world.game().frame;
            p.set_frame();
            p.m->w32(kPrimitives, p.primitives);
            p.call(0x80088B58, {kView});
            p.effects().update();
            const bool same = same_billboards(p);
            SH_CHECK(same);
            if (!same) return;
        }
    }
}

// The bars are compared by what reaches the drawing function.
SH_TEST(meters_equal_the_original) {
    Pair& p = pair();
    struct Bar {
        s32 segments, y, shift;
        u8 color[3];
    };
    std::vector<Bar> bars;
    const int hook = p.m->on_call(0x8008A908, [&](oracle::Machine& o) {
        const u32 color = o.arg(3);
        bars.push_back({static_cast<s32>(o.arg(0)),
                        static_cast<s32>(o.arg(1)),
                        static_cast<s32>(o.arg(2)),
                        {o.r8(color), o.r8(color + 1), o.r8(color + 2)}});
        o.set_result(0);
        return true;
    });
    p.call(0x80083758);
    p.call(0x800875E0);
    p.effects().clear_emitters();
    p.effects().clear_billboards();
    for (const u32 variable :
         {0x800CD400u, 0x800CD404u, 0x800CD410u, 0x800CD414u, 0x800CD418u, 0x800CD41Cu, 0x800CD424u, 0x800CD42Cu}) {
        p.m->w32(variable, 0);
    }
    p.m->w32(p.body() + 0xC8, p.m->r32(p.body() + 0xC8) & ~0x20u);
    p.m->w16(p.game() + 0x16E, 0);
    Actor& body = *p.world.actor(p.player().actor);
    s32 boss = 1000, fuel = 0;
    for (int frame = 0; frame < 6000; ++frame) {
        if (chance(3)) body.health = static_cast<s16>(random(-50, 8000));
        if (chance(3)) p.player().air = static_cast<s16>(random(0, 2000));
        if (chance(3)) boss = random(0, 1000);
        if (chance(3)) fuel = random(0, 3000);
        const bool shows_boss = frame % 700 < 500;
        p.m->w16(p.body() + 0x3E4, static_cast<u16>(body.health));
        ++p.world.game().frame;
        p.set_frame();
        bars.clear();
        p.effects().end_picture();
        p.effects().begin_tick();
        if (shows_boss) {
            p.call(0x8008B0C4, {static_cast<u32>(boss), 1000});
            p.effects().show_boss_health(boss, 1000);
        }
        p.call(0x8008B2AC, {static_cast<u32>(p.player().air)});
        p.effects().show_air(0);
        p.call(0x8008B324, {static_cast<u32>(fuel)});
        p.effects().show_fuel(0, fuel);
        p.call(0x8008AEC0);
        p.effects().update();
        SH_CHECK(p.m->rs16(p.body() + 0x3E4) == body.health);
        std::erase_if(bars, [](const Bar& bar) { return bar.segments <= 0; });
        const auto& own = p.effects().pictures().meters;
        bool same = bars.size() == own.size();
        for (std::size_t i = 0; same && i < own.size(); ++i) {
            SAME("segments", std::min(bars[i].segments, 20), own[i].segments);
            SAME("y", bars[i].y, own[i].y);
            SAME("shift", bars[i].shift, own[i].shift);
            // Of the air and the fuel the original passes a table.
            SAME("red", bars[i].color[0], own[i].color.r);
            SAME("green", bars[i].color[1], own[i].color.g);
            SAME("blue", bars[i].color[2], own[i].color.b);
        }
        SH_CHECK(same);
        if (!same) break;
    }
    p.m->remove_hook(hook);
}

// Bodies that exist in both: made of nothing but the fields the effects read.
struct Puppets {
    static constexpr u32 kSize = 0x4C0;
    explicit Puppets(Pair& pair, int count) : p(pair), list_there(p.m->r32(p.game() + 0x48)) {
        p.call(0x80083758);
        p.call(0x800875E0);
        p.effects().clear_emitters();
        p.effects().clear_billboards();
        for (int i = 0; i < count; ++i) {
            there.push_back(p.m->scratch_alloc(kSize));
            here.push_back(p.world.create_actor().self);
        }
    }
    ~Puppets() { p.m->w32(p.game() + 0x48, list_there); }

    Actor& actor(std::size_t i) { return *p.world.actor(here[i]); }
    // Both lists hold these bodies and no others.
    void list() {
        for (std::size_t i = 0; i < here.size(); ++i) {
            actor(i).next_actor = i + 1 < here.size() ? here[i + 1] : EntityRef{};
            p.m->w32(there[i] + 0x1C, i + 1 < there.size() ? there[i + 1] : 0);
        }
        p.world.game().all_actors = here[0];
        p.m->w32(p.game() + 0x48, there[0]);
    }
    void put() {
        for (std::size_t i = 0; i < here.size(); ++i) {
            const Actor& a = actor(i);
            const u32 at = there[i];
            const auto word = [&](u32 offset, s32 value) { p.m->w32(at + offset, static_cast<u32>(value)); };
            const auto half = [&](u32 offset, s32 value) { p.m->w16(at + offset, static_cast<u16>(value)); };
            word(0xCC, a.shadow), word(0xD0, a.floor_y), word(0xD4, a.shadow_size), word(0xDC, a.floor_found);
            word(0x110, a.collision_kind), word(0x27C, a.water_y), word(0x39C, a.script_int_a);
            half(0x206, a.height), half(0x3E4, a.health), half(0x484, a.hidden);
            for (u32 k = 0; k < 3; ++k) {
                word(0x1F4 + k * 4, (&a.pos.x)[k]), word(0x224 + k * 4, (&a.vel.x)[k]);
                word(0x3F8 + k * 4, (&a.vector_a.x)[k]), word(0x408 + k * 4, (&a.vector_b.x)[k]);
            }
        }
    }
    bool same() {
        bool same = true;
        for (std::size_t i = 0; i < here.size(); ++i) {
            const Actor& a = actor(i);
            SAME("shadow", p.m->rs32(there[i] + 0xCC), a.shadow);
            SAME("vel x", p.m->rs32(there[i] + 0x224), a.vel.x);
            SAME("vel z", p.m->rs32(there[i] + 0x22C), a.vel.z);
            SAME("pos y", p.m->rs32(there[i] + 0x1F8), a.pos.y);
            SAME("health", p.m->rs16(there[i] + 0x3E4), a.health);
        }
        return same;
    }

    Pair& p;
    u32 list_there;
    std::vector<u32> there;
    std::vector<EntityRef> here;
};

SH_TEST(fans_equal_the_original) {
    Pair& p = pair();
    Puppets bodies(p, 6);
    bodies.list();
    int events = 0, moved = 0, killed = 0;
    const int hook = p.m->on_call(0x8006371C, [&](oracle::Machine&) { return ++events, true; });
    for (int run = 0; run < 3000; ++run) {
        Actor& fan = bodies.actor(0);
        fan = {};
        fan.self = bodies.here[0];
        fan.pos = {random(-9000, 9000), random(-500, 500), random(-9000, 9000)};
        fan.height = static_cast<s16>(random(500, 4000));
        fan.script_int_a = random(0, 4096);
        const auto end = [&] {
            const s32 length = random(1000, 12000) * (chance(50) ? 1 : -1);
            return chance(50) ? Vec3i{fan.pos.x + length, 0, fan.pos.z} : Vec3i{fan.pos.x, 0, fan.pos.z + length};
        };
        fan.vector_a = end();
        fan.vector_b = end();
        for (std::size_t i = 1; i < bodies.here.size(); ++i) {
            Actor& a = bodies.actor(i);
            a = {};
            a.self = bodies.here[i];
            const s32 spread = chance(30) ? 400 : 8000;
            a.pos = {fan.pos.x + random(-spread, spread), fan.pos.y + random(-1500, 1500),
                     fan.pos.z + random(-spread, spread)};
            a.vel = {random(-100, 100), 0, random(-100, 100)};
            a.collision_kind = 1 << random(0, 14);
            if (chance(60)) a.collision_kind |= 2;
            a.health = static_cast<s16>(random(-5, 60));
        }
        bodies.list();
        bodies.put();
        const std::vector<Vec3i> before = [&] {
            std::vector<Vec3i> v;
            for (std::size_t i = 1; i < bodies.here.size(); ++i) v.push_back(bodies.actor(i).vel);
            return v;
        }();
        const u32 object = p.m->r32(0x800CDC64);
        p.m->w32(0x800CDC64, bodies.there[0] + 0x10);
        p.call(0x800961DC);
        p.m->w32(0x800CDC64, object);
        const int alive = events;
        p.effects().update_fan(fan);
        const bool same = bodies.same();
        SH_CHECK(same);
        if (!same) break;
        killed += alive != 0 ? 1 : 0;
        events = 0;
        for (std::size_t i = 1; i < bodies.here.size(); ++i) moved += bodies.actor(i).vel.x != before[i - 1].x;
    }
    p.m->remove_hook(hook);
    std::printf("    %d pushed along x, %d runs with a death\n", moved, killed);
    SH_CHECK(moved > 500 && killed > 50);
}

SH_TEST(shadows_and_smoke_of_bodies_equal_the_original) {
    Pair& p = pair();
    p.set_camera();
    Puppets bodies(p, 4);
    p.world.game().root_actors = {};
    p.set_seed(1234567);
    for (std::size_t i = 0; i < bodies.here.size(); ++i) bodies.actor(i).shadow = 0x29A;
    for (int frame = 0; frame < 400; ++frame) {
        for (std::size_t i = 0; i < bodies.here.size(); ++i) {
            Actor& a = bodies.actor(i);
            a.pos = p.place();
            a.water_y = a.pos.y - random(0, 300);
            a.floor_y = a.pos.y + random(0, 900);
            a.shadow_size = random(50, 700);
            a.floor_found = chance(80) ? 1 : 0;
            a.hidden = chance(10) ? 1 : 0;
        }
        bodies.put();
        for (std::size_t i = 0; i < bodies.here.size(); ++i) {
            p.call(0x8008A760, {bodies.there[i]});
            p.effects().update_shadow(bodies.actor(i));
            if (!chance(50)) continue;
            constexpr s32 kKinds[] = {2, 6, 7, 8, 1};
            const s32 kind = kKinds[random(0, 4)];
            if (kind == 6 && !chance(20)) continue;
            p.call(0x8008A550, {bodies.there[i], static_cast<u32>(kind)});
            p.effects().body_effects(bodies.actor(i), kind);
        }
        bool same = bodies.same() && same_emitters(p) && same_billboards(p) && p.same_seed();
        for (std::size_t i = 0; i < bodies.here.size(); ++i) {
            const Billboard* shadow = p.effects().billboard(bodies.actor(i).shadow);
            SH_CHECK(shadow != nullptr);
            if (shadow == nullptr || (shadow->flags & kBillboardUsesCorners) == 0) continue;
            const u32 at = kBillboards + static_cast<u32>(shadow - p.effects().billboards().data()) * 0x48 + 0x28;
            for (u32 corner = 0; corner < 4; ++corner) {
                const Vec3i& pos = shadow->corners[corner];
                const Vec3i& eye = p.player().camera_pos;
                // Set in this frame, or the original has them from another place of the camera, which stands still
                // here.
                SAME("corner x", p.m->rs16(at + corner * 8), static_cast<s16>(pos.x - eye.x));
                SAME("corner y", p.m->rs16(at + corner * 8 + 2), static_cast<s16>(pos.y - eye.y));
                SAME("corner z", p.m->rs16(at + corner * 8 + 4), static_cast<s16>(pos.z - eye.z));
            }
        }
        SH_CHECK(same);
        if (!same) return;
        ++p.world.game().frame;
        p.set_frame();
        p.m->w32(kPrimitives, p.primitives);
        p.call(0x80084794, {kView});
        p.call(0x80088B58, {kView});
        p.effects().update();
    }
}

SH_TEST(steam_and_lights_equal_the_original) {
    Pair& p = pair();
    Puppets bodies(p, 1);
    const u32 script = p.m->scratch_alloc(0x60);
    const auto command = [&](u32 function, std::initializer_list<s32> args) {
        u32 at = 0x1F800008;
        for (const s32 value : args) p.m->w32(at, static_cast<u32>(value)), at += 0x1C;
        p.m->w32(0x800CDC64, bodies.there[0] + 0x10);
        const u32 kept = p.m->cpu.r[23];
        p.m->cpu.r[23] = script;  // the running script
        p.call(function);
        p.m->cpu.r[23] = kept;
        return p.m->rs32(script + 0x40);
    };
    for (int run = 0; run < 500; ++run) {
        Actor& a = bodies.actor(0);
        a.pos = p.place();
        a.height = static_cast<s16>(random(0, 900));
        a.vector_a.y = a.pos.y + random(-500, 9000);
        a.script_int_c = random(0, 6);
        a.script_int_d = a.script_int_c + random(0, 6);
        bodies.put();
        p.m->w32(bodies.there[0] + 0x3A4, static_cast<u32>(a.script_int_c));
        p.m->w32(bodies.there[0] + 0x3A8, static_cast<u32>(a.script_int_d));
        p.m->w32(kPrimitives, p.primitives);
        const s32 whole = random(0, 1);
        const s32 original = command(0x80089ACC, {whole});
        const s32 port = p.effects().draw_steam_jet(a, whole != 0);
        if (original != port) std::printf("    steam: original %d, port %d\n", original, port);
        SH_CHECK(original == port);
        if (original != port) return;
    }
    s32 lights = 0;
    for (int i = 0; i < 3; ++i) {
        const Vec3i pos = p.place();
        const s32 made = p.effects().create_billboard(BillboardType::Flare, pos);
        SH_CHECK(p.call(0x8008810C, {4, p.at(pos), 0}) == made);
        lights |= made << (i * 8);
    }
    for (int run = 0; run < 1000; ++run) {
        const s32 from = random(INT32_MIN, INT32_MAX), to = random(INT32_MIN, INT32_MAX);
        const s32 range = random(-2, 3000), value = random(-100, 3000);
        command(0x800962AC, {from, to, value, range, lights});
        p.effects().blend_light_colors(static_cast<u32>(from), static_cast<u32>(to), value, range, lights);
        const bool same = same_billboards(p);
        SH_CHECK(same);
        if (!same) return;
    }
}

// A stored state goes on like the one it was taken from.
SH_TEST(stored_effects_go_on) {
    World first(DataSource{[](const std::string&) { return std::nullopt; }, {}});
    World second(DataSource{[](const std::string&) { return std::nullopt; }, {}});
    first.player(0).connected = 1;
    first.player(0).actor = first.create_actor().self;
    first.player(0).camera = first.create_actor().self;
    first.actor(first.player(0).camera)->water_y = 0xFFFFFF;
    first.player(0).view_scale = {4096, 4096, 4096};
    first.game().next_level = -1;
    first.game().frame = 30;
    Effects& effects = first.system<Effects>();
    for (s32 type = 0; type < 29; ++type) effects.create_emitter(type, {0, 0, 1500}, 20);
    for (s32 type = 0; type < 40; ++type) effects.create_billboard(type, {0, 0, 1500});
    effects.screen_sprite(effects.create_screen_sprite("VORTEX"))->angle = 77;
    for (int i = 0; i < 5; ++i) first.tick({});
    SH_CHECK(second.load_state(first.save_state()));
    SH_CHECK(second.hash() == first.hash());
    for (int i = 0; i < 30; ++i) {
        first.tick({});
        second.tick({});
        SH_CHECK(second.hash() == first.hash());
    }
}
