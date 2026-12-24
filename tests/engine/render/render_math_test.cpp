// The parts of the renderer that need no device.
#include "framework/sh_test.h"

#include "render/frame/picture.h"
#include "render/gfx/math.h"
#include "render/gfx/textures.h"
#include "render/post/post.h"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace sh;

namespace {

bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) < e; }

}  // namespace

SH_TEST(picture_fits_the_window) {
    SH_CHECK((frame::fit_picture(1920, 1080, 4.f / 3.f) == frame::PictureRect{240, 0, 1440, 1080}));
    SH_CHECK((frame::fit_picture(1000, 1000, 2.f) == frame::PictureRect{0, 250, 1000, 500}));
    SH_CHECK((frame::fit_picture(1720, 720, 0.f) == frame::PictureRect{0, 0, 1720, 720}));
    SH_CHECK(near(frame::parse_aspect("16:9"), 16.f / 9.f) && near(frame::parse_aspect("1.6"), 1.6f));
    SH_CHECK(frame::parse_aspect("auto") == 0.f && frame::parse_aspect("0:3") == 0.f);
}

SH_TEST(matrices_invert_and_look) {
    const gfx::Mat4 m = gfx::translation({3.f, -2.f, 5.f}) * gfx::rotation_y(0.7f) * gfx::rotation_x(-0.3f);
    const gfx::Vec3 p{1.f, 2.f, 3.f}, q = gfx::inverse(m).point(m.point(p));
    SH_CHECK(near(p.x, q.x) && near(p.y, q.y) && near(p.z, q.z));
    const gfx::Mat4 view = gfx::look_at({0.f, 0.f, 10.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
    const gfx::Vec3 seen = view.point({1.f, 2.f, 0.f});
    SH_CHECK(near(seen.x, 1.f) && near(seen.y, 2.f) && near(seen.z, -10.f));
}

// screen = h * x / z about the centre of 320 x 240, y down.
SH_TEST(ps1_projection_matches_the_console) {
    const std::int16_t rows[3][3] = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}};
    const std::int32_t t[3] = {0, 0, 0};
    const gfx::Mat4 clip = gfx::perspective_ps1(256.f, 320.f, 240.f, 1.f, 1.f, 1000.f) *
                           gfx::view_from_ps1(gfx::from_ps1(rows, t));
    const float x = 50.f, y = 30.f, z = 200.f;
    const gfx::Vec3 c = clip.point({x, y, z});
    const float w = clip.at(3, 0) * x + clip.at(3, 1) * y + clip.at(3, 2) * z + clip.at(3, 3);
    SH_CHECK(near(160.f + c.x / w * 160.f, 160.f + 256.f * x / z, 1e-2f));
    SH_CHECK(near(120.f - c.y / w * 120.f, 120.f + 256.f * y / z, 1e-2f));
}

SH_TEST(interpolated_rotation_keeps_its_size) {
    const gfx::Mat4 a = gfx::rotation_y(0.f), b = gfx::rotation_y(1.2f), m = gfx::interpolate(a, b, 0.5f);
    SH_CHECK(near(gfx::length(m.direction({1.f, 0.f, 0.f})), 1.f, 1e-3f));
    SH_CHECK(gfx::interpolate(a, b, 0.f) == a);
}

SH_TEST(mip_levels_ignore_hidden_colours) {
    // A visible red texel beside three transparent green ones: the smaller level stays red.
    const std::vector<std::uint8_t> p{255, 0, 0, 255, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0};
    const auto half = gfx::half_size(p, 2, 2);
    SH_CHECK(half.size() == 4 && half[0] == 255 && half[1] == 0 && half[3] >= 63 && half[3] <= 64);
}

SH_TEST(post_names_round_trip) {
    for (int i = 0; i < 9; ++i) {
        const auto look = static_cast<post::Look>(i);
        SH_CHECK(post::look_from_name(post::look_name(look)) == look);
    }
    SH_CHECK(!post::look_from_name("x") && !post::preset("x"));
    SH_CHECK(post::preset("original") == post::Settings{});
}
