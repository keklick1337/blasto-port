// The weapons against the original's functions: a world is copied from the original's memory, the original runs with
// all calls into other parts (billboards, sounds, scripts ...) answered by the test and written down, then ours runs
// with the same answers. Calls, their order and arguments, all fields of all actors, the weapons' variables and the
// seed of rand() must be the same.
#include "framework/sh_test.h"
#include "game/script/script_system.h"
#include "game/weapons/movement.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/weapons.h"
#include "oracle.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace blasto;

namespace {

constexpr u32 kGamePointer = 0x800CDC9C;
constexpr u32 kHeld = 0x800CDE80, kHeldBefore = 0x800CDC08, kLeaving = 0x800CCD08, kHazard = 0x800CCCEC;
constexpr u32 kCheats = 0x800100B8;
constexpr s32 kLevelBank = 0x78666D61, kEnemyBank = 0x31306E65;

std::mt19937 generator(20240607);
s32 pick(s32 low, s32 high) { return std::uniform_int_distribution<s32>(low, high)(generator); }
bool chance(int percent) { return pick(0, 99) < percent; }

struct Entry {
    std::string name;
    std::vector<s32> args;
    std::vector<s32> answer;
    bool operator==(const Entry& o) const { return name == o.name && args == o.args; }
    std::string text() const {
        std::string out = name + "(";
        char number[24];
        for (s32 a : args) std::snprintf(number, sizeof number, "%x ", static_cast<unsigned>(a)), out += number;
        return out + ")";
    }
};

int type_size(FieldType type) {
    switch (type) {
        case FieldType::S8:
        case FieldType::U8:
            return 1;
        case FieldType::S16:
        case FieldType::U16:
            return 2;
        default:
            return 4;
    }
}

class Bench {
public:
    oracle::Machine m;
    std::vector<Entry> log;
    std::size_t cursor = 0;
    std::map<u32, s32> refs;       // address of the original -> our reference
    std::map<s32, u32> addresses;  // and back
    std::vector<u32> actors;       // of the original, in the order of its list
    std::unique_ptr<World> world;
    Weapons* weapons = nullptr;
    std::vector<std::string> errors;
    s32 hazard = 0;
    std::vector<oracle::u8> ram;
    std::vector<oracle::u8> live_ram = std::vector<oracle::u8>(0x200000);
    std::vector<oracle::u8> live_scratchpad = std::vector<oracle::u8>(0x400);
    u32 rand_seed = 0;
    u32 game = 0;
    u32 loop_record = 0;
    s32 loop_frames = 0;
    u32 wall_polygon = 0, wall_object = 0;
    bool message_sent = false;
    bool answering = false;  // the calls into other parts are answered by the test; off: the game runs as it is
    std::map<std::string, int> seen;  // calls of the original in the comparisons so far

    static oracle::Config config() {
        oracle::Config c;
        c.draw = false;
        const std::filesystem::path root = BL_PROJECT_DIR;
        for (const auto& path : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
            if (std::filesystem::exists(path)) c.disc = path.string();
        }
        if (const char* env = std::getenv("BLASTO_DISC")) c.disc = env;
        return c;
    }

    explicit Bench(int level) : m(config()) {
        m.start_level(level);
        m.run_ticks(150);
        ram.resize(0x200000);
        m.read_block(0x80000000, ram.data(), ram.size());
        game = m.r32(kGamePointer);
        // rand(): lui/addiu or gp relative; found by what a call changes.
        rand_seed = find_seed();
        hook();
    }

    u32 find_seed() {
        for (u32 a = 0x800C0000; a < 0x800D0000; a += 4) {
            const u32 before = m.r32(a);
            m.w32(a, 0x12345678);
            m.call(m.address_of("rand"));
            const bool found = m.r32(a) == 0x12345678u * 0x41C64E6Du + 12345u;
            m.w32(a, before);
            if (found) return a;
        }
        return 0;
    }

    // --- The original's side -----------------------------------------------------------------------------------------

    void note(std::string name, std::vector<s32> args, std::vector<s32> answer = {}) {
        log.push_back({std::move(name), std::move(args), std::move(answer)});
    }
    s32 sarg(int i) { return static_cast<s32>(m.arg(i)); }
    std::string text_at(u32 a, size_t max) { return a == 0 ? std::string() : m.string_at(a, max); }
    static s32 hash(std::string_view text) {
        u32 h = 2166136261u;
        for (char c : text) h = (h ^ static_cast<u8>(c)) * 16777619u;
        return static_cast<s32>(h);
    }
    void replace(u32 address, std::function<s32()> handler) {
        m.on_call(address, [this, handler = std::move(handler)](oracle::Machine& machine) {
            if (!answering) return false;
            machine.set_result(static_cast<u32>(handler()));
            return true;
        });
    }
    std::vector<s32> with_pos(s32 first, u32 pos, std::vector<s32> rest = {}) {
        std::vector<s32> out{first};
        for (u32 i = 0; i < 3; ++i) out.push_back(pos == 0 ? 0 : m.rs32(pos + i * 4));
        out.insert(out.end(), rest.begin(), rest.end());
        return out;
    }
    s32 answered(std::string name, std::vector<s32> args, s32 answer) {
        note(std::move(name), std::move(args), {answer});
        return answer;
    }

