#include "app/test_scene.h"

#include "engine/log/sh_log.h"

#include <cmath>
#include <string>
#include <utility>

namespace blasto::app {

namespace gfx = sh::gfx;
namespace mesh = sh::mesh3d;
using sh::draw2d::Color;
using sh::draw2d::TextStyle;

namespace {

constexpr std::array<std::pair<gfx::Blend, const char*>, 6> kBlends{{{gfx::Blend::Opaque, "opaque"},
                                                                     {gfx::Blend::Alpha, "alpha"},
                                                                     {gfx::Blend::Average, "B/2+F/2"},
                                                                     {gfx::Blend::Add, "B+F"},
                                                                     {gfx::Blend::Subtract, "B-F"},
                                                                     {gfx::Blend::AddQuarter, "B+F/4"}}};

std::vector<mesh::Vertex> cube_vertices() {
    std::vector<mesh::Vertex> out;
    for (int face = 0; face < 6; ++face) {
        const int axis = face / 2;
        const float side = face % 2 ? -1.f : 1.f;
        for (const auto& [a, b] : {std::pair{-1.f, -1.f}, {1.f, -1.f}, {-1.f, 1.f}, {-1.f, 1.f}, {1.f, -1.f}, {1.f, 1.f}}) {
            float p[3];
            p[axis] = side;
            p[(axis + 1) % 3] = a * side;
            p[(axis + 2) % 3] = b;
            mesh::Vertex v;
            v.x = p[0], v.y = p[1], v.z = p[2];
            v.u = a * 0.5f + 0.5f, v.v = 0.5f - b * 0.5f;
            // Every corner of its own colour, around the texture's own brightness (128).
            v.rgba = {static_cast<std::uint8_t>(p[0] > 0 ? 200 : 70), static_cast<std::uint8_t>(p[1] > 0 ? 200 : 70),
                      static_cast<std::uint8_t>(p[2] > 0 ? 200 : 70), 255};
            gfx::Vec3 n;
            (axis == 0 ? n.x : axis == 1 ? n.y : n.z) = side;
            v.normal = mesh::pack_normal(n);
            out.push_back(v);
        }
    }
    return out;
}

}  // namespace

void TestScene::make_textures() {
    auto& textures = s_->renderer.textures();
    std::vector<std::uint8_t> p(64 * 64 * 4);
    const auto put = [&p](int x, int y, int r, int g, int b, int a) {
        std::uint8_t* d = &p[static_cast<std::size_t>((y * 64 + x) * 4)];
        d[0] = static_cast<std::uint8_t>(r), d[1] = static_cast<std::uint8_t>(g), d[2] = static_cast<std::uint8_t>(b);
        d[3] = static_cast<std::uint8_t>(a);
    };
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const bool line = x % 16 == 0 || y % 16 == 0;
            const bool dark = ((x / 16) + (y / 16)) % 2 != 0;
            // The upper left square is marked: a mirrored or turned texture shows at once.
            const bool mark = x < 16 && y < 16;
            put(x, y, line ? 40 : mark ? 230 : dark ? 120 : 190, line ? 40 : mark ? 60 : dark ? 130 : 195,
                line ? 50 : mark ? 40 : dark ? 150 : 205, 255);
        }
    tiles_ = textures.create(64, 64, p, {.name = "tiles"});
    // Texel alphas as the console's textures have them: a hole, an opaque frame, a semi-transparent pane.
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const bool rim = x < 6 || y < 6 || x >= 58 || y >= 58;
            const float dx = static_cast<float>(x) - 31.5f, dy = static_cast<float>(y) - 31.5f;
            const bool hole = dx * dx + dy * dy < 90.f;
            if (hole) put(x, y, 0, 0, 0, 0);
            else if (rim) put(x, y, 210, 170, 60, 255);
            else put(x, y, 90, 160, 220, 128);
        }
    glass_ = textures.create(64, 64, p, {.name = "glass"});
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const float dx = static_cast<float>(x) - 31.5f, dy = static_cast<float>(y) - 31.5f;
            const float r = std::sqrt(dx * dx + dy * dy) / 31.5f;
            const float k = r < 1.f ? (1.f - r) * (1.f - r) : 0.f;
            put(x, y, 255, static_cast<int>(150.f + 100.f * k), static_cast<int>(60.f + 160.f * k), static_cast<int>(255.f * k));
        }
    sprite_ = textures.create(64, 64, p, {.name = "glow"});
}

