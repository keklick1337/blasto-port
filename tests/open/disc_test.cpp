// Every level and model of the disc is written as an open file and read again: nothing may be lost.

#include "formats/open/level.h"
#include "formats/open/level_build.h"
#include "formats/open/placement.h"
#include "formats/open/polygon_kind.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"
#include "framework/disc_data.h"
#include "framework/sh_test.h"
#include "open/support.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace fmt = blasto::fmt;
using namespace blasto;

std::vector<std::uint8_t> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// The files of the archive with this extension below LEVEL1.
std::vector<fs::path> archive_files(const std::string& extension) {
    const fs::path root = test::disc_files(BL_WORK_DIR) / "LEVEL1";
    std::error_code error;
    if (!fs::is_directory(root, error)) SH_SKIP("no files of the disc (BLASTO_DATA made with --raw)");
    std::vector<fs::path> out;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (entry.path().extension() == extension) out.push_back(entry.path());
    }
    return out;
}

SH_TEST(disc_placements) {
    std::size_t files = 0, placements = 0;
    for (const fs::path& path : archive_files(".NMC")) {
        const auto original = fmt::parse_nmc(read_file(path));
        if (!original) continue;
        const auto again = open::read_placement(open::write_placement(original.value()));
        if (!again) std::printf("    %s: %s\n", path.filename().c_str(), again.error().c_str());
        SH_CHECK(again && again.value() == original.value());
        const auto back = fmt::parse_nmc(fmt::write_nmc(original.value()));
        SH_CHECK(back && back.value() == original.value());
        ++files;
        placements += original.value().placements.size();
    }
    std::printf("    %zu files with %zu placements\n", files, placements);
    SH_CHECK(files == 15);
}

// What the game, the view and the scripts read of a model. The pixels are in the pictures.
bool same_model(const fmt::StaticModel& a, const fmt::StaticModel& b) {
    const auto same_size = [](const fmt::Texture& x, const fmt::Texture& y) {
        return x.name == y.name && x.width == y.width && x.height == y.height && x.bits == y.bits;
    };
    return a.box_size == b.box_size && a.box_min == b.box_min && a.position == b.position &&
           a.uses_level_textures == b.uses_level_textures && a.polygons == b.polygons &&
           a.texture_name_indices == b.texture_name_indices && a.effect_names == b.effect_names &&
           a.file_bytes == b.file_bytes &&
           std::equal(a.textures.begin(), a.textures.end(), b.textures.begin(), b.textures.end(), same_size);
}

bool same_skin(const fmt::SkinModel& a, const fmt::SkinModel& b) {
    const auto same_size = [](const fmt::Texture& x, const fmt::Texture& y) {
        return x.name == y.name && x.width == y.width && x.height == y.height && x.bits == y.bits;
    };
    return a.frame_bytes == b.frame_bytes && a.frame_count == b.frame_count && a.bones == b.bones &&
           a.vertices == b.vertices && a.polygons == b.polygons && a.dropped_polygons == b.dropped_polygons &&
           a.frames == b.frames &&
           std::equal(a.textures.begin(), a.textures.end(), b.textures.begin(), b.textures.end(), same_size);
}

