// blasto-shot: the port's picture of a moment of the original (capture.py), without the simulation.
//
//     blasto-shot [options] SCENE.json...        writes SCENE.png beside each
//
// Needs SDL_VIDEODRIVER=offscreen when no window shall open.

#include "formats/blasto/blf.h"
#include "formats/blasto/blo.h"
#include "formats/blasto/bof.h"
#include "formats/open/level.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"
#include "formats/png/sh_png.h"
#include "i18n/mini_json.h"
#include "render/frame/renderer.h"
#include "view/level_mesh.h"
#include "view/model_mesh.h"
#include "view/shadows.h"
#include "view/sky.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace gfx = sh::gfx;
using namespace blasto;
using Json = sh::i18n::json::Value;

double total_ms = 0.0;

std::optional<std::string> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), {});
}

std::int64_t number(const Json& v, const char* key, std::int64_t fallback = 0) {
    const Json* m = v.find(key);
    return m && m->kind == Json::Kind::Integer ? m->integer : m && m->kind == Json::Kind::Bool ? m->boolean : fallback;
}
std::string text(const Json& v, const char* key) {
    const Json* m = v.find(key);
    return m ? m->string : std::string();
}
float item(const Json& v, const char* key, std::size_t i) {
    const Json* m = v.find(key);
    return m && i < m->items.size() ? static_cast<float>(m->items[i].integer) : 0.f;
}
gfx::Vec3 vector(const Json& v, const char* key) { return {item(v, key, 0), item(v, key, 1), item(v, key, 2)}; }
view::Color color(const Json& v, const char* key, std::size_t at = 0) {
    const auto c = [&](std::size_t i) { return static_cast<std::uint8_t>(std::clamp(item(v, key, at + i), 0.f, 255.f)); };
    return {c(0), c(1), c(2)};
}

struct Options {
    fs::path data = "gamedata/convert";
    int width = 1024, height = 768, msaa = 0, loops = 0, lines = 0;
    float distance = 1.f;
    std::string renderer = "gl", filter = "bilinear", suffix;
};

// Loads files once and draws scenes.
class Shots {
public:
    Shots(sh::frame::Renderer& renderer, const Options& options)
        : renderer_(renderer), options_(options),
          textures_(renderer.textures(), [this](const std::string& path) { return read(path); }),
          sky_(textures_, renderer.textures()), models_(renderer.meshes(), textures_), shadows_(renderer) {}

    std::optional<std::string> read(const std::string& path) const {
        constexpr std::string_view kPrefix = "convert/";
        return read_file(options_.data / (path.starts_with(kPrefix) ? path.substr(kPrefix.size()) : path));
    }

    void draw(const Json& s) {
        const Json& c = *s.find("camera");
        view::Camera camera;
        camera.pos = vector(c, "pos");
        camera.angles = vector(c, "angles");
        camera.scale = vector(c, "scale") * (1.f / 4096.f);
        scene_.begin({}, camera, renderer_.aspect());

        view::Surroundings around;
        around.distance.fog_start = static_cast<float>(number(s, "draw_distance"));
        around.distance.limit = static_cast<float>(number(s, "far_distance"));
        around.distance.background = color(s, "background");
        around.distance = around.distance.scaled(options_.distance);
        const Json& sky = *s.find("sky");
        around.sky_id = static_cast<int>(number(sky, "id"));
        around.sky_brightness = static_cast<float>(number(sky, "brightness"));
        around.sky_column_shift = static_cast<int>(number(sky, "column_shift"));
        const Json& horizon = *s.find("horizon");
        around.horizon = {.enabled = number(horizon, "enabled") != 0,
                          .y = static_cast<float>(number(horizon, "y")),
                          .color = color(horizon, "color"),
                          .translucent = number(horizon, "translucent") != 0,
                          .blend_mode = static_cast<int>(number(horizon, "blend")),
                          .scroll_shift = static_cast<int>(number(horizon, "shift"))};
        around.under_water = number(s, "under_water") != 0;
        around.tinted = number(s, "tint") != 0;
        around.tint = color(s, "tint_color");
        around.tint_blend_mode = static_cast<int>(number(s, "tint_blend"));
        around.darkness = static_cast<float>(number(s, "white_flash"));
        around.game_time = static_cast<double>(number(s, "game_time"));
        sky_.draw(scene_, around);

        shadows_.begin();
        for (const Json& l : s.find("levels")->items) {
            if (number(l, "visible") == 0) continue;
            Level* level = find_level(text(l, "name"));
            if (!level) continue;
            shadows_.add_level(*level->mesh, vector(l, "offset"));
            view::DrawDistance distance = around.distance;
            if (number(l, "height") > 0) distance.height = static_cast<float>(number(l, "height")) * options_.distance;
            std::map<std::array<std::int64_t, 3>, const Json*> changed;
            for (const Json& p : l.find("changed")->items)
                changed[{p.find("cell")->items[0].integer, p.find("cell")->items[1].integer, number(p, "index")}] = &p;
            level->mesh->draw(scene_, vector(l, "offset"), distance,
                              [&](int x, int z, const fmt::StaticPolygon& p, view::DynamicPolygon& d) {
                                  const auto it = changed.find({x, z, p.index});
                                  if (it == changed.end()) return false;
                                  const Json& j = *it->second;
                                  for (std::size_t i = 0; i < 3; ++i) {
                                      d.colors[i] = color(j, "colors", i * 3);
                                      if (j.find("uv")) d.uv[i] = {item(j, "uv", i * 2), item(j, "uv", i * 2 + 1)};
                                  }
                                  d.translucent = number(j, "translucent") != 0;
                                  return true;
                              });
        }
        for (const Json& a : s.find("actors")->items) text(a, "kind") == "skin" ? skin(a) : rigid(a);
        scene_.finish_world();
        const view::Color b = around.distance.background;
        renderer_.draw_scene(scene_.meshes(), scene_.mesh_camera(),
                             {static_cast<float>(b.r) / 255.f, static_cast<float>(b.g) / 255.f, static_cast<float>(b.b) / 255.f, 1.f});
        scene_.draw_screen(renderer_.canvas());
    }

private:
    struct Level {
        fmt::Level file;
        std::unique_ptr<view::LevelMesh> mesh;
    };

