#pragma once

#include "formats/blasto/vec.h"
#include "formats/common/json.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>

// Reading of JSON written by hand: every mistake is reported with the line and the name of the field.
namespace blasto::open {

// Remembers the first mistake; everything read after it is harmless and useless.
class JsonErrors {
public:
    bool ok() const { return message_.empty(); }
    const std::string& message() const { return message_; }
    void add(const sh::json::Value& where, std::string_view what);

private:
    std::string message_;
};

// The members of one object. A field that is absent leaves the target as it is.
class JsonFields {
public:
    // `known`: the keys that may stand here. Any other one is a mistake, but for "note" and names that begin with '_',
    // which are the author's own.
    JsonFields(const sh::json::Value& object, JsonErrors& errors, std::initializer_list<std::string_view> known);

    const sh::json::Value* find(std::string_view key) const;
    // The same, but its absence is a mistake.
    const sh::json::Value* need(std::string_view key) const;

    template <typename T>
    void integer(std::string_view key, T& out) const {
        if (const auto* value = find(key)) out = checked<T>(*value, key);
    }
    void flag(std::string_view key, bool& out) const;
    // At most `longest` characters: the names of the original have 8.
    void text(std::string_view key, std::string& out, std::size_t longest) const;
    void vector(std::string_view key, fmt::Vec3i& out) const;
    void vector(std::string_view key, fmt::Vec3s& out) const;
    void colour(std::string_view key, fmt::Rgb8& out) const;

    // A list of at most `out.size()` whole numbers; the rest of `out` keeps its values.
    template <typename Range>
    void integers(std::string_view key, Range& out) const {
        const auto* value = find(key);
        if (value == nullptr) return;
        if (!value->is_array() || value->array().size() > out.size()) {
            errors_.add(*value,
                        std::string(key) + " must be a list of at most " + std::to_string(out.size()) + " numbers");
            return;
        }
        for (std::size_t i = 0; i < value->array().size(); ++i) {
            out[i] = checked<typename Range::value_type>(value->array()[i], key);
        }
    }

    JsonErrors& errors() const { return errors_; }

    template <typename T>
    T checked(const sh::json::Value& value, std::string_view key) const {
        return static_cast<T>(checked_range(value, key, std::numeric_limits<T>::min(), std::numeric_limits<T>::max()));
    }

private:
    std::int64_t checked_range(const sh::json::Value& value, std::string_view key, std::int64_t least,
                               std::int64_t most) const;
    template <typename T>
    void triple(std::string_view key, T& x, T& y, T& z) const;

    const sh::json::Value& object_;
    JsonErrors& errors_;
};

// [1, 2, 3] on one line.
void write_list(sh::json::Writer& json, std::string_view key, std::initializer_list<std::int64_t> values);
void write_list(sh::json::Writer& json, std::string_view key, const fmt::Vec3i& v);
void write_list(sh::json::Writer& json, std::string_view key, const fmt::Vec3s& v);
void write_list(sh::json::Writer& json, std::string_view key, const fmt::Rgb8& c);

}  // namespace blasto::open