// "" or the first thing that differs.
std::string difference(const fmt::Level& a, const fmt::Level& b) {
    if (a.columns != b.columns || a.rows != b.rows || a.origin != b.origin || a.cell_width != b.cell_width ||
        a.cell_height != b.cell_height || a.cell_depth != b.cell_depth) {
        return "the grid";
    }
    for (std::size_t c = 0; c < a.cells.size(); ++c) {
        fmt::LevelCell x = a.cells[c], y = b.cells[c];
        if (x.polygons != y.polygons) return "the polygons of cell " + std::to_string(c);
        x.textures.clear(), y.textures.clear();
        if (x != y) return "cell " + std::to_string(c);
    }
    if (a.texture_names != b.texture_names) return "the names of textures";
    for (std::size_t i = 0; i < a.textures.size(); ++i) {
        const fmt::Texture &x = a.textures[i], &y = b.textures[i];
        if (x.name != y.name || x.width != y.width || x.height != y.height || x.bits != y.bits) {
            return "texture " + a.texture_names[i];
        }
    }
    if (a.effect_names != b.effect_names) return "the effects";
    if (a.marks != b.marks) return "the marks";
    if (a.links != b.links) return "the links";
    if (a.objects.size() != b.objects.size()) return "the objects";
    for (std::size_t i = 0; i < a.objects.size(); ++i) {
        const fmt::LevelObject &x = a.objects[i], &y = b.objects[i];
        if (x.name != y.name || x.script != y.script || x.activation_distance != y.activation_distance ||
            x.first_mark != y.first_mark || x.mark_count != y.mark_count || x.position != y.position ||
            !same_model(x.model, y.model)) {
            return "object " + x.name;
        }
    }
    return {};
}

struct Known {
    std::string name;
    fmt::Level level;
    std::vector<std::uint8_t> glb;
};

const std::vector<Known>& disc_levels_once() {
    static const std::vector<Known> levels = [] {
        std::vector<Known> out;
        for (const fs::path& path : archive_files(".BLF")) {
            auto level = fmt::parse_blf(read_file(path));
            if (!level) continue;
            const std::string name = path.stem().string();
            auto glb = open::write_level(level.value(), {"../textures/LEVEL1/BLF/" + name + "/", name, {}});
            if (!glb) std::printf("    %s: %s\n", name.c_str(), glb.error().c_str());
            SH_CHECK(glb);
            out.push_back({name, std::move(level.value()), std::move(glb.value())});
        }
        return out;
    }();
    return levels;
}

SH_TEST(disc_levels) {
    std::size_t bytes = 0;
    for (const Known& known : disc_levels_once()) {
        bytes += known.glb.size();
        open::Report report;
        const auto again = open::read_level(known.glb, {{}, &report});
        const std::string wrong = again ? difference(known.level, again.value()) : again.error();
        if (!wrong.empty()) std::printf("    %s: %s\n", known.name.c_str(), wrong.c_str());
        SH_CHECK(wrong.empty() && report.exact);
    }
    std::printf("    %zu levels, %.1f MB\n", disc_levels_once().size(), static_cast<double>(bytes) / 1e6);
    SH_CHECK(disc_levels_once().size() == 35);
}