    // The open file, else (of an import with --raw) those of the disc.
    template <class T, class Parse, class Read>
    T* load(std::map<std::string, std::unique_ptr<T>>& files, const std::string& name, const std::string& open_path,
            const std::vector<std::string>& paths, const Parse& parse, const Read& read_open) {
        const auto [it, fresh] = files.try_emplace(name);
        if (!fresh) return it->second.get();
        const auto keep = [&](const std::string& path, auto parsed) {
            if (parsed)
                it->second = std::make_unique<T>(std::move(parsed).value());
            else
                std::fprintf(stderr, "%s: %s\n", path.c_str(), parsed.error().c_str());
        };
        if (const auto glb = read(open_path)) {
            keep(open_path, read_open(fmt::Bytes(reinterpret_cast<const std::uint8_t*>(glb->data()), glb->size()), {}));
        }
        for (const std::string& path : paths) {
            if (it->second) break;
            const auto bytes = read("raw/LEVEL1/" + path);
            if (!bytes) continue;
            keep(path, parse({reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size()}));
        }
        if (!it->second) std::fprintf(stderr, "no file for '%s'\n", name.c_str());
        return it->second.get();
    }

    Level* find_level(const std::string& name) {
        std::unique_ptr<Level>& level = levels_[name];
        if (level) return level.get();
        fmt::Level* file = load(level_files_, name, "levels/" + name + ".glb", {"BLF/" + name + ".BLF"}, fmt::parse_blf,
                                open::read_level);
        if (!file) return nullptr;
        level = std::make_unique<Level>();
        level->file = std::move(*file);
        level->mesh = std::make_unique<view::LevelMesh>(renderer_.meshes(), textures_, level->file, name);
        return level.get();
    }

