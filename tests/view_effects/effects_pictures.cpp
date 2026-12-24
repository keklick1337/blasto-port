// Lets the original make every kind of emitter and billboard before a black background, takes the state it draws them
// from into the port and saves both pictures: NAME.ref.png and NAME.png.
#include "game/effects/effects.h"
#include "mirror.h"
#include "oracle.h"
#include "render/frame/renderer.h"
#include "view/effects/effects_view.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

namespace blasto {

constexpr u32 kEmitters = 0x801F4DA0, kBillboards = 0x800D2FD8;

// Reads the tables of the original.
struct EffectsState {
    static void load(Effects& effects, oracle::Machine& m) {
        const u32 mask = m.r32(0x800CD2E0);
        for (u32 i = 0; i < 32; ++i) {
            Emitter& e = effects.emitters_[i];
            const u32 serial = e.serial;
            const Emitter old = e;
            e = {};
            if (((mask >> i) & 1) == 0) continue;
            const u32 a = kEmitters + i * 0x2C;
            e.used = 1;
            e.pos = {m.rs32(a), m.rs32(a + 4), m.rs32(a + 8)};
            e.age = m.rs16(a + 0x10);
            e.type = m.rs16(a + 0x12);
            e.flags = m.r16(a + 0x18);
            e.particle_count = m.rs16(a + 0x1A);
            e.frames_left = m.rs16(a + 0x28);
            e.view_distance = m.rs16(a + 0x2A);
            e.serial = old.used != 0 && old.type == e.type ? serial : ++effects.serial_;
            const EmitterDef& def = *emitter_def(e.type);
            for (u32 n = 0; n < static_cast<u32>(e.particle_count); ++n) {
                Particle& p = e.particles[n];
                const u32 b = m.r32(a + 0x14) + n * 0x2C;
                p.angle = m.rs16(b);
                p.angle_step = m.rs16(b + 8);
                p.offset_x = m.rs16(b + 0x10), p.offset_y = m.rs16(b + 0x12);
                p.red = m.rs16(b + 0x18), p.green = m.rs16(b + 0x1A), p.blue = m.rs16(b + 0x1C);
                p.respawn_period = m.rs16(b + 0x1E), p.next_respawn = m.rs16(b + 0x20);
                p.vel_x = m.rs16(b + 0x22), p.vel_y = m.rs16(b + 0x24);
                p.width = m.rs16(b + 0x26), p.height = m.rs16(b + 0x28);
                p.start_delay = m.rs16(b + 0x2A);
                // The place of the cell on the texture page, less that of the texture.
                const u32 texture = m.r32(a + 0x1C);
                if (texture == 0 || def.texture_columns < 2) continue;
                const bool four_bits = (m.r32(texture + 4) & 0x3C00) == 0x1000;
                const s32 u = (m.r16(texture + 2) & 0x3F) << (four_bits ? 2 : 1);
                p.column = static_cast<u8>((m.rs16(b + 0x14) - u) / m.rs16(a + 0x24));
                p.row = static_cast<u8>((m.rs16(b + 0x16) - static_cast<s32>(m.r32(texture + 4) & 0xFF)) /
                                        m.rs16(a + 0x26));
            }
        }
        for (u32 i = 0; i < 62; ++i) {
            Billboard& b = effects.billboards_[i];
            b = {};
            if (((m.r32(0x800CD3DC + (i >> 5) * 4) >> (i & 31)) & 1) == 0) continue;
            const u32 a = kBillboards + i * 0x48;
            b.used = 1;
            b.serial = i + 1000;
            b.type = m.r8(a + 0x1C);
            b.pos = {m.rs32(a), m.rs32(a + 4), m.rs32(a + 8)};
            b.flags = m.rs32(a + 0xC) & ~0x800;  // the port never waits for a texture
            b.age = m.rs16(a + 0x10);
            b.angle = m.rs16(a + 0x12);
            b.size = m.rs16(a + 0x14);
            b.depth_bias = static_cast<s16>(static_cast<s32>(m.r32(a + 0x14) << 6) >> 22);
            b.row = m.r8(a + 0x1F), b.column = m.r8(a + 0x20);
            b.color = {m.r8(a + 0x21), m.r8(a + 0x22), m.r8(a + 0x23)};
            b.width = m.rs16(a + 0x3E), b.height = m.rs16(a + 0x46);
        }
    }
};

}  // namespace blasto

