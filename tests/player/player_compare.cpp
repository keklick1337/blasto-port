#include "player_compare.h"

#include "game/camera/camera.h"
#include "game/player/player_controller.h"
#include "script/test_world.h"

#include <array>
#include <deque>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace blasto::test {
namespace {

using oracle::Machine;

constexpr u32 kActorSize = 0x490;

// Functions of other parts that change something, with the number of arguments that are compared.
struct Known {
    u32 address;
    const char* name;
    int args;
};
constexpr Known kKnown[] = {
    {0x8005B710, "move", 2},
    {0x8007A3B4, "anim_bank_select", 2},
    {0x8007A5EC, "anim_bank_use", 3},
    {0x8007A814, "anim_restart", 2},
    {0x8007A8A4, "anim_set", 2},
    {0x8007A98C, "anim_set_now", 2},
    {0x8007AB54, "anim_loop", 4},
    {0x8007AC6C, "anim_once", 4},
    {0x8007AD84, "upper_anim_set", 2},
    {0x8007AE04, "upper_anim_set_now", 2},
    {0x8007A880, "upper_anim_restart_now", 2},
    {0x8007AEEC, "upper_anim_advance", 4},
    {0x8004D3C4, "anim_sound", 6},
    {0x8005DA28, "apply_character_defaults", 0},
    {0x80040038, "attach_shadow", 1},
    {0x8008D53C, "weapon_update", 0},
    {0x8008C050, "shoot", 1},
    {0x8008FAAC, "drop_egg", 0},
    {0x8008B584, "reset_weapons", 0},
    {0x80091A7C, "update_weapon_effects", 0},
    {0x800833A8, "apply_floor_force", 1},
    {0x8008A550, "body_effects", 2},
    {0x80073464, "sound", 3},
    {0x80078204, "sound_on_actor", 3},
    {0x80078260, "footstep", 3},
    {0x80098ED4, "voice_hurt", 2},
    {0x800991F8, "voice_long_fall", 1},
    {0x80099DF8, "voice_climb", 0},
    {0x8009A4B0, "voice_event", 2},
    {0x80097F9C, "voice_stop", 0},
};

const Known* known(u32 address) {
    for (const Known& k : kKnown) {
        if (k.address == address) return &k;
    }
    return nullptr;
}

struct Change {
    std::size_t number;
    s32 value;
};

struct Call {
    u32 address = 0;
    std::array<s32, 6> args{};
    s32 result = 0;
    std::vector<Change> changes;
    u32 seed = 0;
};

struct Ray {
    std::array<s32, 7> question{};
    RayHit hit;
};

}  // namespace

struct Recorder {
    Machine& m;
    Mirror& mirror;
    bool recording = false;
    int depth = 0;
    std::deque<Call> calls;
    std::vector<Ray> rays;
    std::vector<std::string> problems;

    void problem(std::string text) { problems.push_back(std::move(text)); }

    std::vector<s32> image() {
        std::vector<s32> out;
        out.reserve(mirror.numbers().size());
        for (const Mirror::Number& n : mirror.numbers()) out.push_back(mirror.original(n));
        return out;
    }

    bool on_call(const Known& k) {
        if (!recording || depth > 0) return false;
        ++depth;
        Call call;
        call.address = k.address;
        std::vector<u32> args;
        for (int i = 0; i < 6; ++i) args.push_back(m.arg(i));
        for (std::size_t i = 0; i < static_cast<std::size_t>(k.args); ++i) call.args[i] = static_cast<s32>(args[i]);
        const std::vector<s32> before = image();
        call.result = static_cast<s32>(m.call(m.relocate(k.address), args));
        const std::vector<s32> after = image();
        for (std::size_t i = 0; i < before.size(); ++i) {
            if (before[i] != after[i]) call.changes.push_back({i, after[i]});
        }
        call.seed = m.r32(mirror.random_seed_address());
        m.set_result(static_cast<u32>(call.result));
        calls.push_back(std::move(call));
        --depth;
        return true;
    }

    bool on_ray() {
        if (!recording || depth > 0) return false;
        ++depth;
        const u32 from = m.arg(0), way = m.arg(1), kind = m.arg(2);
        Ray ray;
        for (u32 i = 0; i < 3; ++i) {
            ray.question[i] = m.rs32(from + i * 4);
            ray.question[i + 3] = m.rs32(way + i * 4);
        }
        ray.question[6] = static_cast<s32>(kind);
        ray.hit.triangle = static_cast<s32>(m.call(m.relocate(0x80059A3C), {from, way, kind, m.arg(3)}));
        ray.hit.level = mirror.ref(mirror.global(0x800CDE04));
        ray.hit.cell_x = static_cast<s32>(mirror.global(0x800CDC24));
        ray.hit.cell_z = static_cast<s32>(mirror.global(0x800CDC28));
        rays.push_back(ray);
        m.set_result(static_cast<u32>(ray.hit.triangle));
        --depth;
        return true;
    }

