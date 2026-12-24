// blasto-view-export: draws a model or a level with a software renderer of its own, to check the readers. The files
// come from the archive as extracted by the import (blasto-import --raw) or by any other tool. For files that other
// programs read see blasto-convert.

#include "scene.h"

#include "formats/png/sh_png.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

namespace fs = std::filesystem;
namespace fmt = blasto::fmt;
namespace ve = blasto::view_export;

constexpr const char* kUsage =
    "usage: blasto-view-export FILE.(BOF|BLO|BLF|TIM) OUT.png [options]\n"
    "  --raw DIR          the extracted archive (holds LEVEL1); needed for pictures shared between files\n"
    "  --size WxH         of the picture (default 960x720)\n"
    "  --yaw N --pitch N  direction of view in degrees, the whole model in the picture\n"
    "  --eye X,Y,Z --at X,Y,Z   camera in game units instead (y points down)\n"
    "  --start N          BLF: camera behind start point N of the level's NMC file\n"
    "  --fov N            vertical field of view in degrees\n"
    "  --frame N          BOF: animation frame, from 0\n"
    "  --unlit            BOF: the plain colours\n"
    "  --markers          BLF: also the invisible polygons\n"
    "  --no-objects       BLF: without the moving objects\n"
    "  --no-cull          also draw the backs\n"
    "  --fog N            fade to the background from this distance\n";

struct Options {
    fs::path input;
    fs::path output;
    fs::path raw;
    int width = 960;
    int height = 720;
    float yaw = 30;
    float pitch = 20;
    std::optional<ve::Vec3> eye;
    ve::Vec3 at{};
    int start = -1;
    float fov = 50;
    int frame = 0;
    bool lit = true;
    bool markers = false;
    bool objects = true;
    bool cull = true;
    ve::Fog fog;
};

std::vector<std::uint8_t> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

bool write_file(const fs::path& path, const std::vector<std::uint8_t>& data) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(out);
}

int fail(const std::string& message) {
    std::fprintf(stderr, "blasto-view-export: %s\n", message.c_str());
    return 1;
}

bool parse_point(const char* text, ve::Vec3& out) {
    return std::sscanf(text, "%f,%f,%f", &out[0], &out[1], &out[2]) == 3;
}

bool parse_options(int argc, char** argv, Options& o) {
    int positional = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("--", 0) != 0) {
            (positional++ == 0 ? o.input : o.output) = arg;
            continue;
        }
        if (arg == "--unlit") {
            o.lit = false;
            continue;
        }
        if (arg == "--markers") {
            o.markers = true;
            continue;
        }
        if (arg == "--no-objects") {
            o.objects = false;
            continue;
        }
        if (arg == "--no-cull") {
            o.cull = false;
            continue;
        }
        if (i + 1 >= argc) {
            return false;
        }
        const char* value = argv[++i];
        ve::Vec3 point{};
        if (arg == "--raw") {
            o.raw = value;
        } else if (arg == "--size") {
            if (std::sscanf(value, "%dx%d", &o.width, &o.height) != 2 || o.width <= 0 || o.height <= 0) {
                return false;
            }
        } else if (arg == "--yaw") {
            o.yaw = std::strtof(value, nullptr);
        } else if (arg == "--pitch") {
            o.pitch = std::strtof(value, nullptr);
        } else if (arg == "--fov") {
            o.fov = std::strtof(value, nullptr);
        } else if (arg == "--frame") {
            o.frame = std::atoi(value);
        } else if (arg == "--start") {
            o.start = std::atoi(value);
        } else if (arg == "--fog") {
            o.fog.on = true;
            o.fog.start = std::strtof(value, nullptr);
        } else if (arg == "--eye" && parse_point(value, point)) {
            o.eye = point;
        } else if (arg == "--at" && parse_point(value, point)) {
            o.at = point;
        } else {
            return false;
        }
    }
    return positional == 2;
}

// Looks for a level's shared pictures: PRELOAD and TIM, then the other levels.
class SharedPictures {
public:
    explicit SharedPictures(fs::path raw) : raw_(std::move(raw)) {}

