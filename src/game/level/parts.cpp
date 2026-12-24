#include "game/level/parts.h"

#include "game/effects/effects.h"
#include "game/level/level_system.h"
#include "game/script/script_system.h"

#include <algorithm>

namespace blasto {

void PartPolygon::sync(StateIo& io) {
    io.sync(cell);
    io.sync(polygon);
    io.sync(part);
    io.sync(type);
    io.sync(changed);
    io.sync(flags);
    io.sync(origin);
    io.sync(vertices);
    io.sync(rest_vertices);
    io.sync(colors);
    io.sync(uv);
    io.sync(rest_uv);
}

TaggedObject* Parts::find(s32 tag, s32 id, EntityRef actor, EntityRef level) const {
    TaggedObject* object = world_.tagged_object(world_.first_tagged_object());
    for (; object != nullptr; object = world_.tagged_object(object->next)) {
        if (object->id == id && object->tag == tag && object->actor == actor && (!level || object->level == level)) {
            return object;
        }
    }
    return nullptr;
}

TaggedObject& Parts::create(LevelInstance* level, Actor* actor, s32 tag, s32 id, std::string_view name,
                            const Vec3i& pos, s32 cell) {
    TaggedObject& object = world_.create_tagged_object(level, actor, tag, id);
    object.pos = pos;
    object.cell = cell;
    polygons_[object.self.id];
    if (level != nullptr) {
        const LevelData* data = levels(world_).data(level->self);
        if (data != nullptr && data->of_mod) world_.scripts().mutable_library().provide_script(Name8(name), "TAGGED");
    }
    world_.scripts().start(object.self, Name8(name), "TAGGED");
    return object;
}

void Parts::add_polygon(TaggedObject& object, const fmt::StaticPolygon& source, s32 cell, const Vec3i& origin) {
    PartPolygon polygon;
    polygon.cell = cell;
    polygon.polygon = static_cast<s32>(source.index);
    polygon.part = source.part;
    polygon.type = source.visible ? static_cast<u8>(source.type) : 20;
    polygon.flags = source.flags;
    polygon.origin = origin;
    polygon.vertices = polygon.rest_vertices = source.vertices;
    for (std::size_t i = 0; i < 3; ++i) {
        polygon.colors[i] = {source.colours[i].r, source.colours[i].g, source.colours[i].b};
        polygon.uv[i] = polygon.rest_uv[i] = {source.uv[i].u, source.uv[i].v};
    }
    polygons_[object.self.id].push_back(polygon);
    ++object.polygon_count;
}

// [part of 800811A8]
void Parts::destroy(TaggedObject& object) {
    if (Effects* effects = world_.find_system<Effects>()) {
        effects->destroy_billboards(object.billboards);
        effects->destroy_billboards(object.billboards_2);
    }
    polygons_.erase(object.self.id);
    world_.free_tagged_object(object);
}

void Parts::remove_cell(EntityRef level, s32 cell) {
    TaggedObject* object = world_.tagged_object(world_.first_tagged_object());
    while (object != nullptr) {
        TaggedObject* next = world_.tagged_object(object->next);
        if (object->level == level && !object->actor) {
            auto& list = polygons_[object->self.id];
            object->polygon_count -=
                static_cast<s32>(std::erase_if(list, [&](const PartPolygon& p) { return p.cell == cell; }));
            // It lives on while it has polygons in other cells, or the cell that made it.
            if (object->cell == cell) object->cell = -1;
            if (list.empty() && object->cell == -1) destroy(*object);
        }
        object = next;
    }
}

const std::vector<PartPolygon>* Parts::find_polygons(EntityRef object) const {
    const auto it = polygons_.find(object.id);
    return it == polygons_.end() ? nullptr : &it->second;
}

const PartPolygon* Parts::find_polygon(EntityRef object, s32 cell, s32 polygon) const {
    if (const auto* list = find_polygons(object)) {
        for (const PartPolygon& entry : *list) {
            if (entry.cell == cell && entry.polygon == polygon) return &entry;
        }
    }
    return nullptr;
}

void Parts::sync(StateIo& io) {
    u32 count = static_cast<u32>(polygons_.size());
    io.sync(count);
    if (io.is_loading()) {
        polygons_.clear();
        for (u32 i = 0; i < count && io.ok(); ++i) {
            s32 id = 0;
            io.sync(id);
            io.sync(polygons_[id]);
        }
        return;
    }
    for (auto& [id, list] : polygons_) {
        s32 key = id;
        io.sync(key);
        io.sync(list);
    }
}

}  // namespace blasto