    s32 replay(u32 address, std::initializer_list<s32> args) {
        const Known& k = *known(address);
        std::string text = k.name;
        for (const s32 a : args) text += std::format(" {:X}", static_cast<u32>(a));
        if (calls.empty()) {
            problem("calls too much: " + text);
            return 0;
        }
        const Call call = calls.front();
        bool same = call.address == address;
        std::size_t i = 0;
        for (const s32 a : args) same = same && call.args[i++] == a;
        if (!same) {
            std::string other = known(call.address)->name;
            for (int n = 0; n < known(call.address)->args; ++n) {
                other += std::format(" {:X}", static_cast<u32>(call.args[static_cast<std::size_t>(n)]));
            }
            problem("calls " + text + " where the original calls " + other);
            // Go on with a later call that fits, when there is one.
            std::size_t later = 0;
            while (later < calls.size() && calls[later].address != address) ++later;
            if (later == calls.size()) return 0;
            const Call found = calls[later];
            for (std::size_t n = 0; n <= later; ++n) calls.pop_front();
            return finish(found);
        }
        calls.pop_front();
        return finish(call);
    }

    s32 finish(const Call& call) {
        for (const Change& change : call.changes) Mirror::store(mirror.numbers()[change.number], change.value);
        mirror.w.random().seed(call.seed);
        return call.result;
    }
};

namespace {

class ReplayLinks final : public PlayerLinks {
public:
    explicit ReplayLinks(Recorder& recorder) : r_(recorder), m_(recorder.m), mirror_(recorder.mirror) {}

    void move(Actor& actor, s32 mask, Contact) override { r_.replay(0x8005B710, {at(actor), mask}); }
    bool contact_surface(const Actor& actor, ContactSlot slot, Surface& out) override {
        // The triangle belongs to the fields of the actor as the port has them now.
        const u32 real = mirror_.address(actor.self);
        const u32 copy = m_.scratch_alloc(kActorSize);
        std::vector<u8> block(kActorSize);
        m_.read_block(real, block.data(), block.size());
        m_.write_block(copy, block.data(), block.size());
        for (const FieldInfo& field : fields_of(StructId::Actor)) {
            const s32 offset = field.original_offset;
            if (!((offset >= 0x118 && offset < 0x154) || offset == 0xD8)) continue;
            const s32 value = read_field(&actor, field);
            if (field.type == FieldType::Ref) {
                m_.w32(copy + static_cast<u32>(offset), mirror_.address(EntityRef(value)));
            } else if (field.type == FieldType::S32) {
                m_.w32(copy + static_cast<u32>(offset), static_cast<u32>(value));
            } else {
                m_.w16(copy + static_cast<u32>(offset), static_cast<u16>(value));
            }
        }
        const u32 key_offset[] = {0, 0x118, 0x11C, 0x120, 0xD8};
        const bool none = m_.r32(copy + key_offset[static_cast<int>(slot)]) == 0;
        const u32 found = m_.call(m_.relocate(0x800589CC), {copy, static_cast<u32>(slot)});
        m_.scratch_reset();
        return !none && read(found, out);
    }
    RayHit cast_ray(const Vec3i& from, const Vec3i& way, s32 kind) override {
        const std::array<s32, 7> question{from.x, from.y, from.z, way.x, way.y, way.z, kind};
        for (const Ray& ray : r_.rays) {
            if (ray.question == question) return ray.hit;
        }
        r_.problem(std::format("casts a ray the original does not: {} {} {} -> {} {} {} kind {}", from.x, from.y,
                               from.z, way.x, way.y, way.z, kind));
        return {};
    }
    bool surface_of(const RayHit& hit, Surface& out) override {
        return read(m_.call(m_.relocate(0x80058A8C), {mirror_.address(hit.level), static_cast<u32>(hit.cell_x),
                                                      static_cast<u32>(hit.cell_z), static_cast<u32>(hit.triangle)}),
                    out);
    }
    void store_ground_normal(int, const Vec3i&) override {}
    s32 water_height(s32 x, s32 z) override {
        return static_cast<s32>(m_.call(m_.relocate(0x8006F2F4), {static_cast<u32>(x), static_cast<u32>(z)}));
    }
    bool level_contains(const LevelInstance& level, const Actor&, const Vec3i& pos) override {
        const u32 v = m_.scratch_alloc(16);
        m_.write_block(v, &pos, 12);
        const u32 r = m_.call(m_.relocate(0x80042DC8), {mirror_.address(level.self), v});
        m_.scratch_reset();
        return r != 0;
    }
    EntityRef find_tagged(s32 tag, s32 id) override {
        return EntityRef(
            static_cast<s32>(m_.call(m_.relocate(0x80080D58), {static_cast<u32>(tag), static_cast<u32>(id), 0u, 0u})));
    }
    void apply_floor_force(Actor& player) override { r_.replay(0x800833A8, {at(player)}); }
    void begin_loading() override { mirror_.w.game().reloading = 1; }
    bool is_loading() override { return mirror_.w.game().reloading != 0; }

