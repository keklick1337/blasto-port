#include "formats/open/level.h"

#include "formats/common/json.h"
#include "formats/open/exact_part.h"
#include "formats/open/exact_polygons.h"
#include "formats/open/json_fields.h"
#include "formats/open/named_lists.h"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace blasto::open {
namespace {

namespace gltf = sh::gltf;
using fmt::StaticPolygon;
using fmt::Vec3i;

constexpr std::string_view kInfoKey = "blasto_level";  // of the root node's extras: a text with JSON in it
constexpr std::int64_t kInfoVersion = 1;
constexpr std::uint32_t kExactVersion = 1;
constexpr const char* kDamaged = "its exact numbers are damaged";
constexpr std::size_t kLevelEffects = 64, kObjectEffects = 16;

std::string two_digits(std::size_t number) { return (number < 10 ? "0" : "") + std::to_string(number); }

// "object 07 DOOR script:SLIDE path:5+3". The number keeps the order, which decides who is made first.
std::string object_name(const fmt::LevelObject& object, std::size_t number) {
    std::string name = "object " + two_digits(number) + " " + escaped_name(object.name);
    if (!object.script.empty()) name += " script:" + escaped_name(object.script);
    if (object.first_mark != 0 || object.mark_count != 0) {
        name += " path:" + std::to_string(object.first_mark) + "+" + std::to_string(object.mark_count);
    }
    return name;
}

// ---- What stands in the root node -----------------------------------------------------------------------------------

struct ObjectInfo {
    std::string name;
    std::string script;
    std::int32_t activation_distance = 0, first_mark = 0, mark_count = 0;
    bool level_textures = true;
    Vec3i box_size, box_min, measured;   // the last only where it is not the box
    std::vector<std::int16_t> textures;  // StaticModel::texture_name_indices
    std::vector<std::string> effects;
    std::int64_t file_bytes = 0;
    std::int32_t mesh = -1;
};

struct Info {
    std::int32_t columns = 0, rows = 0;
    Vec3i origin, cell;
    std::vector<fmt::Texture> textures;
    std::vector<PictureSize> sizes;  // of coordinates, for pictures that are elsewhere
    std::vector<std::string> effects;
    std::vector<Vec3i> marks;
    std::vector<fmt::LinkPoint> links;
    std::vector<std::int32_t> meshes;  // visible, walls, water
    std::vector<ObjectInfo> objects;
};

void write_texts(sh::json::Writer& json, std::string_view key, const std::vector<std::string>& texts) {
    json.key(key).begin_array();
    std::size_t used = texts.size();
    while (used > 0 && texts[used - 1].empty()) --used;
    for (std::size_t i = 0; i < used; ++i) json.value(texts[i]);
    json.end_array();
}

std::string info_text(const fmt::Level& level, const PictureTable& pictures, const std::vector<int>& meshes,
                      const std::vector<int>& object_meshes) {
    sh::json::Writer json;
    json.begin_object().member("version", kInfoVersion);
    write_list(json, "grid", {level.columns, level.rows});
    write_list(json, "origin", level.origin);
    write_list(json, "cell", {level.cell_width, level.cell_height, level.cell_depth});
    json.key("meshes").begin_array();
    for (const int mesh : meshes) json.value(mesh);
    json.end_array();
    json.key("textures").begin_array();
    for (std::size_t i = 0; i < level.texture_names.size(); ++i) {
        const fmt::Texture& texture = level.textures[i];
        json.begin_object().member("name", level.texture_names[i]);
        write_list(json, "size", {texture.width, texture.height, texture.bits});
        const PictureSize size = pictures.pictures[i].size;
        if (texture.width == 0 && size.width != 0) write_list(json, "elsewhere", {size.width, size.height});
        json.end_object();
    }
    json.end_array();
    write_texts(json, "effects", level.effect_names);
    json.key("marks").begin_array();
    for (const Vec3i& mark : level.marks) json.value(mark.x).value(mark.y).value(mark.z);
    json.end_array();
    json.key("links").begin_array();
    for (const fmt::LinkPoint& link : level.links) {
        json.value(link.position.x).value(link.position.y).value(link.position.z).value(link.id);
    }
    json.end_array();
    json.key("objects").begin_array();
    for (std::size_t i = 0; i < level.objects.size(); ++i) {
        const fmt::LevelObject& object = level.objects[i];
        const fmt::StaticModel& model = object.model;
        json.begin_object().member("name", object.name).member("script", object.script);
        json.member("activation_distance", object.activation_distance);
        write_list(json, "path", {object.first_mark, object.mark_count});
        write_list(json, "box_size", model.box_size);
        write_list(json, "box_min", model.box_min);
        if (const Vec3i size = measured_size(model); !is_about(size, model.box_size))
            write_list(json, "measured", size);
        json.member("level_textures", model.uses_level_textures);
        json.key("textures").begin_array();
        for (const std::int16_t texture : model.texture_name_indices) json.value(texture);
        json.end_array();
        write_texts(json, "effects", model.effect_names);
        json.member("bytes", model.file_bytes).member("mesh", object_meshes[i]).end_object();
    }
    json.end_array().end_object();
    return json.take();
}

void read_texts(const JsonFields& fields, std::string_view key, std::vector<std::string>& out, std::size_t count) {
    out.assign(count, {});
    const auto* list = fields.find(key);
    if (list == nullptr) return;
    for (std::size_t i = 0; i < list->array().size() && i < count; ++i) out[i] = list->array()[i].string();
}

std::vector<std::int32_t> read_numbers(const JsonFields& fields, std::string_view key) {
    std::vector<std::int32_t> out;
    if (const auto* list = fields.find(key)) {
        for (const auto& value : list->array()) out.push_back(fields.checked<std::int32_t>(value, key));
    }
    return out;
}

sh::Result<Info> read_info(const std::string& text) {
    using Out = sh::Result<Info>;
    const auto parsed = sh::json::parse(text);
    if (!parsed) return Out::fail(parsed.error());
    JsonErrors errors;
    const JsonFields fields(
        parsed.value(), errors,
        {"version", "grid", "origin", "cell", "meshes", "textures", "effects", "marks", "links", "objects"});
    Info info;
    std::int64_t version = 0;
    fields.integer("version", version);
    if (version != kInfoVersion) return Out::fail("made for another version of the game");
    std::array<std::int32_t, 2> grid{};
    fields.integers("grid", grid);
    info.columns = grid[0], info.rows = grid[1];
    fields.vector("origin", info.origin);
    fields.vector("cell", info.cell);
    info.meshes = read_numbers(fields, "meshes");
    if (const auto* list = fields.find("textures")) {
        for (const auto& value : list->array()) {
            const JsonFields texture(value, errors, {"name", "size", "elsewhere"});
            fmt::Texture& to = info.textures.emplace_back();
            texture.text("name", to.name, 256);
            std::array<std::uint16_t, 3> size{};
            texture.integers("size", size);
            to.width = size[0], to.height = size[1], to.bits = static_cast<std::uint8_t>(size[2]);
            std::array<std::uint16_t, 2> elsewhere = {size[0], size[1]};
            texture.integers("elsewhere", elsewhere);
            info.sizes.push_back({elsewhere[0], elsewhere[1]});
        }
    }
    read_texts(fields, "effects", info.effects, kLevelEffects);
    const std::vector<std::int32_t> marks = read_numbers(fields, "marks");
    for (std::size_t i = 0; i + 2 < marks.size(); i += 3) {
        info.marks.push_back({marks[i], marks[i + 1], marks[i + 2]});
    }
    const std::vector<std::int32_t> links = read_numbers(fields, "links");
    for (std::size_t i = 0; i + 3 < links.size(); i += 4) {
        info.links.push_back({{links[i], links[i + 1], links[i + 2]}, links[i + 3]});
    }
    if (const auto* list = fields.find("objects")) {
        for (const auto& value : list->array()) {
            const JsonFields object(value, errors,
                                    {"name", "script", "activation_distance", "path", "box_size", "box_min", "measured",
                                     "level_textures", "textures", "effects", "bytes", "mesh"});
            ObjectInfo& to = info.objects.emplace_back();
            object.text("name", to.name, 256);
            object.text("script", to.script, 256);
            object.integer("activation_distance", to.activation_distance);
            std::array<std::int32_t, 2> path{};
            object.integers("path", path);
            to.first_mark = path[0], to.mark_count = path[1];
            object.vector("box_size", to.box_size);
            object.vector("box_min", to.box_min);
            object.vector("measured", to.measured);
            object.flag("level_textures", to.level_textures);
            for (const std::int32_t number : read_numbers(object, "textures")) {
                to.textures.push_back(static_cast<std::int16_t>(number));
            }
            read_texts(object, "effects", to.effects, kObjectEffects);
            object.integer("bytes", to.file_bytes);
            object.integer("mesh", to.mesh);
        }
    }
    return errors.ok() ? Out::ok(std::move(info)) : Out::fail(errors.message());
}

// ---- Reading --------------------------------------------------------------------------------------------------------

class Reader {
public:
    Reader(gltf::ReadFile& file, const LevelReadOptions& options) : file_(file), options_(options) {}

