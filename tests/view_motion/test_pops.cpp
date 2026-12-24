// The far end of what one sees: with the soft distance nothing large appears or vanishes from one picture to the next.
// Needs the data of an import and a graphics driver that draws without a window; each is a reason to skip.
#include "framework/sh_test.h"
#include "pop_film.h"
#include "render/device/device_host.h"

#include <SDL3/SDL.h>

using namespace blasto;
using namespace blasto::test;

namespace {

constexpr int kWidth = 480, kHeight = 270;

struct Sum {
    int area = 0, largest = 0;
};

Sum walk(sh::frame::Renderer& renderer, int level, bool fade) {
    PopFilmOptions options;
    options.level = level;
    options.seconds = 12;
    options.stay = 0;
    options.view.distance_fade = fade;
    PopFilm film(renderer, options);
    Sum sum;
    film.play([&](const Pop& pop, const sh::frame::Image&, const sh::frame::Image&) {
        sum.area += pop.area;
        sum.largest = std::max(sum.largest, pop.area);
    });
    return sum;
}

SH_TEST(nothing_pops_at_the_far_end) {
    disc_source();  // skips first when there is no data
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!SDL_Init(SDL_INIT_VIDEO)) throw sh::test::Skip{"no video driver without a window"};
    auto host = sh::gpu::DeviceHost::create(sh::gpu::device_params("gl", kWidth, kHeight, 0, 4));
    if (!host) throw sh::test::Skip{"no graphics device"};
    sh::frame::Renderer renderer(*host);
    sh::frame::Settings settings;
    settings.msaa = 4;
    settings.hdr = false;
    settings.swap_interval = 0;
    renderer.apply(settings);
    // SPORT1 has a sky behind its tunnels, DESERT1 rocks that stand alone.
    for (const int level : {0, 7}) {
        const Sum hard = walk(renderer, level, false), soft = walk(renderer, level, true);
        std::printf("    level %d: %d pixels popped, the largest %d; soft: %d, %d\n", level, hard.area, hard.largest,
                    soft.area, soft.largest);
        SH_CHECK(soft.area * 4 <= hard.area);
        SH_CHECK(soft.largest < 200);
    }
}

}  // namespace
