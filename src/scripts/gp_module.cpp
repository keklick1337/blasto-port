#include "scripts/gp_module.h"

#include <cstring>

namespace blasto::scripts {
namespace {

// Little-endian numbers and names of a file; reading outside gives zeros and clears `ok`.
struct Reader {
    std::span<const std::uint8_t> data;
    bool ok = true;

    std::uint32_t number(std::size_t offset, std::size_t size) {
        if (offset + size > data.size()) {
            ok = false;
            return 0;
        }
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < size; ++i) value |= static_cast<std::uint32_t>(data[offset + i]) << (8 * i);
        return value;
    }
    std::string name(std::size_t offset, std::size_t size) {
        std::string text;
        for (std::size_t i = 0; i < size; ++i) {
            const char c = static_cast<char>(number(offset + i, 1));
            if (c == '\0') break;
            text += c;
        }
        return text;
    }
};

std::string text_of(const std::int32_t* words, int count) {
    std::string text;
    for (int i = 0; i < count * 4; ++i) {
        const char c = static_cast<char>(static_cast<std::uint32_t>(words[i / 4]) >> (8 * (i % 4)));
        if (c == '\0') break;
        text += c;
    }
    return text;
}

}  // namespace

sh::Result<std::vector<GpItem>> read_gp_module(std::span<const std::uint8_t> file) {
    using R = sh::Result<std::vector<GpItem>>;
    Reader in{file};
    const std::uint32_t count = in.number(12, 4);
    if (!in.ok || count == 0 || count > 1000) return R::fail("not a script module");
    std::vector<GpItem> items;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t record = 0x20 + i * 0x1C;
        const std::size_t offset = in.number(record, 4);
        GpItem item;
        item.name = in.name(record + 8, 8);
        const std::size_t code_offset = in.number(record + 16, 4);
        const std::size_t code_size = in.number(record + 20, 4);
        const std::size_t entries = in.number(record + 24, 4);
        if (!in.ok || offset > file.size() || code_offset > file.size() || code_size > file.size() || entries > 10000) {
            return R::fail("item " + std::to_string(i) + " lies outside of the file");
        }
        for (std::size_t j = 0; j < entries; ++j) {
            const std::size_t at = offset + j * 20;
            item.entries.push_back({in.name(at, 8), in.name(at + 8, 8), static_cast<int>(in.number(at + 16, 2)),
                                    static_cast<int>(in.number(at + 18, 2))});
        }
        for (std::size_t j = 0; j < code_size / 4; ++j) {
            item.code.push_back(static_cast<std::int32_t>(in.number(offset + code_offset + j * 4, 4)));
        }
        if (!in.ok) return R::fail("item " + item.name + " lies outside of the file");
        for (const GpEntry& entry : item.entries) {
            if (entry.start + entry.size > static_cast<int>(item.code.size())) {
                return R::fail("script " + entry.name + " lies outside of its item " + item.name);
            }
        }
        items.push_back(std::move(item));
    }
    return R::ok(std::move(items));
}

// An instruction is one word: bits 0-12 command; with bit 13 one argument in the upper half, whose type is in the bits
// 14-15; otherwise the types of two arguments (4 bits each), 22-26 the number of arguments and 27-31 the pops. The
// types of further arguments follow, eight to a word, then the arguments.  // [800639D8]
sh::Result<GpInstruction> decode(const std::vector<std::int32_t>& code, int pc) {
    using R = sh::Result<GpInstruction>;
    const int size = static_cast<int>(code.size());
    bool inside = true;
    const auto word = [&](int at) -> std::int32_t {
        if (at < 0 || at >= size) {
            inside = false;
            return 0;
        }
        return code[static_cast<std::size_t>(at)];
    };
    const std::uint32_t op = static_cast<std::uint32_t>(word(pc));
    GpInstruction out;
    out.pc = pc;
    out.command = static_cast<int>(op & 0x1FFF);
    const bool in_word = (op & 0x2000) != 0;
    std::uint32_t types = in_word ? ((op >> 14) & 3) + 1 : (op >> 14) & 0xFF;
    const int count = in_word ? 1 : static_cast<int>((op >> 22) & 0x1F);
    out.pops = in_word ? 0 : static_cast<int>(op >> 27);

    int at = count < 3 ? pc + 1 : pc + ((count - 2) >> 3) + 2;
    for (int i = 0; i < count; ++i) {
        if (i >= 2 && (i - 2) % 8 == 0) types = static_cast<std::uint32_t>(word(pc + (i - 2) / 8 + 1));
        const std::uint32_t type = types & 0xF;
        types >>= 4;
        std::int32_t value;
        if (in_word) {
            value = static_cast<std::int32_t>(op) >> 16;
            if (type == 4) value = static_cast<std::int32_t>(op & 0xFFFF0000u);
            --at;
        } else {
            value = word(at);
        }
        GpArg arg;
        arg.value = value;
        switch (type) {
            case 1:
            case 6:
                break;
            case 2:
                arg.type = GpArg::Type::Half;
                break;
            case 3:
                arg.type = GpArg::Type::Word;
                break;
            case 4:
                arg.type = GpArg::Type::Label;
                arg.value = (value >> 16) + at;
                break;
            case 8:
                arg.type = GpArg::Type::Label;
                arg.value = value + kCommonCode;
                break;
            case 5:
            case 7: {
                const int words = type == 5 ? 2 : 4;
                std::int32_t text[4] = {};
                for (int k = 0; k < words; ++k) text[k] = word(at + k);
                arg.type = type == 5 ? GpArg::Type::Name : GpArg::Type::Text;
                arg.text = text_of(text, words);
                at += words - 1;
                break;
            }
            default:
                return R::fail("unknown argument type " + std::to_string(type) + " at " + std::to_string(pc));
        }
        out.args.push_back(std::move(arg));
        ++at;
    }
    out.next = at;
    if (!inside) return R::fail("the instruction at " + std::to_string(pc) + " runs over the end");
    return R::ok(std::move(out));
}

}  // namespace blasto::scripts