sh::Result<void> TestScene::init(Services& services) {
    s_ = &services;
    make_textures();
    auto& meshes = s_->renderer.meshes();
    cube_ = meshes.create_mesh(cube_vertices());
    std::array<mesh::Vertex, 4> floor;
    for (int i = 0; i < 4; ++i) {
        mesh::Vertex& v = floor[static_cast<std::size_t>(i)];
        v.x = i % 2 ? 40.f : -40.f;
        v.z = i / 2 ? 10.f : -70.f;
        v.u = v.x / 2.f, v.v = v.z / 2.f;
    }
    const std::array<std::uint32_t, 6> indices{0, 2, 1, 1, 2, 3};
    floor_ = meshes.create_mesh(floor, indices);
    view_ = s_->renderer.create_view(160, 120, 4, "test view");

    sh::audio::Sound tone;
    tone.rate = 22050;
    tone.pcm.resize(11025);
    for (std::size_t i = 0; i < tone.pcm.size(); ++i) {
        const double t = static_cast<double>(i) / tone.rate, fade = 1.0 - static_cast<double>(i) / tone.pcm.size();
        tone.pcm[i] = static_cast<std::int16_t>(12000.0 * fade * std::sin(2.0 * 3.14159265358979 * 440.0 * t));
    }
    tone_ = std::make_shared<const sh::audio::Sound>(std::move(tone));

    sound_action_ = s_->input.add({.id = "test_sound", .label = "Test sound", .group = "Test", .keys = "Space", .pad = "pad:a"});
    turn_action_ = s_->input.add({.id = "test_turn", .label = "Turn", .group = "Test", .axis = true,
                                  .keys = "-Left, +Right", .pad = "pad:leftx"});
    quit_action_ = s_->input.add({.id = "test_quit", .label = "Quit", .group = "Test", .keys = "Escape", .pad = "pad:back"});

    using namespace sh::console;
    const auto add = [this](CommandSpec spec) { (void)s_->commands.add(std::move(spec)); };
    add({.name = "tone", .help = "Plays the test tone.",
         .args = {{.name = "pitch", .type = ArgType::Float, .optional = true}},
         .run = [this](Context&, const Args& a) {
             s_->audio.play(tone_, {.pitch = static_cast<float>(a.number(0, 1.0)), .reverb = 0.5f});
             return sh::Result<void>::ok();
         }});
    add({.name = "movie", .help = "Plays a movie file (.STR) in the test scene; without a name stops it.",
         .args = {{.name = "file", .type = ArgType::Rest, .optional = true}},
         .run = [this](Context&, const Args& a) {
             if (movie_) movie_->release(s_->renderer.textures());
             movie_.reset();
             if (!a.has(0)) return sh::Result<void>::ok();
             auto opened = sh::fmv::Movie::open(a.joined(0), &s_->audio);
             if (!opened) return sh::Result<void>::fail(opened.error());
             movie_ = std::move(opened.value());
             return sh::Result<void>::ok();
         }});
    s_->audio.set_reverb(4, 0.4f);
    return sh::Result<void>::ok();
}

void TestScene::shutdown() {
    auto& r = s_->renderer;
    if (movie_) movie_->release(r.textures());
    movie_.reset();
    r.destroy_view(view_);
    r.meshes().destroy_mesh(cube_);
    r.meshes().destroy_mesh(floor_);
    for (const gfx::TextureId t : {tiles_, glass_, sprite_}) r.textures().destroy(t);
}

void TestScene::tick(const std::array<sh::input::Snapshot, sh::input::kPlayers>& input) {
    const sh::input::Snapshot& in = input[0];
    before_ = now_;
    now_.turn = now_.turn * 0.8f + in[turn_action_].value * 0.03f;
    now_.angle += 0.03f + now_.turn;
    ++ticks_;
    if (in[sound_action_].pressed) {
        s_->audio.play(tone_, {.reverb = 0.5f});
        s_->input.rumble(0, 0.4f, 0.6f, 200);
    }
    if (in[quit_action_].pressed) s_->quit();
}

void TestScene::fill_scene(mesh::Scene& scene, float angle) {
    scene.clear();
    scene.fog = mesh::Fog::between(8.f, 45.f, {0.10f, 0.12f, 0.20f});
    scene.lighting.ambient = {0.35f, 0.35f, 0.45f};
    scene.lighting.count = 1;
    scene.lighting.lights[0] = {gfx::normalize({0.5f, 1.f, 0.6f}), {1.1f, 1.0f, 0.8f}};
    mesh::Material tiles{.texture = tiles_};
    scene.add(floor_, gfx::translation({0.f, -1.6f, 0.f}), tiles);
    const gfx::Mat4 spin = gfx::rotation_y(angle) * gfx::rotation_x(angle * 0.6f);
    scene.add(cube_, gfx::translation({-2.4f, 0.3f, 0.f}) * spin, tiles);
    mesh::Material lit = tiles;
    lit.lit = true;
    lit.cull = sh::rhi::CullMode::Back;
    scene.add(cube_, gfx::translation({2.4f, 0.3f, 0.f}) * spin, lit);
    for (int i = 0; i < 8; ++i)
        scene.add(cube_, gfx::translation({(i % 2 ? 5.f : -5.f), -0.6f, -4.f - 5.f * static_cast<float>(i)}), tiles);
    // Console-style panes: opaque frame, blended glass, a hole, in one draw each.
    mesh::Material glass{.texture = glass_, .blend = gfx::Blend::Average, .texel_blend = true};
    glass.lit = false;
    scene.add(cube_, gfx::translation({0.f, 0.f, -1.5f}) * gfx::rotation_y(-angle * 0.5f), glass);
    mesh::Material glow{.texture = sprite_, .blend = gfx::Blend::Add};
    for (int i = 0; i < 10; ++i) {
        const float a = angle + static_cast<float>(i) * 0.628f;
        scene.add_billboard({std::cos(a) * 3.8f, 1.8f + 0.3f * std::sin(a * 3.f), std::sin(a) * 3.8f}, {0.35f, 0.f, 0.f},
                            {0.f, 0.35f, 0.f}, {0.f, 0.f, 1.f, 1.f}, {128, 128, 128, 255}, glow);
    }
}