    void hook() {
        // Effects
        replace(0x8008810C, [this] {
            return answered("billboard", with_pos(sarg(0), m.arg(1), {sarg(2)}), chance(90) ? pick(1, 255) : 0);
        });
        replace(0x80087A90, [this] {
            note("size", {sarg(0), sarg(1)});
            return 0;
        });
        replace(0x80087A58, [this] { return answered("get_size", {sarg(0)}, pick(0, 100)); });
        replace(0x80087CB0, [this] {
            note("color", {sarg(0), sarg(1), sarg(2), sarg(3)});
            return 0;
        });
        replace(0x80087C40, [this] {
            const std::vector<s32> rgb{pick(0, 255), pick(0, 255), pick(0, 255)};
            for (int i = 0; i < 3; ++i) m.w32(m.arg(i + 1), static_cast<u32>(rgb[static_cast<size_t>(i)]));
            note("get_color", {sarg(0)}, rgb);
            return 1;
        });
        replace(0x800879F0, [this] {
            note("pos", with_pos(sarg(0), m.arg(1)));
            return 0;
        });
        replace(0x80087584, [this] {
            note("bias", {sarg(0), sarg(1)});
            return 0;
        });
        replace(0x800877C4, [this] {
            if (sarg(1) != 0) note("hidden", {sarg(1), sarg(0)});
            return 0;
        });
        replace(0x800878C0, [this] {
            note("destroy", {sarg(0)});
            return 0;
        });
        replace(0x80083C44,
                [this] { return answered("emitter", with_pos(sarg(0), m.arg(1), {sarg(2), sarg(3)}), pick(1, 32)); });
        replace(0x800844E4, [this] {
            note("emitter_color", {sarg(0), sarg(1), sarg(2), sarg(3)});
            return 0;
        });
        replace(0x80091198, [this] {
            note("ribbon", {sarg(0)});
            return 0;
        });
        replace(0x8008CDB0, [this] {
            note("marker", {sarg(0)});
            return 0;
        });
        replace(0x8008BAC8, [] { return 0; });
        replace(0x8008B988, [] { return 0; });
        // Level
        const auto cast = [this](const char* name) {
            std::vector<s32> args = with_pos(0, m.arg(0));
            const std::vector<s32> way = with_pos(0, m.arg(1));
            args.insert(args.end(), way.begin() + 1, way.end());
            return answered(name, args, chance(30) ? 1 : 0);
        };
        replace(0x80059A3C, [cast] { return cast("level_blocks"); });
        replace(0x8005B46C, [cast] { return cast("actors_block"); });
        replace(0x80059824, [] { return 0; });
        replace(0x800589CC, [this] { return static_cast<s32>(wall_polygon); });
        replace(0x80080D58, [this] { return static_cast<s32>(wall_object); });
        // Actors
        replace(0x8003F728, [this] {
            const u32 record = m.scratch_alloc(0x490);
            note("create", {hash(text_at(m.arg(1), 8))}, {static_cast<s32>(record)});
            Actor fresh;  // the defaults of World::create_actor
            fresh.character_id = -1;
            fresh.draw_depth_offset = 0x118;
            fresh.new_flags = 3;
            fresh.home_pos.y = 1234567890;
            fresh.scale = {0x1000, 0x1000, 0x1000};
            fresh.light_color[0] = fresh.light_color[1] = fresh.light_color[2] = 0x80;
            fresh.light_dir.z = 0x7D00;
            fresh.step_surface = -1;
            for (const FieldInfo& f : fields_of(StructId::Actor)) {
                if (f.original_offset >= 0 && f.type != FieldType::Ref) store(record, f, read_field(&fresh, f));
            }
            return static_cast<s32>(record);
        });
        replace(0x8003DEC4, [this] { return answered("model_is_loaded", {hash(text_at(m.arg(0), 8))}, pick(0, 1)); });
        replace(0x8003ED60, [this] { return answered("model_number", {sarg(0)}, pick(0, 3)); });
        replace(0x8004FD0C, [this] {
            const Matrix matrix = random_matrix();
            std::vector<s32> answer;
            for (u32 i = 0; i < 9; ++i) {
                m.w16(m.arg(1) + i * 2, static_cast<u16>(matrix.m[i / 3][i % 3]));
                answer.push_back(matrix.m[i / 3][i % 3]);
            }
            const s32 t[3] = {matrix.t.x, matrix.t.y, matrix.t.z};
            for (u32 i = 0; i < 3; ++i) m.w32(m.arg(1) + 20 + i * 4, static_cast<u32>(t[i])), answer.push_back(t[i]);
            note("bone", {sarg(0), sarg(2)}, answer);
            return 0;
        });
        replace(0x80095A90, [this] {
            const std::vector<s32> out{pick(-600, 600), pick(-600, 600), pick(-600, 600)};
            for (u32 i = 0; i < 3; ++i) m.w32(m.arg(3) + i * 4, static_cast<u32>(out[i]));
            note("transform", {sarg(0), m.rs16(m.arg(1)), m.rs16(m.arg(1) + 2), m.rs16(m.arg(1) + 4), sarg(2), sarg(4)},
                 out);
            return 0;
        });
        replace(0x80040038, [this] {
            note("shadow", {sarg(0)});
            return 0;
        });
        // Player
        replace(0x8004127C, [this] {
            note("die", {sarg(0), sarg(1)});
            return 0;
        });
        replace(0x8007A3B4, [] { return 0; });
        replace(0x8007A5EC, [this] { return answered("carry", {sarg(0)}, pick(0, 1)); });
        // Sound
        replace(0x8007798C, [] { return kLevelBank; });
        replace(0x80077904, [] { return kEnemyBank; });
        const auto low = [this](int i) { return static_cast<s32>(static_cast<s16>(m.arg(i))); };
        replace(0x80073464, [this, low] {
            note("play", {sarg(0), low(1), low(2), low(3)});
            return 0;
        });
        replace(0x80078204, [this, low] {
            note("play_at", {sarg(0), sarg(1), low(2)});
            return 0;
        });
        replace(0x80078044, [this] {
            note("place", {sarg(0), sarg(1), sarg(2), sarg(3)});
            return 0;
        });
        replace(0x8003EDE4, [] { return 0; });
        replace(0x8003CB50, [this] {
            loop_record = m.scratch_alloc(0x40);
            note("loop", {sarg(0) - 0x460, sarg(1), sarg(2), sarg(3)});
            return static_cast<s32>(loop_record);
        });
        replace(0x80075468, [this, low] {
            note("stop", {sarg(0), low(1)});
            return 0;
        });
        replace(0x800752C4, [this, low] { return answered("pitch", {sarg(0), low(1), low(2)}, pick(40, 80)); });
        replace(0x8007514C, [this, low] {
            note("set_pitch", {sarg(0), low(1), low(2), low(3), low(4)});
            return 0;
        });
        replace(0x80074638, [this, low] { return answered("volume", {sarg(0), low(1), low(2)}, pick(0, 127)); });
        replace(0x800744B0, [this, low] {
            note("fade", {sarg(0), low(1), low(2), low(3), low(4)});
            return 0;
        });
        replace(0x80097FE0, [] { return 1; });
        replace(0x80097F9C, [this] {
            note("interrupt", {});
            return 0;
        });
        replace(0x80098ED4, [this] {
            note("remark_hurt", {sarg(0), sarg(1)});
            return 0;
        });
        replace(0x80099670, [this] {
            note("remark_enemy", {sarg(0), sarg(1)});
            return 0;
        });
        replace(0x8009A178, [this] {
            note("remark_shooting", {});
            return 0;
        });
        replace(0x8009927C, [this] {
            note("remark_pickup", {sarg(0)});
            return 0;
        });
        replace(0x8009A4B0, [this, low] {
            note("remark_event", {sarg(0), low(1)});
            return 0;
        });
        // Scripts
        replace(0x80062D60, [this] {
            note("start", {sarg(0), hash(text_at(m.arg(1), 8)), hash(text_at(m.arg(2), 8))});
            return static_cast<s32>(log.size());  // number of the record + 1
        });
        replace(0x80062E50, [this] {
            Entry& entry = log[static_cast<size_t>(sarg(0)) - 1];
            for (int i = 0; i < sarg(1); ++i) entry.args.push_back(sarg(i + 2));
            return 0;
        });
        replace(0x8006371C, [this] {
            note("event", {sarg(0), sarg(1), sarg(2)});
            return 0;
        });
        replace(0x80062540, [this] {
            std::vector<s32> args{sarg(0), sarg(1), sarg(2)};
            for (int i = 0; i < sarg(4); ++i) args.push_back(m.rs32(m.arg(3) + static_cast<u32>(i) * 4));
            note("message", args);
            return 0;
        });
    }

    static Matrix random_matrix() {
        Matrix out = rot_matrix_yxz({static_cast<s16>(pick(0, 4095)), static_cast<s16>(pick(0, 4095)), 0});
        out.t = {pick(-20000, 20000), pick(-3000, 3000), pick(-20000, 20000)};
        return out;
    }

    // --- Memory ------------------------------------------------------------------------------------------------------

    s32 load(u32 record, const FieldInfo& f) {
        const u32 a = record + static_cast<u32>(f.original_offset);
        switch (f.type) {
            case FieldType::S8:
                return static_cast<s8>(m.r8(a));
            case FieldType::U8:
                return m.r8(a);
            case FieldType::S16:
                return m.rs16(a);
            case FieldType::U16:
                return m.r16(a);
            default:
                return m.rs32(a);
        }
    }
    void store(u32 record, const FieldInfo& f, s32 value) {
        const u32 a = record + static_cast<u32>(f.original_offset);
        const int size = type_size(f.type);
        if (size == 1) m.w8(a, static_cast<u32>(value));
        if (size == 2) m.w16(a, static_cast<u32>(value));
        if (size == 4) m.w32(a, static_cast<u32>(value));
    }
    void set(u32 actor, const char* name, s32 value) {
        const FieldInfo* f = find_field(StructId::Actor, name);
        if (f == nullptr) std::abort();
        store(actor, *f, value);
    }
    s32 get(u32 actor, const char* name) { return load(actor, *find_field(StructId::Actor, name)); }
    u32 player() { return m.r32(game + 0x54); }

    // Everything back as it was after the start.
    void begin() {
        m.write_block(0x80000000, ram.data(), ram.size());
        m.scratch_reset();
        log.clear();
        errors.clear();
        cursor = 0;
        loop_record = 0;
        loop_frames = 0;
        actors.clear();
        for (u32 a = m.r32(game + 0x48); a != 0; a = m.r32(a + 0x1C)) actors.push_back(a);
        m.w32(rand_seed, static_cast<u32>(generator()));
        wall_polygon = m.scratch_alloc(0x20);
        wall_object = m.scratch_alloc(0x80);
        m.w32(0x800CD150, 1);
    }

    // The moment the running game is in, for `compare_live`.
    void begin_live() {
        m.read_block(0x80000000, live_ram.data(), live_ram.size());
        m.read_block(0x1F800000, live_scratchpad.data(), live_scratchpad.size());
        m.scratch_reset();
        log.clear();
        errors.clear();
        cursor = 0;
        loop_record = 0;
        loop_frames = 0;
        actors.clear();
        for (u32 a = m.r32(game + 0x48); a != 0; a = m.r32(a + 0x1C)) actors.push_back(a);
        wall_polygon = m.scratch_alloc(0x20);
        wall_object = m.scratch_alloc(0x80);
        m.w32(0x800CD150, 1);
        m.w32(kHazard, 0);
    }
    void end_live() {
        m.write_block(0x80000000, live_ram.data(), live_ram.size());
        m.write_block(0x1F800000, live_scratchpad.data(), live_scratchpad.size());
    }

