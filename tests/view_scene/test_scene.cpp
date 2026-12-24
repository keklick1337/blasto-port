#include "framework/sh_test.h"
#include "view/level_mesh.h"
#include "view/model_mesh.h"
#include "view/scene.h"

#include <algorithm>
#include <cmath>

using namespace blasto::view;

namespace {

bool near(float a, float b, float by = 0.01f) { return std::abs(a - b) <= by; }
bool near(Vec3 a, Vec3 b, float by = 0.05f) { return near(a.x, b.x, by) && near(a.y, b.y, by) && near(a.z, b.z, by); }

Camera camera(Vec3 pos, Vec3 angles, Vec3 scale = {1.f, 1.f, 1.f}) {
    Camera c;
    c.pos = pos, c.angles = angles, c.scale = scale;
    return c;
}

// A fog's share at a depth, as the shader works it out.
float share(const sh::mesh3d::Fog& f, float depth) {
    return std::clamp(f.constant + f.linear * depth + f.reciprocal / depth, 0.f, f.maximum);
}

}  // namespace

SH_TEST(what_lies_ahead_is_in_the_middle) {
    Scene scene;
    scene.begin({}, camera({100.f, 200.f, 300.f}, {}), 4.f / 3.f);
    const auto p = scene.project({100.f, 200.f, 1300.f});
    SH_CHECK(p && near(p->x, 256.f) && near(p->y, 120.f) && near(p->depth, 1000.f));
    // y goes down in the world as on the screen; the projection distance is 240 lines.
    const auto q = scene.project({200.f, 300.f, 1300.f});
    SH_CHECK(q && near(q->x, 256.f + 24.f) && near(q->y, 120.f + 24.f));
    SH_CHECK(!scene.project({100.f, 200.f, 200.f}));
}

SH_TEST(camera_angles_turn_like_the_original) {
    Scene scene;
    scene.begin({}, camera({}, {0.f, 1024.f, 0.f}), 4.f / 3.f);
    const auto p = scene.project({1000.f, 0.f, 0.f});  // a quarter to the right looks along x
    SH_CHECK(p && near(p->x, 256.f) && near(p->depth, 1000.f, 0.1f));
    SH_CHECK(near(scene.eye_forward(), {1.f, 0.f, 0.f}));
}

SH_TEST(view_scale_is_of_the_eye) {
    Scene scene;
    scene.begin({}, camera({}, {}, {1.f, 0.6f, 0.75f}), 4.f / 3.f);
    const auto p = scene.project({100.f, 100.f, 1000.f});
    SH_CHECK(p && near(p->depth, 750.f) && near(p->x, 256.f + 32.f) && near(p->y, 120.f + 19.2f));
}

SH_TEST(eye_space_leads_back) {
    Scene scene;
    scene.begin({}, camera({5000.f, -300.f, 12000.f}, {3807.f, 52.f, 90.f}, {1.f, 0.6f, 0.75f}), 16.f / 9.f);
    const Vec3 world{5600.f, 100.f, 13000.f};
    SH_CHECK(near(scene.from_eye(scene.to_eye(world)), world, 0.1f));
    if (const auto p = scene.project(world)) SH_CHECK(near(scene.unproject(*p), world, 0.5f));
}

SH_TEST(wide_pictures_show_more_at_the_sides) {
    Scene scene;
    scene.begin({}, camera({}, {}), 4.f / 3.f);
    SH_CHECK(near(scene.canvas_left(), 0.f) && near(scene.canvas_right(), 512.f));
    scene.begin({}, camera({}, {}), 16.f / 9.f);
    SH_CHECK(near(scene.canvas_left(), -85.33f) && near(scene.canvas_right(), 597.33f));
    const auto p = scene.project({100.f, 0.f, 1000.f});
    SH_CHECK(p && near(p->x, 280.f));  // things keep their place around the middle
}

SH_TEST(right_before_the_eye_the_console_stops_dividing) {
    Scene scene;
    scene.begin({}, camera({}, {}), 4.f / 3.f);
    SH_CHECK(near(scene.with_console_limit({50.f, 20.f, 300.f}), {50.f, 20.f, 300.f}));
    SH_CHECK(near(scene.with_console_limit({60.f, 30.f, 60.f}), {30.f, 15.f, 60.f}));
}

SH_TEST(angles_go_the_shorter_way) {
    SH_CHECK(near(lerp_angle(4000.f, 100.f, 0.5f), 4098.f));
    SH_CHECK(near(lerp_angle(100.f, 4000.f, 0.5f), 2.f));
}

