#pragma once

#include "formats/blasto/vec.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

// Base types of the simulation. Everything here is plain data: it can be copied, hashed and stored.
namespace blasto {

using s8 = std::int8_t;
using u8 = std::uint8_t;
using s16 = std::int16_t;
using u16 = std::uint16_t;
using s32 = std::int32_t;
using u32 = std::uint32_t;
using s64 = std::int64_t;
using u64 = std::uint64_t;

using fmt::Vec3i;
using fmt::Vec3s;

enum class EntityKind : u8 {
    None = 0,
    Actor = 1,
    Game = 2,
    Level = 3,
    Group = 4,
    Model = 5,
    TaggedObject = 6,
};

// The number of an entity of one world: kind, index and generation in 32 bits. 0 is null; every other value is
// negative, like the pointers of the original, because the scripts keep references and numbers in the same variables
// and compare them. The two low bits are 0 as in an address: some scripts test bits of a number that may be a reference
// (DoIdle: `script_int_d & 1`). World::actor(ref) and its siblings give the entity, or null when it was removed.
struct EntityRef {
    s32 id = 0;

    constexpr EntityRef() = default;
    constexpr explicit EntityRef(s32 value) : id(value) {}
    static constexpr EntityRef make(EntityKind kind, u32 index, u32 generation) {
        return EntityRef(static_cast<s32>(0x80000000u | (static_cast<u32>(kind) << 28) | ((generation & 0xFFF) << 16) |
                                          (index & 0x3FFF) << 2));
    }

    constexpr explicit operator bool() const { return id != 0; }
    constexpr bool operator==(const EntityRef&) const = default;

    // None for null and for values that are no reference.
    constexpr EntityKind kind() const {
        const u32 kind = (static_cast<u32>(id) >> 28) & 7;
        return id < 0 && (id & 3) == 0 && kind <= 6 ? static_cast<EntityKind>(kind) : EntityKind::None;
    }
    constexpr u32 index() const { return static_cast<u32>(id) >> 2 & 0x3FFF; }
    constexpr u32 generation() const { return (static_cast<u32>(id) >> 16) & 0xFFF; }
};

// A name of up to 8 characters, padded with zeros; 8 characters have no terminator. Case matters.
struct Name8 {
    std::array<char, 8> chars{};

    constexpr Name8() = default;
    constexpr Name8(std::string_view text) {  // NOLINT: names are written as literals everywhere
        for (std::size_t i = 0; i < text.size() && i < chars.size(); ++i) {
            chars[i] = text[i];
        }
    }
    constexpr Name8(const char* text) : Name8(std::string_view(text)) {}  // NOLINT
    constexpr std::string_view view() const {
        std::size_t length = 0;
        while (length < chars.size() && chars[length] != '\0') {
            ++length;
        }
        return {chars.data(), length};
    }
    std::string str() const { return std::string(view()); }
    constexpr bool empty() const { return chars[0] == '\0'; }
    constexpr bool operator==(const Name8&) const = default;
};

struct SafePosition {
    Vec3i pos{};
    s32 valid = 0;
};

}  // namespace blasto
