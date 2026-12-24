// What the editor writes, as the game reads it: every level of the disc written and read again, an edited level played,
// a new level played.
#include "editor/document/geometry.h"
#include "editor/document/piece.h"
#include "editor/level_files.h"
#include "editor/view/knowledge.h"
#include "formats/open/level_list.h"
#include "framework/sh_test.h"
#include "game/level/level_table.h"
#include "game/script/script_system.h"
#include "level/disc_world.h"

#include <cmath>
#include <cstdio>

using namespace blasto;
using namespace blasto::editor;

namespace {

std::map<std::string, std::string> files_of(const DataSource& data, const Document& doc) {
    auto files = write_level_files(data, doc.name(), doc.to_level(), doc.to_placement());
    SH_CHECK(files);
    if (!files) std::printf("%s: %s\n", doc.name().c_str(), files.error().c_str());
    return files ? std::move(files.value()) : std::map<std::string, std::string>();
}

std::unique_ptr<Document> document_of(const DataSource& data, const std::string& name) {
    auto read = load_level(data, name);
    SH_CHECK(read);
    return std::make_unique<Document>(name, read.value().level, read.value().placement);
}

bool alike(const Document& a, const Document& b) {
    bool same = a.polygons().count() == b.polygons().count() && a.objects().count() == b.objects().count() &&
                a.placements().count() == b.placements().count() && a.marks().count() == b.marks().count() &&
                a.links().count() == b.links().count() && a.environment().effect_names == b.environment().effect_names;
    // Their order may be another one: the corners and colours of all of them together.
    std::multiset<std::array<std::int32_t, 13>> first, second;
    const auto collect = [](const Document& d, auto& out) {
        d.polygons().each([&](Id, const Polygon& p) {
            std::array<std::int32_t, 13> k{};
            std::size_t low = 0;
            const auto before = [&](std::size_t i, std::size_t j) {
                const Vec3i &m = p.at[i], &n = p.at[j];
                return std::tie(m.x, m.y, m.z) < std::tie(n.x, n.y, n.z);
            };
            for (std::size_t i = 1; i < 3; ++i)
                if (before(i, low)) low = i;
            for (std::size_t i = 0; i < 3; ++i) {
                const std::size_t c = (low + i) % 3;
                k[i * 4] = p.at[c].x, k[i * 4 + 1] = p.at[c].y, k[i * 4 + 2] = p.at[c].z;
                k[i * 4 + 3] = p.colours[c].r << 16 | p.colours[c].g << 8 | p.colours[c].b;
            }
            k[12] = p.flags;
            out.insert(k);
        });
    };
    collect(a, first), collect(b, second);
    same = same && first == second;
    const auto pa = a.to_placement(), pb = b.to_placement();
    return same && pa == pb;
}

SH_TEST(every_level_is_written_and_read_again) {
    const DataSource data = test::disc_source();
    const LevelTable table(data);
    int count = 0;
    for (const open::LevelEntry& entry : table.levels()) {
        if (!load_level(data, entry.name)) continue;
        const auto doc = document_of(data, entry.name);
        const auto again = document_of(with_files(data, files_of(data, *doc)), entry.name);
        const bool same = alike(*doc, *again);
        if (!same) std::printf("%s differs\n", entry.name.c_str());
        SH_CHECK(same);
        ++count;
    }
    SH_CHECK(count > 25);
}

// An actor made from a placement, near this place.
const Actor* placed_near(World& world, const Vec3i& at) {
    for (u32 index = 0; index < 4096; ++index) {
        const Actor* a = world.actor_at(index);
        if (a == nullptr || a->placement == 0 || a->parent) continue;
        if (std::max({std::abs(a->pos.x - at.x), std::abs(a->pos.y - at.y), std::abs(a->pos.z - at.z)}) < 1500)
            return a;
    }
    return nullptr;
}

SH_TEST(an_edited_level_is_played) {
    const DataSource data = test::disc_source();
    const auto doc = document_of(data, "SPORT1");
    // A deck in the air, the start point up there, and an enemy in sight of it: none appears close to a player.
    // Far from the ship that brings him: its script would take him along.
    const Vec3i deck{4000, -4000, 22000};
    const Vec3i item{deck.x + 500, deck.y, deck.z + 4000};
    {
        Document::Edit edit(*doc, "deck");
        Shape shape;
        shape.like.colours.fill({90, 90, 90});
        add_box(*doc, shape, {deck.x - 1000, deck.y + 200, deck.z - 1000},
                {deck.x + 1000, deck.y + 400, deck.z + 1000});
        doc->change<Start>(0).position = deck;
        Id like = kNone;
        doc->placements().each([&](Id id, const Placement& p) {
            if (like == kNone && p.object == "EYEBOT") like = id;
        });
        SH_CHECK(like != kNone);
        Placement one = doc->placements()[like];
        one.move_to(item);
        one.clear(fmt::placement_parameter::kVisibilityGroup);
        doc->add(one);
    }
    const LevelTable table(data);
    for (const bool changed : {true, false}) {
        World world(changed ? with_files(data, files_of(data, *doc)) : data);
        levels(world).begin_level(table.number("SPORT1"));
        for (int i = 0; i < 90; ++i) world.tick({});
        const Vec3i at = world.actor(world.player(0).actor)->pos;
        std::printf("  he stands at %d %d %d\n", at.x, at.y, at.z);
        SH_CHECK((std::abs(at.y - (deck.y + 200)) < 60) == changed);
        SH_CHECK((placed_near(world, item) != nullptr) == changed);
        if (changed) SH_CHECK(doc->undo());
    }
}

SH_TEST(a_new_level_is_played) {
    const DataSource data = test::disc_source();
    const auto doc = new_document("MYLEVEL");
    auto files = files_of(data, *doc);
    const LevelTable table(data);
    open::LevelList list{{table.levels().begin(), table.levels().end()}, table.links()};
    list.levels.push_back({50, "MYLEVEL", {"MY LEVEL"}, "SPORT1", {}});
    files["convert/levels.json"] = open::write_level_list(list);
    World world(with_files(data, std::move(files)));
    const LevelTable now(world.data());
    SH_CHECK(now.number("MYLEVEL") == 50);
    levels(world).begin_level(50);
    for (int i = 0; i < 240; ++i) world.tick({});
    const Actor* body = world.actor(world.player(0).actor);
    SH_CHECK(body != nullptr);
    const Vec3i start = doc->starts()[0].position;
    std::printf("  he stands at %d %d %d, health %d\n", body->pos.x, body->pos.y, body->pos.z, body->health);
    SH_CHECK(std::abs(body->pos.x - start.x) < 50 && std::abs(body->pos.y) < 60 &&
             std::abs(body->pos.z - start.z) < 50);
    SH_CHECK(body->health > 0 && levels(world).finished() == 0);
}

// The scripts of a soldier are in items that no script of a new level loads.
SH_TEST(scripts_of_placements_come_by_themselves) {
    const DataSource data = test::disc_source();
    const Knowledge knowledge(data, 50);
    SH_CHECK(knowledge.character("COP") != nullptr && knowledge.character("COP")->in_table);
    SH_CHECK(knowledge.script("COP") != nullptr);

    const auto doc = new_document("MYLEVEL");
    {
        Document::Edit edit(*doc, "cop");
        Placement cop;
        cop.object = cop.script = "COP";
        const Vec3i start = doc->starts()[0].position;
        cop.move_to({start.x + 1500, start.y, start.z});
        doc->add(cop);
    }
    auto files = files_of(data, *doc);
    const LevelTable table(data);
    open::LevelList list{{table.levels().begin(), table.levels().end()}, table.links()};
    list.levels.push_back({50, "MYLEVEL", {"MY LEVEL"}, "SPORT1", {}});
    files["convert/levels.json"] = open::write_level_list(list);
    World world(with_files(data, std::move(files)));
    levels(world).begin_level(50);
    bool runs = false;
    for (int i = 0; i < 300 && !runs; ++i) {
        world.tick({});
        ScriptSystem& scripts = world.scripts();
        for (s32 n = scripts.first_script(); n != 0 && !runs; n = scripts.scripts().find(n)->next) {
            const ScriptInstance& script = *scripts.scripts().find(n);
            runs = script.module != 0 &&
                   scripts.library().item(script.module).entries[static_cast<std::size_t>(script.entry)].name ==
                       Name8("COP");
        }
    }
    SH_CHECK(runs);
}

// The level's file only has the sizes of its own pictures. The second time it is written, those of other levels must
// not be lost.
SH_TEST(pictures_of_other_levels_keep_their_size) {
    const DataSource data = test::disc_source();
    auto doc = new_document("MYLEVEL");
    {
        Document::Edit edit(*doc, "picture");
        const Id picture = doc->add(TextureEntry{"ture/h2o", picture_by_name(data, "ture/h2o", 64, 32)});
        Polygons all;
        doc->polygons().each([&](Id id, const Polygon&) { all.push_back(id); });
        set_texture(*doc, all, picture);
    }
    for (int round = 0; round < 3; ++round) {
        auto files = files_of(data, *doc);
        const LevelTable table(data);
        open::LevelList list{{table.levels().begin(), table.levels().end()}, table.links()};
        list.levels.push_back({50, "MYLEVEL", {"MY LEVEL"}, "SPORT1", {}});
        files["convert/levels.json"] = open::write_level_list(list);
        doc = document_of(with_files(data, std::move(files)), "MYLEVEL");
        const Id picture = doc->texture_by_name("ture/h2o");
        SH_CHECK(picture != kNone && doc->textures()[picture].width() == 64 && doc->textures()[picture].height() == 32);
        bool laid = true;
        doc->polygons().each([&](Id, const Polygon& p) { laid = laid && !(p.uv[0] == p.uv[1] && p.uv[1] == p.uv[2]); });
        SH_CHECK(laid);
    }
}

}  // namespace
