#pragma once

#include "formats/blasto/static_polygon.h"
#include "game/state_io.h"
#include "game/world.h"

#include <array>
#include <map>
#include <vector>

// Tagged objects: polygons of a level or of a rigid model that belong to a script (lights, water jets, conveyors,
// switches). The polygons of an object are grouped in parts by a number the script knows.
namespace blasto {

// How a polygon of a tagged object looks now. The view draws it instead of the polygon of the file.
struct PartPolygon {
    s32 cell = -1;    // of the level: x | z << 16; -1 = the polygon belongs to the model of TaggedObject::actor
    s32 polygon = 0;  // number in the cell or the model (StaticPolygon::index)
    u8 part = 0;
    u8 type = 0;     // 1 coloured, 3 textured, 17 water, 20 invisible
    u8 changed = 0;  // 1 = something below differs from the file
    u16 flags = 0;   // fmt::polygon_flags
    Vec3i origin{};  // add it to the vertices to get world coordinates (cells only)
    std::array<Vec3s, 3> vertices{};
    std::array<Vec3s, 3> rest_vertices{};
    std::array<std::array<u8, 3>, 3> colors{};
    std::array<std::array<u8, 2>, 3> uv{};  // texels
    std::array<std::array<u8, 2>, 3> rest_uv{};

    void sync(StateIo& io);
};

class LevelSystem;

class Parts {
public:
    explicit Parts(World& world) : world_(world) {}

    // The object with this tag and copy number that belongs to the actor (null = to a level). level null = any.
    TaggedObject* find(s32 tag, s32 id, EntityRef actor, EntityRef level) const;  // [80080D58]
    // Finds or creates it, starts its script (the tag's name, kind TAGGED).  // [80080DD0]
    TaggedObject& create(LevelInstance* level, Actor* actor, s32 tag, s32 id, std::string_view name, const Vec3i& pos,
                         s32 cell);
    void add_polygon(TaggedObject& object, const fmt::StaticPolygon& polygon, s32 cell,
                     const Vec3i& origin);  // [80081358]
    void destroy(TaggedObject& object);     // [800811A8]
    // Takes the polygons of a cell out of all objects.
    void remove_cell(EntityRef level, s32 cell);

    // In the order they were added; the original's lists run the other way, newest first.
    std::vector<PartPolygon>& polygons(EntityRef object) { return polygons_[object.id]; }
    const std::vector<PartPolygon>* find_polygons(EntityRef object) const;
    // The polygons of a cell or a model that scripts have changed: calls f(object, polygon).
    template <class F>
    void each(F&& f) const {
        for (const auto& [id, list] : polygons_) {
            for (const PartPolygon& polygon : list) f(EntityRef(id), polygon);
        }
    }
    const PartPolygon* find_polygon(EntityRef object, s32 cell, s32 polygon) const;

    void forget(EntityRef object) { polygons_.erase(object.id); }
    void sync(StateIo& io);

private:
    World& world_;
    std::map<s32, std::vector<PartPolygon>> polygons_;  // by TaggedObject::self
};

}  // namespace blasto
