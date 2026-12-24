#include "view/sky.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace blasto::view {

namespace mesh3d = sh::mesh3d;

namespace {

// The panorama is 16 tiles of 64 x 32 texels around and 6 rows high; the first and the last row go on for ever. The
// background picture holds the tiles, 4 in a row.  // [D_800C09AC]
constexpr int kColumns = 16, kRows = 6, kTileW = 64, kTileH = 32;
using TileMap = std::array<std::array<std::uint8_t, kColumns>, kRows>;

constexpr std::array<std::uint8_t, kColumns> all(std::uint8_t tile) {
    std::array<std::uint8_t, kColumns> row{};
    row.fill(tile);
    return row;
}

constexpr std::array<TileMap, 7> kTileMaps = {{
    {},
    {{all(25),
      {29, 21, 30, 11, 31, 29, 0, 1, 2, 3, 21, 30, 29, 8, 9, 10},
      {22, 20, 27, 15, 24, 26, 4, 5, 6, 7, 28, 27, 26, 12, 13, 14},
      {27, 26, 23, 19, 20, 28, 20, 20, 26, 27, 20, 20, 27, 16, 17, 18},
      {20, 20, 28, 27, 20, 20, 27, 28, 20, 20, 20, 26, 28, 20, 27, 20},
      all(20)}},
    {{all(27),
      {29, 11, 0, 1, 2, 3, 11, 29, 11, 8, 9, 10, 11, 29, 11, 11},
      {30, 28, 4, 5, 6, 7, 30, 28, 15, 12, 13, 14, 28, 30, 15, 28},
      {21, 19, 31, 26, 19, 19, 19, 19, 31, 16, 17, 18, 26, 19, 31, 20},
      {25, 26, 19, 19, 19, 19, 19, 26, 19, 26, 19, 19, 19, 19, 19, 24},
      all(19)}},
    {{all(25),
      {24, 24, 24, 24, 24, 24, 24, 24, 18, 0, 1, 2, 3, 24, 24, 24},
      {28, 8, 9, 10, 11, 28, 26, 19, 27, 4, 5, 6, 7, 28, 16, 17},
      {31, 12, 13, 14, 15, 31, 22, 29, 31, 31, 31, 31, 23, 29, 20, 21},
      {23, 31, 29, 31, 31, 23, 31, 31, 31, 23, 31, 29, 31, 31, 31, 31},
      all(31)}},
    {{all(22),
      {11, 8, 21, 9, 20, 13, 0, 1, 2, 8, 7, 9, 8, 13, 20, 10},
      {15, 12, 16, 17, 3, 19, 4, 5, 6, 12, 3, 3, 3, 12, 3, 14},
      {3, 17, 3, 3, 3, 3, 3, 3, 3, 17, 3, 16, 3, 18, 3, 3},
      {19, 3, 3, 18, 3, 3, 19, 3, 3, 3, 19, 3, 3, 3, 3, 3},
      all(3)}},
    {{all(29),
      {29, 28, 0, 1, 2, 28, 28, 25, 28, 29, 25, 26, 27, 25, 28, 28},
      {28, 29, 4, 5, 6, 29, 12, 13, 14, 15, 29, 30, 31, 29, 29, 29},
      {29, 25, 8, 9, 10, 29, 16, 17, 18, 19, 28, 29, 29, 28, 25, 28},
      {7, 3, 7, 11, 11, 3, 20, 21, 22, 23, 3, 7, 11, 3, 7, 11},
      all(24)}},
    {{all(18),
      {23, 31, 18, 29, 18, 18, 0, 1, 2, 3, 18, 31, 19, 18, 29, 30},
      {30, 22, 12, 13, 18, 30, 4, 5, 6, 7, 18, 18, 30, 31, 20, 21},
      {29, 18, 16, 17, 15, 18, 8, 9, 10, 11, 29, 31, 18, 18, 24, 25},
      {26, 14, 27, 14, 14, 26, 14, 14, 14, 27, 14, 26, 14, 14, 27, 14},
      all(28)}},
}};

// Rows of the panorama above and below what the camera can show: the row that begins at line 0 when the camera looks
// straight up and down.
constexpr int kFirstRow = -8, kRowCount = 30;

int map_row(int row) { return row < 3 ? 0 : row - 3 < kRows ? row - 3 : kRows - 1; }

}  // namespace

Sky::~Sky() {
    if (panorama_) gpu_.destroy(panorama_);
}

void Sky::clear() { composed_ = -1; }