    sh::Result<fmt::Level> exact(fmt::Bytes numbers) {
        const auto info = find_info();
        if (!info) return Out::fail(info.error());
        begin(info.value());
        const fmt::DataView view(numbers);
        if (view.u32(0) != kExactVersion) return Out::fail("made for another version of the game");
        std::int64_t at = 4;
        std::vector<LoosePolygon> loose;
        std::vector<MaterialUse> uses = materials(level_.effect_names, info.value().meshes);
        for (const std::int32_t mesh : info.value().meshes) {
            if (!read(mesh, uses, loose)) return Out::fail(error_);
        }
        for (std::size_t c = 0; c < level_.cells.size(); ++c) {
            fmt::LevelCell& cell = level_.cells[c];
            cell.column = static_cast<std::int32_t>(c) % level_.columns;
            cell.row = static_cast<std::int32_t>(c) / level_.columns;
            cell.origin_x = cell_block(level_.origin.x, level_.cell_width, cell.column);
            cell.origin_z = cell_block(level_.origin.z, level_.cell_depth, cell.row);
            if (!read_exact_polygons(view, at, loose, {cell.origin_x, 0, cell.origin_z}, cell.polygons))
                return Out::fail(kDamaged);
            for (const StaticPolygon& polygon : cell.polygons) {
                if (polygon.texture >= 0) cell.textures.push_back(polygon.texture);
            }
            std::sort(cell.textures.begin(), cell.textures.end());
            cell.textures.erase(std::unique(cell.textures.begin(), cell.textures.end()), cell.textures.end());
        }
        level_.marks = info.value().marks;
        level_.links = info.value().links;
        for (const ObjectInfo& from : info.value().objects) {
            fmt::LevelObject& object = level_.objects.emplace_back(new_object(from));
            loose.clear();
            uses = materials(object.model.effect_names, {from.mesh});
            if (!read(from.mesh, uses, loose)) return Out::fail(error_);
            if (!read_exact_polygons(view, at, loose, {}, object.model.polygons)) return Out::fail(kDamaged);
            for (const gltf::ReadNode& node : file_.nodes) {
                if (node.mesh != from.mesh) continue;
                object.position = to_units({node.translation[0], node.translation[1], node.translation[2]});
                break;
            }
            object.model.position = object.position;
        }
        if (view.overrun()) return Out::fail(kDamaged);
        if (options_.report != nullptr) options_.report->exact = true;
        return Out::ok(std::move(level_));
    }

