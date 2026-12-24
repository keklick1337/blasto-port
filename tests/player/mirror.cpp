#include "mirror.h"

#include "game/state/fields.h"

#include <cstring>

namespace blasto::test {
namespace {

constexpr u32 kFirstLevel = 0x800CDC6C;

int size_of(FieldType type) {
    switch (type) {
        case FieldType::S8:
            return -1;
        case FieldType::U8:
            return 1;
        case FieldType::S16:
            return -2;
        case FieldType::U16:
            return 2;
        default:
            return 4;
    }
}

}  // namespace

EntityRef Mirror::ref(u32 address) const {
    if (address == 0) return {};
    const auto it = refs_.find(address);
    return it != refs_.end() ? it->second : EntityRef(static_cast<s32>(address));
}

u32 Mirror::address(EntityRef ref) const {
    const auto it = addresses_.find(ref.id);
    return it != addresses_.end() ? it->second : static_cast<u32>(ref.id);
}

u32 Mirror::random_seed_address() {
    if (seed_address_ != 0) return seed_address_;
    u32 high[32]{};
    const u32 start = m.address_of("rand");
    for (u32 a = start; a < start + 0x20; a += 4) {
        const u32 word = m.r32(a);
        if (word >> 26 == 0x0F) high[word >> 16 & 31] = word << 16;
        const u32 base = high[word >> 21 & 31];
        if (word >> 26 == 0x23 && base != 0) return seed_address_ = base + static_cast<u32>(static_cast<s16>(word));
    }
    return 0;
}

s32 Mirror::original(const Number& n) {
    if (n.is_ref) {
        u32 value = m.r32(n.address);
        // Actors made since the import (a shot, during the call that is compared) stand before those it knows.
        while (n.place == &w.game().all_actors && value != 0 && !refs_.contains(value)) value = m.r32(value + 0x1C);
        return ref(value).id;
    }
    switch (n.size) {
        case -1:
            return static_cast<s8>(m.r8(n.address));
        case 1:
            return m.r8(n.address);
        case -2:
            return m.rs16(n.address);
        case 2:
            return m.r16(n.address);
        default:
            return m.rs32(n.address);
    }
}

s32 Mirror::ported(const Number& n) {
    switch (n.size) {
        case -1:
            return *static_cast<const s8*>(n.place);
        case 1:
            return *static_cast<const u8*>(n.place);
        case -2:
            return *static_cast<const s16*>(n.place);
        case 2:
            return *static_cast<const u16*>(n.place);
        default:
            return *static_cast<const s32*>(n.place);
    }
}

void Mirror::store(const Number& n, s32 value) {
    std::memcpy(n.place, &value, static_cast<std::size_t>(std::abs(n.size)));
}

void Mirror::add(std::string name, u32 address, int size, bool is_ref, void* place) {
    numbers_.push_back({std::move(name), address, size, is_ref, place});
}

void Mirror::add_record(const std::string& name, StructId type, u32 address, void* record) {
    for (const FieldInfo& field : fields_of(type)) {
        if (field.original_offset < 0) continue;
        if (field.name == "update_kind" || field.name.starts_with("first_") || field.type == FieldType::Name) continue;
        add(name + "." + std::string(field.name), address + static_cast<u32>(field.original_offset),
            size_of(field.type), field.type == FieldType::Ref, static_cast<u8*>(record) + field.offset);
    }
}

void Mirror::import() {
    refs_.clear();
    addresses_.clear();
    numbers_.clear();
    // The World keeps its entities from one import to the next: they are freed and made again.
    std::vector<Actor*> old;
    for (int i = 0; i < 0x8000; ++i) {
        Actor* actor = w.actor_at(static_cast<u32>(i));
        if (actor != nullptr) old.push_back(actor);
    }
    std::vector<Actor*> actors = old;
    const u32 game = m.game();
    std::vector<u32> found;
    for (u32 a = m.r32(game + 0x48); a != 0; a = m.r32(a + 0x1C)) found.push_back(a);
    while (actors.size() < found.size()) actors.push_back(&w.create_actor());
    std::vector<u32> found_levels;
    for (u32 a = global(kFirstLevel); a != 0; a = m.r32(a + 0x14)) found_levels.push_back(a);
    // The chain is cut after the levels that exist now, so those of before are kept here.
    std::vector<LevelInstance*>& levels = levels_;
    if (levels.empty()) {  // whoever made the world may have loaded them
        for (LevelInstance* l = w.level(w.first_level()); l != nullptr; l = w.level(l->next)) levels.push_back(l);
    }
    while (levels.size() < found_levels.size()) levels.push_back(&w.create_level(0));

    refs_[game] = w.game().self;
    for (std::size_t i = 0; i < found.size(); ++i) refs_[found[i]] = actors[i]->self;
    for (std::size_t i = 0; i < found_levels.size(); ++i) refs_[found_levels[i]] = levels[i]->self;
    for (const auto& [address, ref] : refs_) addresses_[ref.id] = address;

    const auto read_all = [&] {
        for (const Number& n : numbers_) store(n, original(n));
        numbers_.clear();
    };
    for (std::size_t i = 0; i < found.size(); ++i) {
        const EntityRef self = actors[i]->self;
        *actors[i] = {};
        actors[i]->self = self;
        add_record("", StructId::Actor, found[i], actors[i]);
        read_all();
    }
    for (std::size_t i = 0; i < found_levels.size(); ++i) {
        add_record("", StructId::LevelInstance, found_levels[i], levels[i]);
        read_all();
        levels[i]->next = i + 1 < found_levels.size() ? levels[i + 1]->self : EntityRef{};
    }

    PlayerState& state = w.player(0);
    PlayerBody& body = w.system<PlayerSystem>().body(0);
    add_record("game", StructId::GameState, game, &w.game());
    add_record("state", StructId::PlayerState, game, &state);
    for (int i = 0; i < 16; ++i) {
        const u32 slot = game + 0x32C + static_cast<u32>(i) * 16;
        SafePosition& entry = state.safe_positions[i];
        const std::string name = "state.safe_positions[" + std::to_string(i) + "]";
        add(name + ".x", slot, 4, false, &entry.pos.x);
        add(name + ".y", slot + 4, 4, false, &entry.pos.y);
        add(name + ".z", slot + 8, 4, false, &entry.pos.z);
        add(name + ".valid", slot + 12, 4, false, &entry.valid);
    }
    const auto global_number = [&](const char* name, u32 address, auto& place) {
        using T = std::remove_reference_t<decltype(place)>;
        const u32 at = m.relocate(address);
        const std::string full = std::string("body.") + name;
        if constexpr (std::is_same_v<T, Vec3i>) {
            add(full + ".x", at, 4, false, &place.x);
            add(full + ".y", at + 4, 4, false, &place.y);
            add(full + ".z", at + 8, 4, false, &place.z);
        } else if constexpr (std::is_same_v<T, Vec3s>) {
            add(full + ".x", at, -2, false, &place.x);
            add(full + ".y", at + 2, -2, false, &place.y);
            add(full + ".z", at + 4, -2, false, &place.z);
        } else {
            add(full, at, sizeof(T) == 2 ? -2 : 4, false, &place);
        }
    };
#define BL_BODY(address, type, name, meaning) \
    if (address != 0) global_number(#name, address, body.name);
#include "game/player/body_fields.def"
    add("body.used_level", m.relocate(0x800CCD1C), 4, true, &body.used_level);
    global_number("reloading", 0x800CCD0C, w.game().reloading);
    global_number("controls_mirrored", 0x800CCFC4, state.controls_mirrored);

    state.connected = 1;
    for (const Number& n : numbers_) store(n, original(n));
    const auto add_actor = [&](const char* name, EntityRef who) {
        if (Actor* actor = w.actor(who)) add_record(name, StructId::Actor, address(who), actor);
    };
    add_actor("player", state.actor);
    add_actor("camera", state.camera);
    if (const Actor* player = w.actor(state.actor)) {
        add_actor("jetpack", player->jetpack);
        add_actor("mount", player->mount);
        add_actor("gun", player->gun);
    }
    w.random().seed(m.r32(random_seed_address()));
}

}  // namespace blasto::test