// Without the exact numbers: how near does the build come to the original's? Compared are the lists of the cells, as
// sets, since the order inside of equal heights is anybody's.
SH_TEST(disc_levels_derived) {
    std::size_t all = 0, missing = 0, extra = 0, planes = 0, normals = 0;
    for (const Known& known : disc_levels_once()) {
        open::Report report;
        const auto again = open::read_level(test::without_exact(known.glb), {{}, &report});
        if (!again) std::printf("    %s: %s\n", known.name.c_str(), again.error().c_str());
        SH_CHECK(again && !report.exact);
        const fmt::Level &a = known.level, &b = again.value();
        SH_CHECK(a.columns == b.columns && a.rows == b.rows && a.origin == b.origin && a.marks == b.marks);
        SH_CHECK(a.objects.size() == b.objects.size() && a.links.size() == b.links.size());
        SH_CHECK(a.texture_names == b.texture_names && a.effect_names == b.effect_names);
        for (std::size_t i = 0; i < a.objects.size(); ++i) {
            // How near the player must be for it to be there comes from the box.
            SH_CHECK(open::is_about(a.objects[i].model.box_size, b.objects[i].model.box_size));
        }
        for (const std::string& note : report.notes) std::printf("    %s: %s\n", known.name.c_str(), note.c_str());
        using Key = std::array<std::int32_t, 13>;
        const auto key_of = [](const fmt::StaticPolygon& p) {
            Key key{};
            for (std::size_t i = 0; i < 3; ++i) {
                key[i * 3] = p.vertices[i].x, key[i * 3 + 1] = p.vertices[i].y, key[i * 3 + 2] = p.vertices[i].z;
            }
            key[9] = p.flags & ~open::kUnreadFlag;
            key[10] = static_cast<std::int32_t>(p.type) << 8 | static_cast<std::int32_t>(p.visible);
            key[11] = p.instance << 8 | p.part;
            key[12] = p.visible ? p.texture << 8 | p.colours[0].r : 0;
            return key;
        };
        for (std::size_t c = 0; c < a.cells.size(); ++c) {
            std::multimap<Key, const fmt::StaticPolygon*> left;
            for (const auto& p : b.cells[c].polygons) left.emplace(key_of(p), &p);
            for (const auto& p : a.cells[c].polygons) {
                ++all;
                const auto it = left.find(key_of(p));
                if (it == left.end()) {
                    ++missing;
                    continue;
                }
                const int word = static_cast<std::int16_t>(it->second->plane_word - p.plane_word);
                planes += word < -2 || word > 2;
                const auto far = [](int x, int y) { return std::abs(x - y) > 0x400; };
                normals += far(it->second->normal.x, p.normal.x) || far(it->second->normal.y, p.normal.y) ||
                           far(it->second->normal.z, p.normal.z);
                left.erase(it);
            }
            extra += left.size();
        }
    }
    std::printf("    %zu polygons: %zu missing, %zu extra, %zu planes and %zu normals off\n", all, missing, extra,
                planes, normals);
    SH_CHECK(missing * 500 < all && extra * 400 < all && planes * 500 < all && normals * 500 < all);
}

SH_TEST(disc_static_models) {
    std::size_t files = 0, bytes = 0, off = 0, polygons = 0;
    for (const fs::path& path : archive_files(".BLO")) {
        const auto original = fmt::parse_blo(read_file(path));
        if (!original) continue;
        const fmt::StaticModel& a = original.value();
        const std::string name = path.stem().string();
        const auto glb = open::write_static_model(a, {"../textures/LEVEL1/BLO/" + name + "/", name, {}});
        SH_REQUIRE(glb);
        SH_CHECK(!open::has_skin(glb.value()));
        ++files, bytes += glb.value().size();
        const auto again = open::read_static_model(glb.value());
        if (!again) std::printf("    %s: %s\n", name.c_str(), again.error().c_str());
        SH_CHECK(again && same_model(a, again.value()));
        // Without the exact numbers the polygons are the same but for a step of the normal.
        open::Report report;
        const auto derived = open::read_static_model(test::without_exact(glb.value()), {{}, &report});
        if (!derived) std::printf("    %s: %s\n", name.c_str(), derived.error().c_str());
        SH_REQUIRE(derived);
        for (const std::string& note : report.notes) std::printf("    %s: %s\n", name.c_str(), note.c_str());
        polygons += a.polygons.size();
        const fmt::StaticModel& b = derived.value();
        SH_CHECK(open::is_about(a.box_size, b.box_size));
        std::multimap<std::array<std::int32_t, 12>, int> left;
        const auto key_of = [](const fmt::StaticPolygon& p) {
            std::array<std::int32_t, 12> key{};
            for (std::size_t i = 0; i < 3; ++i) {
                key[i * 3] = p.vertices[i].x, key[i * 3 + 1] = p.vertices[i].y, key[i * 3 + 2] = p.vertices[i].z;
            }
            key[9] = p.flags & ~open::kUnreadFlag;
            key[10] = p.texture << 9 | static_cast<int>(p.type) << 1 | p.translucent;
            key[11] = p.colours[1].g << 16 | p.uv[2].u << 8 | p.uv[2].v;
            return key;
        };
        for (const auto& p : b.polygons) left.emplace(key_of(p), 0);
        for (const auto& p : a.polygons) {
            const auto it = left.find(key_of(p));
            if (it != left.end()) {
                left.erase(it);
            } else {
                ++off;
            }
        }
    }
    std::printf("    %zu models, %.1f MB; without exact numbers %zu of %zu polygons are not there\n", files,
                static_cast<double>(bytes) / 1e6, off, polygons);
    SH_CHECK(files == 73);
    SH_CHECK(off * 50 < polygons);
}