    void anim_bank_select(Actor&, s32 set, s32 variant) override { r_.replay(0x8007A3B4, {set, variant}); }
    s32 anim_bank_use(Actor& a, s32 set, s32 variant) override { return r_.replay(0x8007A5EC, {at(a), set, variant}); }
    void anim_restart(Actor& a, s32 anim) override { r_.replay(0x8007A814, {at(a), anim}); }
    void anim_set(Actor& a, s32 anim) override { r_.replay(0x8007A8A4, {at(a), anim}); }
    void anim_set_now(Actor& a, s32 anim) override { r_.replay(0x8007A98C, {at(a), anim}); }
    s32 anim_loop(Actor& a, s32 anim, s32 speed, s32 blend) override {
        return r_.replay(0x8007AB54, {at(a), anim, speed, blend});
    }
    s32 anim_once(Actor& a, s32 anim, s32 speed, s32 blend) override {
        return r_.replay(0x8007AC6C, {at(a), anim, speed, blend});
    }
    void upper_anim_set(Actor& a, s32 anim) override { r_.replay(0x8007AD84, {at(a), anim}); }
    void upper_anim_set_now(Actor& a, s32 anim) override { r_.replay(0x8007AE04, {at(a), anim}); }
    void upper_anim_restart_now(Actor& a, s32 anim) override { r_.replay(0x8007A880, {at(a), anim}); }
    s32 upper_anim_advance(Actor& a, s32 anim, s32 speed, s32 blend) override {
        return r_.replay(0x8007AEEC, {at(a), anim, speed, blend});
    }
    s32 anim_speed(const Actor& a) override { return ask(0x8007B388, a, 0); }
    s32 anim_blend_speed(const Actor& a) override { return ask(0x8007B3B8, a, 0); }
    s32 anim_first_frame(const Actor& a, s32 anim) override { return ask(0x8007B3E8, a, anim); }
    s32 anim_last_frame(const Actor& a, s32 anim) override { return ask(0x8007B40C, a, anim); }
    void anim_sound(Actor&, bool once, s32 before, s32 now, s32 frame, s32 bank, s32 sound) override {
        r_.replay(0x8004D3C4, {once ? 1 : 0, before, now, frame, bank, sound});
    }
    void anim_step(Actor& a, bool once, s32 before, s32 now, s32 frame, s32 step) override {
        r_.replay(0x8004D3C4, {once ? 1 : 0, before, now, frame, at(a), step});
    }
    s32 surface_below(const Actor& actor) override {
        Surface floor;
        if (contact_surface(actor, ContactSlot::Floor, floor)) return floor.kind();
        return static_cast<s32>(mirror_.global(0x800CCDCC));
    }
    Vec3s body_size(const Actor& actor) override {
        const u32 size = m_.relocate(0x800C1CE8) + static_cast<u32>(actor.character_id) * 100;
        return {m_.rs16(size), m_.rs16(size + 2), m_.rs16(size + 4)};
    }
    void apply_character_defaults(Actor&) override { r_.replay(0x8005DA28, {}); }
    void attach_shadow(Actor& a) override { r_.replay(0x80040038, {at(a)}); }

    s32 weapon_update(Actor&) override { return r_.replay(0x8008D53C, {}); }
    void shoot(Actor&, s32 shot) override { r_.replay(0x8008C050, {shot}); }
    void drop_egg(Actor&) override { r_.replay(0x8008FAAC, {}); }
    void reset_weapons(Actor&) override { r_.replay(0x8008B584, {}); }
    void update_weapon_effects(Actor&) override { r_.replay(0x80091A7C, {}); }

    void jetpack_breaks(Actor&) override { r_.replay(0x80073464, {kBankEffects, 3, -2}); }
    void jetpack_explodes(Actor&) override {}
    void body_effects(Actor& a, s32 kind) override { r_.replay(0x8008A550, {at(a), kind}); }

