#include "formats/blasto/nmc.h"

#include <initializer_list>

namespace blasto::fmt {
namespace {

// Record types of the file. Each record: type, length in words with these two, data.
enum Tag : std::int32_t {
    kTagVersion = 1,
    kTagBackground = 2,
    kTagLights = 4,
    kTagPlacements = 5,
    kTagBackgroundColour = 9,
    kTagVisibleGroups = 10,
    kTagHorizonY = 12,
    kTagHorizonColour = 13,
    kTagHorizonTranslucent = 14,
    kTagHorizonBlend = 15,
    kTagHorizonScroll = 16,
    kTagHorizonEnabled = 17,
    kTagUnderwaterColour = 18,
    kTagUnderwaterBlend = 19,
    kTagUnused20 = 20,
    kTagUnused21 = 21,
    kTagDrawDistance = 22,
    kTagEnd = 255,
};

constexpr std::int32_t kVersion = 0x12;
constexpr std::int32_t kDefaultDrawDistance = 0xDAC;
constexpr std::int64_t kWaypoints = 256;
constexpr std::int64_t kWaypointsAt = 0x0C;
constexpr std::int64_t kValuesAt = 0x110C;
constexpr std::int64_t kStartsAt = 0x1174;
constexpr std::int64_t kStartYawsAt = 0x11A4;
constexpr std::int64_t kPlacementHeaderBytes = 0x11B0;
constexpr std::int64_t kPlacementFixedBytes = 0x18;
constexpr std::int32_t kMaxPlacements = 10000;

Vec3i read_vector(const DataView& view, std::int64_t at) { return {view.i32(at), view.i32(at + 4), view.i32(at + 8)}; }

Rgb8 read_colour(const DataView& view, std::int64_t at) { return {view.u8(at), view.u8(at + 1), view.u8(at + 2)}; }

BlendMode read_blend(const DataView& view, std::int64_t at) { return static_cast<BlendMode>(view.i32(at) & 3); }

LevelLights read_lights(const DataView& view, std::int64_t at) {
    LevelLights lights;
    for (std::int64_t i = 0; i < 3; ++i) {
        const auto light = static_cast<std::size_t>(i);
        lights.directions[light] = {view.i16(at + i * 8), view.i16(at + i * 8 + 2), view.i16(at + i * 8 + 4)};
        for (std::int64_t c = 0; c < 3; ++c) {
            lights.colours[light][static_cast<std::size_t>(c)] = view.u16(at + 24 + i * 6 + c * 2);
        }
    }
    return lights;
}

// [80055E20] Returns the bytes of the record.
std::int64_t read_placement(const DataView& view, std::int64_t at, Placement& out) {
    out.object = view.text(at, 8);
    out.script = view.text(at + 8, 8);
    std::int64_t value_at = at + kPlacementFixedBytes;
    for (std::size_t i = 0; i < kPlacementParameters; ++i) {
        if ((view.u8(at + 0x10 + static_cast<std::int64_t>(i / 8)) >> (i % 8) & 1) == 0) {
            continue;
        }
        out.present |= std::uint64_t{1} << i;
        if (i < placement_parameter::kFirstFlag || i > placement_parameter::kLastFlag) {
            out.parameters[i] = view.i32(value_at);
            value_at += 4;
        }
    }
    return value_at - at;
}

class Writer {
public:
    void byte(std::int32_t value) { out.push_back(static_cast<std::uint8_t>(value)); }
    void half(std::int32_t value) { byte(value), byte(value >> 8); }
    void word(std::int32_t value) { half(value), half(value >> 16); }
    void words(std::initializer_list<std::int32_t> values) {
        for (const std::int32_t value : values) word(value);
    }
    void text(const std::string& value) {
        for (std::size_t i = 0; i < 8; ++i) byte(i < value.size() ? value[i] : 0);
    }
    void record(Tag tag, std::initializer_list<std::int32_t> values) {
        words({tag, static_cast<std::int32_t>(values.size()) + 2}), words(values);
    }
    // The length is filled in by end().
    void begin(Tag tag) { start_ = out.size(), words({tag, 0}); }
    void end() {
        const std::size_t length = (out.size() - start_) / 4;
        for (std::size_t i = 0; i < 4; ++i) out[start_ + 4 + i] = static_cast<std::uint8_t>(length >> i * 8);
    }

