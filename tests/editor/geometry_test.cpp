// Work on triangles: every shape is closed and seen from the right side, nothing opens gaps.
#include "editor/document/geometry.h"
#include "framework/sh_test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace blasto;
using namespace blasto::editor;

namespace {

struct Empty {
    Document doc{"T",
                 [] {
                     auto level = std::make_shared<fmt::Level>();
                     level->columns = level->rows = 1;
                     level->cell_width = level->cell_height = level->cell_depth = 4096;
                     level->cells.resize(1);
                     return level;
                 }(),
                 {}};
};

// Six times the signed volume: positive when all polygons are seen from outside. Every edge must be there twice.
double volume(const Document& doc, bool* closed = nullptr) {
    double sum = 0.0;
    std::map<Edge, int> edges;
    doc.polygons().each([&](Id, const Polygon& p) {
        const Vec3d a = to_double(p.at[0]), b = to_double(p.at[1]), c = to_double(p.at[2]);
        sum -= a.x * (b.y * c.z - b.z * c.y) + a.y * (b.z * c.x - b.x * c.z) + a.z * (b.x * c.y - b.y * c.x);
        for (std::size_t i = 0; i < 3; ++i) ++edges[edge_of({kNone, p.at[i]}, {kNone, p.at[(i + 1) % 3]})];
    });
    if (closed != nullptr)
        *closed = std::all_of(edges.begin(), edges.end(), [](const auto& e) { return e.second == 2; });
    return sum / 6.0;
}

Polygons everything(const Document& doc) {
    Polygons all;
    doc.polygons().each([&](Id id, const Polygon&) { all.push_back(id); });
    return all;
}

SH_TEST(shapes_are_closed_and_seen_from_outside) {
    const auto check = [](const char* name, double expected, auto&& make) {
        Empty e;
        {
            Document::Edit edit(e.doc, name);
            make(e.doc);
        }
        bool closed = false;
        const double v = volume(e.doc, &closed);
        if (std::abs(v - expected) > std::abs(expected) * 0.05 || !closed)
            std::printf("  %s: %g, not %g, closed %d\n", name, v, expected, closed);
        SH_CHECK(std::abs(v - expected) <= std::abs(expected) * 0.05);
        SH_CHECK(closed);
    };
    const double box = 1000.0 * 500.0 * 2000.0;
    check("box", box, [](Document& d) { add_box(d, Shape{}, {0, 0, 0}, {1000, -500, 2000}); });
    check("room", -box, [](Document& d) { add_box(d, Shape{}, {0, 0, 0}, {1000, -500, 2000}, true); });
    check("large box", 9000.0 * 6000.0 * 9000.0,
          [](Document& d) { add_box(d, Shape{}, {0, 0, 0}, {9000, -6000, 9000}); });
    check("cylinder", 3.14159 * 500 * 500 * 1000,
          [](Document& d) { add_cylinder(d, Shape{}, {0, 0, 0}, 500, 1000, 24); });
}

SH_TEST(ramps_and_stairs_rise_to_all_sides) {
    for (int turns = 0; turns < 4; ++turns) {
        Empty e;
        Document::Edit edit(e.doc, "ramp");
        add_ramp(e.doc, Shape{}, {0, 0, 0}, {1000, -400, 2000}, turns);
        const Vec3d top = turns == 0   ? Vec3d{1, 0, 0}
                          : turns == 1 ? Vec3d{0, 0, 1}
                          : turns == 2 ? Vec3d{-1, 0, 0}
                                       : Vec3d{0, 0, -1};
        bool slope = false;
        e.doc.polygons().each([&](Id, const Polygon& p) {
            const Vec3d f = facing(p);
            if (f.y > -0.5) return;
            slope = true;
            SH_CHECK(f.x * top.x + f.z * top.z < 0.0);  // leans towards its foot
        });
        SH_CHECK(slope);
        const double v = volume(e.doc);  // without its bottom, which lies in y = 0
        SH_CHECK(std::abs(v - 1000.0 * 400 * 2000 / 2) < 1e7);
    }
    for (int turns = 0; turns < 4; ++turns) {
        Empty e;
        Document::Edit edit(e.doc, "stairs");
        add_stairs(e.doc, Shape{}, {0, 0, 0}, {1000, -400, 2000}, turns, 4);
        SH_CHECK(std::abs(volume(e.doc) - 1000.0 * 400 * 2000 * 5 / 8) < 1e7);
    }
}

SH_TEST(extruding_keeps_a_shape_closed) {
    Empty e;
    Document::Edit edit(e.doc, "x");
    add_box(e.doc, Shape{}, {0, 0, 0}, {1000, -500, 1000});
    Polygons top;
    e.doc.polygons().each([&](Id id, const Polygon& p) {
        if (facing(p).y < -0.9) top.push_back(id);
    });
    SH_CHECK(top.size() == 2);
    SH_CHECK(extrude(e.doc, top, {0, -300, 0}).size() == 8);
    bool closed = false;
    SH_CHECK(std::abs(volume(e.doc, &closed) - 1000.0 * 800 * 1000) < 1000.0 && closed);
    SH_CHECK(extrude(e.doc, top, {0, 700, 0}).size() == 8);  // and down into it
    (void)subdivide(e.doc, top);
    volume(e.doc, &closed);
    SH_CHECK(closed);
}

SH_TEST(corners_move_welded_and_split_edges_stay_shut) {
    Empty e;
    Document::Edit edit(e.doc, "x");
    add_box(e.doc, Shape{}, {0, 0, 0}, {1000, -500, 1000});
    transform_points(e.doc, {{kNone, {0, -500, 0}}}, scaling(1, 1, 1), {}, {0, -100, 0});
    bool closed = false;
    volume(e.doc, &closed);
    SH_CHECK(closed);
    const Point middle = split_edge(e.doc, edge_of({kNone, {0, 0, 0}}, {kNone, {1000, 0, 0}}));
    SH_CHECK((middle.at == Vec3i{500, 0, 0}));
    volume(e.doc, &closed);
    SH_CHECK(closed);
    SH_CHECK(weld(e.doc, {middle, {kNone, {0, 0, 0}}}, 600) == 1);
    volume(e.doc, &closed);
    SH_CHECK(closed);
    const double before = volume(e.doc);
    mirror(e.doc, everything(e.doc), 0, 100);
    SH_CHECK(std::abs(volume(e.doc) - before) < 1.0);
    flip(e.doc, everything(e.doc));
    SH_CHECK(std::abs(volume(e.doc) + before) < 1.0);
}

SH_TEST(pictures_go_on_over_an_edge) {
    Empty e;
    Document::Edit edit(e.doc, "x");
    Shape shape;
    shape.like.type = fmt::PolygonType::TexturedGouraud;
    shape.like.texture = 0;
    const Polygons floor = add_plane(e.doc, shape, {0, 0, 0}, {1000, 0, 1000});
    const Polygons wall = add_wall(e.doc, shape, {0, 0, 1000}, {1000, 0, 1000}, 1000);
    SH_CHECK(floor.size() == 2 && wall.size() == 2);
    SH_CHECK(other_half(e.doc, floor[0]) == floor[1]);
    Polygons all = floor;
    all.insert(all.end(), wall.begin(), wall.end());
    SH_CHECK(linked(e.doc, {floor[0]}, true, true).size() == 2);
    SH_CHECK(linked(e.doc, {floor[0]}, false, false).size() == 4);
    SH_CHECK(uv_continue(e.doc, floor[0], all) == 3);
    std::map<Vec3i, Texel, VecLess> seen;
    bool same = true;
    for (const Id id : all) {
        const Polygon& p = e.doc.polygons()[id];
        SH_CHECK(std::abs(texel_density(p) - 1.0 / 16) < 0.002);
        for (std::size_t i = 0; i < 3; ++i) {
            const auto [it, fresh] = seen.emplace(p.at[i], p.uv[i]);
            same = same && (fresh || it->second == p.uv[i]);
        }
    }
    SH_CHECK(same);
    uv_fit(e.doc, floor, {0, 0}, {64, 32});
    const UvBox box = uv_box(e.doc, floor);
    SH_CHECK(box.low[0] == 0 && box.high[0] == 64 && box.high[1] == 32);
}

}  // namespace