SH_TEST(history_forgets_the_dead_and_does_not_smear_the_new) {
    History<float> h;
    h.set(1, 10.f), h.finish();
    SH_CHECK(*h.before(1) == 10.f && *h.now(1) == 10.f);
    h.set(1, 20.f), h.set(2, 5.f), h.finish();
    SH_CHECK(*h.before(1) == 10.f && *h.now(1) == 20.f && *h.before(2) == 5.f);
    h.set(1, 90.f, true), h.finish();
    SH_CHECK(*h.before(1) == 90.f && !h.now(2));
}

SH_TEST(cuts_of_the_camera) {
    const Camera still = camera({}, {}), walked = camera({250.f, 0.f, 0.f}, {});
    SH_CHECK(!is_cut(still, still, walked, false));
    SH_CHECK(!is_cut(still, still, camera({}, {0.f, 4096.f - 300.f, 0.f}), false));  // 300 to the left
    SH_CHECK(is_cut(still, still, camera({}, {0.f, 2048.f, 0.f}), false));
    SH_CHECK(is_cut(still, walked, camera({3000.f, 0.f, 0.f}, {}), false));
    // Fast, but it was before: the rocket.
    SH_CHECK(!is_cut(still, camera({1300.f, 0.f, 0.f}, {}), camera({2500.f, 0.f, 0.f}, {}), false));
    // Easing out after a cut is motion, going to yet another place is not.
    SH_CHECK(!is_cut(still, still, camera({1300.f, 0.f, 0.f}, {}), true));
    SH_CHECK(is_cut(still, still, camera({9000.f, 0.f, 0.f}, {}), true));
}

SH_TEST(fog_of_the_draw_distance) {
    DrawDistance d;
    d.fog_start = 6000.f;
    SH_CHECK(near(share(d.fog(), 5999.f), 0.f) && near(share(d.fog(), 6512.f), 0.5f) && near(share(d.fog(), 8000.f), 1.f));
    const DrawDistance far = d.scaled(4.f);
    SH_CHECK(near(share(far.fog(), 23999.f), 0.f) && near(far.limit, 42000.f));
}

SH_TEST(far_end_that_fades) {
    DrawDistance d;
    d.fog_start = 6000.f;
    SH_CHECK(!d.far_fade({}));
    d.fade = true;
    // Never on what the fog has not covered yet, and always before the end.
    for (const float scale : {1.f, 2.f, 10.f}) {
        const DrawDistance s = d.scaled(scale);
        const sh::mesh3d::FarFade f = s.far_fade({1.f, 2.f, 3.f});
        SH_CHECK(f && near(f.end, s.limit) && f.begin < f.end && near(share(s.fog(), f.begin + 1.f), 1.f));
        SH_CHECK(f.height_begin < f.height_end && f.eye.y == 2.f);
    }
    // A fog that reaches farther than the limit still leaves some way.
    d.fog_start = 20000.f;
    SH_CHECK(d.far_fade({}).begin < d.far_fade({}).end);
}

SH_TEST(polygons_cut_between_two_heights) {
    DynamicPolygon p;
    p.corners = {Vec3{0.f, 0.f, 0.f}, Vec3{100.f, 0.f, 0.f}, Vec3{0.f, 100.f, 0.f}};
    p.uv = {{{0.f, 0.f}, {100.f, 0.f}, {0.f, 100.f}}};
    const auto area = [](const std::vector<DynamicPolygon>& parts) {
        float sum = 0.f;
        for (const DynamicPolygon& t : parts) {
            const Vec3 a = t.corners[1] - t.corners[0], b = t.corners[2] - t.corners[0];
            sum += (a.x * b.y - a.y * b.x) * 0.5f;  // signed: the winding must stay
        }
        return sum;
    };
    SH_CHECK(near(area(part_between(p, -10.f, 200.f)), 5000.f));
    SH_CHECK(near(area(part_between(p, 50.f, 200.f)), 1250.f));
    SH_CHECK(near(area(part_between(p, 0.f, 50.f)), 3750.f));
    SH_CHECK(part_between(p, 150.f, 200.f).empty());
    for (const DynamicPolygon& t : part_between(p, 20.f, 60.f))
        for (std::size_t i = 0; i < 3; ++i) {
            SH_CHECK(t.corners[i].y >= 19.9f && t.corners[i].y <= 60.1f);
            SH_CHECK(near(t.uv[i][0], t.corners[i].x) && near(t.uv[i][1], t.corners[i].y));
        }
}