    std::optional<ve::Picture> operator()(const std::string& name) {
        if (raw_.empty() || name.empty()) {
            return std::nullopt;
        }
        for (const char* dir : {"LEVEL1/PRELOAD", "LEVEL1/TIM"}) {
            const fs::path path = raw_ / dir / (name + ".TIM");
            if (fs::exists(path)) {
                if (auto texture = fmt::parse_tim_texture(read_file(path), name)) {
                    return ve::picture_of(texture.value());
                }
            }
        }
        if (levels_.empty()) {
            for (const auto& entry : fs::directory_iterator(raw_ / "LEVEL1/BLF")) {
                if (auto level = fmt::parse_blf(read_file(entry.path()))) {
                    levels_.push_back(std::move(level.value()));
                }
            }
        }
        for (const fmt::Level& level : levels_) {
            for (const fmt::Texture& texture : level.textures) {
                if (texture.width != 0 && texture.name == name) {
                    return ve::picture_of(texture);
                }
            }
        }
        std::fprintf(stderr, "no picture %s\n", name.c_str());
        return std::nullopt;
    }

private:
    fs::path raw_;
    std::vector<fmt::Level> levels_;
};

std::string png_of(int width, int height, std::vector<std::uint8_t> rgba, const fs::path& path) {
    sh::png::Image image;
    image.width = static_cast<std::uint32_t>(width);
    image.height = static_cast<std::uint32_t>(height);
    image.pixels = std::move(rgba);
    auto png = sh::png::encode(image, 6);
    if (!png) {
        return png.error();
    }
    return write_file(path, png.value()) ? "" : "cannot write " + path.string();
}

int run(const Options& o) {
    const std::vector<std::uint8_t> data = read_file(o.input);
    if (data.empty()) {
        return fail("cannot read " + o.input.string());
    }
    const std::string kind = o.input.extension().string();
    const std::string name = o.input.stem().string();
    ve::Scene scene;
    std::optional<ve::Camera> camera;
    if (kind == ".TIM") {
        const auto texture = fmt::parse_tim_texture(data, name);
        if (!texture) {
            return fail(texture.error());
        }
        const std::string error =
            png_of(texture.value().width, texture.value().height, fmt::to_rgba8(texture.value()), o.output);
        return error.empty() ? 0 : fail(error);
    }
    if (kind == ".BOF") {
        const auto model = fmt::parse_bof(data);
        if (!model) {
            return fail(model.error());
        }
        if (o.frame < 0 || o.frame >= model.value().frame_count) {
            return fail("the model has " + std::to_string(model.value().frame_count) + " frames");
        }
        std::optional<ve::Picture> environment;
        if (!o.raw.empty()) {
            if (auto t = fmt::parse_tim_texture(read_file(o.raw / "LEVEL1/PRELOAD/ENVIRO.TIM"), "ENVIRO")) {
                environment = ve::picture_of(t.value());
            }
        }
        scene = ve::skin_scene(model.value(), o.frame, o.lit, environment);
        scene.background = {0.25f, 0.28f, 0.35f};
    } else if (kind == ".BLO") {
        const auto model = fmt::parse_blo(data);
        if (!model) {
            return fail(model.error());
        }
        scene = ve::model_scene(model.value());
        scene.background = {0.25f, 0.28f, 0.35f};
    } else if (kind == ".BLF") {
        const auto level = fmt::parse_blf(data);
        if (!level) {
            return fail(level.error());
        }
        scene = ve::level_scene(level.value(), SharedPictures(o.raw), o.objects, o.markers);
        if (o.start >= 0 && o.start < 3 && !o.raw.empty()) {
            const auto placement = fmt::parse_nmc(read_file(o.raw / "LEVEL1/NMC" / (name + ".NMC")));
            if (!placement) {
                return fail(placement.error());
            }
            const fmt::StartPoint& start = placement.value().starts[static_cast<std::size_t>(o.start)];
            const float yaw = static_cast<float>(start.yaw) * 6.2831853f / 4096.0f;
            const ve::Vec3 at = {static_cast<float>(start.position.x), static_cast<float>(start.position.y) - 300,
                                 static_cast<float>(start.position.z)};
            camera = ve::Camera{{at[0] - std::sin(yaw) * 1200, at[1] - 350, at[2] - std::cos(yaw) * 1200}, at, o.fov};
            const fmt::Vec3i& c = placement.value().background_colour;
            scene.background = {c.x / 255.0f, c.y / 255.0f, c.z / 255.0f};
        }
    } else {
        return fail("unknown kind of file " + kind);
    }
    if (o.eye) {
        camera = ve::Camera{*o.eye, o.at, o.fov};
    }
    if (!camera) {
        camera = ve::frame_scene(scene, o.yaw, o.pitch, o.fov);
    }
    ve::Image image = ve::render(scene, *camera, o.width, o.height, o.fog, o.cull);
    const std::string error = png_of(image.width, image.height, std::move(image.rgba), o.output);
    return error.empty() ? 0 : fail(error);
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parse_options(argc, argv, options)) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    return run(options);
}
