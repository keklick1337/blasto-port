#pragma once

#include "game/state/actor.h"
#include "game/state/game_state.h"
#include "game/state/group.h"
#include "game/state/level.h"

#include <span>
#include <string_view>

// Description of the fields of the state structures, made from fields.def: for the scripts' access by name, the hash,
// the snapshots, the script translator and developer tools.
namespace blasto {

enum class StructId : u8 { Actor, GameState, PlayerState, LevelInstance, Group, Model, TaggedObject, Count };

enum class FieldType : u8 { S8, U8, S16, U16, S32, U32, Ref, Name, SafePosition };

// One number a script can name. A vector or an array makes one entry per element: `pos_x`, `light1_color_0`.
struct FieldInfo {
    StructId owner;
    FieldType type;
    s16 original_offset;  // of this element in BLASTO.EXE's structure, -1 = the original has no such field
    u16 offset;           // in the C++ structure
    std::string_view name;     // name in the scripts
    std::string_view meaning;  // comment of the whole field
};

// All fields, structure by structure in the order of the structures. The index of an entry is the field's number in
// this version of the program (StackValue::slot).
std::span<const FieldInfo> fields();
std::span<const FieldInfo> fields_of(StructId owner);

// Null when there is none. A name is unique within a structure.
const FieldInfo* find_field(StructId owner, std::string_view name);
// Finds the element at an offset of the original.
const FieldInfo* find_field_at(StructId owner, s32 original_offset);

// Read and write a number of a structure; a write keeps the low bits, a read extends the sign as the type says.
s32 read_field(const void* record, const FieldInfo& field);
void write_field(void* record, const FieldInfo& field, s32 value);

std::string_view struct_name(StructId id);

}  // namespace blasto