    // From any file: the names of nodes and materials tell what is what.
    sh::Result<fmt::Level> derived() {
        if (const auto info = find_info()) {
            begin(info.value());
            level_.cells.clear();
            known_objects_ = info.value().objects;
        } else {
            level_.effect_names.assign(kLevelEffects, {});
        }
        note_lost_colours(file_, kInfoKey, options_.report);
        for (const gltf::ReadAnimation& animation : file_.animations) {
            note("the animation \"" + animation.name + "\" is not used: things in levels are moved by scripts");
            break;
        }
        // Whose mesh is whose: an object owns everything below its node.
        std::vector<int> owner(file_.nodes.size(), -1);
        for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
            int at = static_cast<int>(i);
            for (std::size_t steps = 0; at >= 0 && steps <= file_.nodes.size(); ++steps) {
                if (is_object(file_.nodes[static_cast<std::size_t>(at)])) owner[i] = at;
                at = file_.nodes[static_cast<std::size_t>(at)].parent;
            }
        }
        std::vector<LoosePolygon> loose;
        std::vector<int> meshes;
        for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
            if (owner[i] < 0) meshes.push_back(file_.nodes[i].mesh);
        }
        const std::vector<MaterialUse> uses = materials(level_.effect_names, meshes);
        bool any = false;
        for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
            const gltf::ReadNode& node = file_.nodes[i];
            if (owner[i] >= 0) continue;
            if (node.mesh >= 0) {
                any = true;
                if (!read(node.mesh, uses, loose, &node.world)) return Out::fail(error_);
            } else {
                read_point(node);
            }
        }
        if (!any) return Out::fail("there is no mesh in it");
        if (!finish_points()) return Out::fail(error_);
        for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
            if (owner[i] == static_cast<int>(i) && !read_object(static_cast<int>(i), owner)) return Out::fail(error_);
        }
        std::stable_sort(objects_.begin(), objects_.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& [number, object] : objects_) {
            level_.objects.push_back(std::move(object));
        }
        if (auto built = build_cells(level_, std::move(loose), options_.report); !built)
            return Out::fail(built.error());
        for (fmt::LevelObject& object : level_.objects) {
            if (object.model.box_min == Vec3i{}) object.model.box_min = level_.origin;
        }
        return Out::ok(std::move(level_));
    }

