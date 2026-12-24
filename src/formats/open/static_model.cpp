#include "formats/open/static_model.h"

#include "formats/common/json.h"
#include "formats/open/exact_part.h"
#include "formats/open/exact_polygons.h"
#include "formats/open/json_fields.h"
#include "formats/open/named_lists.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace blasto::open {
namespace {

namespace gltf = sh::gltf;
using fmt::StaticPolygon;
using fmt::Vec3i;

constexpr std::string_view kInfoKey = "blasto_model";
constexpr std::int64_t kInfoVersion = 1;
constexpr std::uint32_t kExactVersion = 1;
constexpr std::size_t kEffects = 16;

std::string info_text(const fmt::StaticModel& model) {
    sh::json::Writer json;
    json.begin_object().member("version", kInfoVersion);
    write_list(json, "box_size", model.box_size);
    write_list(json, "box_min", model.box_min);
    if (const Vec3i size = measured_size(model); !is_about(size, model.box_size)) write_list(json, "measured", size);
    write_list(json, "position", model.position);
    json.member("level_textures", model.uses_level_textures);
    json.key("textures").begin_array();
    for (std::size_t i = 0; i < model.textures.size(); ++i) {
        const fmt::Texture& texture = model.textures[i];
        json.begin_object().member("name", texture.name);
        write_list(json, "size", {texture.width, texture.height, texture.bits});
        json.member("index", model.texture_name_indices[i]).end_object();
    }
    json.end_array();
    json.key("effects").begin_array();
    for (const std::string& name : model.effect_names) json.value(name);
    json.end_array();
    json.member("bytes", model.file_bytes).end_object();
    return json.take();
}

struct Info {
    fmt::StaticModel model;  // without polygons
    Vec3i measured;          // the size of the polygons where it is not the box
};

sh::Result<Info> read_info(const std::string& text) {
    using Out = sh::Result<Info>;
    const auto parsed = sh::json::parse(text);
    if (!parsed) return Out::fail(parsed.error());
    JsonErrors errors;
    const JsonFields fields(
        parsed.value(), errors,
        {"version", "box_size", "box_min", "measured", "position", "level_textures", "textures", "effects", "bytes"});
    std::int64_t version = 0;
    fields.integer("version", version);
    if (version != kInfoVersion) return Out::fail("made for another version of the game");
    Info info;
    fmt::StaticModel& model = info.model;
    fields.vector("measured", info.measured);
    fields.vector("box_size", model.box_size);
    fields.vector("box_min", model.box_min);
    fields.vector("position", model.position);
    fields.flag("level_textures", model.uses_level_textures);
    fields.integer("bytes", model.file_bytes);
    if (const auto* list = fields.find("textures")) {
        for (const auto& value : list->array()) {
            const JsonFields texture(value, errors, {"name", "size", "index"});
            fmt::Texture& to = model.textures.emplace_back();
            texture.text("name", to.name, 256);
            std::array<std::uint16_t, 3> size{};
            texture.integers("size", size);
            to.width = size[0], to.height = size[1], to.bits = static_cast<std::uint8_t>(size[2]);
            texture.integer("index", model.texture_name_indices.emplace_back());
        }
    }
    if (const auto* list = fields.find("effects")) {
        for (const auto& value : list->array()) model.effect_names.push_back(value.string());
    }
    return errors.ok() ? Out::ok(std::move(info)) : Out::fail(errors.message());
}

Info known_model(const gltf::ReadFile& file) {
    for (const gltf::ReadNode& node : file.nodes) {
        const std::string text = extras_text(node.extras, kInfoKey);
        if (text.empty()) continue;
        if (auto info = read_info(text)) return std::move(info.value());
    }
    Info info;
    info.model.effect_names.assign(kEffects, {});
    return info;
}

}  // namespace