    void sound(s32 bank, s32 number) override { r_.replay(0x80073464, {bank_of(bank), number, -2}); }
    void sound_default_volume(s32 bank, s32 number) override { r_.replay(0x80073464, {bank_of(bank), number, -1}); }
    void sound_on_actor(Actor& a, s32 bank, s32 number) override {
        r_.replay(0x80078204, {at(a), bank_of(bank), number});
    }
    void footstep(Actor&, s32 step) override { r_.replay(0x80078260, {0, bank_of(kMainBank), step}); }
    void voice_hurt(Actor&, s32 kind, s32 health) override { r_.replay(0x80098ED4, {kind, health}); }
    void voice_long_fall(Actor& a) override { r_.replay(0x800991F8, {at(a)}); }
    void voice_climb(Actor&) override { r_.replay(0x80099DF8, {}); }
    void voice_event(Actor&, s32 line, s32 yaw) override { r_.replay(0x8009A4B0, {line, yaw}); }
    void voice_stop_centred() override {
        if (mirror_.global(0x800CD150) != 0) r_.replay(0x80097F9C, {});
    }

private:
    s32 at(const Actor& actor) const { return static_cast<s32>(mirror_.address(actor.self)); }
    s32 bank_of(s32 bank) {
        if (bank == kMainBank) return static_cast<s32>(m_.call(m_.relocate(0x8007798C)));
        if (bank == kEnemyBank) return static_cast<s32>(m_.call(m_.relocate(0x80077904)));
        return bank;
    }
    s32 ask(u32 function, const Actor& actor, s32 anim) {
        // Only the character counts, which a new set of animations changes in between.
        const u32 real = mirror_.address(actor.self);
        const u32 copy = m_.scratch_alloc(kActorSize);
        std::vector<u8> block(kActorSize);
        m_.read_block(real, block.data(), block.size());
        m_.write_block(copy, block.data(), block.size());
        m_.w32(copy + 0x2C8, static_cast<u32>(actor.character_id));
        const s32 r = static_cast<s32>(m_.call(m_.relocate(function), {copy, static_cast<u32>(anim)}));
        m_.scratch_reset();
        return r;
    }
    bool read(u32 triangle, Surface& out) {
        if (triangle < 0x80000000) return false;
        out.normal = {m_.rs16(triangle), m_.rs16(triangle + 2), m_.rs16(triangle + 4)};
        out.flags = m_.r16(triangle + 0xE);
        out.tag_id = m_.r8(triangle + 0x16);
        out.tag_value = m_.r8(triangle + 0x17);
        for (u32 i = 0; i < 3; ++i) out.vertex_y[i] = m_.rs16(triangle + 0xA + i * 8);
        return true;
    }

    Recorder& r_;
    Machine& m_;
    Mirror& mirror_;
};

s8 stick(int raw, bool up) { return static_cast<s8>(std::clamp(up ? 0x80 - raw : raw - 0x80, -127, 127)); }

}  // namespace

PlayerCompare::PlayerCompare(Machine& machine) : m_(machine), first_tick_(machine.ticks()) {
    world_ = std::make_unique<World>(with_scripts("").source());
    if (world_->find_system<PlayerSystem>() == nullptr) world_->add_system<PlayerSystem>(*world_);
    mirror_ = std::make_unique<Mirror>(m_, *world_);
    recorder_ = std::make_unique<Recorder>(Recorder{m_, *mirror_, false, 0, {}, {}, {}});
    world_->system<PlayerSystem>().set_links(std::make_unique<ReplayLinks>(*recorder_));
    const auto hook = [&](u32 address, std::function<bool()> f) {
        hooks_.push_back(m_.on_call(m_.relocate(address), [f](Machine&) { return f(); }));
    };
    for (const Known& k : kKnown) hook(k.address, [this, &k] { return recorder_->on_call(k); });
    hook(0x80059A3C, [this] { return recorder_->on_ray(); });
    const auto entry = [&](const char* what, u32 address, std::function<void()> port) {
        hook(address, [this, what, address, port] {
            if (active_) return false;
            compare(what, address, port);
            return true;
        });
    };
    entry("player_init", 0x8004A4A0, [this] { PlayerController(*world_, 0).init(); });
    hook(0x8004AB10, [this] {
        if (!active_) make_changes();
        return false;
    });
    entry("player_update", 0x8004AB10, [this] {
        const Actor* player = world_->actor(world_->player(0).actor);
        anims_seen.insert(std::format("{}/{:X}{}", world_->player(0).movement_mode, player->anim_id,
                                      player->anim_set_is_scripted != 0 ? "s" : ""));
        PlayerController(*world_, 0).update();
    });
    entry("read_buttons", 0x800618E0, [this] {
        const u32 pad = m_.relocate(0x800CE058);
        PlayerInput input;
        input.buttons = ~(static_cast<u32>(m_.r8(pad + 2)) << 8 | m_.r8(pad + 3)) & 0xFFFF;
        if (m_.r8(pad + 1) != 0x41) {
            input.right_x = stick(m_.r8(pad + 4), false);
            input.right_y = stick(m_.r8(pad + 5), true);
            input.left_x = stick(m_.r8(pad + 6), false);
            input.left_y = stick(m_.r8(pad + 7), true);
        }
        PlayerController(*world_, 0).read_buttons(input);
    });
    entry("respawn", 0x80040DA0, [this] { PlayerController(*world_, 0).respawn(static_cast<s32>(m_.arg(0))); });
    entry("camera_init", 0x80042174, [this] { init_camera(*world_, 0); });
    entry("camera_update", 0x80042288, [this] { update_camera(*world_, 0); });
}

