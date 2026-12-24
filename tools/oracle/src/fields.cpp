// The names of the state structures' fields, taken from the port's own list, so that traces of the oracle and of the
// port use the same names.
#include <format>

#include "fields.h"

namespace oracle {
namespace {

constexpr FieldType type_of(std::string_view t) {
    if (t == "s32") return FieldType::kS32;
    if (t == "s16") return FieldType::kS16;
    if (t == "u16") return FieldType::kU16;
    if (t == "u8") return FieldType::kU8;
    if (t == "Vec3i") return FieldType::kVec3i;
    if (t == "Vec3s") return FieldType::kVec3s;
    if (t == "EntityRef") return FieldType::kPointer;
    if (t == "Name8") return FieldType::kName8;
    return FieldType::kNone;
}

#define BL_PORT (-1)
#define BL_FIELD(structure, offset, type, name, meaning) {#structure, #name, type_of(#type), offset, 1},
#define BL_FIELD_AS(structure, offset, type, name, script_name, meaning) {#structure, #name, type_of(#type), offset, 1},
#define BL_ARRAY(structure, offset, type, name, count, meaning) {#structure, #name, type_of(#type), offset, count},

constexpr Field kFields[] = {
#include "game/state/fields.def"
};

}  // namespace

std::span<const Field> all_fields() { return kFields; }

std::string fields_json(Machine& m, std::string_view structure, u32 a, std::initializer_list<std::string_view> only) {
    std::string out;
    for (const Field& f : kFields) {
        if (f.structure != structure || f.offset < 0 || f.type == FieldType::kNone) continue;
        if (only.size() && std::find(only.begin(), only.end(), f.name) == only.end()) continue;
        u32 at = a + static_cast<u32>(f.offset);
        out += std::format("{}\"{}\":", out.empty() ? "" : ",", f.name);
        auto list = [&](int n, auto read) {
            out += '[';
            for (int i = 0; i < n; i++) out += std::format("{}{}", i ? "," : "", read(static_cast<u32>(i)));
            out += ']';
        };
        auto one = [&](auto read) {
            if (f.count > 1)
                list(f.count, read);
            else
                out += std::format("{}", read(0u));
        };
        switch (f.type) {
            case FieldType::kS32:
                one([&](u32 i) { return m.rs32(at + i * 4); });
                break;
            case FieldType::kPointer:
                one([&](u32 i) { return m.r32(at + i * 4); });
                break;
            case FieldType::kS16:
                one([&](u32 i) { return m.rs16(at + i * 2); });
                break;
            case FieldType::kU16:
                one([&](u32 i) { return m.r16(at + i * 2); });
                break;
            case FieldType::kU8:
                one([&](u32 i) { return m.r8(at + i); });
                break;
            case FieldType::kVec3i:
                list(3, [&](u32 i) { return m.rs32(at + i * 4); });
                break;
            case FieldType::kVec3s:
                list(3, [&](u32 i) { return m.rs16(at + i * 2); });
                break;
            case FieldType::kName8:
                out += quote_json(m.string_at(at, 8));
                break;
            case FieldType::kNone:
                break;
        }
    }
    return out;
}

}  // namespace oracle
