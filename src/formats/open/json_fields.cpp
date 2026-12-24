#include "formats/open/json_fields.h"

#include <algorithm>

namespace blasto::open {

void JsonErrors::add(const sh::json::Value& where, std::string_view what) {
    if (!message_.empty()) return;
    message_ = (where.line() != 0 ? "line " + std::to_string(where.line()) + ": " : std::string()) + std::string(what);
}

JsonFields::JsonFields(const sh::json::Value& object, JsonErrors& errors, std::initializer_list<std::string_view> known)
    : object_(object), errors_(errors) {
    if (!object.is_object()) {
        errors.add(object, "an object { } is expected here");
        return;
    }
    for (const auto& [key, value] : object.members()) {
        if (std::find(known.begin(), known.end(), key) == known.end() && key != "note" && !key.starts_with('_')) {
            errors.add(value, "unknown field \"" + key + "\"");
        }
    }
}

const sh::json::Value* JsonFields::find(std::string_view key) const { return object_.find(key); }

const sh::json::Value* JsonFields::need(std::string_view key) const {
    const auto* value = object_.find(key);
    if (value == nullptr) errors_.add(object_, "the field \"" + std::string(key) + "\" is missing");
    return value;
}

std::int64_t JsonFields::checked_range(const sh::json::Value& value, std::string_view key, std::int64_t least,
                                       std::int64_t most) const {
    if (value.is_integer() && value.integer() >= least && value.integer() <= most) return value.integer();
    errors_.add(value, std::string(key) + " must be a whole number from " + std::to_string(least) + " to " +
                           std::to_string(most));
    return 0;
}

void JsonFields::flag(std::string_view key, bool& out) const {
    const auto* value = find(key);
    if (value == nullptr) return;
    if (!value->is_bool()) return errors_.add(*value, std::string(key) + " must be true or false");
    out = value->boolean();
}

void JsonFields::text(std::string_view key, std::string& out, std::size_t longest) const {
    const auto* value = find(key);
    if (value == nullptr) return;
    if (!value->is_string() || value->string().size() > longest) {
        return errors_.add(*value,
                           std::string(key) + " must be a text of at most " + std::to_string(longest) + " characters");
    }
    out = value->string();
}

template <typename T>
void JsonFields::triple(std::string_view key, T& x, T& y, T& z) const {
    const auto* value = find(key);
    if (value == nullptr) return;
    if (!value->is_array() || value->array().size() != 3) {
        return errors_.add(*value, std::string(key) + " must be a list of 3 numbers");
    }
    x = checked<T>(value->array()[0], key);
    y = checked<T>(value->array()[1], key);
    z = checked<T>(value->array()[2], key);
}

void JsonFields::vector(std::string_view key, fmt::Vec3i& out) const { triple(key, out.x, out.y, out.z); }
void JsonFields::vector(std::string_view key, fmt::Vec3s& out) const { triple(key, out.x, out.y, out.z); }
void JsonFields::colour(std::string_view key, fmt::Rgb8& out) const { triple(key, out.r, out.g, out.b); }

void write_list(sh::json::Writer& json, std::string_view key, std::initializer_list<std::int64_t> values) {
    json.key(key).inline_next().begin_array();
    for (const std::int64_t value : values) json.value(value);
    json.end_array();
}
void write_list(sh::json::Writer& json, std::string_view key, const fmt::Vec3i& v) {
    write_list(json, key, {v.x, v.y, v.z});
}
void write_list(sh::json::Writer& json, std::string_view key, const fmt::Vec3s& v) {
    write_list(json, key, {v.x, v.y, v.z});
}
void write_list(sh::json::Writer& json, std::string_view key, const fmt::Rgb8& c) {
    write_list(json, key, {c.r, c.g, c.b});
}

}  // namespace blasto::open