    static bool is_bookkeeping(const FieldInfo& f) {
        return f.name == "first_script" || f.name == "first_trigger" || f.name == "first_message" ||
               f.name == "update_kind" || f.name == "model" || f.name == "skin_model" || f.name == "level" ||
               f.name == "group" || f.name == "tagged_objects" || f.name == "self" || f.name == "placement" ||
               f.name == "next_in_group" || f.name == "prev_in_group" || f.name == "ground_level" ||
               f.name == "wall_level" || f.name == "ledge_level";
    }
    s32 to_ref(u32 address) {
        const auto it = refs.find(address);
        return it == refs.end() ? 0 : it->second;
    }

    // A world with the actors, the player and the weapons of the original's memory.
    void copy_world() {
        DataSource source;
        source.read = [](const std::string&) { return std::optional<std::string>(); };
        source.list = [](const std::string&) { return std::vector<std::string>(); };
        world = std::make_unique<World>(std::move(source));
        weapons = world->find_system<Weapons>();
        if (weapons == nullptr) weapons = &world->add_system<Weapons>(*world);
        weapons->set_links(make_links());
        refs.clear();
        addresses.clear();
        const auto link = [this](u32 address, EntityRef ref) {
            refs[address] = ref.id;
            addresses[ref.id] = address;
        };
        link(game, world->game().self);
        LevelInstance& level = world->create_level(0);
        for (auto it = actors.rbegin(); it != actors.rend(); ++it) link(*it, world->create_actor().self);
        for (u32 address : actors) {
            Actor& actor = *world->actor(EntityRef(refs[address]));
            for (const FieldInfo& f : fields_of(StructId::Actor)) {
                if (f.original_offset < 0 || is_bookkeeping(f)) continue;
                const s32 value = load(address, f);
                write_field(&actor, f, f.type == FieldType::Ref ? to_ref(static_cast<u32>(value)) : value);
            }
            if (const u32 model = m.r32(address + 0x64))
                actor.model = world->create_model(Name8(m.string_at(model + 0x1C, 8))).self;
            if (m.r32(address + 0x48) != 0) actor.level = level.self;
        }
        PlayerState& state = world->player(0);
        for (const FieldInfo& f : fields_of(StructId::GameState)) {
            if (f.original_offset < 0 || f.name.starts_with("first_") || f.type == FieldType::Name) continue;
            const s32 value = load(game, f);
            write_field(&world->game(), f, f.type == FieldType::Ref ? to_ref(static_cast<u32>(value)) : value);
        }
        for (const FieldInfo& f : fields_of(StructId::PlayerState)) {
            if (f.original_offset < 0 || f.type == FieldType::SafePosition) continue;
            const s32 value = load(game, f);
            write_field(&state, f, f.type == FieldType::Ref ? to_ref(static_cast<u32>(value)) : value);
        }
        state.connected = 1;
        world->random().seed(m.r32(rand_seed));
        hazard = m.rs32(kHazard);
        each_variable([this](u32 address, int size, auto& value, const char*) {
            using T = std::remove_reference_t<decltype(value)>;
            value = static_cast<T>(size == 1 ? m.r8(address) : size == 2 ? m.rs16(address) : m.rs32(address));
        });
        PlayerWeapons& w = weapons->player(0);
        for (u32 i = 0; i < 3; ++i) w.lock_targets[i] = EntityRef(to_ref(m.r32(0x801F4858 + i * 4)));
        for (u32 i = 0; i < 32; ++i) {
            weapons->shared().flame_pos[i] = {m.rs32(0x801F4878 + i * 16), m.rs32(0x801F487C + i * 16),
                                              m.rs32(0x801F4880 + i * 16)};
        }
        ScriptSystem& scripts = world->scripts();
        scripts.on_start = [this](EntityRef owner, Name8 name, Name8 kind, std::span<const s32> args) {
            std::vector<s32> list{at(owner), hash(name.view()), hash(kind.view())};
            for (s32 a : args) list.push_back(at_value(a));
            play("start", list);
        };
        scripts.on_event = [this](EntityRef object, s32 event, std::span<const s32> args) {
            // Part of sending a message, which the original's side answers as a whole.
            if (event == 0 && std::exchange(message_sent, false)) return;
            play("event", {at(object), event, args.empty() ? 0 : at_value(args[0])});
        };
        scripts.on_message = [this](EntityRef receiver, EntityRef sender, s32 type, std::span<const s32> args) {
            std::vector<s32> list{at(receiver), at(sender), type};
            for (s32 a : args) list.push_back(at_value(a));
            play("message", list);
            message_sent = true;
        };
    }

    template <class F>
    void each_variable(F&& f) {
        PlayerWeapons& w = weapons->player(0);
        SharedWeapons& s = weapons->shared();
        f(0x800CD432, 2, w.special_weapon, "special_weapon");
        f(0x800CD434, 2, w.pistol_level, "pistol_level");
        f(0x800CD436, 2, w.ammo, "ammo");
        f(0x800CD430, 2, w.big_health, "big_health");
        f(0x800CD542, 2, w.pending_health, "pending_health");
        f(0x800CD51A, 2, w.endless, "endless");
        f(0x800CD51C, 2, w.pistol_charge, "pistol_charge");
        f(0x800CD51E, 2, w.special_charge, "special_charge");
        f(0x800CD520, 2, w.pistol_queued, "pistol_queued");
        f(0x800CD522, 2, w.special_queued, "special_queued");
        f(0x800CD528, 2, w.flame_stream, "flame_stream");
        f(0x800CD540, 2, w.ammo_display_timer, "ammo_display_timer");
        f(0x800CD52C, 4, w.update_frame, "update_frame");
        f(0x800CD534, 4, w.double_tap_active, "double_tap_active");
        f(0x800CD538, 4, w.special_press_frame, "special_press_frame");
        f(0x800CD53C, 4, w.double_tap_frame, "double_tap_frame");
        f(0x800CD5BC, 4, w.trigger_state, "trigger_state");
        f(0x800CD548, 4, w.recent_shot_index, "recent_shot_index");
        f(0x800CD5B4, 4, w.lock_frame, "lock_frame");
        f(0x800CD5B8, 4, w.lock_timer, "lock_timer");
        f(0x800CD438, 4, w.banner_frame, "banner_frame");
        f(0x800CCD9C, 4, w.hurt_until_frame, "hurt_until_frame");
        f(0x800CCDA0, 4, w.hurt_check_frame, "hurt_check_frame");
        for (u32 i = 0; i < 4; ++i) f(0x800D0D70 + i * 4, 4, w.recent_shot_frames[i], "recent_shot_frames");
        f(0x800CD524, 2, s.shots_muted, "shots_muted");
        f(0x800CD526, 1, s.heavy_effect_a, "heavy_effect_a");
        f(0x800CD527, 1, s.heavy_effect_b, "heavy_effect_b");
        f(0x800CD5C0, 4, s.last_flame_frame, "last_flame_frame");
        f(0x800CD5C4, 4, s.shot_counter, "shot_counter");
        f(0x800CD5E8, 4, s.flame_frame, "flame_frame");
        for (u32 i = 0; i < 32; ++i) f(0x800D2F98 + i, 1, s.flame_ages[i], "flame_ages");
    }

    // --- Our side ----------------------------------------------------------------------------------------------------

    void fail(std::string text) {
        if (errors.size() < 12) errors.push_back(std::move(text));
    }
    s32 at(EntityRef ref) {
        if (!ref) return 0;
        const auto it = addresses.find(ref.id);
        return it == addresses.end() ? -1 : static_cast<s32>(it->second);
    }
    s32 at_value(s32 value) { return addresses.contains(value) ? static_cast<s32>(addresses[value]) : value; }

    std::vector<s32> play(const std::string& name, std::vector<s32> args) {
        const Entry mine{name, std::move(args), {}};
        if (cursor >= log.size()) {
            fail("call too many: " + mine.text());
            return {};
        }
        const Entry& expected = log[cursor++];
        if (!(expected == mine)) fail("call " + mine.text() + ", the original " + expected.text());
        return expected.name == name ? expected.answer : std::vector<s32>{};
    }
    s32 play1(const std::string& name, std::vector<s32> args) {
        const std::vector<s32> answer = play(name, std::move(args));
        return answer.empty() ? 0 : answer[0];
    }

    std::unique_ptr<WeaponLinks> make_links();
    s32 ask(u32 function, const Actor& actor, s32 value = 0) {
        return static_cast<s32>(m.call(function, {static_cast<u32>(at(actor.self)), static_cast<u32>(value)}));
    }