    std::vector<std::uint8_t> out;

private:
    std::size_t start_ = 0;
};

}  // namespace

std::vector<std::uint8_t> write_nmc(const LevelPlacement& level) {
    const auto colour = [](const Rgb8& c) { return c.r | c.g << 8 | c.b << 16; };
    Writer file;
    file.record(kTagVersion, {level.version});
    file.begin(kTagBackground), file.text(level.background), file.end();
    file.record(kTagBackgroundColour,
                {level.background_colour.x, level.background_colour.y, level.background_colour.z});
    file.record(kTagDrawDistance, {level.draw_distance});
    file.begin(kTagLights);
    for (const Vec3s& d : level.lights.directions) file.half(d.x), file.half(d.y), file.half(d.z), file.half(0);
    for (const auto& light : level.lights.colours) {
        for (const std::uint16_t channel : light) file.half(channel);
    }
    file.half(0), file.end();
    file.record(kTagHorizonEnabled, {level.horizon.enabled});
    file.record(kTagHorizonY, {level.horizon.y});
    file.record(kTagHorizonColour, {colour(level.horizon.colour)});
    file.record(kTagHorizonTranslucent, {level.horizon.translucent});
    file.record(kTagHorizonBlend, {static_cast<std::int32_t>(level.horizon.blend)});
    file.record(kTagHorizonScroll, {level.horizon.scroll_shift});
    file.record(kTagUnderwaterColour, {colour(level.underwater.colour)});
    file.record(kTagUnderwaterBlend, {static_cast<std::int32_t>(level.underwater.blend)});
    file.record(kTagUnused20, {level.unused_environment[0]});
    file.record(kTagUnused21, {level.unused_environment[1]});
    file.begin(kTagVisibleGroups);
    for (const std::int16_t group : level.visible_groups) file.half(group);
    file.end();

    file.begin(kTagPlacements);
    file.words({static_cast<std::int32_t>(level.placements.size()), 0, 0});
    for (std::size_t i = 0; i < static_cast<std::size_t>(kWaypoints); ++i) {
        const Waypoint waypoint = i < level.waypoints.size() ? level.waypoints[i] : Waypoint{};
        file.words({waypoint.position.x, waypoint.position.y, waypoint.position.z, waypoint.yaw});
    }
    constexpr std::int64_t kUnreadBytes = kValuesAt - kWaypointsAt - kWaypoints * 16;
    for (std::int64_t i = 0; i < kUnreadBytes; ++i) file.byte(0);
    for (const std::int16_t value : level.values) file.half(value);
    for (const StartPoint& start : level.starts) {
        file.words({start.position.x, start.position.y, start.position.z, 0});
    }
    for (const StartPoint& start : level.starts) file.word(start.yaw);
    for (const Placement& placement : level.placements) {
        file.text(placement.object), file.text(placement.script);
        for (std::size_t i = 0; i < 8; ++i) file.byte(static_cast<std::int32_t>(placement.present >> i * 8 & 0xFF));
        for (std::size_t i = 0; i < kPlacementParameters; ++i) {
            const bool flag = i >= placement_parameter::kFirstFlag && i <= placement_parameter::kLastFlag;
            if (placement.has(i) && !flag) file.word(placement.parameters[i]);
        }
    }
    file.end();
    file.record(kTagEnd, {});
    return std::move(file.out);
}

sh::Result<LevelPlacement> parse_nmc(Bytes file) {
    using Out = sh::Result<LevelPlacement>;
    const DataView view(file);
    LevelPlacement level;
    level.draw_distance = kDefaultDrawDistance;
    std::int64_t at = 0;
    for (;;) {
        const std::int32_t tag = view.i32(at);
        const std::int64_t length = std::int64_t{view.i32(at + 4)} * 4;
        const std::int64_t data = at + 8;
        if (tag == kTagEnd) {
            break;
        }
        if (length < 8 || !view.has(at, length)) {
            return Out::fail("NMC: bad record of type " + std::to_string(tag) + " at " + std::to_string(at));
        }
        at += length;
        switch (tag) {
            case kTagVersion:
                level.version = view.i32(data);
                if (level.version != kVersion) {
                    return Out::fail("NMC: version " + std::to_string(level.version) + " is not supported");
                }
                break;
            case kTagBackground:
                level.background = view.text(data, 8);
                break;
            case kTagLights:
                level.lights = read_lights(view, data);
                break;
            case kTagBackgroundColour:
                level.background_colour = read_vector(view, data);
                break;
            case kTagVisibleGroups:
                for (std::size_t i = 0; i < level.visible_groups.size(); ++i) {
                    level.visible_groups[i] = view.i16(data + static_cast<std::int64_t>(i * 2));
                }
                break;
            case kTagHorizonY:
                level.horizon.y = view.i32(data);
                break;
            case kTagHorizonColour:
                level.horizon.colour = read_colour(view, data);
                break;
            case kTagHorizonTranslucent:
                level.horizon.translucent = view.i32(data) != 0;
                break;
            case kTagHorizonBlend:
                level.horizon.blend = read_blend(view, data);
                break;
            case kTagHorizonScroll:
                level.horizon.scroll_shift = view.i32(data) & 31;
                break;
            case kTagHorizonEnabled:
                level.horizon.enabled = view.i32(data) != 0;
                break;
            case kTagUnderwaterColour:
                level.underwater.colour = read_colour(view, data);
                break;
            case kTagUnderwaterBlend:
                level.underwater.blend = read_blend(view, data);
                break;
            case kTagUnused20:
                level.unused_environment[0] = view.i32(data);
                break;
            case kTagUnused21:
                level.unused_environment[1] = view.i32(data);
                break;
            case kTagDrawDistance:
                if (view.i32(data) != 0) {
                    level.draw_distance = view.i32(data);
                }
                break;
            case kTagPlacements: {
                const std::int32_t count = view.i32(data);
                if (count < 0 || count > kMaxPlacements) {
                    return Out::fail("NMC: " + std::to_string(count) + " placements");
                }
                for (std::int64_t i = 0; i < kWaypoints; ++i) {
                    const std::int64_t waypoint = data + kWaypointsAt + i * 16;
                    level.waypoints.push_back({read_vector(view, waypoint), view.i32(waypoint + 12)});
                }
                for (std::size_t i = 0; i < level.values.size(); ++i) {
                    level.values[i] = view.i16(data + kValuesAt + static_cast<std::int64_t>(i * 2));
                }
                for (std::int64_t i = 0; i < 3; ++i) {
                    level.starts[static_cast<std::size_t>(i)] = {read_vector(view, data + kStartsAt + i * 16),
                                                                 view.i32(data + kStartYawsAt + i * 4)};
                }
                std::int64_t placement_at = data + kPlacementHeaderBytes;
                for (std::int32_t i = 0; i < count; ++i) {
                    Placement placement;
                    placement_at += read_placement(view, placement_at, placement);
                    level.placements.push_back(std::move(placement));
                }
                if (placement_at != data - 8 + length) {
                    return Out::fail("NMC: the placements do not fill their record");
                }
                break;
            }
            default:
                return Out::fail("NMC: unknown record type " + std::to_string(tag));
        }
        if (view.overrun()) {
            break;
        }
    }
    if (view.overrun()) {
        return Out::fail("NMC: truncated");
    }
    return Out::ok(std::move(level));
}

}  // namespace blasto::fmt