    gfx::Mat4 place_of(const Json& a) const {
        gfx::Mat4 m;
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) m.at(r, c) = item(a, "matrix", static_cast<std::size_t>(r * 3 + c)) / 4096.f;
            m.at(r, 3) = item(a, "matrix", static_cast<std::size_t>(9 + r));
        }
        return scene_.eye_to_world() * m;
    }

    void skin(const Json& a) {
        const std::string name = text(a, "skin");
        fmt::SkinModel* model =
            load(skins_, name, "models/" + name + ".glb", {"BOF/" + name + ".BOF", "PRELOAD/" + name + ".BOF"},
                 fmt::parse_bof, open::read_skin_model);
        if (!model) return;
        // The corners of the original's buffer: bone after bone in the order it walks them.
        std::vector<std::size_t> bones(model->bones.size());
        for (std::size_t i = 0; i < bones.size(); ++i) bones[i] = i;
        std::sort(bones.begin(), bones.end(), [&](std::size_t x, std::size_t y) { return model->bones[x].number < model->bones[y].number; });
        const Json& points = *a.find("points");
        std::vector<gfx::Vec3> positions(model->vertices.size());
        std::size_t next = 0;
        for (const std::size_t bone : bones)
            for (std::size_t v = 0; v < positions.size(); ++v) {
                if (model->vertices[v].bone != bone) continue;
                if (next + 3 > points.items.size()) break;
                const auto x = static_cast<float>(points.items[next].integer), y = static_cast<float>(points.items[next + 1].integer),
                           z = static_cast<float>(points.items[next + 2].integer);
                positions[v] = scene_.unproject({x, y, std::max(z, 1.f)});
                next += 3;
            }
        view::SkinDraw d;
        d.model = model;
        d.pictures = name;
        d.positions = positions;
        for (std::size_t i = 0; i < 3; ++i)
            for (std::size_t k = 0; k < 3; ++k) {
                d.light.direction[i][k] = item(a, "light_directions", i * 3 + k);
                d.light.color[i][k] = item(a, "light_colors", k * 3 + i);
            }
        const gfx::Vec3 turn = vector(a, "rotation") * (6.2831853f / 4096.f);
        gfx::Mat4 eye = scene_.world_to_eye();
        for (int r = 0; r < 3; ++r) eye.at(r, 3) = 0.f;
        // [8004FE88] The original's own product, whatever it means.
        const gfx::Mat4 m = gfx::rotation_y(turn.y) * gfx::rotation_x(turn.x) * gfx::rotation_z(turn.z) * eye * eye;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) d.mirror[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = m.at(r, c);
        for (std::size_t i = 0; i < 4; ++i) d.face_offset[i] = static_cast<std::uint8_t>(item(a, "face", i));
        if (number(a, "tinted") != 0) {
            d.tinted = true;
            const auto word = static_cast<std::uint32_t>(number(a, "tint_colors"));
            d.tint = view::color_from_word(word);
            d.tint_translucent = (word >> 25 & 1) != 0;
            d.tint_amount = 1.f;
        }
        if (const Json* clip = a.find("clip"); clip && clip->kind == Json::Kind::Integer) {
            d.clipped = true;
            d.clip_at = vector(a, "pos");
            d.clip_at.y = static_cast<float>(clip->integer);
            d.clip_color = view::color_from_word(static_cast<std::uint32_t>(number(a, "clip_color")));
        }
        d.bias = view::kBodiesBeforeWorld - static_cast<float>(number(a, "depth_offset"));
        models_.draw_skin(scene_, d);
        if (a.find("outline_floor"))
            shadows_.draw_outline(scene_, view::ModelDrawer::corners_of(d), vector(a, "pos"), static_cast<float>(number(a, "outline_floor")));
        else if (a.find("shadow_radius"))
            shadows_.draw_patch(scene_, {.center = {item(a, "pos", 0), static_cast<float>(number(a, "shadow_floor")), item(a, "pos", 2)},
                                         .half_width = static_cast<float>(number(a, "shadow_radius")),
                                         .half_depth = static_cast<float>(number(a, "shadow_radius"))},
                                textures_.find("SHADOW"), {0x3C, 0x3C, 0x3C}, view::Blend::Subtract);
    }

    void rigid(const Json& a) {
        const std::string name = text(a, "model");
        Level* level = text(a, "level").empty() ? nullptr : find_level(text(a, "level"));
        const fmt::StaticModel* model = nullptr;
        bool of_level = false;
        if (level)
            for (const fmt::LevelObject& o : level->file.objects)
                if (o.name == name) model = &o.model, of_level = o.model.uses_level_textures;
        if (!model)
            model = load(rigids_, name, "models/" + name + ".glb", {"BLO/" + name + ".BLO", "PRELOAD/" + name + ".BLO"},
                         fmt::parse_blo, open::read_static_model);
        if (!model) return;
        view::RigidDraw d;
        d.screen_space = number(a, "screen_space") != 0;
        d.place = d.screen_space ? scene_.world_to_eye() * place_of(a) : place_of(a);
        d.bias = static_cast<float>(number(a, "depth_offset")) * -4.f;
        d.sway = number(a, "root", 1) != 0;
        d.wipe_from = item(a, "wipe", 0), d.wipe_to = item(a, "wipe", 1);
        const Json& polygons = *a.find("polygons");
        d.state = [&](const fmt::StaticPolygon& p, view::DynamicPolygon& out) {
            if (p.index >= polygons.items.size()) return false;
            const Json& j = polygons.items[p.index];
            const auto c = [&](std::size_t i) { return static_cast<std::uint8_t>(j.items[i].integer); };
            for (std::size_t i = 0; i < 3; ++i) out.colors[i] = {c(i * 3), c(i * 3 + 1), c(i * 3 + 2)};
            out.translucent = c(9) != 0;
            return true;
        };
        models_.draw_rigid(scene_, *model,
                           [&](int index) { return of_level ? level->mesh->texture(index) : models_.model_texture(name, index); }, d);
    }

    sh::frame::Renderer& renderer_;
    const Options& options_;
    view::TextureStore textures_;
    view::Sky sky_;
    view::ModelDrawer models_;
    view::Shadows shadows_;
    view::Scene scene_;
    std::map<std::string, std::unique_ptr<fmt::Level>> level_files_;
    std::map<std::string, std::unique_ptr<Level>> levels_;
    std::map<std::string, std::unique_ptr<fmt::SkinModel>> skins_;
    std::map<std::string, std::unique_ptr<fmt::StaticModel>> rigids_;
};