    // Compares everything after both have run.
    void compare() {
        for (const Entry& e : log) ++seen[e.name];
        if (cursor < log.size()) fail("call missing: " + log[cursor].text());
        for (const auto& [address, ref] : refs) {
            const Actor* actor = world->actor(EntityRef(ref));
            if (actor == nullptr) continue;
            const bool fresh = address < 0x80010000;
            for (const FieldInfo& f : fields_of(StructId::Actor)) {
                if (f.original_offset < 0 || is_bookkeeping(f)) continue;
                if (fresh && (f.name.starts_with("next_") || f.name.starts_with("prev_"))) continue;
                if (f.name == "prev_actor" || f.name == "prev_sibling") continue;
                const s32 mine = read_field(actor, f);
                const s32 theirs = load(address, f);
                const bool same = f.type == FieldType::Ref ? at(EntityRef(mine)) == theirs ||
                                                                 (mine == 0 && !refs.contains(static_cast<u32>(theirs)))
                                                           : mine == theirs;
                if (!same) {
                    char text[160];
                    std::snprintf(text, sizeof text, "%s of %x: %d, the original %d", std::string(f.name).c_str(),
                                  address, mine, theirs);
                    fail(text);
                }
            }
        }
        each_variable([this](u32 address, int size, auto& value, const char* name) {
            const s32 theirs = size == 1 ? m.r8(address) : size == 2 ? m.rs16(address) : m.rs32(address);
            if (static_cast<s32>(value) != theirs) {
                fail(std::string(name) + ": " + std::to_string(value) + ", the original " + std::to_string(theirs));
            }
        });
        for (u32 i = 0; i < 3; ++i) {
            if (at(weapons->player(0).lock_targets[i]) != m.rs32(0x801F4858 + i * 4)) fail("lock_targets");
        }
        for (u32 i = 0; i < 32; ++i) {
            const Vec3i theirs{m.rs32(0x801F4878 + i * 16), m.rs32(0x801F487C + i * 16), m.rs32(0x801F4880 + i * 16)};
            if (!(weapons->shared().flame_pos[i] == theirs)) fail("flame_pos");
        }
        if (world->random().state() != m.r32(rand_seed)) fail("seed of rand");
        if (hazard != m.rs32(kHazard)) fail("hazard");
        if (world->player(0).lives != m.rs16(game + 0x4E2)) fail("lives");
        if (world->game().chicken_count != m.rs16(game + 0x6C)) fail("chicken_count");
        if (loop_record != 0 && loop_frames != m.rs32(loop_record + 0x24)) fail("frames of the loop sound");
    }

    // Flight of a shot. The markers are a list of ours and calls of the original.
    void fly(Actor& shot) {
        std::vector<Entry> markers;
        std::erase_if(log, [&](const Entry& e) {
            if (e.name != "marker") return false;
            markers.push_back(e);
            return true;
        });
        weapons->begin_tick();
        weapons->update_shot(shot);
        const auto& mine = weapons->pictures().markers;
        if (mine.size() != markers.size()) fail("number of markers");
        for (size_t k = 0; k < std::min(mine.size(), markers.size()); ++k) {
            if (at(mine[k].target) != markers[k].args[0]) fail("target of a marker");
        }
    }

    bool report(const std::string& what) {
        if (errors.empty()) return true;
        std::printf("  %s\n", what.c_str());
        for (const std::string& e : errors) std::printf("    %s\n", e.c_str());
        return false;
    }

    // --- Random states -----------------------------------------------------------------------------------------------

    void random_weapons() {
        const auto w16 = [this](u32 a, s32 v) { m.w16(a, static_cast<u32>(v)); };
        const s32 frame = pick(100, 5000);
        m.w32(game + 0x60, static_cast<u32>(frame));
        w16(0x800CD432, chance(20) ? 0 : pick(1, 8) == 1 ? 0 : pick(2, 8));
        w16(0x800CD434, pick(0, 2));
        w16(0x800CD436, chance(20) ? pick(1, 3) : pick(1, 200));
        w16(0x800CD430, pick(0, 1));
        w16(0x800CD542, chance(30) ? pick(0, 4000) : 0);
        w16(0x800CD51A, pick(0, 1));
        w16(0x800CD51C, chance(40) ? 0 : pick(-3, 16));
        w16(0x800CD51E, chance(40) ? 0 : pick(-30, 45));
        w16(0x800CD520, pick(0, 1));
        w16(0x800CD522, pick(0, 1));
        w16(0x800CD528, pick(0, 31));
        w16(0x800CD540, pick(0, 85));
        m.w32(0x800CD52C, static_cast<u32>(frame - (chance(85) ? 1 : pick(0, 2))));
        m.w32(0x800CD534, static_cast<u32>(chance(20)));
        m.w32(0x800CD538, static_cast<u32>(frame - pick(1, 12)));
        m.w32(0x800CD53C, static_cast<u32>(frame - pick(1, 60)));
        static const s32 kStates[] = {0, 1, 2, 4, 0x10, 0x20, 0x40};
        m.w32(0x800CD5BC, static_cast<u32>(kStates[pick(0, 6)]));
        m.w32(0x800CD548, static_cast<u32>(pick(0, 3)));
        for (u32 i = 0; i < 4; ++i) m.w32(0x800D0D70 + i * 4, static_cast<u32>(frame - pick(0, 30)));
        m.w32(0x800CD5B4, static_cast<u32>(frame - pick(0, 2)));
        m.w32(0x800CD5B8, static_cast<u32>(pick(0, 5)));
        m.w32(0x800CD5C0, static_cast<u32>(frame - pick(0, 8)));
        m.w32(0x800CD5C4, static_cast<u32>(pick(0, 8)));
        m.w32(0x800CD5E8, static_cast<u32>(frame - pick(0, 1)));
        for (u32 i = 0; i < 32; ++i) {
            m.w8(0x800D2F98 + i, static_cast<u32>(chance(50) ? 0 : chance(50) ? 0x82 : pick(1, 3)));
            for (u32 k = 0; k < 3; ++k) m.w32(0x801F4878 + i * 16 + k * 4, static_cast<u32>(pick(-9000, 9000)));
        }
        w16(0x800CD524, chance(10));
        w16(0x800CD526, chance(50) ? 0 : pick(0, 0xFFFF));
        m.w32(kLeaving, static_cast<u32>(chance(3)));
        m.w32(0x800CCD9C, static_cast<u32>(frame + pick(-3, 3)));
        m.w32(0x800CCDA0, static_cast<u32>(frame + pick(-2, 1)));
        m.w32(kHazard, 0);
        m.w32(kCheats, static_cast<u32>(chance(70) ? 0 : pick(0, 0x3FFF)));
        static const u32 kButtons[] = {0, 0x80, 0x20, 0xA0, 0x4, 0x84, 0x24};
        m.w32(kHeld, kButtons[pick(0, 6)]);
        m.w32(kHeldBefore, kButtons[pick(0, 6)]);
        m.w16(game + 0x4E0, chance(20));
        m.w32(game + 0x328, chance(10));
        m.w32(game + 0x474, chance(5));
        m.w16(game + 0x12A, chance(10));
        for (u32 i = 0; i < 3; ++i) m.w32(0x801F4858 + i * 4, chance(50) ? 0 : any_actor());
    }
    u32 any_actor() { return actors[static_cast<size_t>(pick(0, static_cast<s32>(actors.size()) - 1))]; }
    u32 any_enemy() {
        std::vector<u32> list;
        for (u32 a : actors) {
            if (a != player() && a != m.r32(game + 0x58) && m.r32(a + 0x24) == 0) list.push_back(a);
        }
        return list.empty() ? 0 : list[static_cast<size_t>(pick(0, static_cast<s32>(list.size()) - 1))];
    }
    // Actors become enemies, targets and so on around the player.
    void random_actors() {
        static const s32 kKinds[] = {2, 2, 2, 2, 0x800, 0x4000, 0x80, 0x10, 0x20, 0x400};
        const u32 hero = player();
        for (u32 a : actors) {
            if (a == hero || a == m.r32(game + 0x58)) continue;
            set(a, "collision_kind", kKinds[pick(0, 9)]);
            set(a, "health", chance(10) ? pick(-100, 0) : pick(1, 4000));
            set(a, "damage", chance(30) ? 0 : pick(1, 900));
            set(a, "flags", chance(50) ? 0 : 1 << pick(0, 17));
            if (chance(10)) set(a, "flags", static_cast<s32>(generator()) & 0x3FFFF);
            set(a, "on_screen", pick(-1, 1));
            set(a, "being_removed", chance(5));
            set(a, "height", pick(100, 900));
            set(a, "bottom_offset", chance(50) ? 0 : pick(100, 500));
            set(a, "removed_flag", chance(30) ? pick(1, 255) : 0);
            set(a, "contact_flags", chance(20) ? 0x20 : 0);
            set(a, "player_distance_squared", pick(1, 100000000));
            set(a, "shadow", chance(50));
            set(a, "character_id", chance(20) ? -1 : pick(0, 60));
            for (u32 i = 0; i < 3; ++i) {
                const s32 span = i == 1 ? 1500 : 9000;
                const s32 value = m.rs32(hero + 0x1F4 + i * 4) + pick(-span, span);
                m.w32(a + 0x1F4 + i * 4, static_cast<u32>(value));
                m.w32(a + 0x1E4 + i * 4, static_cast<u32>(value + pick(-100, 100)));
                m.w32(a + 0x224 + i * 4, static_cast<u32>(pick(-300, 300)));
            }
            m.w32(a + 0xD0, static_cast<u32>(m.rs32(a + 0x1F8) + pick(-60, 60)));
        }
        set(hero, "health", chance(10) ? pick(-100, 0) : chance(30) ? pick(1, 600) : pick(1, 6000));
        set(hero, "damage", chance(70) ? 0 : pick(1, 600));
        set(hero, "on_screen", 1);
        set(hero, "water_y", chance(70) ? 0xFFFFFF : pick(-3000, 3000));
        set(hero, "flags", chance(80) ? 0 : 1 << pick(0, 17));
        set(hero, "bottom_offset", chance(50) ? 0 : pick(100, 500));
        set(hero, "anim_id", chance(50) ? 0x10 : pick(0, 0x26));
        set(hero, "active_anim_set", chance(80) ? 0 : 1);
        set(hero, "mount", 0);
        const u32 camera = m.r32(game + 0x58);
        set(camera, "water_y", chance(50) ? 0xFFFFFF : -30000);
    }
    // Makes an actor of the original look like a shot in flight.
    s32 make_shot(u32 a) {
        const s32 weapon = pick(1, 31);
        const bool own = chance(50) || weapon <= 2;
        u32 code = static_cast<u32>(weapon) |
                   (own && weapon <= 8 ? static_cast<u32>(pick(0, 1) << 8 | pick(0, 2) << 16 | pick(0, 31) << 24)
                    : chance(60)       ? static_cast<u32>(generator()) & 0xFFFFFF00
                                       : 0);
        if (weapon == kWeaponFlame || weapon == kShotFlame) code &= 0x1FFFFFFF;  // the top byte is a stream
        set(a, "shot_code", static_cast<s32>(code));
        set(a, "flags", 0x1000 | (chance(30) ? 0x20 : 0));
        set(a, "health", 0);
        set(a, "damage", chance(10) ? 0x2A0 : chance(5) ? 1 : pick(2, 3000));
        set(a, "billboards", static_cast<s32>(chance(80) ? generator() : generator() & 0xFF));
        set(a, "script_short_a", pick(0, 25));
        set(a, "script_short_b", pick(0, 12));
        set(a, "script_short_c", pick(0, 14));
        set(a, "script_short_d", pick(0, 7));
        set(a, "collision_kind", chance(80) ? 4 : 0x200);
        set(a, "wall_triangle", chance(50));
        for (const char* slot : {"object_a", "object_b", "object_c"}) {
            set(a, slot, chance(40) ? 0 : static_cast<s32>(any_actor()));
        }
        return weapon;
    }
};

class ReplayLinks final : public WeaponLinks {
public:
    explicit ReplayLinks(Bench& bench) : b(bench) {}
    Bench& b;

