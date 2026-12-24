// Bolts, markers, rings, discs and texts as the original draws them and as the port does, before a black background:
// NAME.ref.png and NAME.png.
#include "game/weapons/weapons.h"
#include "mirror.h"
#include "oracle.h"
#include "render/frame/renderer.h"
#include "view/weapons/weapons_view.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>

namespace {

using namespace blasto;
namespace fs = std::filesystem;

class Studio {
public:
    using Extra = std::function<void(oracle::Machine&, World&, Weapons&)>;

    Studio(sh::frame::Renderer& renderer, fs::path data, fs::path out)
        : renderer_(renderer),
          data_(std::move(data)),
          out_(std::move(out)),
          textures_(renderer.textures(), [this](const std::string& path) { return read(path); }),
          view_({renderer, textures_, {}}, actors_),
          world_({[](const std::string&) { return std::nullopt; }, {}}) {
        oracle::Config config;
        config.draw = true;
        config.disc = (fs::path(BL_PROJECT_DIR) / "../blasto-decomp/disks/Blasto/Blasto.cue").string();
        if (const char* disc = std::getenv("BLASTO_DISC")) config.disc = disc;
        m_ = std::make_unique<oracle::Machine>(config);
        m_->start_level(0);
        m_->run_ticks(900);
        // The level, the sky, the actors, particles, sprites, bars and scripts.
        for (const u32 function : {0x8006B7A0u, 0x80066E14u, 0x8003F114u, 0x80084794u, 0x80088B58u, 0x80062E80u}) {
            m_->on_call(function, [](oracle::Machine&) { return true; });
        }
        m_->on_call(0x8008BECC, [this](oracle::Machine& m) {
            if (extra_) {
                mirror_->import();
                Weapons& weapons = world_.system<Weapons>();
                weapons.begin_tick();
                extra_(m, world_, weapons);
            }
            return false;
        });
        for (const u32 color : {0x12Cu, 0x12Eu, 0x130u}) m_->w16(m_->game() + color, 0);
        for (const u32 color : {0x2ECu, 0x2F0u, 0x2F4u}) m_->w32(m_->game() + color, 0);
        mirror_ = std::make_unique<test::Mirror>(*m_, world_);
    }

    // Right, down and forward from the camera.
    Vec3i at(s32 right, s32 down, s32 forward) {
        const u32 g = m_->game();
        const s32 yaw = m_->rs16(g + 0x3E);
        return {m_->rs32(g + 0x14) + ((right * rcos(yaw) + forward * rsin(yaw)) >> 12), m_->rs32(g + 0x18) + down,
                m_->rs32(g + 0x1C) + ((forward * rcos(yaw) - right * rsin(yaw)) >> 12)};
    }

    void picture(const std::string& name, Extra extra) {
        extra_ = std::move(extra);
        view_.reset();
        for (int i = 0; i < 3; ++i) {
            m_->run_ticks(1);
            actors_.capture(world_);
            view_.tick(world_);
        }
        m_->save_picture((out_ / (name + ".ref.png")).string());
        renderer_.capture_png(out_ / (name + ".png"));
        if (renderer_.begin_frame()) {
            const PlayerState& p = world_.player(0);
            view::Camera camera;
            const auto part = [](s32 value, float unit = 1.f) { return static_cast<float>(value) / unit; };
            camera.pos = {part(p.camera_pos.x), part(p.camera_pos.y), part(p.camera_pos.z)};
            camera.angles = {part(p.camera_rot.x), part(p.camera_rot.y), part(p.camera_rot.z)};
            camera.scale = {part(p.view_scale.x, 4096.f), part(p.view_scale.y, 4096.f), part(p.view_scale.z, 4096.f)};
            scene_.begin({1.f, world_.game().frame, 0.0}, camera, renderer_.aspect());
            view_.draw(world_, scene_);
            scene_.finish_world();
            renderer_.draw_scene(scene_.meshes(), scene_.mesh_camera(), {0.f, 0.f, 0.f, 1.f});
            scene_.draw_screen(renderer_.canvas());
        }
        renderer_.end_frame();
    }

private:
    static std::optional<std::string> read_script(const std::string& path) {
        std::ifstream in(fs::path(BL_GAMEDATA) / path, std::ios::binary);
        if (!in) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(in), {});
    }
    std::optional<std::string> read(const std::string& path) const {
        constexpr std::string_view kPrefix = "convert/";
        if (path.starts_with("scripts/")) return read_script(path);
        std::ifstream in(data_ / (path.starts_with(kPrefix) ? path.substr(kPrefix.size()) : path), std::ios::binary);
        if (!in) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(in), {});
    }

    sh::frame::Renderer& renderer_;
    fs::path data_, out_;
    view::TextureStore textures_;
    ActorDrawList actors_;
    view::WeaponsView view_;
    view::Scene scene_;
    World world_;
    std::unique_ptr<oracle::Machine> m_;
    std::unique_ptr<test::Mirror> mirror_;
    Extra extra_;
};

// A script command of the original on the object `self`.
void command(oracle::Machine& m, u32 function, u32 self, std::initializer_list<s32> args) {
    static const u32 script = m.scratch_alloc(0x80);
    u32 at = 0x1F800008;
    for (const s32 value : args) {
        m.w32(at, static_cast<u32>(value));
        at += 0x1C;
    }
    const u32 before = m.r32(0x800CDC64);
    m.cpu.r[23] = script;
    m.w32(0x800CDC64, self + 0x10);
    m.call(function, {});
    m.w32(0x800CDC64, before);
}