private:
    using Out = sh::Result<fmt::Level>;

    void note(std::string text) {
        if (options_.report != nullptr) options_.report->note(std::move(text));
    }
    bool fail(std::string text) {
        error_ = std::move(text);
        return false;
    }

    sh::Result<Info> find_info() const {
        for (const gltf::ReadNode& node : file_.nodes) {
            const std::string text = extras_text(node.extras, kInfoKey);
            if (!text.empty()) return read_info(text);
        }
        return sh::Result<Info>::fail("no information about the level");
    }

    void begin(const Info& info) {
        level_.columns = info.columns;
        level_.rows = info.rows;
        level_.origin = info.origin;
        level_.cell_width = info.cell.x;
        level_.cell_height = info.cell.y;
        level_.cell_depth = info.cell.z;
        constexpr std::int32_t kMaxCells = 4096;
        if (level_.columns < 1 || level_.rows < 1 || level_.columns > kMaxCells || level_.rows > kMaxCells ||
            level_.columns * level_.rows > kMaxCells || level_.cell_width != 4096 || level_.cell_depth != 4096) {
            level_.columns = level_.rows = 0;
        }
        level_.cells.resize(static_cast<std::size_t>(level_.columns * level_.rows));
        for (const fmt::Texture& texture : info.textures) level_.texture_names.push_back(texture.name);
        level_.textures = info.textures;
        for (fmt::Texture& texture : level_.textures) {
            if (texture.width == 0) texture.name.clear();
        }
        sizes_ = info.sizes;
        level_.effect_names = info.effects;
    }

    fmt::LevelObject new_object(const ObjectInfo& from) const {
        fmt::LevelObject object;
        object.name = from.name;
        object.script = from.script;
        object.activation_distance = from.activation_distance;
        object.first_mark = from.first_mark;
        object.mark_count = from.mark_count;
        object.model.box_size = from.box_size;
        object.model.box_min = from.box_min;
        object.model.uses_level_textures = from.level_textures;
        object.model.effect_names = from.effects;
        object.model.effect_names.resize(kObjectEffects);
        object.model.file_bytes = from.file_bytes;
        set_textures(object.model, from.textures);
        return object;
    }

    // The pictures of an object are those of the level.
    void set_textures(fmt::StaticModel& model, const std::vector<std::int16_t>& numbers) const {
        model.texture_name_indices = numbers;
        model.textures.clear();
        for (const std::int16_t number : numbers) {
            fmt::Texture& texture = model.textures.emplace_back();
            if (number < 0 || static_cast<std::size_t>(number) >= level_.textures.size()) continue;
            texture = level_.textures[static_cast<std::size_t>(number)];
        }
    }

    std::vector<MaterialUse> materials(std::vector<std::string>& effects, const std::vector<int>& meshes) {
        NamedLists lists(level_.texture_names, sizes_, options_.find_picture, options_.report);
        std::vector<MaterialUse> out = lists.uses_of(file_, meshes, effects);
        while (level_.textures.size() < level_.texture_names.size()) {
            const PictureSize size = sizes_[level_.textures.size()];
            fmt::Texture& texture = level_.textures.emplace_back();
            texture.name = level_.texture_names[level_.textures.size() - 1];
            texture.width = size.width != 0 ? size.width : kUnknownSize.width;
            texture.height = size.height != 0 ? size.height : kUnknownSize.height;
            texture.bits = 8;
        }
        return out;
    }

    bool read(std::int32_t mesh, const std::vector<MaterialUse>& uses, std::vector<LoosePolygon>& out,
              const std::array<float, 16>* world = nullptr) {
        if (mesh < 0) return true;
        if (static_cast<std::size_t>(mesh) >= file_.meshes.size()) return fail("a mesh is missing");
        const auto done =
            read_mesh(file_, file_.meshes[static_cast<std::size_t>(mesh)], world, uses, out, options_.report);
        return done || fail(done.error());
    }

    static bool is_object(const gltf::ReadNode& node) {
        const auto words = name_words(node.name);
        return !words.empty() && words[0] == "object" && words.size() > 1;
    }

    static int to_number(std::string_view text) {
        int out = -1;
        const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size() ? out : -1;
    }

    // "mark 5" and "link 107": empty nodes whose place counts.
    void read_point(const gltf::ReadNode& node) {
        const auto words = name_words(node.name);
        if (words.size() != 2 || (words[0] != "mark" && words[0] != "link")) return;
        const int number = to_number(words[1]);
        const Vec3i at = to_units({node.world[12], node.world[13], node.world[14]});
        if (number < 0) {
            note("\"" + node.name + "\" has no number");
        } else if (words[0] == "mark") {
            marks_.emplace_back(number, at);
        } else {
            level_.links.push_back({at, number});
        }
    }

    bool finish_points() {
        constexpr int kMostMarks = 256;
        for (const auto& [number, at] : marks_) {
            if (number >= kMostMarks) return fail("mark " + std::to_string(number) + ": the highest number is 255");
            if (static_cast<std::size_t>(number) >= level_.marks.size()) {
                level_.marks.resize(static_cast<std::size_t>(number) + 1);
            }
            level_.marks[static_cast<std::size_t>(number)] = at;
        }
        return true;
    }

    bool read_object(int root, const std::vector<int>& owner) {
        const gltf::ReadNode& node = file_.nodes[static_cast<std::size_t>(root)];
        std::vector<std::string> words = name_words(node.name);
        words.erase(words.begin());
        int number = static_cast<int>(objects_.size()) + 1000;
        if (words.size() > 1 && to_number(words[0]) >= 0) {
            number = to_number(words[0]);
            words.erase(words.begin());
        }
        const std::string name = unescaped_name(words[0]);
        constexpr std::size_t kLongestName = 8;
        if (name.size() > kLongestName) return fail("object \"" + name + "\": a name has at most 8 characters");
        ObjectInfo info;
        const auto known = std::find_if(known_objects_.begin(), known_objects_.end(),
                                        [&](const ObjectInfo& o) { return o.name == name; });
        if (known != known_objects_.end()) info = *known;
        info.name = name;
        // The node's name was written from these, and may have been changed since.
        info.script.clear();
        info.first_mark = info.mark_count = 0;
        info.level_textures = true;
        for (std::size_t i = 1; i < words.size(); ++i) {
            const std::string_view word = words[i];
            if (word.starts_with("script:") && word.size() <= 7 + kLongestName) {
                info.script = unescaped_name(word.substr(7));
            } else if (const auto plus = word.find('+'); word.starts_with("path:") && plus != std::string_view::npos) {
                info.first_mark = to_number(word.substr(5, plus - 5));
                info.mark_count = to_number(word.substr(plus + 1));
                if (info.first_mark < 0 || info.mark_count < 0) return fail(node.name + ": path:FIRST+COUNT is wrong");
            } else {
                note("object \"" + name + "\": \"" + std::string(word) + "\" means nothing");
            }
        }
        fmt::LevelObject object = new_object(info);
        object.position = to_units({node.world[12], node.world[13], node.world[14]});
        object.model.position = object.position;
        std::vector<LoosePolygon> loose;
        std::vector<int> meshes;
        for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
            if (owner[i] == root) meshes.push_back(file_.nodes[i].mesh);
        }
        const std::vector<MaterialUse> uses = materials(object.model.effect_names, meshes);
        for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
            if (owner[i] == root && !read(file_.nodes[i].mesh, uses, loose, &file_.nodes[i].world)) return false;
        }
        std::vector<std::int16_t> textures;
        for (const LoosePolygon& from : loose) {
            StaticPolygon& polygon = object.model.polygons.emplace_back(from.polygon);
            if (!polygon.visible) {
                object.model.polygons.pop_back();
                continue;
            }
            if (polygon.type == fmt::PolygonType::Water) polygon.type = fmt::PolygonType::TexturedGouraud;
            if (const auto wrong = set_vertices(polygon, from.corners, object.position)) {
                return fail("object \"" + name + "\": " + *wrong);
            }
            if (polygon.texture >= 0) textures.push_back(polygon.texture);
        }
        if (auto built = rebuild_model(object.model, options_.report, info.measured); !built) {
            return fail("object \"" + name + "\": " + built.error());
        }
        std::sort(textures.begin(), textures.end());
        textures.erase(std::unique(textures.begin(), textures.end()), textures.end());
        set_textures(object.model, textures);
        objects_.emplace_back(number, std::move(object));
        return true;
    }

    gltf::ReadFile& file_;
    const LevelReadOptions& options_;
    fmt::Level level_;
    std::vector<PictureSize> sizes_;
    std::vector<ObjectInfo> known_objects_;
    std::vector<std::pair<int, Vec3i>> marks_;
    std::vector<std::pair<int, fmt::LevelObject>> objects_;
    std::string error_;
};

}  // namespace