    static std::vector<s32> with_pos(s32 first, const Vec3i& pos, std::vector<s32> rest = {}) {
        std::vector<s32> out{first, pos.x, pos.y, pos.z};
        out.insert(out.end(), rest.begin(), rest.end());
        return out;
    }
    s32 billboard(s32 type, const Vec3i& pos, Actor* holder) override {
        return b.play1("billboard", with_pos(type, pos, {holder != nullptr ? b.at(holder->self) : 0}));
    }
    void billboard_size(s32 x, s32 size) override { b.play("size", {x, size}); }
    s32 billboard_get_size(s32 x) override { return b.play1("get_size", {x}); }
    void billboard_color(s32 x, s32 r, s32 g, s32 bl) override { b.play("color", {x, r, g, bl}); }
    bool billboard_get_color(s32 x, s32& r, s32& g, s32& bl) override {
        const std::vector<s32> rgb = b.play("get_color", {x});
        if (rgb.size() == 3) r = rgb[0], g = rgb[1], bl = rgb[2];
        return true;
    }
    void billboard_pos(s32 x, const Vec3i& pos) override { b.play("pos", with_pos(x, pos)); }
    void billboard_depth_bias(s32 x, s32 bias) override { b.play("bias", {x, bias}); }
    void billboard_hidden(s32 x, bool hidden) override {
        if (x != 0) b.play("hidden", {x, hidden ? 1 : 0});
    }
    void billboards_destroy(s32 four) override { b.play("destroy", {four}); }
    s32 emitter(s32 type, const Vec3i& pos, s32 count, s32 scale) override {
        return b.play1("emitter", with_pos(type, pos, {count, scale}));
    }
    void emitter_color(s32 e, s32 r, s32 g, s32 bl) override { b.play("emitter_color", {e, r, g, bl}); }
    void ribbon_to_player(Actor& from) override { b.play("ribbon", {b.at(from.self)}); }
    void show_player_health(int) override {}

    s32 cast(const char* name, const Vec3i& from, const Vec3i& way) {
        return b.play1(name, {0, from.x, from.y, from.z, way.x, way.y, way.z});
    }
    bool level_blocks(Actor&, const Vec3i& from, const Vec3i& way) override {
        return cast("level_blocks", from, way) != 0;
    }
    bool actors_block(Actor&, const Vec3i& from, const Vec3i& way) override {
        return cast("actors_block", from, way) != 0;
    }
    EntityRef tagged_wall(const Actor&, s32& argument) override {
        const s16 flags = b.m.rs16(b.wall_polygon + 0xE);
        if (flags >> 10 == 0 || (flags & 0x100) != 0) return {};
        argument = b.m.r16(b.wall_polygon + 0x16) >> 8;
        const EntityRef object = b.world->create_tagged_object(nullptr, nullptr, 1, 1).self;
        b.addresses[object.id] = b.wall_object;
        return object;
    }

    Actor& create_actor(std::string_view model) override {
        const s32 address = b.play1("create", {Bench::hash(model)});
        Actor& actor = b.world->create_actor();
        b.refs[static_cast<u32>(address)] = actor.self.id;
        b.addresses[actor.self.id] = static_cast<u32>(address);
        return actor;
    }
    bool model_is_loaded(std::string_view model) override {
        return b.play1("model_is_loaded", {Bench::hash(model)}) != 0;
    }
    Matrix bone_matrix(Actor& actor, s32 bone) override {
        const std::vector<s32> v = b.play("bone", {b.at(actor.self), bone});
        Matrix out;
        if (v.size() != 12) return out;
        for (size_t i = 0; i < 9; ++i) out.m[i / 3][i % 3] = static_cast<s16>(v[i]);
        out.t = {v[9], v[10], v[11]};
        return out;
    }
    Vec3i transform_point(Actor& actor, const Vec3s& p, bool add, s32 bone) override {
        const std::vector<s32> v = b.play("transform", {b.at(actor.self), p.x, p.y, p.z, add ? 1 : 0, bone});
        return v.size() == 3 ? Vec3i{v[0], v[1], v[2]} : Vec3i{};
    }
    std::string_view model_name(const Actor& actor) override {
        const Model* model = b.world->model(actor.model);
        return model != nullptr ? model->name.view() : std::string_view{};
    }
    s32 model_name_number(const Actor& actor) override { return b.play1("model_number", {b.at(actor.self)}); }
    s32 aim_spread(const Actor& actor) override { return b.ask(0x8007BE5C, actor); }
    s32 shot_damage(const Actor& actor) override { return b.ask(0x8007C678, actor); }
    WeakSpot weak_spot(const Actor& actor, s32 level) override {
        return {b.ask(0x8007C2F8, actor, level), b.ask(0x8007C378, actor, level), b.ask(0x8007C3F8, actor, level),
                b.ask(0x8007C478, actor, level)};
    }
    s32 launch_sound(const Actor& actor) override {
        const u32 body = 0x800C1CD8 + static_cast<u32>(actor.character_id) * 0x64;
        if (static_cast<s32>(b.m.r32(body + 0x30) >> 27) == 0)
            return b.m.rs16(0x800CDC88) == -1 ? b.m.rs16(0x800CDC8A) : -1;
        const u32 first = 0x801F28E0 + (b.m.r32(body + 0x38) & 0x7FF) * 4;
        return b.m.rs16(first) == -1 ? b.m.rs16(first + 2) : -1;
    }
    void renew_shadow(Actor& actor) override { b.play("shadow", {b.at(actor.self)}); }

