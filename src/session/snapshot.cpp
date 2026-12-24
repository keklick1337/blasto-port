#include "session/snapshot.h"

#include "miniz/include/miniz.h"
#include "net/protocol/wire.h"

#include <algorithm>
#include <string_view>
#include <unordered_map>

namespace blasto::session {
namespace {

constexpr std::size_t kLargest = 16u << 20;  // of a whole state

// The new state is told part by part. Most parts are those of the base in the same order.
enum Step : u8 {
    kSame,    // count: so many parts of the base go on unchanged
    kPatch,   // the next part of the base, of the same length: runs of (skip, count, bytes) until count is 0
    kResize,  // the next part of the base with another length: bytes kept at the begin and at the end, what is between
    kNew,     // key, bytes
    kGoTo,    // number of the part of the base that is the next one now
};

using Bytes = std::span<const u8>;

Bytes part_of(const Snapshot& snapshot, std::size_t number) {
    const std::size_t begin = snapshot.parts[number].begin;
    const std::size_t end =
        number + 1 < snapshot.parts.size() ? snapshot.parts[number + 1].begin : snapshot.data.size();
    return Bytes(snapshot.data).subspan(begin, end - begin);
}

void write_patch(sh::net::Writer& out, Bytes before, Bytes now) {
    constexpr std::size_t kGap = 2;  // equal bytes that are cheaper to repeat than to skip
    std::size_t at = 0;
    for (std::size_t i = 0; i < now.size();) {
        if (before[i] == now[i]) {
            ++i;
            continue;
        }
        std::size_t end = i + 1;
        for (std::size_t n = end; n < now.size() && n <= end + kGap; ++n)
            if (before[n] != now[n]) end = n + 1;
        out.varint(i - at);
        out.varint(end - i);
        out.raw(now.subspan(i, end - i));
        at = i = end;
    }
    out.varint(0);
    out.varint(0);
}

void write_resize(sh::net::Writer& out, Bytes before, Bytes now) {
    const std::size_t shorter = std::min(before.size(), now.size());
    std::size_t head = 0, tail = 0;
    while (head < shorter && before[head] == now[head]) ++head;
    while (tail < shorter - head && before[before.size() - 1 - tail] == now[now.size() - 1 - tail]) ++tail;
    out.varint(head);
    out.varint(tail);
    out.blob(now.subspan(head, now.size() - head - tail));
}

std::vector<u8> pack(const std::vector<u8>& bytes) {
    mz_ulong size = mz_compressBound(static_cast<mz_ulong>(bytes.size()));
    std::vector<u8> packed(size);
    if (mz_compress2(packed.data(), &size, bytes.data(), static_cast<mz_ulong>(bytes.size()), 6) != MZ_OK) return {};
    packed.resize(size);
    return packed;
}

}  // namespace

Snapshot take_snapshot(const World& world, u32 tick) {
    Snapshot snapshot;
    snapshot.tick = tick;
    snapshot.data = world.save_state(&snapshot.parts);
    // The head of the data belongs to no part: it is one of its own.
    if (snapshot.parts.empty() || snapshot.parts.front().begin != 0)
        snapshot.parts.insert(snapshot.parts.begin(), StateIo::Part{});
    return snapshot;
}

std::vector<u8> encode(const Snapshot* base, const Snapshot& now) {
    sh::net::Writer steps;
    std::unordered_map<u64, std::size_t> known;
    if (base != nullptr) {
        known.reserve(base->parts.size());
        for (std::size_t i = 0; i < base->parts.size(); ++i) known.emplace(base->parts[i].key, i);
    }
    std::size_t next = 0;
    u32 same = 0;
    const auto end_same = [&] {
        if (same == 0) return;
        steps.u8(kSame);
        steps.varint(std::exchange(same, 0));
    };
    for (std::size_t i = 0; i < now.parts.size(); ++i) {
        const Bytes bytes = part_of(now, i);
        const auto found = known.find(now.parts[i].key);
        if (found == known.end()) {
            end_same();
            steps.u8(kNew);
            steps.varint(now.parts[i].key);
            steps.blob(bytes);
            continue;
        }
        if (found->second != next) {
            end_same();
            steps.u8(kGoTo);
            steps.varint(found->second);
            next = found->second;
        }
        const Bytes before = part_of(*base, next++);
        if (std::ranges::equal(before, bytes)) {
            ++same;
            continue;
        }
        end_same();
        steps.u8(before.size() == bytes.size() ? kPatch : kResize);
        if (before.size() == bytes.size()) {
            write_patch(steps, before, bytes);
        } else {
            write_resize(steps, before, bytes);
        }
    }
    end_same();

    sh::net::Writer out;
    out.varint(now.tick);
    out.varint(base != nullptr ? base->tick + 1ull : 0);
    out.varint(now.data.size());
    out.varint(now.parts.size());
    out.u32(static_cast<u32>(mz_crc32(MZ_CRC32_INIT, now.data.data(), now.data.size())));
    const std::vector<u8> packed = pack(steps.bytes());
    const bool smaller = !packed.empty() && packed.size() < steps.size();
    out.varint(smaller ? steps.size() : 0);
    out.raw(smaller ? packed : steps.bytes());
    return out.take();
}

std::optional<Snapshot> decode(const Snapshot* base, std::span<const u8> bytes) {
    sh::net::Reader head(bytes);
    Snapshot now;
    now.tick = static_cast<u32>(head.varint());
    const u64 base_tick = head.varint();
    const u64 size = head.varint();
    const u64 parts = head.varint();
    const u32 sum = head.u32();
    const u64 unpacked = head.varint();
    if (head.failed() || size > kLargest || unpacked > kLargest || parts > size + 1) return std::nullopt;
    if (base_tick == 0) base = nullptr;
    if (base_tick != 0 && (base == nullptr || base->tick + 1ull != base_tick)) return std::nullopt;

    Bytes body = bytes.subspan(bytes.size() - head.remaining());
    std::vector<u8> plain;
    if (unpacked != 0) {
        plain.resize(unpacked);
        mz_ulong length = static_cast<mz_ulong>(unpacked);
        if (mz_uncompress(plain.data(), &length, body.data(), static_cast<mz_ulong>(body.size())) != MZ_OK)
            return std::nullopt;
        plain.resize(length);
        body = plain;
    }
    sh::net::Reader in(body);
    now.data.reserve(size);
    now.parts.reserve(parts);
    std::size_t next = 0;
    const auto add = [&](u64 key, Bytes part) {
        now.parts.push_back({key, now.data.size()});
        now.data.insert(now.data.end(), part.begin(), part.end());
        return now.data.size() <= size && now.parts.size() <= parts;
    };
    const auto has_next = [&](u64 count) {
        return base != nullptr && count <= base->parts.size() - std::min(next, base->parts.size());
    };
    while (!in.at_end()) {
        const u8 step = in.u8();
        if (step == kNew) {
            const u64 key = in.varint();
            const std::vector<u8> part = in.blob(kLargest);
            if (in.failed() || !add(key, part)) return std::nullopt;
            continue;
        }
        if (step == kGoTo) {
            next = static_cast<std::size_t>(in.varint());
            if (in.failed()) return std::nullopt;
            continue;
        }
        if (step == kSame) {
            u64 count = in.varint();
            if (in.failed() || !has_next(count)) return std::nullopt;
            for (; count > 0; --count, ++next)
                if (!add(base->parts[next].key, part_of(*base, next))) return std::nullopt;
            continue;
        }
        if (in.failed() || !has_next(1)) return std::nullopt;
        const Bytes before = part_of(*base, next);
        const u64 key = base->parts[next++].key;
        std::vector<u8> part;
        if (step == kPatch) {
            part.assign(before.begin(), before.end());
            for (std::size_t at = 0;;) {
                const u64 skip = in.varint(), count = in.varint();
                if (in.failed() || skip > part.size() - at || count > part.size() - at - skip) return std::nullopt;
                if (count == 0) break;
                at += skip;
                for (u64 i = 0; i < count; ++i) part[at++] = in.u8();
            }
        } else if (step == kResize) {
            const u64 front = in.varint(), tail = in.varint();
            const std::vector<u8> between = in.blob(kLargest);
            if (in.failed() || front > before.size() || tail > before.size() - front) return std::nullopt;
            part.assign(before.begin(), before.begin() + static_cast<std::ptrdiff_t>(front));
            part.insert(part.end(), between.begin(), between.end());
            part.insert(part.end(), before.end() - static_cast<std::ptrdiff_t>(tail), before.end());
        } else {
            return std::nullopt;
        }
        if (in.failed() || !add(key, part)) return std::nullopt;
    }
    if (in.failed() || now.data.size() != size || now.parts.size() != parts) return std::nullopt;
    if (static_cast<u32>(mz_crc32(MZ_CRC32_INIT, now.data.data(), now.data.size())) != sum) return std::nullopt;
    return now;
}

}  // namespace blasto::session
