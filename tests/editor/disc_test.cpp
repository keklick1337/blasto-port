// Every level of the disc through the editor's document and back.
#include "editor/document/document.h"
#include "editor/document/file_polygons.h"
#include "editor/level_files.h"
#include "framework/sh_test.h"
#include "game/level/level_table.h"
#include "level/disc_world.h"

#include <cmath>
#include <cstdio>

using namespace blasto;
using namespace blasto::editor;

namespace {

struct Loaded {
    std::string name;
    std::shared_ptr<const fmt::Level> level;
    fmt::LevelPlacement placement;
};

std::vector<Loaded> levels() {
    const DataSource data = test::disc_source();
    std::vector<Loaded> out;
    const LevelTable table(data);
    for (const open::LevelEntry& entry : table.levels()) {
        auto read = load_level(data, entry.name);
        if (!read) continue;
        out.push_back({entry.name, read.value().level, std::move(read.value().placement)});
    }
    return out;
}

SH_TEST(levels_nobody_touched_come_back_as_they_were) {
    for (const Loaded& l : levels()) {
        const Document doc(l.name, l.level, l.placement);
        const fmt::Level back = doc.to_level();
        bool same = back.columns == l.level->columns && back.rows == l.level->rows && back.cells == l.level->cells &&
                    back.marks == l.level->marks && back.links == l.level->links &&
                    back.texture_names == l.level->texture_names && back.effect_names == l.level->effect_names &&
                    back.objects.size() == l.level->objects.size();
        for (std::size_t i = 0; same && i < back.objects.size(); ++i)
            same = back.objects[i].model.polygons == l.level->objects[i].model.polygons &&
                   back.objects[i].model.box_size == l.level->objects[i].model.box_size &&
                   back.objects[i].position == l.level->objects[i].position;
        if (!same) std::printf("%s differs\n", l.name.c_str());
        SH_CHECK(same);
        SH_CHECK(doc.to_placement().placements.size() == l.placement.placements.size());
    }
}

// What the editor works out for a new polygon is what the disc has for the same one.
SH_TEST(planes_and_copies_made_anew_are_those_of_the_disc) {
    long polygons = 0, close = 0, planes = 0, own_level_textures = 0, objects = 0;
    long copies_disc = 0, copies_made = 0, cells = 0, sorted = 0;
    const TextureSize size = [](Id) { return Texel{256, 256}; };
    for (const Loaded& l : levels()) {
        Document doc(l.name, l.level, l.placement);
        for (const auto& o : l.level->objects) ++objects, own_level_textures += o.model.uses_level_textures;
        for (const fmt::LevelCell& cell : l.level->cells) {
            ++cells;
            bool in_order = true;
            int list = -1;
            int last = -99999;
            for (const fmt::StaticPolygon& p : cell.polygons) {
                const int now = (p.type == fmt::PolygonType::Gouraud ? 0
                                 : p.type == fmt::PolygonType::Water ? 4
                                                                     : 2) +
                                !p.visible;
                if (now != list) list = now, last = -99999;
                in_order = in_order && p.vertices[0].y >= last;
                last = p.vertices[0].y;
                const Vec3i origin{cell.origin_x, 0, cell.origin_z};
                const fmt::StaticPolygon made = polygon_to_file(polygon_from_file(p, origin), origin,
                                                                {l.level->origin.x + cell.column * l.level->cell_width,
                                                                 0, l.level->origin.z + cell.row * l.level->cell_depth},
                                                                size);
                if (!p.collides()) continue;
                ++polygons;
                const Vec3s a = made.collision_normal(), b = p.collision_normal();
                close += std::abs(a.x - b.x) + std::abs(a.y - b.y) + std::abs(a.z - b.z) < 60;
                const int off = static_cast<std::int16_t>(made.plane_word - p.plane_word);
                planes += std::abs(off) <= 8;
            }
            sorted += in_order;
            for (const auto& p : cell.polygons) copies_disc += !p.visible;
        }
        {
            Document::Edit edit(doc, "all");
            for (Id id = 0; id < doc.polygons().size(); ++id)
                if (doc.polygons()[id].object == kNone) doc.change<Polygon>(id).source = -1;
        }
        const fmt::Level again = doc.to_level();
        for (const auto& c : again.cells)
            for (const auto& p : c.polygons) copies_made += !p.visible;
    }
    std::printf(
        "  %ld collide, normals alike %ld, planes alike %ld; cells %ld in order %ld; invisible: disc %ld, made %ld; "
        "objects %ld with the level's textures %ld\n",
        polygons, close, planes, cells, sorted, copies_disc, copies_made, objects, own_level_textures);
    SH_CHECK(close > polygons * 98 / 100);
    SH_CHECK(planes > polygons * 90 / 100);
}

}  // namespace
