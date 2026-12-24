#include "editor/document/document.h"

#include "editor/document/file_polygons.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <type_traits>

namespace blasto::editor {
namespace {

constexpr std::size_t kMostSteps = 1000;
constexpr std::size_t kMostBytes = 512u << 20;

// Same corners whichever is the first: a copy in another cell stands for the same triangle.
struct ShapeKey {
    std::array<Vec3i, 3> at;
    std::uint16_t flags;
    bool operator<(const ShapeKey& o) const {
        const VecLess less;
        for (std::size_t i = 0; i < 3; ++i) {
            if (less(at[i], o.at[i])) return true;
            if (less(o.at[i], at[i])) return false;
        }
        return flags < o.flags;
    }
};
ShapeKey key_of(const Polygon& p) {
    ShapeKey k{p.at, p.flags};
    std::sort(k.at.begin(), k.at.end(), VecLess{});
    return k;
}

}  // namespace

void Polygon::set_effect(int effect) {
    const int low = flags & ((1 << fmt::polygon_flags::kEffectShift) - 1);
    flags = static_cast<std::uint16_t>(low | std::clamp(effect, 0, 64) << fmt::polygon_flags::kEffectShift);
}

void Polygon::set_surface(int surface) {
    flags = static_cast<std::uint16_t>((flags & ~fmt::polygon_flags::kSurfaceMask) |
                                       (surface & fmt::polygon_flags::kSurfaceMask));
}

template <class T>
constexpr Kind Document::kind_of() {
    if constexpr (std::is_same_v<T, Placement>) return Kind::Placement;
    if constexpr (std::is_same_v<T, Object>) return Kind::Object;
    if constexpr (std::is_same_v<T, Start>) return Kind::Start;
    if constexpr (std::is_same_v<T, Waypoint>) return Kind::Waypoint;
    if constexpr (std::is_same_v<T, Mark>) return Kind::Mark;
    if constexpr (std::is_same_v<T, Link>) return Kind::Link;
    if constexpr (std::is_same_v<T, Polygon>) return Kind::Polygon;
    if constexpr (std::is_same_v<T, TextureEntry>) return Kind::Texture;
}

template <class F>
void Document::each_table(F&& f) {
    const auto one = [&]<class T>(Table<T>& table) { f(table, kind_of<T>()); };
    std::apply([&](auto&... tables) { (one(tables), ...); }, tables_);
}

Document::Document(std::string name, std::shared_ptr<const fmt::Level> level, const fmt::LevelPlacement& placement)
    : name_(std::move(name)), source_(std::move(level)) {
    const fmt::Level& file = *source_;
    auto& textures = std::get<Table<TextureEntry>>(tables_);
    for (std::size_t i = 0; i < file.texture_names.size(); ++i) {
        TextureEntry entry{file.texture_names[i], nullptr};
        if (i < file.textures.size() && file.textures[i].width != 0)
            entry.picture = std::shared_ptr<const fmt::Texture>(source_, &file.textures[i]);
        textures.put(static_cast<Id>(i), std::move(entry));
    }
    auto& polygons = std::get<Table<Polygon>>(tables_);
    const auto read = [&](std::int32_t cell, std::int32_t number, const fmt::StaticPolygon& from, const Vec3i& origin,
                          Id object) {
        Polygon p = polygon_from_file(from, origin);
        p.object = object;
        p.source = static_cast<std::int32_t>(source_values_.size());
        source_polygons_.push_back({cell, number, polygons.size(), false});
        source_values_.push_back(p);
        polygons.put(polygons.size(), std::move(p));
    };
    // A polygon is drawn in one cell; every other cell it reaches has an invisible copy for the collision.
    struct Known {
        Id polygon;
        std::int32_t cell;
    };
    std::map<ShapeKey, Known> known;
    for (std::size_t c = 0; c < file.cells.size(); ++c) {
        const fmt::LevelCell& cell = file.cells[c];
        for (std::size_t i = 0; i < cell.polygons.size(); ++i) {
            if (!cell.polygons[i].visible) continue;
            read(static_cast<std::int32_t>(c), static_cast<std::int32_t>(i), cell.polygons[i],
                 {cell.origin_x, 0, cell.origin_z}, kNone);
            known.emplace(key_of(source_values_.back()), Known{polygons.size() - 1, static_cast<std::int32_t>(c)});
        }
    }
    for (std::size_t c = 0; c < file.cells.size(); ++c) {
        const fmt::LevelCell& cell = file.cells[c];
        for (std::size_t i = 0; i < cell.polygons.size(); ++i) {
            if (cell.polygons[i].visible) continue;
            const Vec3i origin{cell.origin_x, 0, cell.origin_z};
            const ShapeKey key = key_of(polygon_from_file(cell.polygons[i], origin));
            const auto it = known.find(key);
            // Two alike in one cell are two.
            if (it != known.end() && it->second.cell != static_cast<std::int32_t>(c)) {
                source_polygons_.push_back(
                    {static_cast<std::int32_t>(c), static_cast<std::int32_t>(i), it->second.polygon, true});
                continue;
            }
            read(static_cast<std::int32_t>(c), static_cast<std::int32_t>(i), cell.polygons[i], origin, kNone);
            known.emplace(key, Known{polygons.size() - 1, static_cast<std::int32_t>(c)});
        }
    }
    std::sort(source_polygons_.begin(), source_polygons_.end(), [](const SourcePolygon& a, const SourcePolygon& b) {
        return a.cell != b.cell ? a.cell < b.cell : a.number < b.number;
    });
    auto& objects = std::get<Table<Object>>(tables_);
    for (std::size_t n = 0; n < file.objects.size(); ++n) {
        const fmt::LevelObject& from = file.objects[n];
        Object o;
        o.name = from.name;
        o.script = from.script;
        o.activation_distance = from.activation_distance;
        o.first_mark = from.first_mark;
        o.mark_count = from.mark_count;
        o.position = from.position;
        o.effect_names = from.model.effect_names;
        o.source = static_cast<std::int32_t>(n);
        const Id id = objects.size();
        objects.put(id, std::move(o));
        for (std::size_t i = 0; i < from.model.polygons.size(); ++i)
            read(-1 - static_cast<std::int32_t>(n), static_cast<std::int32_t>(i), from.model.polygons[i], {}, id);
    }
    for (const Vec3i& mark : file.marks) std::get<Table<Mark>>(tables_).put(marks().size(), Mark{mark});
    for (const fmt::LinkPoint& link : file.links)
        std::get<Table<Link>>(tables_).put(links().size(), Link{link.position, link.id});

    for (const fmt::Placement& from : placement.placements)
        std::get<Table<Placement>>(tables_).put(placements().size(),
                                                Placement{from.object, from.script, from.present, from.parameters});
    for (std::size_t i = 0; i < 256; ++i) {
        const fmt::Waypoint from = i < placement.waypoints.size() ? placement.waypoints[i] : fmt::Waypoint{};
        std::get<Table<Waypoint>>(tables_).put(static_cast<Id>(i), Waypoint{from.position, from.yaw});
    }
    for (std::size_t i = 0; i < placement.starts.size(); ++i)
        std::get<Table<Start>>(tables_).put(static_cast<Id>(i),
                                            Start{placement.starts[i].position, placement.starts[i].yaw});
    environment_ = {placement.background,
                    placement.background_colour,
                    placement.draw_distance,
                    placement.lights,
                    placement.horizon,
                    placement.underwater,
                    placement.unused_environment,
                    placement.visible_groups,
                    placement.values,
                    placement.version,
                    file.effect_names,
                    {},
                    {}};
    environment_.effect_names.resize(64);
}

bool Document::has(Ref ref) const {
    switch (ref.kind) {
        case Kind::Placement:
            return placements().has(ref.id);
        case Kind::Object:
            return objects().has(ref.id);
        case Kind::Start:
            return starts().has(ref.id);
        case Kind::Waypoint:
            return waypoints().has(ref.id) && waypoints()[ref.id].used();
        case Kind::Mark:
            return marks().has(ref.id);
        case Kind::Link:
            return links().has(ref.id);
        case Kind::Polygon:
            return polygons().has(ref.id);
        case Kind::Texture:
            return textures().has(ref.id);
    }
    return false;
}

Vec3i Document::position(Ref ref) const {
    if (!has(ref)) return {};
    switch (ref.kind) {
        case Kind::Placement: {
            const Id object = object_of_placement(placements()[ref.id]);
            return object == kNone ? placements()[ref.id].position() : objects()[object].position;
        }
        case Kind::Object:
            return objects()[ref.id].position;
        case Kind::Start:
            return starts()[ref.id].position;
        case Kind::Waypoint:
            return waypoints()[ref.id].position;
        case Kind::Mark:
            return marks()[ref.id].position;
        case Kind::Link:
            return links()[ref.id].position;
        case Kind::Polygon: {
            const Polygon& p = polygons()[ref.id];
            const auto middle = [](std::int64_t a, std::int64_t b, std::int64_t c) {
                return static_cast<std::int32_t>((a + b + c) / 3);
            };
            return origin_of(p) + Vec3i{middle(p.at[0].x, p.at[1].x, p.at[2].x),
                                        middle(p.at[0].y, p.at[1].y, p.at[2].y),
                                        middle(p.at[0].z, p.at[1].z, p.at[2].z)};
        }
        case Kind::Texture:
            break;
    }
    return {};
}

Id Document::placement_of_object(Id object) const {
    const Object* o = objects().find(object);
    if (o == nullptr) return kNone;
    for (Id id = placements().size(); id-- > 0;)
        if (placements().has(id) && placements()[id].object == o->name) return id;
    return kNone;
}

Id Document::object_of_placement(const Placement& placement) const {
    for (Id id = 0; id < objects().size(); ++id)
        if (objects().has(id) && objects()[id].name == placement.object) return id;
    return kNone;
}

Id Document::texture_by_name(std::string_view name) const {
    for (Id id = 0; id < textures().size(); ++id)
        if (textures().has(id) && textures()[id].name == name) return id;
    return kNone;
}

// ---- changing -------------------------------------------------------------------------------------------------------

template <class T>
void Document::remember(Id id) {
    if (!open_) begin("?", 0);  // a change outside of an Edit: still a step that can be taken back
    auto& places = open_places_[static_cast<std::size_t>(kind_of<T>())];
    auto& records = std::get<std::vector<Record<T>>>(open_->records);
    if (!places.emplace(id, records.size()).second) return;
    const T* now = std::get<Table<T>>(tables_).find(id);
    records.push_back({id, now != nullptr ? std::optional<T>(*now) : std::nullopt, std::nullopt});
}
template void Document::remember<Placement>(Id);
template void Document::remember<Object>(Id);
template void Document::remember<Start>(Id);
template void Document::remember<Waypoint>(Id);
template void Document::remember<Mark>(Id);
template void Document::remember<Link>(Id);
template void Document::remember<Polygon>(Id);
template void Document::remember<TextureEntry>(Id);

Environment& Document::change_environment() {
    if (!open_) begin("?", 0);
    if (!open_->environment_before) open_->environment_before = environment_;
    return environment_;
}

void Document::begin(std::string label, int gesture) {
    for (auto& places : open_places_) places.clear();
    if (gesture != 0 && !undo_.empty() && undo_.back().gesture == gesture && redo_.empty()) {
        open_ = std::move(undo_.back());
        undo_.pop_back();
        std::size_t kind = 0;
        const auto index = [&](const auto& records) {
            for (std::size_t i = 0; i < records.size(); ++i) open_places_[kind].emplace(records[i].id, i);
            ++kind;
        };
        std::apply([&](const auto&... records) { (index(records), ...); }, open_->records);
        return;
    }
    open_.emplace();
    open_->label = std::move(label);
    open_->gesture = gesture;
    open_->before = revision_;
}

void Document::finish(bool keep) {
    if (!open_) return;
    Step step = std::move(*open_);
    open_.reset();
    if (!keep) {
        apply(step, false);
        revision_ = step.before;
        return;
    }
    touched_.clear();
    std::vector<Ref> changed;
    bool empty = true;
    each_table([&]<class T>(Table<T>& table, Kind kind) {
        auto& records = std::get<std::vector<Record<T>>>(step.records);
        for (Record<T>& r : records) {
            const T* now = table.find(r.id);
            r.after = now != nullptr ? std::optional<T>(*now) : std::nullopt;
            changed.push_back({kind, r.id});
            if (now != nullptr) touched_.push_back({kind, r.id});
            step.bytes += sizeof(Record<T>);
        }
        std::erase_if(records, [](const Record<T>& r) { return r.before == r.after; });
        empty = empty && records.empty();
    });
    if (step.environment_before) {
        step.environment_after = environment_;
        if (*step.environment_before == environment_)
            step.environment_before.reset(), step.environment_after.reset();
        else
            empty = false;
        changed.push_back({Kind::Texture, kNone});
    }
    if (empty) {
        revision_ = step.before;
    } else {
        redo_.clear();
        step.after = revision_ = ++last_revision_;
        undo_.push_back(std::move(step));
        std::size_t bytes = 0;
        for (const Step& s : undo_) bytes += s.bytes;
        while (undo_.size() > kMostSteps || (bytes > kMostBytes && undo_.size() > 1)) {
            bytes -= undo_.front().bytes;
            undo_.erase(undo_.begin());
        }
    }
    if (on_change)
        for (const Ref& ref : changed) on_change(ref);
}

void Document::apply(const Step& step, bool forward) {
    touched_.clear();
    each_table([&]<class T>(Table<T>& table, Kind kind) {
        const auto& records = std::get<std::vector<Record<T>>>(step.records);
        for (const Record<T>& r : records) {
            table.put(r.id, forward ? r.after : r.before);
            if (table.has(r.id)) touched_.push_back({kind, r.id});
        }
    });
    if (step.environment_before) environment_ = forward ? *step.environment_after : *step.environment_before;
    if (!on_change) return;
    each_table([&]<class T>(Table<T>&, Kind kind) {
        for (const Record<T>& r : std::get<std::vector<Record<T>>>(step.records)) on_change({kind, r.id});
    });
    if (step.environment_before) on_change({Kind::Texture, kNone});
}

std::vector<std::string> Document::undo_labels() const {
    std::vector<std::string> labels;
    for (auto it = undo_.rbegin(); it != undo_.rend(); ++it) labels.push_back(it->label);
    return labels;
}

bool Document::undo() {
    if (open_ || undo_.empty()) return false;
    redo_.push_back(std::move(undo_.back()));
    undo_.pop_back();
    apply(redo_.back(), false);
    redo_.back().gesture = 0;  // a drag that goes on makes a step of its own
    revision_ = redo_.back().before;
    return true;
}

bool Document::redo() {
    if (open_ || redo_.empty()) return false;
    undo_.push_back(std::move(redo_.back()));
    redo_.pop_back();
    apply(undo_.back(), true);
    revision_ = undo_.back().after;
    return true;
}

Document::Edit::Edit(Document& document, std::string label, int gesture)
    : document_(document), outer_(document.depth_++ == 0) {
    if (!outer_) return;
    if (document_.open_) document_.finish(true);
    document_.begin(std::move(label), gesture);
}

Document::Edit::~Edit() {
    --document_.depth_;
    if (outer_) document_.finish(true);
}

void Document::Edit::cancel() { document_.finish(false); }

// ---- the file -------------------------------------------------------------------------------------------------------

fmt::LevelPlacement Document::to_placement() const {
    fmt::LevelPlacement out;
    const Environment& e = environment_;
    out.version = e.version;
    out.background = e.background;
    out.background_colour = e.background_colour;
    out.draw_distance = e.draw_distance;
    out.lights = e.lights;
    out.horizon = e.horizon;
    out.underwater = e.underwater;
    out.unused_environment = e.unused_environment;
    out.visible_groups = e.visible_groups;
    out.values = e.values;
    waypoints().each([&](Id, const Waypoint& w) { out.waypoints.push_back({w.position, w.yaw}); });
    starts().each([&](Id id, const Start& s) { out.starts[static_cast<std::size_t>(id)] = {s.position, s.yaw}; });
    placements().each([&](Id, const Placement& p) {
        fmt::Placement to;
        to.object = p.object;
        to.script = p.script;
        to.present = p.present;
        to.parameters = p.parameters;
        out.placements.push_back(std::move(to));
    });
    return out;
}

fmt::Level Document::to_level() const {
    const fmt::Level& file = *source_;
    fmt::Level out;
    out.columns = file.columns;
    out.rows = file.rows;
    out.origin = file.origin;
    out.cell_width = file.cell_width;
    out.cell_height = file.cell_height;
    out.cell_depth = file.cell_depth;
    out.effect_names = environment_.effect_names;
    // Scripts and objects name marks by number: a place in the middle that is empty stays, at 0.
    for (Id id = 0; id < marks().size(); ++id) out.marks.push_back(marks().has(id) ? marks()[id].position : Vec3i{});
    while (!out.marks.empty() && !marks().has(static_cast<Id>(out.marks.size()) - 1)) out.marks.pop_back();
    links().each([&](Id, const Link& l) { out.links.push_back({l.position, l.id}); });
    // Numbers of textures stay: an empty place keeps an empty name.
    for (Id id = 0; id < textures().size(); ++id) {
        const TextureEntry* t = textures().find(id);
        out.texture_names.push_back(t != nullptr ? t->name : std::string());
        out.textures.push_back(t != nullptr && t->picture ? *t->picture : fmt::Texture{});
        out.textures.back().name = out.texture_names.back();
    }
    while (!out.texture_names.empty() && !textures().has(static_cast<Id>(out.texture_names.size()) - 1))
        out.texture_names.pop_back(), out.textures.pop_back();

    const auto untouched = [&](Id id) {
        const Polygon* p = polygons().find(id);
        return p != nullptr && p->source >= 0 && *p == source_values_[static_cast<std::size_t>(p->source)];
    };
    CellBuilder cells(out, [this](Id texture) {
        const TextureEntry* t = textures().find(texture);
        return Texel{t != nullptr ? t->width() : 0, t != nullptr ? t->height() : 0};
    });
    std::vector<Vec3i> reach;  // of what is new, for the size of the grid
    polygons().each([&](Id id, const Polygon& p) {
        if (p.object == kNone && !untouched(id)) reach.insert(reach.end(), p.at.begin(), p.at.end());
    });
    cells.start(file.cells, reach);
    for (std::size_t n = 0; n < source_polygons_.size(); ++n) {
        const SourcePolygon& s = source_polygons_[n];
        if (s.cell < 0) continue;
        if (untouched(s.polygon))
            cells.keep(s.cell,
                       file.cells[static_cast<std::size_t>(s.cell)].polygons[static_cast<std::size_t>(s.number)]);
        else
            cells.changed(s.cell);
    }
    polygons().each([&](Id id, const Polygon& p) {
        if (p.object == kNone && !untouched(id)) cells.add(p);
    });
    cells.finish();

    objects().each([&](Id id, const Object& from) {
        fmt::LevelObject o;
        o.name = from.name;
        o.script = from.script;
        o.activation_distance = from.activation_distance;
        o.first_mark = from.first_mark;
        o.mark_count = from.mark_count;
        o.position = from.position;
        const fmt::LevelObject* base = from.source >= 0 && from.source < static_cast<std::int32_t>(file.objects.size())
                                           ? &file.objects[static_cast<std::size_t>(from.source)]
                                           : nullptr;
        bool same = base != nullptr;
        std::vector<Id> own;
        polygons().each([&](Id p, const Polygon& polygon) {
            if (polygon.object == id) own.push_back(p), same = same && untouched(p);
        });
        if (same && own.size() == base->model.polygons.size()) {
            o.model = base->model;
        } else {
            std::vector<Polygon> list;
            for (const Id p : own) list.push_back(polygons()[p]);
            const auto size = [this](Id texture) {
                const TextureEntry* t = textures().find(texture);
                return Texel{t != nullptr ? t->width() : 0, t != nullptr ? t->height() : 0};
            };
            o.model = model_from_polygons(list, size);
        }
        o.model.effect_names = from.effect_names;
        o.model.position = from.position;
        out.objects.push_back(std::move(o));
    });
    return out;
}

}  // namespace blasto::editor
