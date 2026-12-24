#include "game/state_io.h"

namespace blasto {

void StateIo::number(u64& bits, std::size_t size) {
    if (is_loading()) {
        if (in_.size() < size) {
            ok_ = false;
            in_ = {};
            bits = 0;
            return;
        }
        bits = 0;
        for (std::size_t i = 0; i < size; ++i) bits |= static_cast<u64>(in_[i]) << (8 * i);
        in_ = in_.subspan(size);
        return;
    }
    for (std::size_t i = 0; i < size; ++i) {
        const u8 byte = static_cast<u8>(bits >> (8 * i));
        if (out_ != nullptr) {
            out_->push_back(byte);
        } else {
            *hash_ = (*hash_ ^ byte) * 0x100000001B3ull;
        }
    }
}

void StateIo::sync_fields(StructId id, void* record) {
    auto* base = static_cast<u8*>(record);
    for (const FieldInfo& field : fields_of(id)) {
        if (field.type == FieldType::Name) {
            sync(*reinterpret_cast<Name8*>(base + field.offset));
        } else if (field.type == FieldType::SafePosition) {
            auto& safe = *reinterpret_cast<SafePosition*>(base + field.offset);
            sync(safe.pos);
            sync(safe.valid);
        } else {
            u64 bits = static_cast<u32>(read_field(record, field));
            const std::size_t size = field.type == FieldType::S8 || field.type == FieldType::U8     ? 1
                                     : field.type == FieldType::S16 || field.type == FieldType::U16 ? 2
                                                                                                    : 4;
            number(bits, size);
            if (is_loading()) write_field(record, field, static_cast<s32>(static_cast<u32>(bits)));
        }
    }
}

}  // namespace blasto
