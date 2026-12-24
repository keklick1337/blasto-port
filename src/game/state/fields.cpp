#include "game/state/fields.h"

#include <cstddef>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace blasto {
namespace {

// A field as fields.def lists it.
struct RawField {
    StructId owner;
    FieldType type;       // of one number
    u8 elements;          // numbers per array element: 3 for vectors
    u16 count;            // array elements, 0 = no array
    s32 original_offset;
    std::size_t offset;
    std::size_t size;     // of the whole field
    std::size_t align;
    const char* name;
    const char* meaning;
};

template <class T>
constexpr FieldType type_of() {
    if constexpr (std::is_same_v<T, s8>) return FieldType::S8;
    if constexpr (std::is_same_v<T, u8>) return FieldType::U8;
    if constexpr (std::is_same_v<T, s16> || std::is_same_v<T, Vec3s>) return FieldType::S16;
    if constexpr (std::is_same_v<T, u16>) return FieldType::U16;
    if constexpr (std::is_same_v<T, s32> || std::is_same_v<T, Vec3i>) return FieldType::S32;
    if constexpr (std::is_same_v<T, u32>) return FieldType::U32;
    if constexpr (std::is_same_v<T, EntityRef>) return FieldType::Ref;
    if constexpr (std::is_same_v<T, Name8>) return FieldType::Name;
    if constexpr (std::is_same_v<T, SafePosition>) return FieldType::SafePosition;
}
template <class T>
constexpr u8 elements_of() {
    return std::is_same_v<T, Vec3i> || std::is_same_v<T, Vec3s> ? 3 : 1;
}

constexpr RawField kRaw[] = {
#define BL_FIELD(structure, off, type, name, meaning) BL_FIELD_AS(structure, off, type, name, #name, meaning)
#define BL_FIELD_AS(structure, off, type, name, script_name, meaning)                                                 \
    {StructId::structure, type_of<type>(), elements_of<type>(), 0, off, offsetof(structure, name),                    \
     sizeof(structure::name), alignof(type), script_name, meaning},
#define BL_ARRAY(structure, off, type, name, count, meaning)                                                          \
    {StructId::structure, type_of<type>(), elements_of<type>(), count, off, offsetof(structure, name),                \
     sizeof(structure::name), alignof(type), #name, meaning},
#include "game/state/fields.def"
};

// The declared types must be the listed ones.
#define BL_FIELD(structure, off, type, name, meaning) static_assert(std::is_same_v<decltype(structure::name), type>);
#define BL_FIELD_AS(structure, off, type, name, script_name, meaning) BL_FIELD(structure, off, type, name, meaning)
#define BL_ARRAY(structure, off, type, name, count, meaning) \
    static_assert(std::is_same_v<decltype(structure::name), type[count]>);
#include "game/state/fields.def"

// Lays the listed fields out as the compiler does: a member missing in fields.def, or in another place, changes an
// offset or the size.
constexpr bool layout_matches(StructId owner, std::size_t size) {
    std::size_t end = 0;
    std::size_t align = 1;
    for (const RawField& field : kRaw) {
        if (field.owner != owner) continue;
        end = (end + field.align - 1) / field.align * field.align;
        if (field.offset != end) return false;
        end += field.size;
        align = field.align > align ? field.align : align;
    }
    return (end + align - 1) / align * align == size;
}
static_assert(layout_matches(StructId::Actor, sizeof(Actor)), "Actor and fields.def differ");
static_assert(layout_matches(StructId::GameState, sizeof(GameState)), "GameState and fields.def differ");
static_assert(layout_matches(StructId::PlayerState, sizeof(PlayerState)), "PlayerState and fields.def differ");
static_assert(layout_matches(StructId::LevelInstance, sizeof(LevelInstance)), "LevelInstance and fields.def differ");
static_assert(layout_matches(StructId::Group, sizeof(Group)), "Group and fields.def differ");
static_assert(layout_matches(StructId::Model, sizeof(Model)), "Model and fields.def differ");
static_assert(layout_matches(StructId::TaggedObject, sizeof(TaggedObject)), "TaggedObject and fields.def differ");

std::size_t type_size(FieldType type) {
    switch (type) {
        case FieldType::S8:
        case FieldType::U8:
            return 1;
        case FieldType::S16:
        case FieldType::U16:
            return 2;
        case FieldType::Name:
            return 8;
        case FieldType::SafePosition:
            return 16;
        default:
            return 4;
    }
}

struct Tables {
    std::vector<std::string> names;  // storage of the made names
    std::vector<FieldInfo> all;
    std::size_t first[static_cast<std::size_t>(StructId::Count) + 1] = {};
    std::unordered_map<std::string_view, u16> by_name[static_cast<std::size_t>(StructId::Count)];
    std::unordered_map<s32, u16> by_offset[static_cast<std::size_t>(StructId::Count)];

    Tables() {
        std::size_t total = 0;
        for (const RawField& raw : kRaw) total += raw.elements * (raw.count != 0 ? raw.count : 1u);
        names.reserve(total);  // the views into it must stay valid
        all.reserve(total);
        for (std::size_t owner = 0; owner < static_cast<std::size_t>(StructId::Count); ++owner) {
            first[owner] = all.size();
            for (const RawField& raw : kRaw) {
                if (static_cast<std::size_t>(raw.owner) == owner) add(raw);
            }
        }
        first[static_cast<std::size_t>(StructId::Count)] = all.size();
        for (std::size_t i = 0; i < all.size(); ++i) {
            const auto owner = static_cast<std::size_t>(all[i].owner);
            by_name[owner].emplace(all[i].name, static_cast<u16>(i));
            if (all[i].original_offset >= 0) by_offset[owner].emplace(all[i].original_offset, static_cast<u16>(i));
        }
    }

    void add(const RawField& raw) {
        const std::size_t step = type_size(raw.type);
        const unsigned count = raw.count != 0 ? raw.count : 1u;
        for (unsigned index = 0; index < count; ++index) {
            for (unsigned element = 0; element < raw.elements; ++element) {
                std::string name = raw.name;
                if (raw.count != 0) name += "_" + std::to_string(index);
                if (raw.elements == 3) name += element == 0 ? "_x" : element == 1 ? "_y" : "_z";
                names.push_back(std::move(name));
                const std::size_t delta = (index * raw.elements + element) * step;
                all.push_back({raw.owner, raw.type,
                               static_cast<s16>(raw.original_offset < 0 ? -1 : raw.original_offset + static_cast<s32>(delta)),
                               static_cast<u16>(raw.offset + delta), names.back(), raw.meaning});
            }
        }
    }
};

const Tables& tables() {
    static const Tables instance;
    return instance;
}

template <class T>
T load(const void* record, u16 offset) {
    T value;
    std::memcpy(&value, static_cast<const char*>(record) + offset, sizeof(T));
    return value;
}
template <class T>
void store(void* record, u16 offset, s32 value) {
    const T narrow = static_cast<T>(value);
    std::memcpy(static_cast<char*>(record) + offset, &narrow, sizeof(T));
}

}  // namespace

std::span<const FieldInfo> fields() { return tables().all; }

std::span<const FieldInfo> fields_of(StructId owner) {
    const Tables& t = tables();
    const auto index = static_cast<std::size_t>(owner);
    return std::span(t.all).subspan(t.first[index], t.first[index + 1] - t.first[index]);
}

const FieldInfo* find_field(StructId owner, std::string_view name) {
    const auto& map = tables().by_name[static_cast<std::size_t>(owner)];
    const auto it = map.find(name);
    return it == map.end() ? nullptr : &tables().all[it->second];
}

const FieldInfo* find_field_at(StructId owner, s32 original_offset) {
    const auto& map = tables().by_offset[static_cast<std::size_t>(owner)];
    const auto it = map.find(original_offset);
    return it == map.end() ? nullptr : &tables().all[it->second];
}

s32 read_field(const void* record, const FieldInfo& field) {
    switch (field.type) {
        case FieldType::S8:
            return load<s8>(record, field.offset);
        case FieldType::U8:
            return load<u8>(record, field.offset);
        case FieldType::S16:
            return load<s16>(record, field.offset);
        case FieldType::U16:
            return load<u16>(record, field.offset);
        default:
            return load<s32>(record, field.offset);
    }
}

void write_field(void* record, const FieldInfo& field, s32 value) {
    switch (field.type) {
        case FieldType::S8:
        case FieldType::U8:
            store<u8>(record, field.offset, value);
            break;
        case FieldType::S16:
        case FieldType::U16:
            store<u16>(record, field.offset, value);
            break;
        default:
            store<s32>(record, field.offset, value);
            break;
    }
}

std::string_view struct_name(StructId id) {
    constexpr std::string_view kNames[] = {"Actor", "GameState", "PlayerState", "LevelInstance",
                                           "Group", "Model",     "TaggedObject"};
    return kNames[static_cast<std::size_t>(id)];
}

}  // namespace blasto
