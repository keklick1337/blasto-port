// bl_pops: how much of the picture appears or vanishes at once on a walk through levels, in numbers and pictures. By
// hand (docs/STATUS.md, "Picture of the world"); tests/view_motion/test_pops.cpp is the check.
//
//     bl_pops [--seconds N] [--distance F] [--effects] [--keep DIR] [--size WxH] [--every K]
//             [--fade] [--bench N] [--renderer R] [--seed N] LEVEL...
//
// --keep writes the picture before and after of the largest pops; --every the K-th pictures too. Needs
// SDL_VIDEODRIVER=offscreen when no window shall open.
#include "formats/png/sh_png.h"
#include "pop_film.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace blasto;
using namespace blasto::test;

namespace {

void write(const std::filesystem::path& file, const sh::frame::Image& image) {
    sh::png::Image out;
    out.width = static_cast<std::uint32_t>(image.width);
    out.height = static_cast<std::uint32_t>(image.height);
    out.color_type = sh::png::ColorType::Rgba;
    out.pixels = image.rgba;
    const auto bytes = sh::png::encode(out, 6);
    if (!bytes) return;
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.value().data()), static_cast<std::streamsize>(bytes.value().size()));
}

int run(int argc, char** argv) {
    PopFilmOptions options;
    std::filesystem::path keep;
    std::string renderer_name = "gl";
    int width = 480, height = 270, every = 0, bench = 0;
    std::vector<int> chosen;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--effects")
            options.effects = true;
        else if (a == "--fade")
            options.view.distance_fade = true;
        else if (!a.starts_with("--"))
            chosen.push_back(std::atoi(a.c_str()));
        else if (i + 1 >= argc)
            return 2;
        else if (a == "--seconds")
            options.seconds = std::atoi(argv[++i]);
        else if (a == "--distance")
            options.view.draw_distance = static_cast<float>(std::atof(argv[++i]));
        else if (a == "--seed")
            options.seed = std::atoi(argv[++i]);
        else if (a == "--keep")
            keep = argv[++i];
        else if (a == "--every")
            every = std::atoi(argv[++i]);
        else if (a == "--bench") bench = std::atoi(argv[++i]);
        else if (a == "--renderer")
            renderer_name = argv[++i];
        else if (a == "--size")
            std::sscanf(argv[++i], "%dx%d", &width, &height);
        else
            return 2;
    }
    auto host = sh::gpu::DeviceHost::create(sh::gpu::device_params(renderer_name, width, height, 0, 4));
    if (!host) return 1;
    sh::frame::Renderer renderer(*host);
    sh::frame::Settings settings;
    settings.msaa = 4;
    settings.hdr = false;
    settings.swap_interval = 0;
    settings.filtering = sh::gfx::Filtering::Anisotropic;
    renderer.apply(settings);
    host->device().setProfiling(bench > 0);
    if (!keep.empty()) std::filesystem::create_directories(keep);
    std::printf("level  pictures  pops>=20  pops>=100  largest%%  area/minute%%\n");
    for (const int level : chosen) {
        options.level = level;
        PopFilm film(renderer, options);
        int pictures = 0, small = 0, large = 0, largest = 0;
        double area = 0.0;
        PopFilm::Cost hard, soft;
        int measured = 0;
        film.play([&](const Pop& pop, const sh::frame::Image& before, const sh::frame::Image& now) {
            ++pictures;
            small += pop.area >= 20, large += pop.area >= 100, largest = std::max(largest, pop.area);
            if (pop.area >= 20) area += pop.area;
            char name[64];
            if (bench > 0 && pop.picture % 480 == 479) {
                ++measured;
                film.cost(false, bench);  // the card has to wake up
                for (const auto& [fade, sum] : {std::pair{false, &hard}, std::pair{true, &soft}}) {
                    const PopFilm::Cost c = film.cost(fade, bench);
                    sum->cpu += c.cpu, sum->gpu += c.gpu, sum->draws += c.draws;
                }
            }
            if (every > 0 && pop.picture % every == 0 && !keep.empty()) {
                std::snprintf(name, sizeof name, "L%02d_%05d.png", level, pop.picture);
                write(keep / name, now);
            }
            if (pop.area < 60) return;
            std::printf("    picture %5d tick %4d: %5d pixels at %d,%d..%d,%d, eye %.0f %.0f %.0f %s\n", pop.picture,
                        static_cast<int>(pop.tick), pop.area, pop.box[0], pop.box[1], pop.box[2], pop.box[3], pop.eye.x,
                        pop.eye.y, pop.eye.z, pop.body.c_str());
            if (keep.empty() || pop.area < 150) return;
            std::snprintf(name, sizeof name, "L%02d_%05d_%05d_a.png", level, pop.area, pop.picture);
            write(keep / name, before);
            std::snprintf(name, sizeof name, "L%02d_%05d_%05d_b.png", level, pop.area, pop.picture);
            write(keep / name, now);
        });
        const double pixels = width * height;
        std::printf("%5d  %8d  %8d  %9d  %8.2f  %12.1f\n", level, pictures, small, large, 100.0 * largest / pixels,
                    area * 100.0 / pixels * 60.0 / options.seconds);
        for (const auto& [name, sum] : {std::pair{"hard", &hard}, std::pair{"soft", &soft}})
            if (measured > 0)
                std::printf("       %s: %.3f ms of the processor, %.3f of the graphics card, %u draws\n", name,
                            sum->cpu / measured, sum->gpu / measured, sum->draws / static_cast<unsigned>(measured));
        std::fflush(stdout);
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "%s\n", SDL_GetError()), 1;
    int result = 1;
    try {
        result = run(argc, argv);
    } catch (const sh::test::Skip& skip) {
        std::fprintf(stderr, "%s\n", skip.reason.c_str());
    }
    SDL_Quit();
    return result;
}
