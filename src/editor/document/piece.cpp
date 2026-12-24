#include "editor/document/piece.h"

#include <algorithm>
#include <map>

namespace blasto::editor {
namespace {

constexpr std::size_t kFirstPathParameter = 7;  // eight waypoint numbers, a byte each
constexpr std::size_t kNameLength = 8;

}  // namespace

std::string free_object_name(const Document& document, std::string_view like) {
    const auto taken = [&](const std::string& name) {
        bool found = false;
        document.objects().each([&](Id, const Object& o) { found = found || o.name == name; });
        document.placements().each([&](Id, const Placement& p) { found = found || p.object == name; });
        return found;
    };
    std::string stem(like.substr(0, kNameLength));
    if (stem.empty()) stem = "OBJECT";
    if (!taken(stem)) return stem;
    while (stem.size() > 1 && stem.back() >= '0' && stem.back() <= '9') stem.pop_back();
    for (int n = 2;; ++n) {
        const std::string number = std::to_string(n);
        std::string name = stem.substr(0, kNameLength - number.size()) + number;
        if (!taken(name)) return name;
    }
}

Id free_waypoint(const Document& document) {
    for (Id id = 1; id < document.waypoints().size(); ++id)  // 0 is no waypoint in a path
        if (!document.waypoints()[id].used()) return id;
    return kNone;
}

Id texture_in(Document& document, const TextureEntry& entry) {
    if (const Id id = document.texture_by_name(entry.name); id != kNone) return id;
    return document.add(entry);
}

int effect_in(Document& document, std::string_view name) {
    if (name.empty()) return 0;
    const auto& names = document.environment().effect_names;
    if (const auto it = std::find(names.begin(), names.end(), name); it != names.end())
        return static_cast<int>(it - names.begin()) + 1;
    constexpr std::size_t kMost = 64;
    for (std::size_t i = 0; i < kMost; ++i) {
        if (i < names.size() && !names[i].empty()) continue;
        auto& changed = document.change_environment().effect_names;
        if (changed.size() < kMost) changed.resize(kMost);
        changed[i] = name;
        return static_cast<int>(i) + 1;
    }
    return 0;
}

Piece take_piece(const Document& document, const Selection& selection) {
    Piece piece;
    piece.level = document.name();
    std::map<Id, Id> objects, textures;
    std::set<Id> waypoints, marks;
    const auto add_object = [&](Id id) {
        if (objects.contains(id)) return;
        objects.emplace(id, static_cast<Id>(piece.objects.size()));
        Object o = document.objects()[id];
        o.source = -1;
        const std::int32_t first = o.first_mark;
        o.first_mark = static_cast<std::int32_t>(piece.marks.size());
        for (std::int32_t n = 0; n < o.mark_count; ++n)
            piece.marks.push_back(document.marks().has(first + n) ? document.marks()[first + n] : Mark{o.position});
        piece.objects.push_back(std::move(o));
        if (const Id placement = document.placement_of_object(id); placement != kNone)
            piece.placements.push_back(document.placements()[placement]);
    };
    for (const Ref ref : selection.things) {
        if (!document.has(ref)) continue;
        switch (ref.kind) {
            case Kind::Object:
                add_object(ref.id);
                break;
            case Kind::Placement: {
                const Placement& p = document.placements()[ref.id];
                if (const Id object = document.object_of_placement(p); object != kNone)
                    add_object(object);
                else
                    piece.placements.push_back(p);
                break;
            }
            case Kind::Waypoint:
                waypoints.insert(ref.id);
                break;
            case Kind::Mark:
                marks.insert(ref.id);
                break;
            case Kind::Link:
                piece.links.push_back(document.links()[ref.id]);
                break;
            default:
                break;
        }
    }
    for (const Id id : marks) piece.marks.push_back(document.marks()[id]);
    const auto add_waypoint = [&](Id id) {
        piece.waypoints.push_back(document.waypoints()[id]);
        piece.waypoint_numbers.push_back(id);
    };
    for (const Id id : waypoints) add_waypoint(id);
    piece.chosen_waypoints = piece.waypoints.size();
    for (const Placement& p : piece.placements)
        for (std::size_t n = kFirstPathParameter; n < kFirstPathParameter + 2; ++n)
            for (int i = 0; p.has(n) && i < 4; ++i) {
                const auto id = static_cast<Id>(static_cast<std::uint32_t>(p.get(n)) >> (i * 8) & 0xFF);
                if (id != 0 && document.waypoints()[id].used() && waypoints.insert(id).second) add_waypoint(id);
            }
    document.polygons().each([&](Id id, const Polygon& p) {
        const auto object = p.object == kNone ? objects.end() : objects.find(p.object);
        if (object == objects.end() && !selection.polygons.contains(id)) return;
        Polygon copy = p;
        copy.source = -1;
        if (object != objects.end()) {
            copy.object = object->second;
        } else if (p.object != kNone) {  // a part of an object becomes a part of the level
            const Vec3i origin = document.origin_of(p);
            for (Vec3i& v : copy.at) v = v + origin;
            copy.object = kNone;
        }
        if (p.texture != kNone) {
            const auto [it, fresh] = textures.emplace(p.texture, static_cast<Id>(piece.textures.size()));
            if (fresh) piece.textures.push_back(document.textures()[p.texture]);
            copy.texture = it->second;
        }
        piece.polygons.push_back(std::move(copy));
    });
    piece.effect_names = document.environment().effect_names;

    Bounds b = bounds_of(document, selection);
    if (b.valid()) piece.pivot = rounded({(b.low.x + b.high.x) / 2, b.high.y, (b.low.z + b.high.z) / 2});
    return piece;
}

Selection put_piece(Document& document, const Piece& piece, const Vec3i& at) {
    Selection made;
    const Vec3i by = at - piece.pivot;
    std::map<std::int32_t, Id> waypoints;
    const std::size_t count = piece.level == document.name() ? piece.chosen_waypoints : piece.waypoints.size();
    for (std::size_t i = 0; i < count; ++i) {
        const Id id = free_waypoint(document);
        if (id == kNone) break;
        Waypoint w = piece.waypoints[i];
        w.position = w.position + by;
        document.change<Waypoint>(id) = w;
        waypoints.emplace(piece.waypoint_numbers[i], id);
        if (i < piece.chosen_waypoints) made.things.insert({Kind::Waypoint, id});
    }
    std::vector<Id> marks;
    for (Mark m : piece.marks) {
        m.position = m.position + by;
        marks.push_back(document.add(m));
    }
    std::vector<Id> objects;
    std::map<std::string, std::string> renamed;
    std::size_t path_marks = 0;
    for (Object o : piece.objects) {
        const std::string old = o.name;
        o.name = free_object_name(document, o.name);
        renamed.emplace(old, o.name);
        o.position = o.position + by;
        if (o.mark_count > 0) {
            path_marks = std::max(path_marks, static_cast<std::size_t>(o.first_mark + o.mark_count));
            o.first_mark = marks[static_cast<std::size_t>(o.first_mark)];
        }
        objects.push_back(document.add(std::move(o)));
        made.things.insert({Kind::Object, objects.back()});
    }
    for (std::size_t i = path_marks; i < marks.size(); ++i) made.things.insert({Kind::Mark, marks[i]});
    for (Link l : piece.links) {
        l.position = l.position + by;
        made.things.insert({Kind::Link, document.add(l)});
    }
    for (Placement p : piece.placements) {
        p.move_to(p.position() + by);
        for (std::size_t n = kFirstPathParameter; n < kFirstPathParameter + 2; ++n) {
            if (!p.has(n)) continue;
            auto word = static_cast<std::uint32_t>(p.get(n));
            for (int i = 0; i < 4; ++i) {
                const auto it = waypoints.find(static_cast<std::int32_t>(word >> (i * 8) & 0xFF));
                if (it != waypoints.end() && it->first != 0)
                    word = (word & ~(0xFFu << (i * 8))) | static_cast<std::uint32_t>(it->second) << (i * 8);
            }
            p.set(n, static_cast<std::int32_t>(word));
        }
        const auto name = renamed.find(p.object);
        if (name != renamed.end()) p.object = name->second;
        const Id id = document.add(std::move(p));
        if (name == renamed.end()) made.things.insert({Kind::Placement, id});
    }
    std::vector<Id> textures;
    for (const TextureEntry& t : piece.textures) textures.push_back(texture_in(document, t));
    for (Polygon p : piece.polygons) {
        if (p.texture != kNone) p.texture = textures[static_cast<std::size_t>(p.texture)];
        if (const int effect = p.effect(); effect > 0 && static_cast<std::size_t>(effect) <= piece.effect_names.size())
            p.set_effect(effect_in(document, piece.effect_names[static_cast<std::size_t>(effect) - 1]));
        const bool of_level = p.object == kNone;
        if (of_level)
            for (Vec3i& v : p.at) v = v + by;
        else
            p.object = objects[static_cast<std::size_t>(p.object)];
        const Id id = document.add(std::move(p));
        if (of_level) made.polygons.insert(id);
    }
    return made;
}

}  // namespace blasto::editor
