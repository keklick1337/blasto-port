#pragma once

#include <algorithm>
#include <span>
#include <string>
#include <string_view>

#include "oracle.h"

namespace oracle {

enum class FieldType { kNone, kS32, kS16, kU16, kU8, kVec3i, kVec3s, kPointer, kName8 };

struct Field {
    std::string_view structure, name;
    FieldType type;
    int offset;  // in the original; -1: the original does not have it
    int count;
};

// src/game/state/fields.def of the port.
std::span<const Field> all_fields();

// `"name":value,...` of the structure at an address: all fields, or only the named ones. Pointers are addresses.
std::string fields_json(Machine& m, std::string_view structure, u32 address,
                        std::initializer_list<std::string_view> only = {});

std::string quote_json(const std::string& s);

}  // namespace oracle
