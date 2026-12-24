#include "check.h"

#include "formats/blasto/texture.h"
#include "formats/common/json.h"
#include "formats/gltf/gltf_reader.h"
#include "formats/open/key_demo.h"
#include "formats/open/level.h"
#include "formats/open/level_list.h"
#include "formats/open/placement.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <span>

namespace blasto::convert {
namespace {

namespace fs = std::filesystem;

void say(const char* label, const std::string& text) { std::printf("  %-9s %s\n", label, text.c_str()); }

std::string joined(const std::set<std::string>& words) {
    std::string out;
    for (const std::string& word : words) out += (out.empty() ? "" : ", ") + word;
    return out.empty() ? "none" : out;
}

std::string metres(std::int32_t units) {
    constexpr double kUnits = 256;
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", units / kUnits);
    return text;
}

struct Counts {
    std::size_t shown = 0, walls = 0, water = 0;
    std::set<std::string> effects;
    std::set<std::string> pictures;

    void add(const fmt::StaticPolygon& polygon, const fmt::Level& level) {
        const std::vector<std::string>& names = level.effect_names;
        add_picture(polygon, level);
        ++(!polygon.visible ? walls : polygon.type == fmt::PolygonType::Water ? water : shown);
        const int effect = polygon.effect();
        if (effect > 0 && static_cast<std::size_t>(effect) <= names.size()) {
            effects.insert(names[static_cast<std::size_t>(effect - 1)]);
        }
    }
    // Only what a polygon shows: the levels of the disc list pictures that nobody has.
    void add_picture(const fmt::StaticPolygon& polygon, const fmt::Level& level) {
        const auto texture = static_cast<std::size_t>(polygon.texture);
        if (polygon.visible && polygon.texture >= 0 && texture < level.texture_names.size()) {
            pictures.insert(level.texture_names[texture]);
        }
    }
};

// The highest floor below a place: what a player who appears there falls on.
std::optional<std::int32_t> floor_below(const fmt::Level& level, const fmt::Vec3i& place) {
    constexpr std::int32_t kInside = 256;  // a start may be a little below its floor
    std::optional<std::int32_t> best;
    for (const fmt::LevelCell& cell : level.cells) {
        for (const fmt::StaticPolygon& polygon : cell.polygons) {
            // Normals point into the solid, so that of a floor points down, and y grows downwards.
            if (!polygon.collides() || polygon.type == fmt::PolygonType::Water || polygon.normal.y <= 0) continue;
            std::array<double, 3> x{}, y{}, z{};
            for (std::size_t i = 0; i < 3; ++i) {
                x[i] = polygon.vertices[i].x + cell.origin_x - place.x;
                y[i] = polygon.vertices[i].y;
                z[i] = polygon.vertices[i].z + cell.origin_z - place.z;
            }
            const double a = x[1] * z[2] - x[2] * z[1], b = x[2] * z[0] - x[0] * z[2], c = x[0] * z[1] - x[1] * z[0];
            const double area = a + b + c;
            if (area == 0 || a * area < 0 || b * area < 0 || c * area < 0) continue;
            const auto height = static_cast<std::int32_t>((a * y[0] + b * y[1] + c * y[2]) / area);
            if (height >= place.y - kInside && (!best || height < *best)) best = height;
        }
    }
    return best;
}

void check_pictures(const std::set<std::string>& names, const open::FindPicture& find, bool& good) {
    std::set<std::string> missing;
    for (const std::string& name : names) {
        if (!name.empty() && !find(name)) missing.insert(fmt::texture_file_name(name) + ".png");
    }
    say("pictures", std::to_string(names.size()) + (missing.empty() ? "" : ", not found: " + joined(missing)));
    good = good && missing.empty();
}

void check_starts(const fmt::Level& level, const fs::path& path) {
    fs::path beside = path;
    beside.replace_extension(".json");
    const auto bytes = read_file(beside);
    if (!bytes) {
        say("starts",
            "no " + beside.filename().string() + " beside it: the level is a part of others, or not finished");
        return;
    }
    const auto placement = open::read_placement({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    if (!placement) {
        say("starts", beside.filename().string() + ": " + placement.error());
        return;
    }
    std::set<std::string> things;
    for (const fmt::Placement& thing : placement.value().placements) things.insert(thing.object);
    say("things", std::to_string(placement.value().placements.size()) + ": " + joined(things));
    const auto& starts = placement.value().starts;
    for (std::size_t i = 0; i < starts.size(); ++i) {
        if (starts[i].position == fmt::Vec3i{} && i != 0) continue;  // as in most levels of the disc
        const auto floor = floor_below(level, starts[i].position);
        say("start", std::to_string(i) + ": " +
                         (floor ? metres(*floor - starts[i].position.y) + " m above a floor"
                                : "no floor below it in this file"));
    }
}

bool check_level(const fs::path& path, fmt::Bytes glb, const open::FindPicture& find, open::Report& report) {
    const auto level = open::read_level(glb, {find, &report});
    if (!level) return say("ERROR", level.error()), false;
    const fmt::Level& file = level.value();
    bool good = true;
    say("numbers", report.exact ? "exact: as this program wrote them" : "computed: made or changed in another program");
    say("size", std::to_string(file.columns) + " x " + std::to_string(file.rows) + " cells of 16 m");
    Counts counts;
    for (const fmt::LevelCell& cell : file.cells) {
        for (const fmt::StaticPolygon& polygon : cell.polygons) counts.add(polygon, file);
    }
    say("polygons", std::to_string(counts.shown) + " shown, " + std::to_string(counts.walls) +
                        " invisible (with the copies in neighbour cells), " + std::to_string(counts.water) +
                        " of water");
    say("effects", joined(counts.effects));
    std::set<std::string> objects;
    for (const fmt::LevelObject& object : file.objects) {
        for (const fmt::StaticPolygon& polygon : object.model.polygons) counts.add_picture(polygon, file);
        objects.insert(object.name + (object.script.empty() ? "" : " (" + object.script + ")"));
    }
    say("objects", joined(objects));
    say("points", std::to_string(file.marks.size()) + " marks, " + std::to_string(file.links.size()) + " links");
    check_pictures(counts.pictures, find, good);
    check_starts(file, path);
    return good;
}

bool check_model(fmt::Bytes glb, const open::FindPicture& find, open::Report& report) {
    const auto model = open::read_static_model(glb, {find, &report});
    if (!model) return say("ERROR", model.error()), false;
    say("numbers", report.exact ? "exact: as this program wrote them" : "computed: made or changed in another program");
    const fmt::Vec3i& size = model.value().box_size;
    say("size", metres(size.x) + " x " + metres(size.y) + " x " + metres(size.z) + " m");
    say("polygons", std::to_string(model.value().polygons.size()));
    say("pictures", std::to_string(model.value().textures.size()));
    return true;
}

bool check_skin(fmt::Bytes glb, const open::FindPicture& find, open::Report& report) {
    const auto model = open::read_skin_model(glb, {find, &report});
    if (!model) return say("ERROR", model.error()), false;
    say("numbers", report.exact ? "exact: as this program wrote them" : "computed: made or changed in another program");
    std::set<std::string> bones;
    for (const fmt::Bone& bone : model.value().bones) bones.insert(std::to_string(bone.number) + " " + bone.name);
    say("bones", std::to_string(bones.size()) + ": " + joined(bones));
    say("frames", std::to_string(model.value().frame_count) + " (30 in a second)");
    say("polygons",
        std::to_string(model.value().polygons.size()) + ", corners " + std::to_string(model.value().vertices.size()));
    say("pictures", std::to_string(model.value().textures.size()));
    return true;
}

bool check_json(const fs::path& path, std::string_view text) {
    const auto is_said = [](const auto& result, const std::string& what) {
        say(result ? "good" : "ERROR", result ? what : result.error());
        return static_cast<bool>(result);
    };
    if (path.filename() == "levels.json") return is_said(open::read_level_list(text), "a list of levels");
    if (path.parent_path().filename() == "demos") return is_said(open::read_key_demo(text), "a demo");
    return is_said(open::read_placement(text), "what stands in a level");
}

}  // namespace

std::optional<std::vector<std::uint8_t>> read_file(const fs::path& path) {
    std::error_code error;
    const auto size = fs::is_regular_file(path, error) ? fs::file_size(path, error) : 0;
    std::ifstream in(path, std::ios::binary);
    if (!in || error || !fs::is_regular_file(path, error)) return std::nullopt;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
    return bytes;
}

fmt::Bytes bytes_of(const std::string& text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

Kind kind_of(const fs::path& path, fmt::Bytes glb) {
    if (open::has_skin(glb)) return Kind::SkinModel;
    const auto json = sh::gltf::glb_chunks(glb).json;
    const std::string_view text(reinterpret_cast<const char*>(json.data()), json.size());
    if (text.find("\"blasto_level\"") != text.npos) return Kind::Level;
    if (text.find("\"blasto_model\"") != text.npos) return Kind::StaticModel;
    return path.parent_path().filename() == "models" ? Kind::StaticModel : Kind::Level;
}

open::FindPicture pictures_for(const fs::path& path, Kind kind, const fs::path& data) {
    const char* folder = kind == Kind::Level ? "BLF" : kind == Kind::SkinModel ? "BOF" : "BLO";
    const std::string own = std::string("LEVEL1/") + folder + "/" + path.stem().string() + "/";
    std::vector<fs::path> places = {fs::absolute(path).parent_path().parent_path() / "textures" / own};
    if (!data.empty()) {
        for (const std::string& place : {own, std::string("LEVEL1/PRELOAD/"), std::string("LEVEL1/TIM/")}) {
            places.push_back(data / "textures" / place);
        }
        // The game takes a picture that a level does not have from any other.
        std::error_code error;
        for (const auto& level : fs::directory_iterator(data / "textures/LEVEL1/BLF", error)) {
            places.push_back(level.path());
        }
    }
    return [places = std::move(places)](std::string_view name) -> std::optional<open::Picture> {
        for (const fs::path& place : places) {
            const fs::path file = place / (fmt::texture_file_name(std::string(name)) + ".png");
            const auto bytes = read_file(file);
            const auto size = bytes ? open::png_size(*bytes) : std::nullopt;
            if (size) return open::Picture{file.string(), *size};
        }
        return std::nullopt;
    };
}

bool check(const fs::path& path, const fs::path& data) {
    std::printf("%s\n", path.string().c_str());
    const auto bytes = read_file(path);
    if (!bytes) return say("ERROR", "cannot be read"), false;
    if (path.extension() == ".json") {
        return check_json(path, {reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    }
    if (path.extension() != ".glb") return say("ERROR", "only .glb and .json can be checked"), false;
    const Kind kind = kind_of(path, *bytes);
    const open::FindPicture find = pictures_for(path, kind, data);
    open::Report report;
    say("kind", kind == Kind::Level ? "a level" : kind == Kind::SkinModel ? "a model with bones" : "a model");
    const bool good = kind == Kind::Level       ? check_level(path, *bytes, find, report)
                      : kind == Kind::SkinModel ? check_skin(*bytes, find, report)
                                                : check_model(*bytes, find, report);
    for (const std::string& note : report.notes) say("note", note);
    if (report.notes_left_out != 0) say("note", "and " + std::to_string(report.notes_left_out) + " more");
    return good;
}

}  // namespace blasto::convert
