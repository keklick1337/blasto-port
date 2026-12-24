#pragma once

#include "game/state_io.h"

#include <deque>
#include <memory>
#include <vector>

namespace blasto {

// Owns the entities of one kind. An entity stays at its address until it is freed; its number (EntityRef) becomes
// invalid then. Freed slots are used again oldest first, so an old number is caught for as long as possible.
template <class T, EntityKind Kind, StructId Struct>
class EntityPool {
public:
    // A new record with its default values and its number in `self`.
    T& create() {
        u32 index;
        if (!free_.empty() && (free_.size() > kKeepFree || slots_.size() >= kMaxSlots)) {
            index = free_.front();
            free_.pop_front();
        } else {
            index = static_cast<u32>(slots_.size());
            slots_.push_back(std::make_unique<Slot>());
        }
        Slot& slot = *slots_[index];
        slot.used = 1;
        slot.record = T{};
        slot.record.self = EntityRef::make(Kind, index, slot.generation);
        ++count_;
        return slot.record;
    }

    void free(EntityRef ref) {
        if (find(ref) == nullptr) return;
        Slot& slot = *slots_[ref.index()];
        slot.used = 0;
        slot.generation = (slot.generation + 1) & 0xFFF;
        slot.record = T{};
        free_.push_back(ref.index());
        --count_;
    }

    T* find(EntityRef ref) {
        if (ref.kind() != Kind || ref.index() >= slots_.size()) return nullptr;
        Slot& slot = *slots_[ref.index()];
        return slot.used != 0 && slot.generation == ref.generation() ? &slot.record : nullptr;
    }
    const T* find(EntityRef ref) const { return const_cast<EntityPool*>(this)->find(ref); }

    // The entity in a slot, whatever its generation.
    T* at(u32 index) { return index < slots_.size() && slots_[index]->used != 0 ? &slots_[index]->record : nullptr; }

    std::size_t count() const { return count_; }

    // In slot order, which is not the order the game updates them in: follow the lists of the World for that.
    template <class F>
    void each(F&& f) const {
        for (const auto& slot : slots_) {
            if (slot->used != 0) f(static_cast<const T&>(slot->record));
        }
    }

    void sync(StateIo& io) {
        io.section();
        u32 total = static_cast<u32>(slots_.size());
        io.sync(total);
        if (io.is_loading()) {
            if (total > kMaxSlots) {
                io.fail();
                total = 0;
            }
            slots_.clear();
            count_ = 0;
            for (u32 i = 0; i < total; ++i) slots_.push_back(std::make_unique<Slot>());
        }
        u32 number = 0;
        for (auto& slot : slots_) {
            io.part(number++);
            io.sync(slot->used);
            io.sync(slot->generation);
            if (slot->used == 0) continue;
            io.sync_fields(Struct, &slot->record);
            if constexpr (requires(T& t) { t.sync_more(io); }) slot->record.sync_more(io);
            if (io.is_loading()) ++count_;
        }
        io.section();
        io.sync(free_);
        if (io.is_loading() && !free_list_fits()) {
            io.fail();
            free_.clear();
        }
    }

private:
    // After loading: every number is that of a free slot, none twice. Else create() would give away what is in use.
    bool free_list_fits() const {
        std::vector<bool> seen(slots_.size());
        for (const u32 index : free_) {
            if (index >= slots_.size() || slots_[index]->used != 0 || seen[index]) return false;
            seen[index] = true;
        }
        return true;
    }

    static constexpr std::size_t kMaxSlots = 0x4000;
    static constexpr std::size_t kKeepFree = 64;

    struct Slot {
        u8 used = 0;
        u32 generation = 0;
        T record{};
    };
    std::vector<std::unique_ptr<Slot>> slots_;
    std::deque<u32> free_;
    std::size_t count_ = 0;
};

}  // namespace blasto
