// The things of a level without a disc: moving a choice, pieces, paths of objects, the check, parameters of scripts,
// shapes of other programs.
#include "editor/document/check.h"
#include "editor/document/edit_things.h"
#include "editor/document/file_polygons.h"
#include "editor/document/import_mesh.h"
#include "editor/document/parameters.h"
#include "editor/document/piece.h"
#include "editor/level_files.h"
#include "framework/sh_test.h"

#include <algorithm>
#include <cstring>

using namespace blasto;
using namespace blasto::editor;

namespace {

Id add_placement(Document& doc, const char* object, const char* script, const Vec3i& at) {
    Placement p;
    p.object = object, p.script = script;
    p.move_to(at);
    return doc.add(p);
}

Polygons add_test_box(Document& doc, const Vec3i& low, const Vec3i& high) {
    Shape shape;
    return add_box(doc, shape, low, high);
}

bool found(const std::vector<Problem>& problems, const char* text) {
    return std::ranges::any_of(problems, [&](const Problem& p) { return std::strcmp(p.text, text) == 0; });
}

SH_TEST(a_choice_turns_about_its_middle) {
    const auto doc = new_document("T");
    Document::Edit edit(*doc, "x");
    Selection chosen;
    chosen.things.insert({Kind::Placement, add_placement(*doc, "A", "", {100, 0, 0})});
    chosen.things.insert({Kind::Placement, add_placement(*doc, "B", "", {-100, 0, 0})});
    const Transform drag(*doc, chosen, {});
    // However often it is applied, it counts from the beginning.
    for (const double degrees : {30.0, 60.0, 90.0}) drag.apply(*doc, turn_about(1, degrees), {}, {0, 0, 5}, degrees);
    const Vec3i a = doc->position(*chosen.things.begin()), b = doc->position(*chosen.things.rbegin());
    SH_CHECK(a.x == 0 && std::abs(a.z - 5) == 100 && a.z + b.z == 10 && b.x == 0);
    const std::int32_t yaw = doc->placements()[chosen.things.begin()->id].get(3);
    SH_CHECK(yaw == 1024 || yaw == 3072);
}

SH_TEST(faces_become_an_object_with_a_path_and_back) {
    const auto doc = new_document("T");
    const std::size_t before = doc->polygons().count();
    Document::Edit edit(*doc, "x");
    const Polygons box = add_test_box(*doc, {1000, -600, 1000}, {2000, -400, 2000});
    const Id lift = object_from(*doc, box, "LIFT", "WPPLAT");
    SH_CHECK(doc->objects()[lift].position == Vec3i({1500, -400, 1500}));
    set_path(*doc, lift, {{{1500, -400, 1500}}, {{1500, -1400, 1500}}});
    SH_CHECK(path_of(*doc, lift).size() == 2);

    // It goes to another level with its polygons, its path and, when that name is taken, another one.
    const Piece piece = take_piece(*doc, {.things = {{Kind::Object, lift}}, .polygons = {}, .edges = {}, .points = {}});
    const auto other = new_document("U");
    {
        Document::Edit paste(*other, "paste");
        put_piece(*other, piece, {5000, 0, 5000});
        const Selection second = put_piece(*other, piece, {8000, 0, 8000});
        const Id made = second.things.begin()->id;
        SH_CHECK(other->objects().count() == 2 && other->objects()[made].name == "LIFT2");
        const auto path = path_of(*other, made);
        SH_CHECK(path.size() == 2 && path[1].position.y - path[0].position.y == -1000);
        SH_CHECK(path[0].position == other->objects()[made].position);
    }
    SH_CHECK(other->undo() && other->objects().count() == 0 && other->marks().count() == 0);

    SH_CHECK(object_into_level(*doc, lift).size() == box.size());
    SH_CHECK(doc->objects().count() == 0 && doc->marks().count() == 0);
    SH_CHECK(doc->polygons().count() == before + box.size());
    const auto top = floor_below(*doc, {1500, -2000, 1500});
    SH_CHECK(top && *top == -600.0);
}

SH_TEST(a_placement_brings_the_waypoints_it_walks_along) {
    const auto doc = new_document("T");
    Document::Edit edit(*doc, "x");
    Waypoint point;
    point.position = {100, 0, 1000};
    doc->change<Waypoint>(9) = point;
    const Id cop = add_placement(*doc, "COP", "COP", {100, 0, 0});
    doc->change<Placement>(cop).set(7, 9);
    const Selection chosen{.things = {{Kind::Placement, cop}}, .polygons = {}, .edges = {}, .points = {}};
    const Piece piece = take_piece(*doc, chosen);
    const auto points = [](const Document& d) {
        int count = 0;
        d.waypoints().each([&](Id, const Waypoint& w) { count += w.used() ? 1 : 0; });
        return count;
    };
    // In the same level both walk the same way.
    put_piece(*doc, piece, {500, 0, 0});
    SH_CHECK(points(*doc) == 1);

    const auto other = new_document("U");
    Document::Edit paste(*other, "paste");
    const Selection made = put_piece(*other, piece, {1100, 0, 0});
    SH_CHECK(made.things.size() == 1 && points(*other) == 1);
    const Id way = other->placements()[made.things.begin()->id].get(7);
    SH_CHECK(way != 0 && other->waypoints()[way].position == Vec3i({1100, 0, 1000}));
}

SH_TEST(the_check_finds_what_keeps_a_level_from_being_played) {
    const auto doc = new_document("T");
    CheckAgainst known;
    known.model_exists = [](const std::string& name) { return name == "COP"; };
    known.script_exists = known.model_exists;
    known.ends_level = [](const std::string& name) { return name == "EXIT"; };
    SH_CHECK(!found(check_level(*doc, known), "start_without_floor") && found(check_level(*doc, known), "no_exit"));
    Document::Edit edit(*doc, "x");
    // A floor that leads on; to a level there is not.
    known.ends_level = [](const std::string& name) { return name == "ENDLEV"; };
    known.level_exists = [](int number) { return number == 0; };
    const Polygons exit = add_test_box(*doc, {1000, -100, 1000}, {1200, 0, 1200});
    const int effect = effect_in(*doc, "ENDLEV");
    for (const bool there : {false, true}) {
        change_each(*doc, exit, [&](Polygon& p) { p.set_effect(effect), p.instance = there ? 1 : 77; });
        const auto now = check_level(*doc, known);
        SH_CHECK(found(now, "exit_nowhere") != there && found(now, "no_exit") != there);
    }
    doc->change<Start>(0).position = {100000, 0, 0};
    add_placement(*doc, "COP", "COP", {});
    add_placement(*doc, "NOBODY", "NOTHING", {});
    Polygon flat;
    flat.at = {Vec3i{0, 0, 0}, Vec3i{100, 0, 0}, Vec3i{200, 0, 0}};
    doc->add(flat);
    const auto problems = check_level(*doc, known);
    for (const Problem& p : problems) std::printf("  %s\n", p.text);
    SH_CHECK(found(problems, "start_without_floor") && found(problems, "no_model") && found(problems, "no_script"));
    SH_CHECK(problems.front().weight == Problem::Weight::Error);
    SH_CHECK(std::ranges::any_of(
        problems, [](const Problem& p) { return !p.things.empty() && p.things[0].kind == Kind::Polygon; }));
}

SH_TEST(what_a_script_reads_is_found_in_its_text) {
    const auto uses = parameters_read_by("GUARD", [](const std::string& name) -> std::optional<std::string> {
        if (name == "GUARD")
            return "script(\"GUARD\", \"OBJ\", function(self, s)\n    s[-1] = self.param_b\n"
                   "    self:spawn(\"walk\")\nend)\n";
        if (name == "walk")
            return "script(\"walk\", \"OBJ\", function(self, s)\n    self:move(self:get_waypoint_id(0))\nend)\n";
        return std::nullopt;
    });
    const auto reads = [&](std::size_t number, const char* script) {
        return std::ranges::any_of(uses,
                                   [&](const ParameterUse& u) { return u.number == number && u.script == script; });
    };
    SH_CHECK(reads(5, "GUARD") && reads(7, "walk") && !reads(4, "GUARD"));
    SH_CHECK(std::ranges::any_of(uses, [](const ParameterUse& u) { return u.number == 7 && u.byte == 0; }));
}

SH_TEST(a_shape_of_another_program_stands_on_its_foot_and_looks_outwards) {
    // A cube of a metre; y up and to the right hand, as in every .obj.
    const auto mesh = read_obj(
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv 0 0 1\nv 1 0 1\nv 1 1 1\nv 0 1 1\n"
        "f 1 4 3 2\nf 5 6 7 8\nf 1 2 6 5\nf 4 8 7 3\nf 1 5 8 4\nf 2 3 7 6\n",
        1.0);
    SH_CHECK(mesh && mesh.value().size() == 12);
    if (!mesh) return;
    const auto doc = new_document("T");
    Document::Edit edit(*doc, "x");
    const Polygons made = put_mesh(*doc, mesh.value(), {1000, 0, 1000}, [](const std::string&) { return kNone; });
    SH_CHECK(made.size() == 12);
    const Vec3d middle{1000, -128, 1000};
    for (const Id id : made) {
        const Polygon& p = doc->polygons()[id];
        const Vec3d a = to_double(p.at[0]);
        // The files keep the normal that points into the solid.
        const Vec3s normal = file_normal(p.at);
        const Vec3d inwards = middle - a;
        SH_CHECK(normal.x * inwards.x + normal.y * inwards.y + normal.z * inwards.z > 0);
        for (const Vec3i& v : p.at) SH_CHECK(v.y <= 0 && v.y >= -256 && std::abs(v.x - 1000) == 128);
    }
    SH_CHECK(!read_obj("v 0 0\nf 1 2 3\n", 1.0));
}

SH_TEST(what_was_taken_back_leaves_nothing_in_the_file) {
    const auto doc = new_document("T");
    const fmt::Level before = doc->to_level();
    {
        Document::Edit edit(*doc, "x");
        const Id picture = texture_in(*doc, {"brick", nullptr});
        const Polygons box = add_test_box(*doc, {40000, -600, 1000}, {42000, -400, 2000});
        change_each(*doc, box, [&](Polygon& p) { p.set_effect(effect_in(*doc, "ENDLEV")), p.texture = picture; });
        object_from(*doc, box, "LIFT", "WPPLAT");
        doc->add(Mark{{1, 2, 3}});
    }
    SH_CHECK(doc->to_level().texture_names.size() == 1);
    SH_CHECK(doc->undo());
    const fmt::Level after = doc->to_level();
    SH_CHECK(after.texture_names == before.texture_names && after.textures.size() == before.textures.size());
    SH_CHECK(after.marks.empty() && after.objects.empty() && after.effect_names == before.effect_names);
    SH_CHECK(after.cells.size() == before.cells.size() && after.columns == before.columns);
}

}  // namespace