PlayerCompare::~PlayerCompare() {
    for (const int id : hooks_) m_.remove_hook(id);
}

void PlayerCompare::load_changes(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("cannot read " + path);
    for (std::string line; std::getline(file, line);) {
        std::istringstream words(line);
        Change change;
        std::string kind;
        if (!(words >> change.tick >> kind)) continue;
        if (kind == "set") words >> change.name;
        for (std::string value; words >> value;) change.values.push_back(value);
        changes.push_back(std::move(change));
    }
}

void PlayerCompare::make_changes() {
    while (!changes.empty() && m_.ticks() - first_tick_ >= changes.front().tick) {
        const Change change = changes.front();
        changes.pop_front();
        const auto number = [&](const std::string& text) -> u32 {
            if (text == "player") return m_.r32(m_.game() + 0x54);
            if (text.starts_with("str:")) {
                const u32 at = m_.scratch_alloc(static_cast<u32>(text.size()));
                m_.write_block(at, text.c_str() + 4, text.size() - 3);
                return at;
            }
            return static_cast<u32>(std::stoll(text, nullptr, 0));
        };
        if (change.name.empty()) {
            std::vector<u32> args;
            for (std::size_t i = 1; i < change.values.size(); ++i) args.push_back(number(change.values[i]));
            m_.call(m_.relocate(number(change.values.at(0))), args);
            m_.scratch_reset();
            continue;
        }
        mirror_->import();
        bool found = false;
        for (const Mirror::Number& n : mirror_->numbers()) {
            if (n.name != change.name) continue;
            const u32 value = number(change.values.at(0));
            m_.write_block(n.address, &value, static_cast<std::size_t>(std::abs(n.size)));
            found = true;
        }
        if (!found) throw std::runtime_error("no number is called " + change.name);
    }
}

void PlayerCompare::compare(const char* what, u32 address, const std::function<void()>& port) {
    active_ = true;
    const std::vector<u32> args{m_.arg(0), m_.arg(1), m_.arg(2), m_.arg(3)};
    mirror_->import();
    recorder_->calls.clear();
    recorder_->rays.clear();
    recorder_->problems.clear();
    recorder_->recording = true;
    const u32 result = m_.call(m_.relocate(address), args);
    recorder_->recording = false;
    port();
    ++updates;
    ++calls[what];
    std::vector<std::string>& problems = recorder_->problems;
    for (const Call& call : recorder_->calls)
        problems.push_back(std::string("does not call ") + known(call.address)->name);
    for (const Mirror::Number& n : mirror_->numbers()) {
        const s32 wanted = mirror_->original(n), got = Mirror::ported(n);
        if (wanted != got) problems.push_back(std::format("{} = {} instead of {}", n.name, got, wanted));
    }
    if (world_->random().state() != m_.r32(mirror_->random_seed_address())) problems.push_back("random numbers differ");
    if (!problems.empty()) {
        ++failures;
        if (failures <= max_reports && report) {
            const Actor* player = world_->actor(world_->player(0).actor);
            std::string text = std::format("tick {} {} (mode {}, anim {:X}):", m_.ticks(), what,
                                           world_->player(0).movement_mode, player != nullptr ? player->anim_id : -1);
            for (std::size_t i = 0; i < problems.size() && i < 12; ++i) text += "\n    " + problems[i];
            if (problems.size() > 12) text += std::format("\n    and {} more", problems.size() - 12);
            report(text);
        }
    }
    m_.set_result(result);
    active_ = false;
}

}  // namespace blasto::test