sh::Result<std::vector<std::uint8_t>> write_level(const fmt::Level& level, const LevelWriteOptions& options) {
    using Out = sh::Result<std::vector<std::uint8_t>>;
    if (level.textures.size() != level.texture_names.size() ||
        level.cells.size() != static_cast<std::size_t>(level.columns) * static_cast<std::size_t>(level.rows)) {
        return Out::fail("the level is not whole");
    }
    PictureTable pictures;
    pictures.names = level.texture_names;
    for (std::size_t i = 0; i < level.textures.size(); ++i) {
        Picture& picture = pictures.pictures.emplace_back();
        const fmt::Texture& texture = level.textures[i];
        if (texture.width != 0) {
            picture = {options.texture_folder + fmt::texture_file_name(level.texture_names[i]) + ".png",
                       {texture.width, texture.height}};
        } else if (options.find_picture) {
            if (auto found = options.find_picture(level.texture_names[i])) picture = std::move(*found);
        }
    }

    std::vector<std::vector<std::uint32_t>> numbers;
    const std::vector<LoosePolygon> loose = loose_polygons(level, &numbers);
    gltf::Document document;
    document.scene_name = options.name;
    document.nodes.emplace_back();  // the root
    document.scene_roots = {0};
    const auto add_node = [&](gltf::Node node, int parent) {
        const int number = static_cast<int>(document.nodes.size());
        document.nodes[static_cast<std::size_t>(parent)].children.push_back(number);
        document.nodes.push_back(std::move(node));
        return number;
    };

    MeshWriter writer(document, pictures);
    std::vector<int> meshes;
    std::vector<std::uint32_t> triangle(loose.size());  // of each loose polygon, counted through the meshes
    std::uint32_t triangles = 0;
    for (const char* name : {"geometry", "walls", "water"}) {
        std::vector<LoosePolygon> members;
        std::vector<std::uint32_t> from, order;
        for (std::size_t i = 0; i < loose.size(); ++i) {
            const StaticPolygon& polygon = loose[i].polygon;
            const std::string_view group = !polygon.visible                          ? "walls"
                                           : polygon.type == fmt::PolygonType::Water ? "water"
                                                                                     : "geometry";
            if (group != name) continue;
            members.push_back(loose[i]);
            from.push_back(static_cast<std::uint32_t>(i));
        }
        const int mesh = writer.add(name, members, level.effect_names, order);
        meshes.push_back(mesh);
        for (const std::uint32_t member : order) triangle[from[member]] = triangles++;
        if (mesh < 0) continue;
        gltf::Node node;
        node.name = name;
        node.mesh = mesh;
        add_node(std::move(node), 0);
    }

    ByteWriter exact;
    exact.u32(kExactVersion);
    for (std::size_t c = 0; c < level.cells.size(); ++c) {
        const std::vector<StaticPolygon>& polygons = level.cells[c].polygons;
        exact.u32(static_cast<std::uint32_t>(polygons.size()));
        for (std::size_t p = 0; p < polygons.size(); ++p) {
            write_exact_polygon(exact, triangle[numbers[c][p]], polygons[p]);
        }
    }

    const auto add_group = [&](const char* name) {
        gltf::Node node;
        node.name = name;
        return add_node(std::move(node), 0);
    };
    std::vector<int> object_meshes;
    const int objects = level.objects.empty() ? 0 : add_group("objects");
    for (std::size_t i = 0; i < level.objects.size(); ++i) {
        const fmt::LevelObject& object = level.objects[i];
        std::vector<std::uint32_t> order;
        gltf::Node node;
        node.name = object_name(object, i);
        node.mesh = writer.add(object.name, loose_of(object.model), object.model.effect_names, order);
        node.translation = to_metres(object.position);
        object_meshes.push_back(node.mesh);
        add_node(std::move(node), objects);
        write_exact_polygons(exact, object.model, order);
    }
    const int marks = level.marks.empty() ? 0 : add_group("marks");
    for (std::size_t i = 0; i < level.marks.size(); ++i) {
        gltf::Node node;
        node.name = "mark " + std::to_string(i);
        node.translation = to_metres(level.marks[i]);
        add_node(std::move(node), marks);
    }
    const int links = level.links.empty() ? 0 : add_group("links");
    for (const fmt::LinkPoint& link : level.links) {
        gltf::Node node;
        node.name = "link " + std::to_string(link.id);
        node.translation = to_metres(link.position);
        add_node(std::move(node), links);
    }
    gltf::Node& root = document.nodes.front();
    root.name = options.name;
    root.extras = "{" + sh::json::quote(kInfoKey) + ":" +
                  sh::json::quote(info_text(level, pictures, meshes, object_meshes)) + "}";
    document.blobs.push_back(exact_blob(exact.take()));
    auto glb = gltf::write_glb(document);
    if (glb) seal(glb.value());
    return glb;
}

sh::Result<fmt::Level> read_level(fmt::Bytes glb, const LevelReadOptions& options) {
    using Out = sh::Result<fmt::Level>;
    const fmt::Bytes exact = exact_numbers(glb);
    const auto file = gltf::ReadFile::open(glb, !exact.empty());
    if (!file) return Out::fail(file.error());
    Reader reader(*file.value(), options);
    return exact.empty() ? reader.derived() : reader.exact(exact);
}

}  // namespace blasto::open