void Sky::draw(Scene& scene, const Surroundings& s) {
    mesh3d::Scene& meshes = scene.meshes();
    meshes.fog = s.distance.fog();
    meshes.far_fade = s.distance.far_fade(scene.camera().pos);
    meshes.brightest = 1.f;
    meshes.sway = {};
    if (s.under_water) {
        // [800A4F2C, 8007DAE8] 8 pixels of the canvas, one wave in 64 lines, a line a tick.
        constexpr float kTurn = 2.f * std::numbers::pi_v<float>;
        meshes.sway.amplitude = 8.f / (scene.canvas_right() - scene.canvas_left());
        meshes.sway.frequency = kTurn * kCanvasH / 64.f;
        meshes.sway.phase = static_cast<float>(std::fmod(s.game_time, 64.0)) * kTurn / 64.f;
    }
    if (s.sky_visible) draw_background(scene, s.sky_id, s.sky_brightness, s.sky_column_shift);
    HorizonState horizon = s.horizon;
    horizon.game_time = s.game_time;
    draw_horizon(scene, horizon);
    // [800A2F14]
    if (s.tinted) {
        Color tint = s.tint;
        // Of a quarter the console's 5 bits leave whole steps only, a visibly weaker tint.
        const auto whole = [](std::uint8_t v) { return static_cast<std::uint8_t>((v >> 5) * 32); };
        if (s.tint_blend_mode == 3) tint = {whole(tint.r), whole(tint.g), whole(tint.b)};
        scene.screen_fill(tint, blend_from_abr(s.tint_blend_mode), 1);
    }
    if (s.darkness > 0.f) {
        const auto v = static_cast<std::uint8_t>(std::min(s.darkness * 4.f, 255.f));
        scene.screen_fill({v, v, v}, Blend::Subtract, 1);
    }
}