    void player_die(int, s32 set, s32 anim) override { b.play("die", {set, anim}); }
    bool player_is_leaving(int) override { return b.m.r32(kLeaving) != 0; }
    void set_hazard(int, s32 hazard) override { b.hazard = hazard; }
    bool carry_animations_ready(Actor& body) override { return b.play1("carry", {b.at(body.self)}) == 1; }
    bool mirror_controls(int) override { return false; }
    u32 held_buttons(int) override { return b.m.r32(kHeld); }
    u32 previous_buttons(int) override { return b.m.r32(kHeldBefore); }
    s32 cheat_flags() override { return b.m.rs32(kCheats); }

    s32 level_bank() override { return kLevelBank; }
    s32 enemy_bank() override { return kEnemyBank; }
    s32 play(s32 bank, s32 sound, s32 volume, s32 pan) override {
        b.play("play", {bank, sound, static_cast<s16>(volume), pan});
        return 0;
    }
    void play_at(const Actor* actor, s32 bank, s32 sound) override {
        b.play("play_at", {actor != nullptr ? b.at(actor->self) : 0, bank, sound});
    }
    void place_sound(const Actor& actor, s32 bank, s32 sound, s32 change) override {
        b.play("place", {b.at(actor.self), bank, sound, change});
    }
    void loop_on_actor(Actor& actor, s32 bank, s32 sound, s32 id, s32 frames) override {
        b.play("loop", {b.at(actor.self), bank, sound, id});
        b.loop_frames = frames;
    }
    void stop_sound(s32 bank, s32 sound) override { b.play("stop", {bank, sound}); }
    s32 get_pitch(s32 bank, s32 sound) override { return b.play1("pitch", {bank, sound, -1}); }
    void set_pitch(s32 bank, s32 sound, s32 pitch, s32 frames) override {
        b.play("set_pitch", {bank, sound, static_cast<s16>(pitch), frames, 2});
    }
    s32 get_volume(s32 bank, s32 sound) override { return b.play1("volume", {bank, sound, -1}); }
    void fade_sound(s32 bank, s32 sound, s32 volume, s32 frames) override {
        b.play("fade", {bank, sound, volume, frames, 2});
    }
    void interrupt_speech() override { b.play("interrupt", {}); }
    void remark_player_hit(int, s32 weapon, s32 left) override { b.play("remark_hurt", {weapon, left}); }
    void remark_enemy_hit(int, s32 how, const Actor& enemy) override {
        b.play("remark_enemy", {how, b.at(enemy.self)});
    }
    void remark_shooting(int) override { b.play("remark_shooting", {}); }
    void remark_pickup(int, s32 what) override { b.play("remark_pickup", {what}); }
    void remark_situation(int, s32 number, s32 yaw) override { b.play("remark_event", {number, yaw}); }
};

std::unique_ptr<WeaponLinks> Bench::make_links() { return std::make_unique<ReplayLinks>(*this); }

Bench& bench() {
    if (Bench::config().disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
    static Bench instance(oracle::Machine::level_id("SPORT1"));
    return instance;
}

// One comparison: `original` runs first, then `ours` on a copy of what was before.
struct Trial {
    Bench& b = bench();
    int failures = 0;

    template <class Setup, class Original, class Ours>
    void run(const std::string& what, Setup&& setup, Original&& original, Ours&& ours) {
        if (failures > 5) return;
        b.begin();
        b.random_actors();
        b.random_weapons();
        setup();
        b.copy_world();
        b.answering = true;
        const auto expected = original();
        const auto result = ours();
        if constexpr (!std::is_same_v<std::decay_t<decltype(result)>, std::nullptr_t>) {
            if (!(result == static_cast<std::decay_t<decltype(result)>>(expected))) {
                b.fail("result " + std::to_string(result) + ", the original " + std::to_string(expected));
            }
        }
        b.answering = false;
        b.compare();
        if (!b.report(what)) ++failures;
    }
    // What the original did in these comparisons; a comparison in which nothing happens proves nothing.
    void expect_seen(std::initializer_list<const char*> names) {
        std::string line = "  seen:";
        for (const auto& [name, count] : b.seen) line += " " + name + " " + std::to_string(count);
        std::printf("%s\n", line.c_str());
        for (const char* name : names) {
            if (b.seen[name] == 0) std::printf("  never seen: %s\n", name), ++failures;
        }
        b.seen.clear();
    }
};

}  // namespace

SH_TEST(fire_control_equals_the_original) {
    Trial t;
    Bench& b = t.b;
    for (int i = 0; i < 4000; ++i) {
        t.run(
            "fire control " + std::to_string(i), [] {}, [&] { return static_cast<s32>(b.m.call(0x8008D53C)); },
            [&] { return b.weapons->fire_control(0); });
    }
    t.expect_seen({});
    SH_CHECK(t.failures == 0);
}

SH_TEST(shots_start_like_the_original) {
    Trial t;
    Bench& b = t.b;
    for (int i = 0; i < 6000; ++i) {
        const s32 weapon = i % 31 + 1;
        const bool of_enemy = (kWeapons[static_cast<size_t>(weapon)].flags & kWeaponOfEnemy) != 0;
        s32 code = weapon;
        if (!of_enemy || chance(50)) code |= pick(0, 1) << 8 | pick(0, 2) << 16 | pick(0, 31) << 24;
        if (weapon >= 9 && chance(30)) code |= static_cast<s32>(generator() & 0xFFFFFF00u);
        u32 shooter = 0;
        const s32 bone = pick(0, 10);
        const bool has_offset = chance(40);
        const Vec3s offset{static_cast<s16>(pick(-200, 200)), static_cast<s16>(pick(-200, 200)),
                           static_cast<s16>(pick(-200, 200))};
        t.run(
            "shot " + std::to_string(weapon), [&] { shooter = of_enemy ? b.any_enemy() : b.player(); },
            [&] {
                u32 at = 0;
                if (has_offset) {
                    at = b.m.scratch_alloc(8);
                    b.m.w16(at, static_cast<u16>(offset.x));
                    b.m.w16(at + 2, static_cast<u16>(offset.y));
                    b.m.w16(at + 4, static_cast<u16>(offset.z));
                }
                return b.m.call(0x8008E160, {shooter, static_cast<u32>(code), static_cast<u32>(bone), at});
            },
            [&] {
                Actor* shot = b.weapons->spawn_shot(*b.world->actor(EntityRef(b.refs[shooter])), code, bone,
                                                    has_offset ? &offset : nullptr);
                return shot != nullptr ? static_cast<u32>(b.at(shot->self)) : 0u;
            });
    }
    t.expect_seen({});
    SH_CHECK(t.failures == 0);
}

SH_TEST(shots_fly_and_end_like_the_original) {
    Trial t;
    Bench& b = t.b;
    for (int i = 0; i < 8000; ++i) {
        const bool end = i % 2 != 0;
        u32 shot = 0;
        s32 weapon = 0;
        t.run((end ? "end of shot " : "flight of shot ") + std::to_string(i),
              [&] {
                  shot = b.any_enemy();
                  weapon = b.make_shot(shot);
                  if (!end && chance(3)) b.set(shot, "shot_code", 100);
                  b.m.w16(b.wall_polygon + 0xE, static_cast<u32>(pick(0, 0xFFFF)));
                  b.m.w16(b.wall_polygon + 0x16, static_cast<u32>(pick(0, 0xFFFF)));
              },
              [&] { return b.m.call(end ? 0x80092290 : 0x80091244, {shot}); },
              [&] {
                  Actor& actor = *b.world->actor(EntityRef(b.refs[shot]));
                  if (end) {
                      b.weapons->explode_shot(actor);
                  } else {
                      b.fly(actor);
                  }
                  return nullptr;
              });
    }
    t.expect_seen({});
    SH_CHECK(t.failures == 0);
}

SH_TEST(hits_equal_the_original) {
    Trial t;
    Bench& b = t.b;
    static const s32 kKinds[] = {0x40, 0x100, 0x400, 0x800, 0x4000, 1, 4, 4, 4, 4, 0x200, 2, 0x8000, 0x80, 0x20, 8};
    for (int i = 0; i < 12000; ++i) {
        const bool of_player = i % 3 == 0;
        u32 who = 0, other = 0;
        t.run((of_player ? "player touched " : "actor touched ") + std::to_string(i),
              [&] {
                  who = of_player ? b.player() : b.any_enemy();
                  do other = b.any_enemy();
                  while (other == who);
                  if (chance(80)) b.make_shot(other);
                  s32 kind = kKinds[pick(0, 15)];
                  if (of_player && chance(60)) kind = 8;
                  if (kind == 1 && !of_player) other = b.player();
                  b.set(other, "collision_kind", kind);
                  if (of_player && chance(20)) {
                      static const s32 kPlain[] = {0xB, 0x12, 0x13};
                      b.set(other, "shot_code", kPlain[pick(0, 2)]);
                  }
                  if (of_player && kind == 0x80) b.set(other, "creator", 0);
              },
              [&] { return b.m.call(of_player ? 0x8004A5A0 : 0x8004B634, {who, other, 0}); },
              [&] {
                  Actor& actor = *b.world->actor(EntityRef(b.refs[who]));
                  Actor& touched = *b.world->actor(EntityRef(b.refs[other]));
                  if (of_player) {
                      b.weapons->player_touched(0, actor, touched);
                  } else {
                      b.weapons->actor_touched(actor, touched);
                  }
                  const s32 blocks = static_cast<s32>(b.m.call(of_player ? 0x8004A5A0 : 0x8004B634, {who, other, 1}));
                  const bool mine =
                      of_player ? b.weapons->player_blocks(0, actor, touched) : b.weapons->actor_blocks(actor, touched);
                  if (mine != (blocks != 0)) b.fail("blocks");
                  return nullptr;
              });
    }
    t.expect_seen({});
    SH_CHECK(t.failures == 0);
}

SH_TEST(guns_and_power_ups_equal_the_original) {
    Trial t;
    Bench& b = t.b;
    static const char* const kModels[] = {"PUS1", "PUN1", "PUX1", "PUF1", "PUH1", "PUR1", "PUC1", "PUM1",
                                          "PUJ1", "PUG1", "PUV1", "PUE1", "PUI1", "PUZ1", "PUQ1"};
    for (int i = 0; i < 6000; ++i) {
        u32 powerup = 0;
        const s32 mode = pick(0, 4);
        const int what = i % 6;
        const auto setup = [&] {
            const u32 gun = b.m.r32(b.player() + 0x360);
            if (gun != 0) b.set(gun, "billboards", static_cast<s32>(chance(50) ? 0 : generator()));
            powerup = b.any_enemy();
            if (const u32 model = b.m.r32(powerup + 0x64)) {
                const std::string name = kModels[pick(0, 14)];
                for (u32 k = 0; k < 8; ++k) b.m.w8(model + 0x1C + k, k < name.size() ? static_cast<u8>(name[k]) : 0);
            }
            b.set(powerup, "script_short_a", pick(1, 25));
            b.set(powerup, "script_short_c", chance(50) ? 0 : pick(1, 100));
            b.set(powerup, "script_short_d", pick(0, 7));
        };
        const auto argument = [&](s32 value) {  // of a script command
            b.m.w32(0x1F800008, static_cast<u32>(value));
            b.m.w32(b.m.relocate(0x800CDC64), powerup + 0x10);
        };
        t.run(
            "gun or power-up " + std::to_string(what) + " mode " + std::to_string(mode), setup,
            [&]() -> s32 {
                switch (what) {
                    case 0:
                        b.m.call(0x80091A7C, {b.player()});
                        break;
                    case 1:
                        b.m.call(0x8009191C);
                        break;
                    case 2:
                        b.m.call(0x80092018, {powerup});
                        break;
                    case 3:
                        b.m.call(0x8008B584);
                        break;
                    case 4:
                        b.m.call(0x8008FAAC);
                        break;
                    default:
                        argument(mode);
                        b.m.call(0x800949C0);
                        break;
                }
                return 0;
            },
            [&]() -> s32 {
                std::erase_if(b.log, [](const Entry& e) { return e.name == "marker"; });
                switch (what) {
                    case 0:
                        b.weapons->update_gun(0);
                        break;
                    case 1:
                        b.weapons->interrupt(0);
                        break;
                    case 2:
                        b.weapons->nuke_all_enemies(EntityRef(b.refs[powerup]));
                        break;
                    case 3:
                        b.weapons->reset_for_new_game(0);
                        break;
                    case 4:
                        b.weapons->drop_egg(0);
                        break;
                    default:
                        b.weapons->collect_powerup(0, *b.world->actor(EntityRef(b.refs[powerup])), mode);
                        break;
                }
                return 0;
            });
    }
    t.expect_seen({});
    SH_CHECK(t.failures == 0);
}

SH_TEST(the_rest_of_the_weapons_equals_the_original) {
    Trial t;
    Bench& b = t.b;
    for (int i = 0; i < 12000; ++i) {
        const int what = i % 17;
        u32 who = 0, script = 0;
        const s32 number = pick(1, 8), ammo = chance(50) ? 0 : pick(1, 99), flags = pick(0, 7);
        const Vec3i target{pick(-70000, 70000), pick(-4000, 4000), pick(-70000, 70000)};
        const s32 speed = pick(1, 400);
        const auto arguments = [&](s32 a) {
            script = b.m.scratch_alloc(0x80);  // the running script, in register s7
            b.m.w32(script + 0x40, 0);
            b.m.cpu.r[23] = script;
            b.m.w32(0x1F800008, static_cast<u32>(a));
            b.m.w32(b.m.relocate(0x800CDC64), who + 0x10);
        };
        const auto reference = [&](u32 address) { return EntityRef(b.to_ref(address)); };
        t.run(
            "function " + std::to_string(what),
            [&] {
                who = b.any_enemy();
                if (what == 10 || what == 11) b.make_shot(who);
                if (what == 11) {
                    b.set(who, "shot_code", chance(50) ? kWeaponHeatSeeker : 0x1D);
                    b.set(who, "object_b", 0);
                    b.set(who, "object_c", 0);
                }
                b.m.w32(b.game + 0x90, static_cast<u32>(chance(30) ? 4 : pick(0, 3)));
                if (what == 12) b.m.w32(b.player() + 0xC8, static_cast<u32>(generator() & 0x3FFFF));
            },
            [&]() -> s32 {
                const u32 n = static_cast<u32>(number), a = static_cast<u32>(ammo), f = static_cast<u32>(flags);
                switch (what) {
                    case 0:
                        b.m.call(0x8008C050, {n | 0x100});
                        return 0;
                    case 1:
                        arguments(chance(50) ? 0 : number);
                        b.m.call(0x8008B684);
                        return b.m.rs32(0x1F800008);
                    case 2:
                        b.m.call(0x80093A8C);
                        return 0;
                    case 3:
                        b.m.call(0x800942EC, {n, a, f});
                        return 0;
                    case 4:
                        b.m.call(0x800927A0);
                        return 0;
                    case 5:
                        arguments(0);
                        b.m.call(0x8009465C);
                        return 0;
                    case 6:
                        arguments(0);
                        b.m.call(0x80094EA8);
                        return 0;
                    case 7:
                        b.m.call(0x8008B6E4, {n, a, f});
                        return 0;
                    case 8:
                        b.m.call(0x8008B7A4);
                        return 0;
                    case 9:
                        b.m.call(0x8008B4F8);
                        return 0;
                    case 10:
                        arguments(0);
                        b.m.call(0x80094430);
                        return b.m.rs32(script + 0x40);
                    case 11:
                        arguments(0);
                        b.m.call(0x800969EC);
                        return b.m.rs32(script + 0x40);
                    case 12:
                        b.m.call(0x8008BB14);
                        return 0;
                    case 13:
                        b.m.call(0x8008BFAC, {who, n, a});
                        return 0;
                    case 14:
                        return static_cast<s32>(b.m.call(0x8008CD6C));
                    case 15:
                        return static_cast<s32>(static_cast<s16>(b.m.call(0x8008B548, {n})));
                    default: {
                        arguments(0);
                        const u32 at = b.m.scratch_alloc(16);
                        b.m.w32(at, static_cast<u32>(target.x));
                        b.m.w32(at + 4, static_cast<u32>(target.y));
                        b.m.w32(at + 8, static_cast<u32>(target.z));
                        b.m.call(0x80082BD4, {at, static_cast<u32>(speed)});
                        return b.m.rs32(script + 0x40);
                    }
                }
            },
            [&]() -> s32 {
                Weapons& w = *b.weapons;
                Actor& actor = *b.world->actor(reference(who));
                switch (what) {
                    case 0:
                        w.shoot(0, number | 0x100);
                        return 0;
                    case 1:
                        w.remove_special_weapon(0, b.m.rs32(0x1F800008));
                        return b.m.rs32(0x1F800008);
                    case 2:
                        w.reset_for_menu(0);
                        return 0;
                    case 3:
                        w.give(0, number, ammo, flags);
                        return 0;
                    case 4:
                        w.give_laser_upgrade(0);
                        return 0;
                    case 5:
                        w.refill(0);
                        return 0;
                    case 6:
                        w.apply_pending_health(0);
                        return 0;
                    case 7:
                        w.spawn_powerup(0, number, ammo, flags);
                        return 0;
                    case 8:
                        w.drop_special_weapon(0);
                        return 0;
                    case 9:
                        w.clear_triggers(0);
                        return 0;
                    case 10:
                        return w.find_target_again(actor) ? 1 : 0;
                    case 11: {
                        const Actor* shot = w.find_nuke_shot(actor.self);
                        return shot != nullptr ? b.at(shot->self) : 0;
                    }
                    case 12:
                        w.stop_charge_effects(0);
                        return 0;
                    case 13:
                        w.blow_off_joint(actor, number, ammo);
                        return 0;
                    case 14:
                        return w.allocate_flame_stream();
                    case 15:
                        return w.reserve_heavy_effect(number) ? 1 : 0;
                    default:
                        return move_to(actor, target, speed);
                }
            });
    }
    t.expect_seen({});
    SH_CHECK(t.failures == 0);
}

namespace {

// The game runs with a player who shoots; at every call of a weapon function the same call is made of the original with
// the test's answers and of ours, on copies of that moment.
class LiveRun {
public:
    LiveRun(int level, int weapon, unsigned seed) : b_(level), weapon_(weapon), random_(seed) {
        const auto watch = [this](u32 address, const char* name, std::function<s32(const std::vector<u32>&)> ours) {
            b_.m.on_call(address, [this, address, name, ours = std::move(ours)](oracle::Machine& m) {
                if (busy_ || !running_ || failures > 5) return false;
                std::vector<u32> args;
                for (int i = 0; i < 4; ++i) args.push_back(m.arg(i));
                compare(address, name, args, ours);
                return false;
            });
        };
        watch(0x8008D53C, "fire control", [this](const auto&) { return b_.weapons->fire_control(0); });
        watch(0x8008E160, "shot", [this](const std::vector<u32>& a) {
            Vec3s offset;
            if (a[3] != 0) offset = {b_.m.rs16(a[3]), b_.m.rs16(a[3] + 2), b_.m.rs16(a[3] + 4)};
            Actor* shooter = actor(a[0]);
            Actor* shot = shooter != nullptr
                              ? b_.weapons->spawn_shot(*shooter, static_cast<s32>(a[1]), static_cast<s32>(a[2]),
                                                       a[3] != 0 ? &offset : nullptr)
                              : b_.weapons->spawn_shot(static_cast<s32>(a[1]), offset);
            return shot != nullptr ? b_.at(shot->self) : 0;
        });
        watch(0x80091244, "flight", [this](const std::vector<u32>& a) { return b_.fly(*actor(a[0])), 0; });
        watch(0x80092290, "end",
              [this](const std::vector<u32>& a) { return b_.weapons->explode_shot(*actor(a[0])), 0; });
        watch(0x80091A7C, "gun", [this](const auto&) {
            std::erase_if(b_.log, [](const Entry& e) { return e.name == "marker"; });
            return b_.weapons->update_gun(0), 0;
        });
        watch(0x8004A5A0, "player touched", [this](const std::vector<u32>& a) {
            if (a[2] != 0) return b_.weapons->player_blocks(0, *actor(a[0]), *actor(a[1])) ? 1 : 0;
            return b_.weapons->player_touched(0, *actor(a[0]), *actor(a[1])), 0;
        });
        watch(0x8004B634, "actor touched", [this](const std::vector<u32>& a) {
            if (a[2] != 0) return b_.weapons->actor_blocks(*actor(a[0]), *actor(a[1])) ? 1 : 0;
            return b_.weapons->actor_touched(*actor(a[0]), *actor(a[1])), 0;
        });
    }