int run(const char* data, const char* out) {
    auto host = sh::gpu::DeviceHost::create(sh::gpu::device_params("gl", 1024, 768, 0, 0));
    if (!host) return 1;
    sh::frame::Renderer renderer(*host);
    sh::frame::Settings settings;
    settings.hdr = false;
    settings.swap_interval = 0;
    settings.filtering = sh::gfx::Filtering::Bilinear;
    renderer.apply(settings);
    fs::create_directories(out);
    Studio studio(renderer, data, out);

    studio.picture("bolts", [&](oracle::Machine& m, World&, Weapons& weapons) {
        static const u32 record = m.scratch_alloc(0x490);
        struct Shot {
            s32 right, down, forward, step_right, step_forward, tail;
            Rgb color;
        };
        const Shot shots[] = {{-900, 100, 1500, 100, 0, 10, {255, 80, 40}},
                              {500, 300, 1500, 0, 90, 10, {60, 200, 255}},
                              {1200, -300, 2500, 70, 70, 0, {90, 90, 250}},
                              {300, -500, 1800, -60, 30, 6, {150, 90, 0}}};
        for (const Shot& shot : shots) {
            BoltPicture bolt;
            bolt.pos = studio.at(shot.right, shot.down, shot.forward);
            const Vec3i to = studio.at(shot.right + shot.step_right, shot.down + 5, shot.forward + shot.step_forward);
            bolt.step = {to.x - bolt.pos.x, to.y - bolt.pos.y, to.z - bolt.pos.z};
            bolt.length = 7;
            bolt.tail = shot.tail;
            bolt.color = shot.color;
            weapons.draw().bolts.push_back(bolt);
            const auto store = [&m](u32 a, const Vec3i& v) {
                m.w32(a, static_cast<u32>(v.x)), m.w32(a + 4, static_cast<u32>(v.y)),
                    m.w32(a + 8, static_cast<u32>(v.z));
            };
            store(record + 0x1F4, bolt.pos);
            store(record + 0x25C, bolt.step);
            m.w32(record + 0x3AC, static_cast<u32>(shot.color.r << 24 | shot.color.g << 16 | shot.color.b << 8 | 18));
            m.w16(record + 0x396, 7);
            m.w16(record + 0x398, static_cast<u32>(shot.tail));
            m.w16(record + 0x39A, shot.tail != 0);
            m.call(0x8008FB78, {record});
        }
    });
    studio.picture("marker", [&](oracle::Machine& m, World& world, Weapons& weapons) {
        m.w32(0x801F4858, m.player());
        m.w16(m.player() + 0x47E, 1);
        m.call(0x8008D12C);
        weapons.draw().markers.push_back({world.player(0).actor, 0});
    });
    struct Ring {
        const char* name;
        s32 radius, spread, outer, inner, height, pulse;
    };
    const Ring rings[] = {{"ring_grey", 500, 60, 100, 60, 0, 0},
                          {"ring_colors", 500, 40, 0x3060FF00, static_cast<s32>(0xFF602001), 0, 0},
                          {"ring_cone", 400, 80, 0x20FF4000, 0x40408000, 200, 0},
                          {"ring_pulse", 500, 60, 200, 200, 0, 32}};
    for (const Ring& ring : rings) {
        studio.picture(ring.name, [&](oracle::Machine& m, World&, Weapons& weapons) {
            const Vec3i pos = studio.at(0, 400, 1900);
            command(
                m, 0x800957BC, m.player(),
                {ring.radius, ring.spread, ring.outer, ring.inner, pos.x, pos.y, pos.z, 0, ring.height, ring.pulse});
            RingPicture picture;
            picture.pos = pos;
            picture.radius = ring.radius, picture.spread = ring.spread;
            picture.outer_color = static_cast<u32>(ring.outer), picture.inner_color = static_cast<u32>(ring.inner);
            picture.height = ring.height, picture.pulse = ring.pulse;
            weapons.draw().rings.push_back(picture);
        });
    }
    studio.picture("discs", [&](oracle::Machine& m, World&, Weapons& weapons) {
        for (const bool blue : {false, true}) {
            const Vec3i pos = studio.at(blue ? 600 : -600, 0, 1900);
            const s32 radius = blue ? 40 : 80;
            command(m, 0x80094714, m.player(),
                    {static_cast<s32>(static_cast<u32>(radius) | (blue ? 0x80000000u : 0u)), pos.x, pos.y, pos.z});
            weapons.draw().discs.push_back({pos, radius, blue, blue ? 1 : 2});
        }
    });
    static const char* const kNames[] = {"texts_pistol", "texts_rapid", "texts_flame", "texts_heat", "texts_alien",
                                         "texts_ice",    "texts_nuke",  "texts_mega",  "texts_laser"};
    for (s32 weapon = 1; weapon <= 9; ++weapon) {
        studio.picture(kNames[weapon - 1], [&](oracle::Machine& m, World&, Weapons& weapons) {
            static const u32 model = m.scratch_alloc(0x490);
            const s32 id = weapon == 9 ? 0x29A : weapon;
            command(m, 0x800966DC, model, {id, 100});
            weapons.player(0).pistol_level = 0;
            weapons.player(0).special_weapon = 2;
            weapons.player(0).ammo = 173;
            weapons.player(0).ammo_display_timer = 60;
            m.w16(0x800CD432, 2), m.w16(0x800CD436, 173), m.w16(0x800CD540, 60);
            weapons.draw_banner(0, nullptr, id, 100);
            weapons.update_effects();
        });
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) return std::fputs("bl_weapons_pictures GAMEDATA/convert OUT_DIR\n", stderr), 2;
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "%s\n", SDL_GetError()), 1;
    const int result = run(argv[1], argv[2]);
    SDL_Quit();
    return result;
}
