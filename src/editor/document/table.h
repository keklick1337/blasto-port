#pragma once

#include "editor/document/types.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace blasto::editor {

// The things of one kind, by their number. Only Document changes it.
template <class T>
class Table {
public:
    Id size() const { return static_cast<Id>(slots_.size()); }  // numbers in use or used before
    std::size_t count() const { return count_; }                // things there are
    bool has(Id id) const { return id >= 0 && id < size() && slots_[static_cast<std::size_t>(id)].has_value(); }
    const T& operator[](Id id) const { return *slots_[static_cast<std::size_t>(id)]; }
    const T* find(Id id) const { return has(id) ? &(*this)[id] : nullptr; }

    template <class F>
    void each(F&& f) const {
        for (Id id = 0; id < size(); ++id)
            if (const auto& slot = slots_[static_cast<std::size_t>(id)]) f(id, *slot);
    }

private:
    friend class Document;
    std::optional<T>& slot(Id id) { return slots_[static_cast<std::size_t>(id)]; }
    void put(Id id, std::optional<T> value) {
        if (id >= size()) slots_.resize(static_cast<std::size_t>(id) + 1);
        auto& at = slot(id);
        count_ += static_cast<std::size_t>(value.has_value()) - static_cast<std::size_t>(at.has_value());
        at = std::move(value);
    }

    std::vector<std::optional<T>> slots_;
    std::size_t count_ = 0;
};

}  // namespace blasto::editor
