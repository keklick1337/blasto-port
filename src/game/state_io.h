#pragma once

#include "game/state/fields.h"

#include <cstddef>
#include <deque>
#include <span>
#include <string>
#include <vector>

namespace blasto {

// Walks the state of a world, to store it, to load it or to hash it. Every part of the world has one function
// `void sync(StateIo& io)` that names each of its members once; the same code serves all three, so they cannot drift
// apart. Numbers are stored little-endian, whatever the machine.
class StateIo {
public:
    // Where a part of a stored state begins. Parts with the same key in two states of one world are the same thing at
    // two times, wherever they lie in the data: a snapshot is sent as what changed in each (src/session/snapshot.h).
    struct Part {
        u64 key = 0;
        std::size_t begin = 0;
    };

    // Stores into `out` and notes the parts, if somebody wants to know them.
    static StateIo saving(std::vector<u8>& out, std::vector<Part>* parts = nullptr) {
        StateIo io(&out, {}, nullptr);
        io.parts_ = parts;
        return io;
    }
    // Reads what saving() stored. A short input reads as zeros and ok() turns false.
    static StateIo loading(std::span<const u8> in) { return StateIo(nullptr, in, nullptr); }
    // Folds the bytes that saving() would store into `hash` (FNV-1a, 64 bits).
    static StateIo hashing(u64& hash) { return StateIo(nullptr, {}, &hash); }

    bool is_loading() const { return out_ == nullptr && hash_ == nullptr; }
    bool ok() const { return ok_; }
    // The rest reads as zeros.
    void fail() {
        ok_ = false;
        in_ = {};
    }
    // Loading: everything was read, nothing is left over.
    bool complete() const { return ok_ && in_.empty(); }

    // What follows is another list or system, or its element number `index`. Both change nothing in the data. The
    // number of sections must not depend on the state.
    void section() {
        ++section_;
        part(0xFFFFFFFF);
    }
    void part(u32 index) {
        if (parts_ != nullptr) parts_->push_back({static_cast<u64>(section_) << 32 | index, out_->size()});
    }

    template <class T>
        requires std::is_integral_v<T> || std::is_enum_v<T>
    void sync(T& value) {
        u64 bits = static_cast<u64>(value);
        number(bits, sizeof(T));
        if (is_loading()) value = static_cast<T>(bits);
    }
    void sync(EntityRef& ref) { sync(ref.id); }
    void sync(Vec3i& v) {
        sync(v.x);
        sync(v.y);
        sync(v.z);
    }
    void sync(Vec3s& v) {
        sync(v.x);
        sync(v.y);
        sync(v.z);
    }
    void sync(Name8& name) {
        for (char& c : name.chars) sync(c);
    }
    void sync(std::string& text) { sequence(text); }
    template <class T>
    void sync(std::vector<T>& values) {
        sequence(values);
    }
    template <class T>
    void sync(std::deque<T>& values) {
        sequence(values);
    }
    // A long list whose elements are parts, numbered from `first` (a multiple of 0x10000).
    template <class T>
    void sync_parts(std::vector<T>& values, u32 first) {
        first_part_ = first;
        sequence(values, true);
    }
    template <class T, std::size_t N>
    void sync_parts(std::array<T, N>& values, u32 first) {
        u32 number = first;
        for (T& value : values) {
            part(number++);
            sync(value);
        }
        part(first | 0xFFFF);
    }
    template <class T, std::size_t N>
    void sync(T (&values)[N]) {
        for (T& value : values) sync(value);
    }
    template <class T, std::size_t N>
    void sync(std::array<T, N>& values) {
        for (T& value : values) sync(value);
    }
    // A record with a sync function of its own.
    template <class T>
        requires requires(T& t, StateIo& io) { t.sync(io); }
    void sync(T& record) {
        record.sync(*this);
    }
    // A structure of src/game/state/: walks the fields of fields.def.
    void sync_fields(StructId id, void* record);

private:
    StateIo(std::vector<u8>* out, std::span<const u8> in, u64* hash) : out_(out), in_(in), hash_(hash) {}

    void number(u64& bits, std::size_t size);
    template <class C>
    void sequence(C& values, bool parts = false) {
        u32 count = static_cast<u32>(values.size());
        sync(count);
        if (is_loading()) {
            if (count > in_.size()) {  // each element has at least one byte: a damaged file
                fail();
                count = 0;
            }
            values.clear();
            values.resize(count);
        }
        u32 number = first_part_;
        for (auto& value : values) {
            if (parts) part(number++);
            sync(value);
        }
        if (parts) part(first_part_ | 0xFFFF);  // what comes after the list
    }

    std::vector<u8>* out_;
    std::span<const u8> in_;
    u64* hash_;
    std::vector<Part>* parts_ = nullptr;
    u32 section_ = 0;
    u32 first_part_ = 0;
    bool ok_ = true;
};

}  // namespace blasto