int usage() {
    std::fputs("blasto-shot [--data DIR] [--size WxH] [--lines N] [--renderer gl|vulkan] [--filter nearest|bilinear|trilinear]\n"
               "            [--msaa N] [--distance F] [--suffix S] [--bench N] SCENE.json...\n",
               stderr);
    return 2;
}

int run(int argc, char** argv) {
    Options options;
    std::vector<fs::path> scenes;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (!a.starts_with("--")) {
            scenes.emplace_back(a);
            continue;
        }
        if (i + 1 >= argc) return usage();
        const std::string v = argv[++i];
        if (a == "--data") options.data = v;
        else if (a == "--size" && std::sscanf(v.c_str(), "%dx%d", &options.width, &options.height) == 2) continue;
        else if (a == "--lines") options.lines = std::atoi(v.c_str());
        else if (a == "--renderer") options.renderer = v;
        else if (a == "--filter") options.filter = v;
        else if (a == "--msaa") options.msaa = std::atoi(v.c_str());
        else if (a == "--distance") options.distance = static_cast<float>(std::atof(v.c_str()));
        else if (a == "--suffix") options.suffix = v;
        else if (a == "--bench") options.loops = std::atoi(v.c_str());
        else return usage();
    }
    if (scenes.empty()) return usage();

    auto host = sh::gpu::DeviceHost::create(sh::gpu::device_params(options.renderer, options.width, options.height, 0, options.msaa));
    if (!host) return 1;
    sh::frame::Renderer renderer(*host);
    sh::frame::Settings settings;
    settings.msaa = options.msaa;
    settings.render_height = options.lines;
    settings.hdr = false;
    settings.swap_interval = 0;
    settings.filtering = options.filter == "nearest"     ? gfx::Filtering::Nearest
                         : options.filter == "trilinear" ? gfx::Filtering::Trilinear
                                                         : gfx::Filtering::Bilinear;
    settings.smooth_scaling = options.filter != "nearest";
    renderer.apply(settings);
    Shots shots(renderer, options);
    for (const fs::path& path : scenes) {
        const auto file = read_file(path);
        if (!file) return std::fprintf(stderr, "cannot read %s\n", path.string().c_str()), 1;
        auto scene = sh::i18n::json::parse(*file);
        if (!scene) return std::fprintf(stderr, "%s: %s\n", path.string().c_str(), scene.error().c_str()), 1;
        fs::path out = path;
        out.replace_extension(options.suffix + ".png");
        renderer.capture_png(out);
        for (int i = 0; i <= options.loops; ++i) {
            if (i == 1) renderer.take_stats();
            const auto start = std::chrono::steady_clock::now();
            if (renderer.begin_frame()) shots.draw(scene.value());
            renderer.end_frame();
            if (i > 0) total_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        if (options.loops > 0) {
            const auto stats = renderer.take_stats();
            std::printf("%s: %.3f ms a picture, %u draws, %llu triangles\n", path.string().c_str(), total_ms / options.loops,
                        stats.scene.draws / static_cast<unsigned>(options.loops),
                        static_cast<unsigned long long>(stats.scene.triangles / static_cast<unsigned>(options.loops)));
            total_ms = 0.0;
        }
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "%s\n", SDL_GetError()), 1;
    const int result = run(argc, argv);
    SDL_Quit();
    return result;
}
