#pragma once

#include "formats/common/status.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Reader of the script modules MODULES\*.GP: a directory of items, each with a list of scripts and code of 32-bit
// words.
namespace blasto::scripts {

// Code addresses from here on belong to the item COMMON of the same module.
constexpr int kCommonCode = 0x100000;

struct GpEntry {
    std::string name;
    std::string kind;  // OBJ, GLOBAL, LEVEL, COMMON, TAGGED
    int start = 0;     // in words from the beginning of the item's code
    int size = 0;
};

struct GpItem {
    std::string name;
    std::vector<GpEntry> entries;
    std::vector<std::int32_t> code;
};

struct GpArg {
    enum class Type {
        Number,  // value
        Half,    // 16-bit variable: value >= 0: a field (high half: the field of the object the low half points to),
                 // < 0: an entry of the value stack, -1 = last
        Word,    // 32-bit variable
        Name,    // text of up to 8 characters
        Text,    // up to 16
        Label,   // code address in this item, or in COMMON from kCommonCode on
    };
    Type type = Type::Number;
    int value = 0;
    std::string text;

    bool is_variable() const { return type == Type::Half || type == Type::Word; }
};

struct GpInstruction {
    int pc = 0;
    int next = 0;
    int command = 0;  // number in the original's table
    int pops = 0;     // entries of the value stack dropped after it
    std::vector<GpArg> args;
};

sh::Result<std::vector<GpItem>> read_gp_module(std::span<const std::uint8_t> file);

// The instruction at a word of the code; an error when it runs over the end.
sh::Result<GpInstruction> decode(const std::vector<std::int32_t>& code, int pc);

}  // namespace blasto::scripts
