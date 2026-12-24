#include "actor_bench.h"

#include "game/script/script_system.h"
#include "game/state/fields.h"

#include <cstdio>
#include <format>

namespace blasto::test {
namespace {

constexpr u32 kCharacters = 0x800C1CB0;
constexpr u32 kCharacterSize = 100;
constexpr u32 kRemoveActor = 0x8003FBF8;

bool is_target(std::string_view name) {
    return name == "turn_target" || name == "look_target" || name == "second_look_target";
}

// Lists of scripts, pictures and polygons that each side numbers in its own way.
bool is_comparable(const FieldInfo& field) {
    static const std::string_view kOwn[] = {"update_kind",    "shadow",         "ground_triangle", "wall_triangle",
                                            "ledge_triangle", "floor_triangle", "tagged_objects",  "placement"};
    if (field.original_offset < 0 || field.type == FieldType::Name || field.name.starts_with("first_")) return false;
    for (const std::string_view own : kOwn) {
        if (field.name == own) return false;
    }
    return true;
}

}  // namespace

// Answers as the original's functions give them, and writes down what is asked.
class RecordedLinks final : public ActorLinks {
public:
    explicit RecordedLinks(ActorBench& bench) : b_(bench) {}

    void play_sound(Actor& actor, s32 sound) override { note("sound", {at(actor), bank(0x80077904), sound}); }
    void footstep(Actor& actor, s32 step) override { note("footstep", {at(actor), bank(0x8007798C), step}); }
    void shoot(Actor& shooter, s32 kind, const Vec3s& muzzle) override {
        note("shoot", {at(shooter), kind, muzzle.x, muzzle.y, muzzle.z});
    }
    s32 water_height(s32 x, s32 z) override {
        return static_cast<s32>(b_.o.call(0x8006F2F4, {static_cast<u32>(x), static_cast<u32>(z)}));
    }
    Floor floor_below(const Actor& actor) override {
        const u32 triangle = b_.o.call(0x800589CC, {static_cast<u32>(at(actor)), 4});
        return {b_.m.r16(triangle + 0xE) & 0xF, b_.m.rs16(triangle + 2)};
    }
    bool waypoint(const Actor&, s32, Waypoint&) override { return false; }
    bool mark(const Actor&, s32, Vec3i&) override { return false; }
    s32 placement_range(const Actor& actor) override {
        return static_cast<s32>(b_.o.call(0x80057D9C, {b_.m.r32(static_cast<u32>(at(actor)) + 0x50), 0x1F}));
    }
    bool placement_is_object(const Actor& actor) override {
        return b_.m.r8(b_.m.r32(static_cast<u32>(at(actor)) + 0x50) + 0x1E) != 0;
    }
    void placement_gone(Actor&) override {}
    void placement_respawns(Actor&, s32) override {}
    s32 body_yaw(int) override { return b_.o.number(0x800CCD38); }
    bool player_in_air(int) override { return b_.o.number(0x800CCD14) != 0; }

private:
    s32 at(const Actor& actor) const { return static_cast<s32>(b_.o.mirror.address(actor.self)); }
    s32 bank(u32 function) { return static_cast<s32>(b_.o.call(function, {})); }
    void note(std::string what, std::vector<s32> args) { b_.calls_.push_back({std::move(what), std::move(args)}); }
    ActorBench& b_;
};

ActorBench::ActorBench(const std::string& level_name) : o(level_name), m(o.m) {
    ScriptSystem& scripts = o.world.scripts();
    scripts.start(o.world.game().self, "chardef", "GLOBAL");
    scripts.run();
    actors(o.world).set_links(std::make_unique<RecordedLinks>(*this));

    const auto stub = [this](u32 address, std::function<bool()> f) {
        hooks_.push_back(
            m.on_call(m.relocate(address), [this, f = std::move(f)](oracle::Machine&) { return stubbed_ && f(); }));
    };
    const auto silent = [this] {
        m.set_result(0);
        return true;
    };
    stub(0x80078204, [this] {
        wanted_.push_back(
            {"sound", {static_cast<s32>(m.arg(0)), static_cast<s32>(m.arg(1)), static_cast<s32>(m.arg(2))}});
        return true;
    });
    stub(0x80078260, [this] {
        wanted_.push_back(
            {"footstep", {static_cast<s32>(m.arg(0)), static_cast<s32>(m.arg(1)), static_cast<s32>(m.arg(2))}});
        return true;
    });
    stub(0x8008E160, [this] {
        const u32 muzzle = m.arg(3);
        wanted_.push_back({"shoot",
                           {static_cast<s32>(m.arg(0)), static_cast<s32>(m.arg(1)), m.rs16(muzzle), m.rs16(muzzle + 2),
                            m.rs16(muzzle + 4)}});
        return true;
    });
    stub(0x800635FC, silent);
    stub(kRemoveActor, [this] {
        m.w16(m.arg(0) + 0x470, 1);  // being_removed
        m.set_result(0);
        return true;
    });
    refresh();
}

ActorBench::~ActorBench() {
    for (const int id : hooks_) m.remove_hook(id);
}

void ActorBench::refresh() {
    std::size_t levels = 0, ours = 0;
    for (u32 a = o.global(0x800CDC6C); a != 0; a = m.r32(a + 0x14)) ++levels;
    for (const LevelInstance* l = o.world.level(o.world.first_level()); l != nullptr; l = o.world.level(l->next))
        ++ours;
    if (levels != ours) {
        o.import();
    } else {
        o.mirror.import();
    }
    sync_characters();
    ActorSystem& system = actors(o.world);
    found_.clear();
    std::map<u32, EntityRef> models;
    const auto model_of = [&](u32 address) {
        if (address == 0) return EntityRef{};
        const auto [entry, is_new] = models.try_emplace(address);
        if (is_new) {
            const Model* model = system.find_model(m.string_at(address + 0x1C, 8));
            if (model != nullptr) entry->second = model->self;
        }
        return entry->second;
    };
    for (Actor* a = o.world.actor(o.world.game().all_actors); a != nullptr; a = o.world.actor(a->next_actor)) {
        const u32 address = o.mirror.address(a->self);
        found_.push_back(address);
        a->model = model_of(m.r32(address + 0x64));
        a->skin_model = model_of(m.r32(address + 0xA4));
        a->placement = static_cast<s32>(m.r32(address + 0x50));
        a->floor_triangle = m.rs32(address + 0xD8);
        a->first_child = o.mirror.ref(m.r32(address + 0x28));  // the mirror leaves out all that begins with first_
        for (s32* target : {&a->turn_target, &a->look_target, &a->second_look_target}) {
            if (*target != 0) *target = o.mirror.ref(static_cast<u32>(*target)).id;
        }
    }
    system.aim_errors = {o.number(0x800CCDBC), o.number(0x800CCDC0), o.number(0x800CCDC4), o.number(0x800CCDC8)};
    system.last_floor_surface = o.number(0x800CCDCC);
}

// The numbers scripts change while they run.
void ActorBench::sync_characters() {
    ActorSystem& system = actors(o.world);
    for (s32 i = 0; i < static_cast<s32>(system.characters().size()); ++i) {
        CharacterDef& c = *system.character(i);
        const u32 at = m.relocate(kCharacters) + static_cast<u32>(i) * kCharacterSize;
        c.anim_speed = m.rs16(at + 0x48);
        c.blend_speed = m.rs16(at + 0x4A);
        c.active_range = m.rs16(at + 0x52);
        c.view_range = m.rs16(at + 0x54);
        c.touch_range = m.rs16(at + 0x56);
        c.view_angle = m.rs16(at + 0x5C);
    }
}

Actor& ActorBench::ported(u32 address) { return *o.world.actor(o.mirror.ref(address)); }

s32 ActorBench::original_value(const FieldInfo& field, u32 address) {
    const u32 at = address + static_cast<u32>(field.original_offset);
    switch (field.type) {
        case FieldType::S8:
            return static_cast<s8>(m.r8(at));
        case FieldType::U8:
            return m.r8(at);
        case FieldType::S16:
            return m.rs16(at);
        case FieldType::U16:
            return m.r16(at);
        case FieldType::Ref:
            return o.mirror.ref(m.r32(at)).id;
        default:
            break;
    }
    const s32 value = m.rs32(at);
    return is_target(field.name) && value != 0 ? o.mirror.ref(static_cast<u32>(value)).id : value;
}

std::string ActorBench::fields_that_differ(const Actor& actor, u32 address) {
    std::string out;
    for (const FieldInfo& field : fields_of(StructId::Actor)) {
        if (!is_comparable(field)) continue;
        if (field.name == "model" || field.name == "skin_model") continue;
        // Before the first frame (it has no such animation) the original reads other bytes of the file.
        if (field.name.starts_with("prev_root_") && (actor.anim_frame < 0 || actor.anim_next_frame < 0)) continue;
        const s32 theirs = original_value(field, address), own = read_field(&actor, field);
        if (theirs != own) out += std::format("\n    {} = {} instead of {}", field.name, own, theirs);
    }
    return out;
}

void ActorBench::set(u32 address, std::string_view name, s32 value) {
    for (const FieldInfo& field : fields_of(StructId::Actor)) {
        if (field.name != name) continue;
        const u32 at = address + static_cast<u32>(field.original_offset);
        Actor& actor = ported(address);
        // A reference is given as the original's address.
        write_field(&actor, field, field.type == FieldType::Ref ? o.mirror.ref(static_cast<u32>(value)).id : value);
        switch (field.type) {
            case FieldType::S8:
            case FieldType::U8:
                m.w8(at, static_cast<u32>(value));
                break;
            case FieldType::S16:
            case FieldType::U16:
                m.w16(at, static_cast<u32>(value));
                break;
            default:
                m.w32(at, static_cast<u32>(value));
                break;
        }
        return;
    }
    difference("no field " + std::string(name));
}

s32 ActorBench::get(u32 address, std::string_view name) {
    for (const FieldInfo& field : fields_of(StructId::Actor)) {
        if (field.name == name) return read_field(&ported(address), field);
    }
    return 0;
}

void ActorBench::difference(const std::string& text) {
    ++different;
    if (++reported_ <= 12) std::printf("  %s\n", text.c_str());
}

void ActorBench::compare(const std::string& what, u32 address, const std::function<s32()>& original,
                         const std::function<s32(Actor&)>& port, bool compare_result) {
    wanted_.clear();
    calls_.clear();
    Actor& actor = ported(address);
    const u32 seed = o.mirror.random_seed_address();
    o.world.random().seed(m.r32(seed));
    const s32 result = port(actor);
    stubbed_ = true;
    const s32 expected = original();
    stubbed_ = false;
    ++compared;
    std::string problems;
    if (compare_result && result != expected)
        problems += std::format("\n    result {} instead of {}", result, expected);
    problems += fields_that_differ(actor, address);
    if (const Actor* mount = o.world.actor(actor.mount)) {
        if (const std::string other = fields_that_differ(*mount, o.mirror.address(mount->self)); !other.empty()) {
            problems += "\n    of the mount:" + other;
        }
    }
    if (o.world.random().state() != m.r32(seed)) problems += "\n    the random numbers differ";
    for (const OtherCall& call : wanted_) ++seen[call.what];
    if (wanted_ != calls_) {
        const auto list = [](const std::vector<OtherCall>& calls) {
            std::string out;
            for (const OtherCall& call : calls) {
                out += " " + call.what + "(";
                for (const s32 a : call.args) out += std::format("{:X} ", static_cast<u32>(a));
                out += ")";
            }
            return out;
        };
        problems += "\n    calls" + list(calls_) + " instead of" + list(wanted_);
    }
    if (!problems.empty()) {
        problems += std::format("\n    now at frame {} -> {}, status {}", actor.anim_frame, actor.anim_next_frame,
                                actor.anim_status);
        difference(std::format("tick {} {} of {:08X} {} (kind {}, anim {}):{}", m.ticks(), what, address,
                               actors(o.world).model_name(actor), actor.character_id, actor.anim_id, problems));
    }
}

}  // namespace blasto::test