SH_TEST(disc_skin_models) {
    std::size_t files = 0, bytes = 0, keys = 0, turned = 0, moved = 0, vertices = 0, beside = 0;
    double worst = 0;
    for (const fs::path& path : archive_files(".BOF")) {
        const auto original = fmt::parse_bof(read_file(path));
        if (!original) continue;
        const fmt::SkinModel& a = original.value();
        const std::string name = path.stem().string();
        const auto glb = open::write_skin_model(a, {"../textures/LEVEL1/BOF/" + name + "/", name, {}});
        if (!glb) std::printf("    %s: %s\n", name.c_str(), glb.error().c_str());
        SH_REQUIRE(glb);
        SH_CHECK(open::has_skin(glb.value()));
        ++files, bytes += glb.value().size();
        const auto again = open::read_skin_model(glb.value());
        SH_REQUIRE(again);
        SH_CHECK(same_skin(a, again.value()));

        open::Report report;
        const auto derived = open::read_skin_model(test::without_exact(glb.value()), {{}, &report});
        if (!derived) std::printf("    %s: %s\n", name.c_str(), derived.error().c_str());
        SH_REQUIRE(derived);
        for (const std::string& note : report.notes) std::printf("    %s: %s\n", name.c_str(), note.c_str());
        const fmt::SkinModel& b = derived.value();
        SH_CHECK(a.frame_count == b.frame_count && a.polygons.size() == b.polygons.size());
        SH_REQUIRE(a.bones.size() == b.bones.size() && a.frame_count == b.frame_count);
        SH_CHECK(a.textures.size() == b.textures.size());
        std::map<int, std::size_t> by_number;
        for (std::size_t i = 0; i < b.bones.size(); ++i) by_number[b.bones[i].number] = i;
        for (std::int32_t f = 0; f < a.frame_count; ++f) {
            const auto x = fmt::pose(a, f, f, 0), y = fmt::pose(b, f, f, 0);
            for (std::size_t i = 0; i < x.size(); ++i) {
                SH_REQUIRE(by_number.contains(a.bones[i].number));
                const fmt::BoneTransform& other = y[by_number[a.bones[i].number]];
                double turn = 0, move = 0;
                for (std::size_t r = 0; r < 3; ++r) {
                    move = std::max(move, std::abs(double(x[i].translation[r]) - other.translation[r]));
                    for (std::size_t c = 0; c < 3; ++c) {
                        turn = std::max(turn, std::abs(double(x[i].rotation[r][c]) - other.rotation[r][c]));
                    }
                }
                ++keys, turned += turn > 0.01, moved += move > 2, worst = std::max(worst, move);
            }
        }
        std::multimap<std::array<int, 4>, int> left;
        for (const auto& v : b.vertices) {
            left.emplace(std::array<int, 4>{b.bones[v.bone].number, v.position.x, v.position.y, v.position.z}, 0);
        }
        for (const auto& p : a.polygons) {
            for (const auto i : p.vertices) {
                const auto& v = a.vertices[i];
                ++vertices;
                beside += !left.contains({a.bones[v.bone].number, v.position.x, v.position.y, v.position.z});
            }
        }
    }
    std::printf(
        "    %zu models, %.1f MB; without exact numbers: of %zu bone keys %zu turned, %zu moved (at most %.1f), "
        "%zu of %zu corners beside\n",
        files, static_cast<double>(bytes) / 1e6, keys, turned, moved, worst, beside, vertices);
    SH_CHECK(files == 86);
    SH_CHECK(turned * 1000 < keys && moved * 1000 < keys && beside * 100 < vertices);
}

}  // namespace