namespace {

using namespace blasto;
namespace fs = std::filesystem;

class Studio {
public:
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
        m_->run_ticks(900);  // the camera has come down to the player
        const auto nothing = [](oracle::Machine&) { return true; };
        // The level, the sky, the actors, the ammunition; scripts, so that nobody else makes effects.
        for (const u32 function : {0x8006B7A0u, 0x80066E14u, 0x8003F114u, 0x8008BECCu, 0x80062E80u})
            m_->on_call(function, nothing);
        m_->on_call(0x80084794, [this](oracle::Machine& m) {
            mirror_->import();
            EffectsState::load(effects(), m);
            effects().end_picture();
            effects().begin_tick();
            if (extra_) extra_(m, world_);
            return false;
        });
        for (const u32 color : {0x12Cu, 0x12Eu, 0x130u}) m_->w16(m_->game() + color, 0);
        for (const u32 color : {0x2ECu, 0x2F0u, 0x2F4u}) m_->w32(m_->game() + color, 0);
        point_ = m_->scratch_alloc(16);
        mirror_ = std::make_unique<test::Mirror>(*m_, world_);
    }

    // Right, down and forward from the camera.
    u32 at(s32 right, s32 down, s32 forward) {
        const u32 g = m_->game();
        const s32 yaw = m_->rs16(g + 0x3E);
        const s32 x = (right * rcos(yaw) + forward * rsin(yaw)) >> 12,
                  z = (forward * rcos(yaw) - right * rsin(yaw)) >> 12;
        m_->w32(point_, m_->r32(g + 0x14) + static_cast<u32>(x));
        m_->w32(point_ + 4, m_->r32(g + 0x18) + static_cast<u32>(down));
        m_->w32(point_ + 8, m_->r32(g + 0x1C) + static_cast<u32>(z));
        return point_;
    }
    s32 emitter(s32 type, s32 right, s32 down, s32 forward, s32 count) {
        return static_cast<s16>(
            m_->call(0x80083C44, {static_cast<u32>(type), at(right, down, forward), static_cast<u32>(count), 0}));
    }
    s32 billboard(s32 type, s32 right, s32 down, s32 forward, s32 size) {
        const u32 made = m_->call(0x8008810C, {static_cast<u32>(type), at(right, down, forward), 0});
        m_->call(0x80087A90, {made, static_cast<u32>(size)});
        return static_cast<s32>(made);
    }
    using Extra = std::function<void(oracle::Machine&, World&)>;
    // What scripts and actors do in every tick, in the original and in the port.
    void each_tick(Extra extra) { extra_ = std::move(extra); }
    void clear() {
        extra_ = {};
        effects().clear_billboards();
        m_->call(0x80083758);
        m_->call(0x800875E0);
        m_->run_ticks(2);
        view_.reset();
    }
    void run(u32 ticks) {
        for (u32 i = 0; i < ticks; ++i) {
            m_->run_ticks(1);
            effects().update();
            actors_.capture(world_);
            view_.tick(world_);
        }
    }
    void save(const std::string& name) {
        m_->save_picture((out_ / (name + ".ref.png")).string());
        renderer_.capture_png(out_ / (name + ".png"));
        if (renderer_.begin_frame()) {
            const PlayerState& p = world_.player(0);
            view::Camera camera;
            camera.pos = {static_cast<float>(p.camera_pos.x), static_cast<float>(p.camera_pos.y),
                          static_cast<float>(p.camera_pos.z)};
            camera.angles = {static_cast<float>(p.camera_rot.x), static_cast<float>(p.camera_rot.y),
                             static_cast<float>(p.camera_rot.z)};
            camera.scale = {static_cast<float>(p.view_scale.x) / 4096.f, static_cast<float>(p.view_scale.y) / 4096.f,
                            static_cast<float>(p.view_scale.z) / 4096.f};
            scene_.begin({1.f, world_.game().frame, 0.0}, camera, renderer_.aspect());
            view_.draw(world_, scene_);
            scene_.finish_world();
            renderer_.draw_scene(scene_.meshes(), scene_.mesh_camera(), {0.f, 0.f, 0.f, 1.f});
            scene_.draw_screen(renderer_.canvas());
        }
        renderer_.end_frame();
    }

private:
    Effects& effects() { return world_.system<Effects>(); }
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
    view::EffectsView view_;
    view::Scene scene_;
    World world_;
    std::unique_ptr<oracle::Machine> m_;
    std::unique_ptr<test::Mirror> mirror_;
    Extra extra_;
    u32 point_ = 0;
};