void TestScene::render(const FrameInfo& f) {
    auto& r = s_->renderer;
    const float angle = std::lerp(before_.angle, now_.angle, f.alpha);
    fill_scene(scene_, angle);

    mesh::Camera camera;
    camera.view = gfx::look_at({0.f, 1.2f, 7.f}, {0.f, 0.2f, 0.f}, {0.f, 1.f, 0.f});
    if (f.fly_view) camera.view = *f.fly_view;
    camera.projection = gfx::perspective(0.9f, r.aspect(), 0.1f, 100.f);
    r.draw_scene(scene_, camera, {0.10f, 0.12f, 0.20f, 1.f});

    mesh::Camera above;
    above.view = gfx::look_at({0.f, 14.f, 0.01f}, {0.f, 0.f, 0.f}, {0.f, 0.f, -1.f});
    above.projection = gfx::perspective(0.9f, 4.f / 3.f, 0.1f, 100.f);
    r.draw_view(view_, scene_, above, std::array<float, 4>{0.f, 0.f, 0.f, 1.f});

    auto& c = r.canvas();
    TextStyle small{.size = 8.f, .align = sh::draw2d::Align::Center};
    // The blend modes over a light and a dark half.
    for (std::size_t i = 0; i < kBlends.size(); ++i) {
        const float x = 12.f + static_cast<float>(i) * 50.f, y = 186.f;
        c.rect({x, y, 23.f, 34.f}, Color::rgb(0xB0B0B0));
        c.rect({x + 23.f, y, 23.f, 34.f}, Color::rgb(0x303848));
        c.sprite(glass_, {x + 7.f, y + 2.f, 32.f, 30.f}, {}, {.color = {1.f, 1.f, 1.f, 0.7f}, .blend = kBlends[i].first});
        c.text(r.ui_font(), x + 23.f, y + 35.f, kBlends[i].second, small);
    }
    c.sprite(r.view_texture(view_), {236.f, 10.f, 72.f, 54.f}, {}, {.opaque = true});
    c.frame({236.f, 10.f, 72.f, 54.f}, 1.f, Color::rgb(0xF0A030));
    TextStyle title{.size = 16.f, .color = Color::rgb(0xF8E8C0), .shadow = {0.f, 0.f, 0.f, 0.8f}};
    c.text(r.ui_font(), 12.f, 8.f, "Blasto PC engine test", title);
    TextStyle body{.size = 8.f, .wrap = 190.f, .shadow = {0.f, 0.f, 0.f, 0.8f}};
    c.text(r.ui_font(), 12.f, 28.f,
           s_->input.prompt(sound_action_, 0) + ": sound   " + s_->input.prompt(turn_action_, 0) +
               ": turn   " + s_->input.prompt(quit_action_, 0) + ": quit   ~: console\n"
               "Текст, ąéîöü, Ελληνικά: characters of the built-in font wrap at the given width.",
           body);
    if (movie_) {
        movie_->update(f.seconds);
        movie_->upload(r.textures());
        if (movie_->texture()) {
            c.fill({0.f, 0.f, 0.f, 1.f});
            const float h = 320.f * static_cast<float>(movie_->height()) / static_cast<float>(movie_->width());
            c.sprite(movie_->texture(), {0.f, (240.f - h) / 2.f, 320.f, h}, {}, {.opaque = true});
        }
        if (movie_->finished()) {
            movie_->release(r.textures());
            movie_.reset();
        }
    }
}

std::vector<std::string> TestScene::debug_lines() const {
    std::vector<std::string> out{"test ticks " + std::to_string(ticks_)};
    if (movie_)
        out.push_back("movie " + std::to_string(movie_->frame()) + "  " + std::to_string(movie_->seconds()) + " s of " +
                      std::to_string(movie_->length()));
    return out;
}

}  // namespace blasto::app
