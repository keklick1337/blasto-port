#include "original.h"

#include "game/actors/actors.h"
#include "game/state/fields.h"

#include <array>
#include <cstdlib>
#include <format>

namespace blasto::test {
namespace {

constexpr u32 kFirstLevel = 0x800CDC6C;
// Bytes of a polygon in memory by the order in which a cell or model holds them.
constexpr std::array<u32, 6> kStrides = {44, 32, 56, 32, 56, 32};
constexpr std::array<u32, 6> kCellCounts = {0x8, 0xE, 0xA, 0x10, 0xC, 0x12};

struct Contact {
    u32 key, cell_x, cell_z, level, actor;
    s32 Actor::* triangle;
};
constexpr Contact kContacts[] = {
    {0x118, 0x126, 0x12E, 0x138, 0x148, &Actor::ground_triangle},
    {0x11C, 0x128, 0x130, 0x13C, 0x14C, &Actor::wall_triangle},
    {0x120, 0x12A, 0x132, 0x140, 0x150, &Actor::ledge_triangle},
    {0x0D8, 0x126, 0x12E, 0x138, 0, &Actor::floor_triangle},
};

}  // namespace

oracle::Machine& shared_machine() {
    static std::unique_ptr<oracle::Machine> machine;
    if (machine) return *machine;
    oracle::Config config;
    config.draw = false;
    config.analog_pad = true;
    config.max_tick = config.max_idle = 1ull << 50;  // the tests call functions, no tick completes
    const std::filesystem::path work = BL_WORK_DIR;
    if (const char* given = std::getenv("BLASTO_DISC")) config.disc = given;
    for (const auto& path : {work / "Blasto.cue", work / "../../blasto-decomp/disks/Blasto/Blasto.cue"}) {
        if (config.disc.empty() && std::filesystem::exists(path)) config.disc = path.string();
    }
    if (config.disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
    machine = std::make_unique<oracle::Machine>(config);
    return *machine;
}

Original::Original(const std::string& level_name) : m(shared_machine()), world(disc_source()), mirror(m, world) {
    const std::filesystem::path snapshot = std::filesystem::path(BL_WORK_DIR) / "reference" / level_name / "start.snap";
    if (!std::filesystem::exists(snapshot)) SH_SKIP("no snapshot of the original (docs/ORACLE.md)");
    m.load_file(snapshot.string());
    import();
}

void Original::import() {
    LevelSystem& system = levels(world);
    LevelInstance* level = world.level(world.first_level());
    for (u32 a = global(kFirstLevel); a != 0; a = m.r32(a + 0x14)) {
        if (level == nullptr) level = system.load_level(m.rs32(a + 0x78));
        level = level != nullptr ? world.level(level->next) : nullptr;
    }
    mirror.import();
    level = world.level(world.first_level());
    for (u32 a = global(kFirstLevel); a != 0 && level != nullptr; a = m.r32(a + 0x14)) {
        copy_cells(*level, a);
        level = world.level(level->next);
    }
    for (Actor* actor = world.actor(world.game().all_actors); actor != nullptr;
         actor = world.actor(actor->next_actor)) {
        const u32 address = mirror.address(actor->self);
        const u32 model = m.r32(address + 0x64);
        Model* found = model != 0 ? actors(world).find_model(m.string_at(model + 0x1C, 8)) : nullptr;
        actor->model = found != nullptr ? found->self : EntityRef{};
        convert_contacts(*actor, address);
    }
}

u32 Original::cell_address(u32 level, s32 x, s32 z) {
    const u32 grid = m.r32(level + 0x20);
    const s32 columns = m.rs32(grid);
    const u32 cell = call(0x8006CA64, {static_cast<u32>(x), static_cast<u32>(z), level});
    if (cell == 0 || m.rs16(cell + 0x24) != x || m.rs16(cell + 0x28) != z || m.r32(cell) == 0) return 0;
    if (m.r8(m.r32(level + 0x24) + static_cast<u32>(z * columns + x) * 4 + 3) != 4) return 0;
    return cell;
}

void Original::copy_cells(LevelInstance& level, u32 address) {
    LevelSystem& system = levels(world);
    LevelData& data = *system.data(level.self);
    polygons = wrong_polygons = changed_polygons = 0;
    for (s32 z = 0; z < data.rows(); ++z) {
        for (s32 x = 0; x < data.columns(); ++x) {
            const u32 cell = cell_address(address, x, z);
            if (cell == 0) {
                if (data.cell(x, z) != nullptr) system.unload_cell(data, x, z);
                continue;
            }
            if (data.cell(x, z) == nullptr) system.load_cell(level, data, x, z);
            LoadedCell& loaded = *data.cell(x, z);
            u32 p = m.r32(cell) + 0x60;
            std::size_t i = 0;
            for (std::size_t list = 0; list < kStrides.size(); ++list) {
                for (s32 n = m.rs16(cell + kCellCounts[list]); n > 0; --n, p += kStrides[list], ++i) {
                    if (i >= loaded.triangles.size()) {
                        ++wrong_polygons;
                        continue;
                    }
                    CollisionTriangle& ours = loaded.triangles[i];
                    CollisionTriangle theirs;
                    theirs.normal = {m.rs16(p), m.rs16(p + 2), m.rs16(p + 4)};
                    theirs.plane = m.r16(p + 6);
                    for (u32 k = 0; k < 3; ++k) {
                        theirs.vertices[k] = {m.rs16(p + 8 + k * 8), m.rs16(p + 10 + k * 8), m.rs16(p + 12 + k * 8)};
                    }
                    theirs.flags = m.r16(p + 14);
                    theirs.id = m.r8(p + 22);
                    theirs.part = m.r8(p + 23);
                    ++polygons;
                    if (!(ours == theirs)) {
                        CollisionTriangle still = theirs;
                        still.flags = ours.flags;
                        still.vertices = ours.vertices;
                        // Only the polygons of tagged objects change.
                        ++(still == ours && ours.tag() != 0 ? changed_polygons : wrong_polygons);
                    }
                    ours = theirs;
                }
            }
            if (i != loaded.triangles.size()) ++wrong_polygons;
        }
    }
}

s32 Original::level_key(u32 key, u32 level, s32 cell_x, s32 cell_z) {
    const u32 cell = level != 0 ? cell_address(level, cell_x, cell_z) : 0;
    if (cell == 0) return static_cast<s32>(key);
    u32 at = key - (static_cast<u32>(cell_x) << 16) - (static_cast<u32>(cell_z) << 24) - 0x60;
    s32 polygon = 0;
    for (std::size_t list = 0; list < kStrides.size(); ++list) {
        const u32 count = m.r16(cell + kCellCounts[list]);
        if (at < count * kStrides[list]) {
            return level_triangle_key(cell_x, cell_z, polygon + static_cast<s32>(at / kStrides[list]));
        }
        at -= count * kStrides[list];
        polygon += static_cast<s32>(count);
    }
    return static_cast<s32>(key);
}

s32 Original::object_key(u32 polygon, u32 actor) {
    if (actor == 0) return static_cast<s32>(polygon);
    const u32 model = m.r32(m.r32(actor + 0x64) + 0x58);
    u32 at = polygon - (model + m.r32(model + 0x74));
    s32 number = 0;
    constexpr std::array<u32, 4> kModelStrides = {36, 44, 48, 56};  // by the type of the polygons
    for (u32 type = 0; type < 4; ++type) {
        const u32 count = m.r32(model + 0x1C + type * 4);
        const u32 stride = kModelStrides[type];
        if (at < count * stride) {
            return object_triangle_key(mirror.ref(actor), number + static_cast<s32>(at / stride));
        }
        at -= count * stride;
        number += static_cast<s32>(count);
    }
    return static_cast<s32>(polygon);
}

void Original::convert_contacts(Actor& actor, u32 address) {
    for (const Contact& contact : kContacts) {
        const u32 key = m.r32(address + contact.key);
        s32 value = 0;
        if (static_cast<s32>(key) > 0) {
            value = level_key(key, m.r32(address + contact.level), m.rs16(address + contact.cell_x),
                              m.rs16(address + contact.cell_z));
        } else if (key != 0) {
            value = object_key(key, contact.actor != 0 ? m.r32(address + contact.actor) : 0);
        }
        actor.*contact.triangle = value;
    }
}

bool Original::is_broken(u32 address, u32 number) {
    for (const Contact& contact : kContacts) {
        const u32 key = m.r32(address + number);
        if (contact.key != number || static_cast<s32>(key) <= 0) continue;
        const u32 level = m.r32(address + contact.level);
        const s32 x = m.rs16(address + contact.cell_x), z = m.rs16(address + contact.cell_z);
        const u32 cell = level != 0 ? cell_address(level, x, z) : 0;
        if (cell == 0) return true;
        u32 end = 0x60;
        for (std::size_t list = 0; list < kStrides.size(); ++list)
            end += m.r16(cell + kCellCounts[list]) * kStrides[list];
        return key - (static_cast<u32>(x) << 16) - (static_cast<u32>(z) << 24) >= end;
    }
    return false;
}

std::string Original::difference(Actor& ported, u32 address) {
    std::string out;
    Actor contacts;
    convert_contacts(contacts, address);
    for (const FieldInfo& field : fields_of(StructId::Actor)) {
        if (field.original_offset < 0 || field.name == "update_kind" || field.name == "model" ||
            field.name.starts_with("first_") || field.type == FieldType::Name) {
            continue;
        }
        const bool wide = field.type == FieldType::Ref || field.type == FieldType::S32 || field.type == FieldType::U32;
        const u32 at = address + static_cast<u32>(field.original_offset);
        const u8* place = reinterpret_cast<const u8*>(&ported) + field.offset;
        s32 theirs = 0, ours = 0;
        if (field.type == FieldType::Ref) {
            theirs = mirror.ref(m.r32(at)).id;
            ours = *reinterpret_cast<const s32*>(place);
        } else if (wide) {
            theirs = m.rs32(at);
            ours = *reinterpret_cast<const s32*>(place);
        } else if (field.type == FieldType::S16 || field.type == FieldType::U16) {
            theirs = m.rs16(at);
            ours = *reinterpret_cast<const s16*>(place);
        } else {
            theirs = m.r8(at);
            ours = *place;
        }
        bool broken = false;
        for (const Contact& contact : kContacts) {
            if (contact.key != static_cast<u32>(field.original_offset)) {
                broken = broken ||
                         (contact.key != 0xD8 && (contact.cell_x == at - address || contact.cell_z == at - address) &&
                          is_broken(address, contact.key));
                continue;
            }
            theirs = contacts.*contact.triangle;
            // The original numbered a polygon of one cell as if it were in another.
            broken = broken || is_broken(address, contact.key);
            if (m.rs32(at) < 0 && ours < 0) {
                // When the actor it belongs to is not noted, any actor with this model will do.
                const Actor* owner = world.actor_at(static_cast<u32>(ours) >> 16 & 0x7FFF);
                if (owner != nullptr) theirs = object_key(m.r32(at), mirror.address(owner->self));
            }
        }
        if (broken) {
            ++broken_numbers;
            continue;
        }
        if (theirs != ours) out += std::format(" {}: {:x} not {:x};", field.name, ours, theirs);
    }
    return out;
}

void Original::write(u32 address, const Vec3i& v) {
    m.w32(address, static_cast<u32>(v.x));
    m.w32(address + 4, static_cast<u32>(v.y));
    m.w32(address + 8, static_cast<u32>(v.z));
}

}  // namespace blasto::test
