#include "formats/open/placement.h"

#include "formats/open/json_fields.h"

#include <algorithm>
#include <charconv>

namespace blasto::open {
namespace {

namespace parameter = fmt::placement_parameter;

constexpr std::string_view kFormat = "blasto-placement";
constexpr std::int64_t kVersion = 1;
constexpr std::int32_t kOriginalVersion = 0x12;  // LevelPlacement::version of every file of the disc
constexpr std::int32_t kDrawDistance = 0xDAC;
constexpr std::size_t kWaypoints = 256;
constexpr std::size_t kNameLength = 8;
constexpr std::array<std::string_view, 4> kBlendNames = {"average", "add", "subtract", "add_quarter"};

bool is_flag(std::size_t p) { return p >= parameter::kFirstFlag && p <= parameter::kLastFlag; }

struct ParameterName {
    std::size_t number;
    std::string_view name;
};
constexpr std::array<ParameterName, 7> kParameterNames = {{{parameter::kX, "x"},
                                                           {parameter::kY, "y"},
                                                           {parameter::kZ, "z"},
                                                           {parameter::kYaw, "yaw"},
                                                           {parameter::kVisibilityGroup, "visibility_group"},
                                                           {parameter::kLoadPriority, "load_priority"},
                                                           {parameter::kActivationRadius, "activation_radius"}}};

template <typename Range>
std::size_t used_length(const Range& values) {
    std::size_t used = std::size(values);
    while (used > 0 && values[used - 1] == typename Range::value_type{}) --used;
    return used;
}

template <typename Range>
void write_used(sh::json::Writer& json, std::string_view key, const Range& values) {
    json.key(key).inline_next().begin_array();
    for (std::size_t i = 0; i < used_length(values); ++i) json.value(values[i]);
    json.end_array();
}

void write_placed(sh::json::Writer& json, const fmt::Placement& placed) {
    json.inline_next().begin_object().member("object", placed.object).member("script", placed.script);
    const bool has_place = placed.has(parameter::kX) && placed.has(parameter::kY) && placed.has(parameter::kZ);
    if (has_place) write_list(json, "position", placed.position());
    for (const ParameterName& p : kParameterNames) {
        if (placed.has(p.number) && !(has_place && p.number <= parameter::kZ)) {
            json.member(p.name, placed.parameters[p.number]);
        }
    }
    const auto each = [&](bool flags, auto&& write) {
        for (std::size_t p = 0; p < fmt::kPlacementParameters; ++p) {
            if (placed.has(p) && parameter_name(p).empty() && is_flag(p) == flags) write(p);
        }
    };
    bool any = false;
    each(false, [&](std::size_t p) {
        if (!any) json.key("parameters").begin_object();
        any = true;
        json.member(std::to_string(p), placed.parameters[p]);
    });
    if (any) json.end_object();
    any = false;
    each(true, [&](std::size_t p) {
        if (!any) json.key("flags").begin_array();
        any = true;
        json.value(p);
    });
    if (any) json.end_array();
    json.end_object();
}

void set_parameter(fmt::Placement& placed, std::size_t number, std::int32_t value) {
    placed.present |= std::uint64_t{1} << number;
    placed.parameters[number] = value;
}

fmt::Placement read_placed(const sh::json::Value& value, JsonErrors& errors) {
    fmt::Placement placed;
    const JsonFields fields(value, errors,
                            {"object", "script", "position", "x", "y", "z", "yaw", "visibility_group", "load_priority",
                             "activation_radius", "parameters", "flags"});
    if (!errors.ok()) return placed;
    fields.need("object");
    fields.text("object", placed.object, kNameLength);
    fields.text("script", placed.script, kNameLength);
    if (fields.find("position") != nullptr) {
        fmt::Vec3i place;
        fields.vector("position", place);
        set_parameter(placed, parameter::kX, place.x);
        set_parameter(placed, parameter::kY, place.y);
        set_parameter(placed, parameter::kZ, place.z);
    }
    for (const ParameterName& p : kParameterNames) {
        if (const auto* given = fields.find(p.name)) {
            set_parameter(placed, p.number, fields.checked<std::int32_t>(*given, p.name));
        }
    }
    if (const auto* list = fields.find("parameters")) {
        if (!list->is_object()) errors.add(*list, "parameters must be an object: { \"4\": 100 }");
        for (const auto& [key, given] : list->members()) {
            std::size_t number = fmt::kPlacementParameters;
            const auto result = std::from_chars(key.data(), key.data() + key.size(), number);
            if (result.ec != std::errc{} || result.ptr != key.data() + key.size() ||
                number >= fmt::kPlacementParameters || is_flag(number)) {
                errors.add(given, "\"" + key + "\" is no number of a parameter (0..22, 31..35)");
                break;
            }
            set_parameter(placed, number, fields.checked<std::int32_t>(given, key));
        }
    }
    if (const auto* list = fields.find("flags")) {
        if (!list->is_array()) errors.add(*list, "flags must be a list of numbers");
        for (const auto& given : list->array()) {
            if (!given.is_integer() || given.integer() < 0 || !is_flag(static_cast<std::size_t>(given.integer()))) {
                errors.add(given, "a flag is a number from 23 to 30");
                break;
            }
            placed.present |= std::uint64_t{1} << given.integer();
        }
    }
    return placed;
}

void read_blend(const JsonFields& fields, fmt::BlendMode& out) {
    std::string name(kBlendNames[static_cast<std::size_t>(out)]);
    fields.text("blend", name, 16);
    const auto found = std::find(kBlendNames.begin(), kBlendNames.end(), name);
    if (found == kBlendNames.end()) {
        return fields.errors().add(*fields.find("blend"), "blend is one of average, add, subtract, add_quarter");
    }
    out = static_cast<fmt::BlendMode>(found - kBlendNames.begin());
}

// A list of objects.
template <typename Read>
void each_of(const JsonFields& fields, std::string_view key, std::size_t most, Read&& read) {
    const auto* list = fields.find(key);
    if (list == nullptr) return;
    if (!list->is_array() || list->array().size() > most) {
        return fields.errors().add(*list, std::string(key) + " must be a list of at most " + std::to_string(most));
    }
    for (std::size_t i = 0; i < list->array().size() && fields.errors().ok(); ++i) read(i, list->array()[i]);
}

}  // namespace

std::string_view parameter_name(std::size_t number) {
    for (const ParameterName& p : kParameterNames) {
        if (p.number == number) return p.name;
    }
    return {};
}

fmt::LevelPlacement new_placement() {
    fmt::LevelPlacement level;
    level.version = kOriginalVersion;
    level.background = "BLACK";
    level.draw_distance = kDrawDistance;
    level.lights.directions = {{{27000, -5000, 5000}, {-27000, -5000, -5000}, {0, 0, 32000}}};
    level.lights.colours = {{{165, 165, 165}, {0, 0, 0}, {128, 128, 128}}};
    level.waypoints.resize(kWaypoints);
    return level;
}

std::string write_placement(const fmt::LevelPlacement& level) {
    sh::json::Writer json(true);
    json.begin_object().member("format", kFormat).member("version", kVersion);
    if (level.version != kOriginalVersion) json.member("original_version", level.version);
    json.member("background", level.background);
    write_list(json, "background_colour", level.background_colour);
    json.member("draw_distance", level.draw_distance);

    json.key("lights").begin_array();
    for (std::size_t i = 0; i < level.lights.directions.size(); ++i) {
        const auto& colour = level.lights.colours[i];
        json.inline_next().begin_object();
        write_list(json, "direction", level.lights.directions[i]);
        write_list(json, "colour", {colour[0], colour[1], colour[2]});
        json.end_object();
    }
    json.end_array();

    const fmt::HorizonPlane& horizon = level.horizon;
    json.key("horizon").inline_next().begin_object().member("enabled", horizon.enabled).member("y", horizon.y);
    write_list(json, "colour", horizon.colour);
    json.member("translucent", horizon.translucent);
    json.member("blend", kBlendNames[static_cast<std::size_t>(horizon.blend)]);
    json.member("scroll_shift", horizon.scroll_shift).end_object();

    json.key("underwater").inline_next().begin_object();
    write_list(json, "colour", level.underwater.colour);
    json.member("blend", kBlendNames[static_cast<std::size_t>(level.underwater.blend)]).end_object();

    if (level.unused_environment != std::array<std::int32_t, 2>{}) {
        write_list(json, "unused_environment", {level.unused_environment[0], level.unused_environment[1]});
    }
    write_used(json, "visible_groups", level.visible_groups);
    write_used(json, "values", level.values);

    json.key("starts").begin_array();
    for (const fmt::StartPoint& start : level.starts) {
        json.inline_next().begin_object();
        write_list(json, "position", start.position);
        json.member("yaw", start.yaw).end_object();
    }
    json.end_array();

    json.key("waypoints").begin_array();
    for (std::size_t i = 0; i < level.waypoints.size(); ++i) {
        const fmt::Waypoint& point = level.waypoints[i];
        if (point == fmt::Waypoint{}) continue;
        json.inline_next().begin_object().member("number", i);
        write_list(json, "position", point.position);
        json.member("yaw", point.yaw).end_object();
    }
    json.end_array();

    json.key("placements").begin_array();
    for (const fmt::Placement& placed : level.placements) write_placed(json, placed);
    json.end_array().end_object();
    return json.take() + "\n";
}

sh::Result<fmt::LevelPlacement> read_placement(std::string_view text) {
    using Out = sh::Result<fmt::LevelPlacement>;
    const auto parsed = sh::json::parse(text);
    if (!parsed) return Out::fail(parsed.error());
    JsonErrors errors;
    fmt::LevelPlacement level = new_placement();
    const JsonFields fields(parsed.value(), errors,
                            {"format", "version", "original_version", "background", "background_colour",
                             "draw_distance", "lights", "horizon", "underwater", "unused_environment", "visible_groups",
                             "values", "starts", "waypoints", "placements"});
    if (!errors.ok()) return Out::fail(errors.message());
    std::string format(kFormat);
    std::int64_t version = kVersion;
    fields.text("format", format, 64);
    fields.integer("version", version);
    if (errors.ok() && format != kFormat) return Out::fail("this is a file of the format \"" + format + "\"");
    if (errors.ok() && version > kVersion) return Out::fail("made for a newer version of the game");
    fields.integer("original_version", level.version);
    fields.text("background", level.background, kNameLength);
    fields.vector("background_colour", level.background_colour);
    fields.integer("draw_distance", level.draw_distance);

    each_of(fields, "lights", level.lights.directions.size(), [&](std::size_t i, const sh::json::Value& value) {
        const JsonFields light(value, errors, {"direction", "colour"});
        light.vector("direction", level.lights.directions[i]);
        light.integers("colour", level.lights.colours[i]);
    });
    if (const auto* value = fields.find("horizon")) {
        const JsonFields horizon(*value, errors, {"enabled", "y", "colour", "translucent", "blend", "scroll_shift"});
        horizon.flag("enabled", level.horizon.enabled);
        horizon.integer("y", level.horizon.y);
        horizon.colour("colour", level.horizon.colour);
        horizon.flag("translucent", level.horizon.translucent);
        read_blend(horizon, level.horizon.blend);
        horizon.integer("scroll_shift", level.horizon.scroll_shift);
        if (level.horizon.scroll_shift < 0 || level.horizon.scroll_shift > 31) {
            errors.add(*value, "scroll_shift is a number from 0 to 31");
        }
    }
    if (const auto* value = fields.find("underwater")) {
        const JsonFields underwater(*value, errors, {"colour", "blend"});
        underwater.colour("colour", level.underwater.colour);
        read_blend(underwater, level.underwater.blend);
    }
    fields.integers("unused_environment", level.unused_environment);
    fields.integers("visible_groups", level.visible_groups);
    fields.integers("values", level.values);
    each_of(fields, "starts", level.starts.size(), [&](std::size_t i, const sh::json::Value& value) {
        const JsonFields start(value, errors, {"position", "yaw"});
        start.vector("position", level.starts[i].position);
        start.integer("yaw", level.starts[i].yaw);
    });
    each_of(fields, "waypoints", kWaypoints, [&](std::size_t, const sh::json::Value& value) {
        const JsonFields point(value, errors, {"number", "position", "yaw"});
        std::int32_t number = -1;
        point.need("number");
        point.integer("number", number);
        if (errors.ok() && (number < 0 || number >= static_cast<std::int32_t>(kWaypoints))) {
            errors.add(value, "the number of a waypoint is 0 to 255");
        }
        if (!errors.ok()) return;
        fmt::Waypoint& out = level.waypoints[static_cast<std::size_t>(number)];
        point.vector("position", out.position);
        point.integer("yaw", out.yaw);
    });
    constexpr std::size_t kMostPlacements = 10000;  // as parse_nmc
    each_of(fields, "placements", kMostPlacements,
            [&](std::size_t, const sh::json::Value& value) { level.placements.push_back(read_placed(value, errors)); });
    if (!errors.ok()) return Out::fail(errors.message());
    return Out::ok(std::move(level));
}

}  // namespace blasto::open
