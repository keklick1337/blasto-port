// The document without a disc: steps, drags, geometry, cells.
#include "editor/document/document.h"
#include "framework/sh_test.h"

using namespace blasto;
using namespace blasto::editor;

namespace {

std::shared_ptr<const fmt::Level> empty_level() {
    auto level = std::make_shared<fmt::Level>();
    level->columns = level->rows = 2;
    level->origin = {-4096, 0, -4096};
    level->cell_width = level->cell_height = level->cell_depth = 4096;
    level->cells.resize(4);
    return level;
}

Polygon triangle(Vec3i a, Vec3i b, Vec3i c) {
    Polygon p;
    p.at = {a, b, c};
    return p;
}

SH_TEST(steps_are_taken_back_and_done_again) {
    Document doc("T", empty_level(), {});
    SH_CHECK(!doc.dirty());
    Id id;
    {
        Document::Edit edit(doc, "Add");
        Placement p;
        p.object = "COP";
        p.move_to({1, 2, 3});
        id = doc.add(p);
    }
    SH_CHECK(doc.dirty() && doc.placements().count() == 1);
    for (int x = 0; x < 5; ++x) {
        Document::Edit edit(doc, "Move", 7);
        doc.change<Placement>(id).move_to({x * 10, 2, 3});
    }
    SH_CHECK(doc.undo_count() == 2);
    SH_CHECK(doc.placements()[id].position().x == 40);
    SH_CHECK(doc.undo());
    SH_CHECK(doc.placements()[id].position().x == 1);
    SH_CHECK(doc.redo());
    SH_CHECK(doc.placements()[id].position().x == 40);
    SH_CHECK(doc.undo() && doc.undo() && !doc.undo());
    SH_CHECK(doc.placements().count() == 0 && !doc.dirty());
    SH_CHECK(doc.redo() && doc.redo() && !doc.redo());
    {
        Document::Edit edit(doc, "Nothing");
        doc.change<Placement>(id).move_to({40, 2, 3});
    }
    SH_CHECK(doc.undo_count() == 2);
    {
        Document::Edit edit(doc, "Given up");
        doc.remove<Placement>(id);
        edit.cancel();
    }
    SH_CHECK(doc.placements().has(id) && doc.undo_count() == 2);
}

SH_TEST(a_large_polygon_is_cut_and_copied_into_the_cells_it_reaches) {
    Document doc("T", empty_level(), {});
    {
        Document::Edit edit(doc, "Floor");
        doc.add(triangle({-6000, 0, -6000}, {6000, 0, -6000}, {-6000, 0, 6000}));
    }
    const fmt::Level level = doc.to_level();
    SH_CHECK(level.columns == 4 && level.rows == 4);
    SH_CHECK(level.origin.x == -8192 && level.origin.z == -8192);
    int visible = 0, copies = 0;
    double area = 0.0;
    for (const auto& c : level.cells) {
        for (const auto& p : c.polygons) {
            (p.visible ? visible : copies)++;
            if (!p.visible) continue;
            const auto &a = p.vertices[0], &b = p.vertices[1], &d = p.vertices[2];
            area +=
                0.5 * std::abs((double(b.x) - a.x) * (double(d.z) - a.z) - (double(d.x) - a.x) * (double(b.z) - a.z));
        }
    }
    SH_CHECK(visible >= 4 && copies > visible);
    SH_CHECK(area > 71.9e6 && area < 72.1e6);
}

}  // namespace
