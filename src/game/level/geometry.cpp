#include "game/level/geometry.h"

#include "engine/log/sh_log.h"
#include "formats/blasto/level_files.h"
#include "formats/open/level.h"
#include "formats/open/placement.h"
#include "game/data_files.h"
#include "game/math/fixed.h"
#include "game/world.h"

namespace blasto {
CollisionTriangle prepare_triangle(const fmt::StaticPolygon& polygon) {
    CollisionTriangle out;
    out.normal = polygon.collision_normal();
    out.plane = polygon.loaded_plane_word();
    out.vertices = polygon.vertices;
    out.flags = polygon.flags;
    out.id = polygon.instance;
    out.part = polygon.part;
    const auto& v = polygon.vertices;
    const int flat_axes = (v[0].x == v[1].x && v[0].x == v[2].x) + (v[0].y == v[1].y && v[0].y == v[2].y) +
                          (v[0].z == v[1].z && v[0].z == v[2].z);
    if (flat_axes >= 2 || v[0] == v[1] || v[1] == v[2] || v[0] == v[2]) {
        out.flags |= fmt::polygon_flags::kNoCollision;
    }
    return out;
}

TriangleLists make_triangle_lists(const std::vector<fmt::StaticPolygon>& polygons) {
    TriangleLists out;
    out.triangles.reserve(polygons.size());
    std::array<s32, 4> counts{};
    for (const fmt::StaticPolygon& polygon : polygons) {
        out.triangles.push_back(prepare_triangle(polygon));
        if (polygon.type == fmt::PolygonType::Water) continue;
        const std::size_t list = (polygon.type == fmt::PolygonType::Gouraud ? 0u : 2u) + (polygon.visible ? 0u : 1u);
        ++counts[list];
    }
    for (std::size_t i = 0; i < counts.size(); ++i) out.starts[i + 1] = out.starts[i] + counts[i];
    return out;
}

std::string_view level_name(s32 level_id) {
    return level_id >= 0 && level_id < static_cast<s32>(fmt::kLevelNames.size())
               ? fmt::kLevelNames[static_cast<std::size_t>(level_id)]
               : std::string_view{};
}

s32 level_id_from_name(std::string_view name) {
    if (name.empty()) return -1;
    for (std::size_t i = 0; i < fmt::kLevelNames.size(); ++i) {
        if (fmt::kLevelNames[i] == name) return static_cast<s32>(i);
    }
    return -1;
}

std::shared_ptr<const LevelGeometry> GeometryCache::level(s32 level_id) {
    const auto [it, fresh] = levels_.try_emplace(level_id);
    if (!fresh) return it->second;
    const std::string name(table_.name(level_id));
    const std::string path = "convert/levels/" + name + ".glb";
    const auto file =
        name.empty() ? std::nullopt : read_data_file(data_, path, "convert/raw/LEVEL1/BLF/" + name + ".BLF");
    if (!file) {
        error_ = path + ": not found";
        return nullptr;
    }
    open::Report report;
    auto parsed = file->raw
                      ? fmt::parse_blf(bytes_of(file->bytes))
                      : open::read_level(bytes_of(file->bytes), {pictures_in(data_, "LEVEL1/BLF/" + name), &report});
    log_notes(file->path, report);
    if (!parsed) {
        error_ = file->path + ": " + parsed.error();
        SH_LOG_ERROR(MAP, "%s", error_.c_str());
        return nullptr;
    }
    auto geometry = std::make_shared<LevelGeometry>();
    geometry->name = name;
    geometry->file = std::move(parsed.value());
    // The game replaces the distance of the file by one it computes from the size.  // [part of 8006788C]
    for (fmt::LevelObject& object : geometry->file.objects) {
        const Vec3i& size = object.model.box_size;
        const s32 sum =
            wrap_add(wrap_add(wrap_mul(size.x, size.x), wrap_mul(size.y, size.y)), wrap_mul(size.z, size.z));
        object.activation_distance = csqrt(sum) >> 6;
    }
    geometry->cells.reserve(geometry->file.cells.size());
    for (const fmt::LevelCell& cell : geometry->file.cells)
        geometry->cells.push_back(make_triangle_lists(cell.polygons));
    return it->second = std::move(geometry);
}

std::shared_ptr<const fmt::LevelPlacement> GeometryCache::placement(s32 level_id) {
    const auto [it, fresh] = placements_.try_emplace(level_id);
    if (!fresh) return it->second;
    const std::string name(table_.name(level_id));
    const auto file = name.empty() ? std::nullopt
                                   : read_data_file(data_, "convert/levels/" + name + ".json",
                                                    "convert/raw/LEVEL1/NMC/" + name + ".NMC");
    if (!file) return nullptr;
    auto parsed = file->raw ? fmt::parse_nmc(bytes_of(file->bytes)) : open::read_placement(file->bytes);
    if (!parsed) {
        error_ = file->path + ": " + parsed.error();
        SH_LOG_ERROR(MAP, "%s", error_.c_str());
        return nullptr;
    }
    return it->second = std::make_shared<const fmt::LevelPlacement>(std::move(parsed.value()));
}

bool GeometryCache::of_mod(s32 level_id) const {
    const std::string name(table_.name(level_id));
    for (const std::string& path : {"convert/levels/" + name + ".glb", "convert/levels/" + name + ".json",
                                    "convert/raw/LEVEL1/BLF/" + name + ".BLF",
                                    "convert/raw/LEVEL1/NMC/" + name + ".NMC"}) {
        if (is_from_mod(data_, path)) return true;
    }
    return false;
}

const TriangleLists& GeometryCache::rigid(const fmt::StaticModel& model) {
    const auto it = rigid_.find(&model);
    return it != rigid_.end() ? it->second : rigid_.emplace(&model, make_triangle_lists(model.polygons)).first->second;
}

}  // namespace blasto