sh::Result<std::vector<std::uint8_t>> write_static_model(const fmt::StaticModel& model, const WriteOptions& options) {
    if (model.textures.size() != model.texture_name_indices.size()) {
        return sh::Result<std::vector<std::uint8_t>>::fail("the model is not whole");
    }
    PictureTable pictures;
    pictures.names = picture_names(model.textures);
    for (std::size_t i = 0; i < model.textures.size(); ++i) {
        pictures.pictures.push_back(
            {options.texture_folder + pictures.names[i] + ".png", {model.textures[i].width, model.textures[i].height}});
    }
    gltf::Document document;
    document.scene_name = options.name;
    MeshWriter writer(document, pictures);
    std::vector<std::uint32_t> order;
    gltf::Node node;
    node.name = options.name;
    node.mesh = writer.add(options.name, loose_of(model), model.effect_names, order);
    node.extras = "{" + sh::json::quote(kInfoKey) + ":" + sh::json::quote(info_text(model)) + "}";
    document.nodes.push_back(std::move(node));
    document.scene_roots = {0};
    ByteWriter exact;
    exact.u32(kExactVersion);
    write_exact_polygons(exact, model, order);
    document.blobs.push_back(exact_blob(exact.take()));
    auto glb = gltf::write_glb(document);
    if (glb) seal(glb.value());
    return glb;
}

sh::Result<fmt::StaticModel> read_static_model(fmt::Bytes glb, const ReadOptions& options) {
    using Out = sh::Result<fmt::StaticModel>;
    const fmt::Bytes exact = exact_numbers(glb);
    const auto opened = gltf::ReadFile::open(glb, !exact.empty());
    if (!opened) return Out::fail(opened.error());
    gltf::ReadFile& file = *opened.value();
    if (!file.skins.empty()) return Out::fail("it has bones");
    Info info = known_model(file);
    fmt::StaticModel& model = info.model;

    std::vector<std::string> names = picture_names(model.textures);
    std::vector<PictureSize> sizes;
    for (const fmt::Texture& texture : model.textures) sizes.push_back({texture.width, texture.height});
    std::vector<int> meshes;
    for (const gltf::ReadNode& node : file.nodes) meshes.push_back(node.mesh);
    const std::vector<MaterialUse> uses =
        NamedLists(names, sizes, options.find_picture, options.report).uses_of(file, meshes, model.effect_names);
    std::vector<LoosePolygon> loose;
    for (const gltf::ReadNode& node : file.nodes) {
        if (node.mesh < 0) continue;
        const auto done = read_mesh(file, file.meshes[static_cast<std::size_t>(node.mesh)],
                                    exact.empty() ? &node.world : nullptr, uses, loose, options.report);
        if (!done) return Out::fail(done.error());
    }
    if (!exact.empty()) {
        const fmt::DataView view(exact);
        std::int64_t at = 4;
        if (view.u32(0) != kExactVersion || !read_exact_polygons(view, at, loose, {}, model.polygons)) {
            return Out::fail("its exact numbers are damaged");
        }
        if (options.report != nullptr) options.report->exact = true;
        return Out::ok(std::move(model));
    }

    note_lost_colours(file, kInfoKey, options.report);
    if (!file.animations.empty() && options.report != nullptr) {
        options.report->note("its animation is not used: a model that moves needs bones");
    }
    add_new_pictures(names, sizes, model.textures);
    model.texture_name_indices.resize(model.textures.size(), 0);
    for (const LoosePolygon& from : loose) {
        if (!from.polygon.visible) continue;
        StaticPolygon& polygon = model.polygons.emplace_back(from.polygon);
        if (polygon.type == fmt::PolygonType::Water) polygon.type = fmt::PolygonType::TexturedGouraud;
        if (const auto wrong = set_vertices(polygon, from.corners, {})) return Out::fail(*wrong);
    }
    constexpr std::size_t kMostPolygons = 20'000;
    if (model.polygons.size() > kMostPolygons) return Out::fail("it has more than 20000 triangles");
    if (const auto built = rebuild_model(model, options.report, info.measured); !built) return Out::fail(built.error());
    return Out::ok(std::move(model));
}

}  // namespace blasto::open