void Sky::compose(int sky_id) {
    if (composed_ == sky_id) return;
    composed_ = sky_id;
    if (panorama_) gpu_.destroy(panorama_);
    panorama_ = {};
    if (sky_id <= 0 || sky_id >= static_cast<int>(kTileMaps.size())) return;
    const std::optional<TextureStore::Pixels> source =
        textures_.pixels("LEVEL1/TIM/BGROUNDS/" + std::string(kBackgroundNames[static_cast<std::size_t>(sky_id)]));
    if (!source || source->width < 4 || source->height < 8) return;
    const int tw = source->width / 4, th = source->height / 8;
    const int width = tw * kColumns, height = th * kRowCount;
    std::vector<std::uint8_t> out(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    const TileMap& map = kTileMaps[static_cast<std::size_t>(sky_id)];
    for (int row = 0; row < kRowCount; ++row) {
        const auto& tiles = map[static_cast<std::size_t>(map_row(row + kFirstRow))];
        for (int y = 0; y < th; ++y) {
            for (int column = 0; column < kColumns; ++column) {
                const int tile = tiles[static_cast<std::size_t>(column)];
                const std::size_t from = (static_cast<std::size_t>((tile >> 2) * th + y) * static_cast<std::size_t>(source->width) +
                                          static_cast<std::size_t>((tile & 3) * tw)) * 4;
                const std::size_t to = (static_cast<std::size_t>(row * th + y) * static_cast<std::size_t>(width) +
                                        static_cast<std::size_t>(column * tw)) * 4;
                std::copy_n(source->rgba.begin() + static_cast<std::ptrdiff_t>(from), tw * 4,
                            out.begin() + static_cast<std::ptrdiff_t>(to));
            }
        }
    }
    // The picture is opaque: the STP bit has no meaning here.
    for (std::size_t i = 3; i < out.size(); i += 4) out[i] = 255;
    panorama_ = gpu_.create(width, height, out, {.wrap_v = sh::gfx::Wrap::Clamp, .mips = false, .name = "sky"});
}

void Sky::draw_background(Scene& scene, int sky_id, float brightness, int column_shift) {
    compose(sky_id);
    if (!panorama_ || brightness <= 0.f) return;
    // A picture that slides past the window: 1024 pixels around, a quarter of the angle.
    const Vec3 angles = scene.camera().angles;
    const float x = angles.y * 0.25f + static_cast<float>(column_shift * kTileW);
    float pitch = std::fmod(angles.x, 4096.f);
    if (pitch >= 2048.f) pitch -= 4096.f;
    if (pitch < -2048.f) pitch += 4096.f;
    const float y = 72.f - pitch * 0.25f - static_cast<float>(kFirstRow * kTileH);

    const float left = scene.canvas_left(), right = scene.canvas_right();
    const auto shade = static_cast<std::uint8_t>(std::clamp(brightness, 0.f, 255.f));
    std::array<mesh3d::Vertex, 4> v;
    for (std::size_t i = 0; i < 4; ++i) {
        const float sx = (i & 1) ? right : left, sy = (i & 2) ? kCanvasH : 0.f;
        v[i].x = (sx - 256.f) / scene.camera().projection * 1000.f;
        v[i].y = (sy - 120.f) / scene.camera().projection * 1000.f;
        v[i].z = 1000.f;
        v[i].u = (x + sx) / static_cast<float>(kColumns * kTileW);
        v[i].v = (y + sy) / static_cast<float>(kRowCount * kTileH);
        v[i].rgba = {shade, shade, shade, 255};
    }
    mesh3d::Material m;
    m.texture = panorama_;
    m.layer = mesh3d::Layer::Background;
    m.fog = false;
    m.covers_all = true;
    constexpr std::array<std::uint32_t, 6> kIndices = {0, 1, 2, 2, 1, 3};
    scene.meshes().add_dynamic(v, kIndices, m, scene.eye_turn());
}

void Sky::draw_horizon(Scene& scene, const HorizonState& s) {
    if (!s.enabled) return;
    const Texture lava = textures_.find("LAVA");
    if (!lava) return;
    constexpr int kSquares = 10;
    constexpr float kSquare = 6000.f, kEdge = -30000.f;
    // The corners stand up to 511 units lower, by a pattern of two numbers that the routine shuffles.
    std::array<std::array<float, kSquares + 1>, kSquares + 1> lower{};
    std::uint32_t line = 0x492759A0u, next = 0x2F3789ECu;
    for (int r = 0; r <= kSquares; ++r) {
        std::uint32_t value = line;
        for (int c = 0; c <= kSquares; ++c) {
            lower[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = static_cast<float>(value >> 16 & 0x1FF);
            if (c % 3 == 2) value -= value << 8 | value >> 24;
        }
        line = next;
        for (int i = 0; i < 3; ++i) next -= next << 8 | next >> 24;
    }
    const float scroll =
        static_cast<float>(std::fmod(s.game_time * 16.0 / static_cast<double>(1 << std::clamp(s.scroll_shift, 0, 16)), 32.0));
    std::vector<mesh3d::Vertex> vertices;
    std::vector<std::uint32_t> indices;
    for (int r = 0; r < kSquares; ++r) {
        for (int c = 0; c < kSquares; ++c) {
            const auto base = static_cast<std::uint32_t>(vertices.size());
            float nearest = 1e9f, farthest = -1e9f;
            for (int i = 0; i < 4; ++i) {
                const int cc = c + (i & 1), rr = r + (i >> 1);
                const Vec3 p{kEdge + kSquare * static_cast<float>(cc),
                             s.y + lower[static_cast<std::size_t>(rr)][static_cast<std::size_t>(cc)],
                             kEdge + kSquare * static_cast<float>(rr)};
                const float z = scene.to_eye(scene.camera().pos + p).z;
                nearest = std::min(nearest, z);
                farthest = std::max(farthest, z);
                const float k = 1.f - std::clamp(z / 16384.f, 0.f, 1.f);
                mesh3d::Vertex v;
                v.x = p.x, v.y = p.y, v.z = p.z;
                v.u = ((i & 1) ? 32.f : 0.f) / 32.f + scroll / 32.f;
                v.v = ((i >> 1) ? 32.f : 0.f) / 32.f + scroll / 32.f;
                v.rgba = {static_cast<std::uint8_t>(static_cast<float>(s.color.r) * k),
                          static_cast<std::uint8_t>(static_cast<float>(s.color.g) * k),
                          static_cast<std::uint8_t>(static_cast<float>(s.color.b) * k), 255};
                vertices.push_back(v);
            }
            if (farthest <= 0.f || nearest >= 16384.f) {
                vertices.resize(base);
                continue;
            }
            for (const std::uint32_t i : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(base + i);
        }
    }
    if (vertices.empty()) return;
    mesh3d::Material m;
    m.texture = lava.id;
    m.layer = mesh3d::Layer::Background;
    m.blend = s.translucent ? blend_from_abr(s.blend_mode) : Blend::Opaque;
    m.texel_blend = true;
    m.fog = false;
    scene.meshes().add_dynamic(vertices, indices, m);
}

}  // namespace blasto::view
