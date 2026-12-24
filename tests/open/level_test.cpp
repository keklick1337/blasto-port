// Levels made here, without any file of the disc.

#include "formats/gltf/gltf_writer.h"
#include "formats/open/level.h"
#include "formats/open/level_build.h"
#include "formats/open/polygon_kind.h"
#include "framework/sh_test.h"
#include "open/support.h"

#include <algorithm>
#include <cstdio>

namespace {

namespace fmt = blasto::fmt;
namespace gltf = sh::gltf;
using namespace blasto;

open::LoosePolygon triangle(fmt::Vec3i a, fmt::Vec3i b, fmt::Vec3i c) {
    open::LoosePolygon out;
    out.corners = {a, b, c};
    for (auto& colour : out.polygon.colours) colour = {200, 100, 50};
    return out;
}

fmt::LevelObject box_object() {
    fmt::LevelObject door;
    door.name = "DOOR";
    door.script = "SLIDE";
    door.activation_distance = 2000;
    door.first_mark = 1;
    door.mark_count = 2;
    door.position = {1000, -200, 3000};
    door.model.position = door.position;
    door.model.uses_level_textures = true;
    door.model.effect_names.assign(16, {});
    for (int i = 0; i < 3; ++i) {
        fmt::StaticPolygon polygon;
        polygon.vertices = {fmt::Vec3s{-100, -100, 0}, {100, -100, static_cast<std::int16_t>(i)}, {0, 100, 0}};
        polygon.colours = {fmt::Rgb8{255, 0, 0}, {0, 255, 0}, {0, 0, 255}};
        door.model.polygons.push_back(polygon);
    }
    return door;
}

// A floor of two pieces across four cells, a wall and water, with all kinds of attributes.
fmt::Level small_level() {
    fmt::Level level;
    level.texture_names = {"/tile a", "water1", "elsewhere"};
    level.textures.resize(3);
    level.textures[0] = {"/tile a", 64, 32, 8};
    level.textures[1] = {"water1", 64, 64, 4};
    level.effect_names.assign(64, {});
    level.effect_names[2] = "SIGN";
    level.marks = {{0, 0, 0}, {500, -10, 500}, {600, -10, 500}};
    level.links = {{{4000, 0, 4000}, 107}};
    std::vector<open::LoosePolygon> polygons;
    polygons.push_back(triangle({0, 0, 0}, {0, 0, 8000}, {8000, 0, 0}));
    polygons.push_back(triangle({8000, 0, 8000}, {8000, 0, 0}, {0, 0, 8000}));
    for (std::size_t i = 0; i < 2; ++i) {
        fmt::StaticPolygon& p = polygons[i].polygon;
        p.type = fmt::PolygonType::TexturedGouraud;
        p.texture = 0;
        p.uv = {fmt::Uv8{0, 0}, {0, 255}, {200, 31}};
        p.flags = fmt::surface::kMetal | fmt::polygon_flags::kNearCamera;
    }
    polygons.push_back(triangle({100, -500, 100}, {900, -500, 100}, {100, 0, 100}));
    polygons.back().polygon.flags = 3 << fmt::polygon_flags::kEffectShift;
    polygons.back().polygon.instance = 2, polygons.back().polygon.part = 7;
    polygons.back().polygon.translucent = true;
    polygons.push_back(triangle({3000, -500, 100}, {5000, -500, 100}, {3000, 0, 100}));
    polygons.back().polygon.visible = false;
    polygons.back().polygon.colours = {};
    polygons.push_back(triangle({0, -50, 0}, {0, -50, 800}, {800, -50, 0}));
    polygons.back().polygon.type = fmt::PolygonType::Water;
    polygons.back().polygon.texture = 1;
    level.objects.push_back(box_object());
    SH_REQUIRE(open::rebuild_model(level.objects.back().model));
    SH_REQUIRE(open::build_cells(level, std::move(polygons)));
    level.objects.back().model.box_min = level.origin;
    return level;
}

std::vector<std::uint8_t> written(const fmt::Level& level) {
    auto glb = open::write_level(level, {"pictures/", "TEST", {}});
    if (!glb) std::printf("    %s\n", glb.error().c_str());
    SH_REQUIRE(glb);
    return std::move(glb.value());
}

const fmt::StaticPolygon* visible_with(const fmt::Level& level, auto&& wanted) {
    for (const fmt::LevelCell& cell : level.cells) {
        for (const fmt::StaticPolygon& polygon : cell.polygons) {
            if (polygon.visible && wanted(polygon)) return &polygon;
        }
    }
    return nullptr;
}

SH_TEST(build_puts_copies_into_cells) {
    const fmt::Level level = small_level();
    SH_CHECK(level.columns == 2 && level.rows == 2 && level.origin == (fmt::Vec3i{0, -500, 0}));
    // The floor reaches into 3 and 4 cells: a visible polygon in the cell of its middle, invisible ones in the others.
    std::size_t visible = 0, floor = 0;
    for (const fmt::LevelCell& cell : level.cells) {
        for (const fmt::StaticPolygon& polygon : cell.polygons) {
            visible += polygon.visible;
            floor += polygon.surface_type() == fmt::surface::kMetal;
            SH_CHECK(polygon.index == static_cast<std::size_t>(&polygon - cell.polygons.data()));
        }
    }
    SH_CHECK(visible == 4);
    SH_CHECK(floor == 7);
    // The floor's normal points into the ground, and its plane goes through its corners.
    const auto* metal = visible_with(level, [](const auto& p) { return p.surface_type() == fmt::surface::kMetal; });
    SH_REQUIRE(metal != nullptr);
    SH_CHECK(metal->normal == (fmt::Vec3s{0, 32767, 0}) && metal->plane_word == 0);
    // Every polygon is found once, and building again changes nothing.
    fmt::Level again = level;
    SH_CHECK(open::loose_polygons(level).size() == 5);
    SH_REQUIRE(open::rebuild_level(again));
    SH_CHECK(again.cells == level.cells);
}

SH_TEST(level_is_read_as_written) {
    const fmt::Level level = small_level();
    open::Report report;
    const auto again = open::read_level(written(level), {{}, &report});
    SH_REQUIRE(again);
    SH_CHECK(report.exact && report.notes.empty());
    SH_CHECK(again.value().cells == level.cells);
    SH_CHECK(again.value().texture_names == level.texture_names && again.value().effect_names == level.effect_names);
    SH_CHECK(again.value().marks == level.marks && again.value().links == level.links);
    SH_REQUIRE(again.value().objects.size() == 1);
    const fmt::LevelObject &a = level.objects[0], &b = again.value().objects[0];
    SH_CHECK(a.model.polygons == b.model.polygons && a.script == b.script && a.position == b.position);
    SH_CHECK(a.first_mark == b.first_mark && a.mark_count == b.mark_count);
}

SH_TEST(level_without_exact_numbers) {
    const fmt::Level level = small_level();
    open::Report report;
    const auto again = open::read_level(test::without_exact(written(level)), {{}, &report});
    if (!again) std::printf("    %s\n", again.error().c_str());
    SH_REQUIRE(again);
    for (const std::string& note : report.notes) std::printf("    %s\n", note.c_str());
    SH_CHECK(!report.exact && report.notes.empty());
    SH_REQUIRE(again.value().cells.size() == level.cells.size());
    for (std::size_t c = 0; c < level.cells.size(); ++c) {
        SH_CHECK(again.value().cells[c].polygons.size() == level.cells[c].polygons.size());
    }
    SH_CHECK(again.value().marks == level.marks && again.value().links == level.links);
    SH_REQUIRE(again.value().objects.size() == 1);
    SH_CHECK(again.value().objects[0].model.polygons == level.objects[0].model.polygons);
    SH_CHECK(again.value().objects[0].script == "SLIDE" && again.value().objects[0].activation_distance == 2000);
    const auto* sign = visible_with(again.value(), [](const auto& p) { return p.effect() == 3; });
    SH_REQUIRE(sign != nullptr);
    SH_CHECK(sign->instance == 2 && sign->part == 7 && sign->translucent);
    SH_CHECK((sign->colours[0] == fmt::Rgb8{200, 100, 50}));
}

// A file no program of ours has seen: no names, no extras, a picture, a moved and turned node.
gltf::Document foreign() {
    gltf::Document document;
    document.textures.push_back({"some/where/bricks.png", true});
    gltf::Material bricks;
    bricks.name = "wall.001";  // not invisible: it has a picture
    bricks.texture = 0;
    gltf::Material metal;
    metal.name = "colour metal funny.002";
    document.materials = {bricks, metal};
    gltf::Mesh mesh;
    mesh.name = "Plane";
    for (int i = 0; i < 2; ++i) {
        gltf::Primitive part;
        part.material = i;
        const float y = static_cast<float>(i);
        part.positions = {-8, y, -8, -8, y, 8, 8, y, 8, 8, y, -8};
        part.texcoords = {0, 0, 0, 2, 2, 2, 2, 0};
        part.indices = {0, 1, 2, 0, 2, 3};
        mesh.primitives.push_back(part);
    }
    document.meshes.push_back(mesh);
    gltf::Node parent, plane, mark, thing;
    parent.name = "Scene";
    parent.children = {1, 2, 3};
    parent.translation = {10, 0, 0};
    plane.name = "Plane";
    plane.mesh = 0;
    mark.name = "mark 1.003";
    mark.translation = {1, 2, 3};
    thing.name = "object LIFT script:UPDOWN path:0+2";
    thing.mesh = 0;
    thing.scale = {0.1f, 0.1f, 0.1f};
    document.nodes = {parent, plane, mark, thing};
    document.scene_roots = {0};
    return document;
}

SH_TEST(level_from_another_program) {
    const auto glb = gltf::write_glb(foreign());
    SH_REQUIRE(glb);
    open::Report report;
    const auto level = open::read_level(
        glb.value(), {[](std::string_view name) {
                          return name == "bricks" ? std::optional(open::Picture{"", {128, 64}}) : std::nullopt;
                      },
                      &report});
    if (!level) std::printf("    %s\n", level.error().c_str());
    SH_REQUIRE(level);
    SH_CHECK(report.notes.size() == 2);
    for (const std::string& note : report.notes) std::printf("    %s\n", note.c_str());
    const fmt::Level& a = level.value();
    SH_CHECK(a.texture_names == std::vector<std::string>{"bricks"});
    SH_CHECK(a.origin == (fmt::Vec3i{512, -256, -2048}));
    const auto* textured = visible_with(a, [](const auto& p) { return p.texture == 0; });
    SH_REQUIRE(textured != nullptr);
    SH_CHECK(textured->normal == (fmt::Vec3s{0, 32767, 0}));  // up in glTF is into the ground here
    SH_CHECK(textured->uv[0] == (fmt::Uv8{0, 0}));
    SH_CHECK(std::any_of(textured->uv.begin(), textured->uv.end(), [](auto uv) { return uv.v == 127; }));
    const auto* metal = visible_with(a, [](const auto& p) { return p.surface_type() == fmt::surface::kMetal; });
    SH_REQUIRE(metal != nullptr);
    SH_CHECK((metal->colours[0] == fmt::Rgb8{255, 255, 255}));
    SH_REQUIRE(a.marks.size() == 2);
    SH_CHECK(a.marks[1] == (fmt::Vec3i{2816, -512, -768}));
    SH_REQUIRE(a.objects.size() == 1);
    SH_CHECK(a.objects[0].name == "LIFT" && a.objects[0].script == "UPDOWN" && a.objects[0].mark_count == 2);
    SH_CHECK(a.objects[0].position == (fmt::Vec3i{2560, 0, 0}));
    SH_CHECK(a.objects[0].model.box_size == (fmt::Vec3i{410, 26, 410}));
}

SH_TEST(level_names_the_mistake) {
    const auto message = [](gltf::Document document) {
        const auto glb = gltf::write_glb(document);
        SH_REQUIRE(glb);
        const auto level = open::read_level(glb.value());
        return level ? std::string() : level.error();
    };
    gltf::Document far = foreign();
    far.nodes[1].translation = {5000, 0, 0};
    std::printf("    %s\n", message(far).c_str());
    SH_CHECK(message(far).find("too far") != std::string::npos);
    gltf::Document empty = foreign();
    empty.nodes[1].mesh = -1;
    SH_CHECK(message(empty).find("no mesh") != std::string::npos);
    gltf::Document name = foreign();
    name.nodes[3].name = "object VERYLONGNAME";
    SH_CHECK(message(name).find("8 characters") != std::string::npos);
    SH_CHECK(!open::read_level(std::vector<std::uint8_t>(100, 7)));
    // Cut short anywhere: an error, no crash.
    const auto glb = written(small_level());
    for (std::size_t size = 0; size < glb.size(); size += 37) {
        SH_CHECK(!open::read_level(fmt::Bytes(glb).first(size)));
    }
}

}  // namespace