    void run(int ticks) {
        running_ = true;
        static const unsigned kWays[] = {0, 0, 0x1000, 0x1000, 0x2000, 0x8000, 0x3000, 0x9000, 0x4000};
        static const unsigned kTriggers[] = {0, 0x80, 0x80, 0x20, 0x20, 0x20};
        unsigned way = 0, trigger = 0;
        int way_left = 0, trigger_left = 0;
        const auto choose = [this](int low, int high) {
            return std::uniform_int_distribution<int>(low, high)(random_);
        };
        for (int tick = 0; tick < ticks; ++tick) {
            if (weapon_ != 0 && tick % 150 == 60) {
                busy_ = true;
                b_.m.call(0x800942EC, {static_cast<u32>(weapon_), 0, 2});
                b_.m.w16(b_.player() + 0x3E4, 6000);
                busy_ = false;
            }
            if (way_left-- <= 0) way = kWays[choose(0, 8)], way_left = choose(5, 40);
            if (trigger_left-- <= 0) {
                trigger = trigger != 0 && choose(0, 1) != 0 ? 0 : kTriggers[choose(0, 5)];
                trigger_left = choose(0, 1) != 0 ? choose(1, 4) : choose(5, 40);
            }
            b_.m.set_input({static_cast<oracle::u16>(way | trigger), 128, 128, 128, 128});
            b_.m.run_ticks(1);
        }
        running_ = false;
    }