// A script command of the original on the object `self`.
s32 command(oracle::Machine& m, u32 function, u32 self, std::initializer_list<s32> args) {
    u32 at = 0x1F800008;
    for (const s32 value : args) {
        m.w32(at, static_cast<u32>(value));
        at += 0x1C;
    }
    const u32 before = m.r32(0x800CDC64);
    m.w32(0x800CDC64, self + 0x10);
    const s32 result = static_cast<s32>(m.call(function, {}));
    m.w32(0x800CDC64, before);
    return result;
}

void screen_and_actors(Studio& studio) {
    for (const std::string name : {"meters", "air", "tint", "look", "steam", "flames", "ribbon"}) {
        for (const bool draw : {false, true}) {  // the first time the textures are loaded
            studio.clear();
            int tick = 0;
            studio.each_tick([&](oracle::Machine& m, World& world) {
                Effects& effects = world.system<Effects>();
                const u32 body = m.player();
                Actor& player = *world.actor(world.player(0).actor);
                // Scripts ask for these pictures before they use them.
                if (++tick == 1 && name == "steam") m.call(0x8003E738, {0x800CD374});
                if (tick == 1 && name == "flames") m.call(0x8003E738, {0x800CD4E8});
                if (name == "meters") {
                    if (tick == 1) command(m, 0x8008A138, body, {1}), effects.show_lives(0, 1);
                    command(m, 0x8008A138, body, {2}), effects.show_lives(0, 2);
                    m.call(0x8008B324, {1900}), effects.show_fuel(0, 1900);
                    m.call(0x8008B0C4, {700, 1000}), effects.show_boss_health(700, 1000);
                } else if (name == "air") {
                    world.player(0).air = 900;
                    m.call(0x8008B2AC, {900}), effects.show_air(0);
                    m.w32(0x800CD400, 10), effects.show_player_health(0);
                } else if (name == "tint") {
                    command(m, 0x8008A388, body, {200, 100, 20, 1});
                    effects.tint_screen(0, {200, 100, 20}, true);
                } else if (name == "look") {
                    m.call(0x80096514, {});
                    effects.draw_look_frame(0, m.rs16(0x800CDD42) - m.rs32(0x800CCD34),
                                            world.actor(world.player(0).camera)->rot.x);
                } else if (name == "steam") {
                    const s32 end = player.pos.y + 1500;
                    m.w32(body + 0x3FC, static_cast<u32>(end)), player.vector_a.y = end;
                    command(m, 0x80089ACC, body, {1}), effects.draw_steam_jet(player, true);
                } else if (name == "flames") {
                    command(m, 0x800941AC, body, {8, 100, -500, 0});
                    effects.draw_jet_flame(player, 8, {100, -500, 0});
                } else if (name == "ribbon") {
                    // From his feet to his head.
                    m.call(0x80091198, {body, 3});
                    effects.draw_ribbon_to_player(player);
                }
            });
            studio.run(draw && name != "ribbon" ? 5 : 30);
            if (draw) studio.save(name);
        }
    }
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
    // Textures come from the disc after the first of their kind is made.
    for (int pass = 0; pass < 2; ++pass) {
        for (s32 first = 0; first < 29; first += 8) {
            studio.clear();
            for (s32 i = 0; i < 8 && first + i < 29; ++i) {
                studio.emitter(first + i, (i % 4) * 700 - 1050, (i / 4) * 700 - 350, 2200, 24);
            }
            studio.run(pass == 0 ? 30 : 6);
            if (pass == 1) studio.save("emitters" + std::to_string(first));
        }
        for (s32 first = 1; first < 39; first += 8) {
            studio.clear();
            for (s32 i = 0; i < 8 && first + i < 39; ++i) {
                studio.billboard(first + i, (i % 4) * 900 - 1350, (i / 4) * 900 - 450, 2600, 50);
            }
            studio.run(pass == 0 ? 30 : 12);
            if (pass == 1) studio.save("billboards" + std::to_string(first));
        }
    }
    screen_and_actors(studio);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) return std::fputs("bl_effects_pictures GAMEDATA/convert OUT_DIR\n", stderr), 2;
    if (!SDL_Init(SDL_INIT_VIDEO)) return std::fprintf(stderr, "%s\n", SDL_GetError()), 1;
    const int result = run(argv[1], argv[2]);
    SDL_Quit();
    return result;
}