    int failures = 0;
    std::map<std::string, int> calls;

private:
    Actor* actor(u32 address) { return address != 0 ? b_.world->actor(EntityRef(b_.to_ref(address))) : nullptr; }

    void compare(u32 address, const char* name, const std::vector<u32>& args,
                 const std::function<s32(const std::vector<u32>&)>& ours) {
        busy_ = true;
        b_.begin_live();
        const bool of_shot = std::string_view(name) == "end";
        if (of_shot && b_.m.r32(args[0] + 0x11C) != 0) {  // the real wall, before the test answers for it
            const u32 wall = b_.m.call(0x800589CC, {args[0], 2});
            for (u32 i = 0; i < 0x20; i += 4) b_.m.w32(b_.wall_polygon + i, b_.m.r32(wall + i));
        }
        b_.copy_world();
        b_.answering = true;
        const bool has_result =
            address == 0x8008D53C || address == 0x8008E160 || (args[2] != 0 && address < 0x80050000);
        const s32 expected = static_cast<s32>(b_.m.call(address, {args[0], args[1], args[2], args[3]}));
        const s32 result = ours(args);
        b_.answering = false;
        if (has_result && result != expected && (address >= 0x80050000 || (result != 0) != (expected != 0))) {
            b_.fail("result " + std::to_string(result) + ", the original " + std::to_string(expected));
        }
        b_.compare();
        ++calls[name];
        if (!b_.report(std::string(name) + " in the running game, tick " + std::to_string(b_.m.ticks()))) ++failures;
        b_.end_live();
        busy_ = false;
    }

    Bench b_;
    int weapon_;
    std::mt19937 random_;
    bool busy_ = false, running_ = false;
};

void run_live(const char* level, int weapon, unsigned seed, int ticks) {
    if (Bench::config().disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
    LiveRun run(oracle::Machine::level_id(level), weapon, seed);
    run.run(ticks);
    std::string line = std::string("  ") + level + " weapon " + std::to_string(weapon) + ":";
    for (const auto& [name, count] : run.calls) line += " " + name + " " + std::to_string(count);
    std::printf("%s\n", line.c_str());
    SH_CHECK(run.failures == 0);
    SH_CHECK(run.calls["shot"] > 0 && run.calls["flight"] > 0);
}

}  // namespace

// Each case is a ctest entry of its own (CMakeLists.txt), so that they run side by side.
static void run_city1(std::initializer_list<int> weapons) {
    for (const int weapon : weapons) run_live("CITY1", weapon, static_cast<unsigned>(weapon) + 1, 480);
}

SH_TEST(shooting_in_city1_with_weapons_0_2_3_equals_the_original) { run_city1({0, 2, 3}); }

SH_TEST(shooting_in_city1_with_weapons_4_5_equals_the_original) { run_city1({4, 5}); }

SH_TEST(shooting_in_city1_with_weapons_6_7_8_equals_the_original) { run_city1({6, 7, 8}); }

SH_TEST(shooting_in_sport1_equals_the_original) {
    run_live("SPORT1", 0, 21, 800);
    run_live("SPORT1", 3, 22, 800);
}

SH_TEST(shooting_in_sport2_and_fort1_equals_the_original) {
    run_live("SPORT2", 4, 23, 700);
    run_live("FORT1", 6, 24, 700);
}

SH_TEST(shooting_in_desert1_equals_the_original) { run_live("DESERT1", 0, 25, 700); }
