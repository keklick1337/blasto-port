#pragma once

#include "game/effects/effect_table.h"
#include "game/math/fixed.h"
#include "game/world.h"

#include <array>
#include <string>
#include <vector>

namespace blasto {

constexpr int kMaxEmitters = 32;
constexpr int kMaxParticles = 32;   // of one emitter
constexpr int kMaxBillboards = 62;  // the six low bits of a handle
constexpr s32 kHealthBarFrames = 70;
constexpr s32 kMaxViewDistance = 12000;

struct Rgb {
    u8 r = 0, g = 0, b = 0;
    bool operator==(const Rgb&) const = default;
};

// A particle moves on the screen, not in the world: offsets and velocities are pixels of a 512 x 240 canvas at a
// distance of 960 units, further away smaller. Fields `shown_*` are what the picture of this tick shows, which is the
// state before the particle moved.
struct Particle {
    s16 angle = 0;  // 256 = full turn
    s16 angle_step = 0;
    s16 offset_x = 0, offset_y = 0;
    s16 vel_x = 0, vel_y = 0;
    s16 width = 0, height = 0;
    s16 red = 0, green = 0, blue = 0;
    s16 respawn_period = 0;
    s16 next_respawn = 0;  // age of the emitter at which it starts again, 0 = never
    s16 start_delay = 0;
    u8 column = 0, row = 0;  // its picture in the texture
    u8 lives = 0;            // counts its starts: another life is another particle for the interpolation
    u8 shown = 0;
    u8 shown_life = 0;
    Rgb shown_color{};
    s16 shown_x = 0, shown_y = 0;
    s16 shown_angle = 0;

    void sync(StateIo& io);
};

enum EmitterFlag : u16 {
    kEmitterOddFrame = 0x4,
    kEmitterSizeNotFixed = 0x20,  // the sizes are still those of the table, to be scaled once by the distance
    kEmitterWaitsForTexture = 0x800,
    kEmitterMadeUnderWater = 0x1000,
};

struct Emitter {
    u8 used = 0;
    u32 serial = 0;  // another for every emitter: which one it is, for the interpolation
    Vec3i pos{};
    s16 age = 0;
    s16 type = 0;
    u16 flags = 0;
    s16 frames_left = 0;    // ends at -1
    s16 view_distance = 0;  // ends when further from the cameras along an axis
    u8 shown = 0;           // drawn in this tick
    u8 shown_additive = 0;  // always blended, because the camera is under water
    s16 particle_count = 0;
    std::array<Particle, kMaxParticles> particles{};

    void sync(StateIo& io);
};

enum BillboardFlag : s32 {
    kBillboardEnding = 0x1,
    kBillboardEnded = 0x2,
    kBillboardFadingIn = 0x8,
    kBillboardFadingOut = 0x10,
    kBillboardFar = 0x80,
    kBillboardStopped = 0x100,      // no animation, no fading
    kBillboardUsesCorners = 0x200,  // a fixed quad instead of facing the camera
    kBillboardHidden = 0x400,
    kBillboardWaitsForTexture = 0x800,
    kBillboardAtLastFrame = 0x2000,
};

// Billboard::shown when the owner is outside the original's picture: only a wider one can show it.
inline constexpr u8 kShownBeside = 2;

struct Billboard {
    u8 used = 0;
    u8 generation = 0;  // 0..3, bits 6 and 7 of the handle
    u32 serial = 0;     // another for every billboard
    u8 type = 0;
    Vec3i pos{};        // in the world, or in the space of the owner
    EntityRef owner{};  // drawn in the owner's space and hidden with it
    s32 flags = 0;
    s16 age = 0;    // frames in the current phase of the fading
    s16 angle = 0;  // 256 = full turn
    s16 size = 0;
    s16 width = 0, height = 0;  // half sizes in world units
    s16 depth_bias = 0;         // pulled towards the camera by 4 times this
    u8 column = 0, row = 0;
    Rgb color{};                     // 0x80 = the picture's own
    std::array<Vec3i, 4> corners{};  // upper left, upper right, lower left, lower right; in the world
    u8 shown = 0;                    // drawn in this tick (1, or kShownBeside), with these:
    u8 shown_column = 0, shown_row = 0;
    s16 shown_angle = 0;
    Rgb shown_color{};

    void sync(StateIo& io);
};

enum ScreenSpriteFlag : s32 {
    kSpriteAddQuarter = 0x1,
    kSpriteAverage = 0x2,
    kSpriteAdd = 0x4,
    kSpriteSubtract = 0x8,
    kSpriteHidden = 0x10,
    kSpriteTurned = 0x40,  // by `angle` round the pivot; twice as wide, to undo the narrow pixels
};

// A picture on the canvas of 512 x 240 that stays until it is destroyed.
struct ScreenSprite {
    s32 handle = 0;
    s8 slot = -1;  // the player who sees it, -1 = everybody
    std::string texture;
    s16 x = 0, y = 0, width = 0, height = 0;
    Rgb color{0x80, 0x80, 0x80};
    u16 depth = 0;  // slot of the original's ordering table: 0 = in front, 8 units of distance each
    s16 angle = 0;  // 4096 = full turn
    s16 pivot_x = 0, pivot_y = 0;
    s32 flags = 0;

    void sync(StateIo& io);
};

// The meters of a player at the lower edge, and what they remember.
struct PlayerMeters {
    s32 health_always_shown = 0;  // [D_800CD404] an option of the player
    s32 health_timer = 0;         // [D_800CD400] frames the bar stays
    s32 shown_health = 0;         // [D_800CD410] follows the health, up by 100 a frame
    s32 shown_air = 0;            // [D_800CD424]
    s32 shown_fuel = 0;           // [D_800CD42C]
    s32 lives_sprite = 0;         // [D_800CD300]
    s32 lives_raised = 0;         // [D_800CD3E4] higher, over the fuel gauge

    void sync(StateIo& io);
};

struct BossMeter {
    s32 frame = 0;   // [D_800CD414] last frame it was asked for
    s32 health = 0;  // [D_800CD418]
    s32 timer = 0;   // [D_800CD41C]

    void sync(StateIo& io);
};

// --- What is drawn for one tick only: made again by each tick, not part of the state ---

// A mirrored bar of the texture HEALTH in the middle of the canvas.  // [8008A908]
struct MeterBar {
    enum class Kind : u8 { Health, Boss, Air, Fuel };
    Kind kind = Kind::Health;
    s8 slot = -1;      // player it belongs to, -1 = everybody
    s32 segments = 0;  // 1..20, 3 pixels each to both sides
    s32 y = 0;
    s32 shift = 0;  // height = that of the picture >> shift
    Rgb color{};
};
// "X n" beside the face.
struct LivesText {
    s8 slot = 0;
    s16 y = 0;
    s16 lives = 0;
};
// [80089ACC] A column of steam from an actor down to a height.
struct SteamJet {
    EntityRef actor{};
    Vec3i pos{};
    s32 top = 0;    // world y where it begins; y points down
    s32 end = 0;    // of the lower end
    s32 frame = 0;  // of the animation, for the lowest of the pieces of 800 units
};
// [80093E64] Two crossed quads, in the space of an actor.
struct JetFlame {
    EntityRef actor{};
    Vec3s offset{};
    s32 size = 0;
};
// [80091198] A twisting band of light from an actor to the player.
struct EnergyRibbon {
    EntityRef from{};
    EntityRef to{};
    s32 length = 0;  // grows to 25 pieces
    s32 time = 0;    // GameState::frame
};
// [8008A388]
struct ScreenTint {
    s8 slot = 0;
    Rgb color{};
    bool blend = false;
};

struct LookFrame {
    s8 slot = 0;
    s32 yaw = 0;  // from the player's own direction, 4096 = full turn
    s32 pitch = 0;
};

struct EffectPictures {
    std::vector<MeterBar> meters;
    std::vector<LivesText> lives;
    std::vector<SteamJet> steam_jets;
    std::vector<JetFlame> flames;
    std::vector<EnergyRibbon> ribbons;
    std::vector<ScreenTint> tints;
    std::vector<LookFrame> look_frames;
};

// Particles, billboards, sprites on the screen and the meters: everything the original's effects.c shows that is no
// weapon. The view draws it from here; nothing here knows how. Handles are small numbers, 0 = none, and every function
// ignores a handle that does not exist (any more).
class Effects final : public System {
public:
    explicit Effects(World& world) : world_(world) {}
    void sync(StateIo& io) override;

    const std::array<Emitter, kMaxEmitters>& emitters() const { return emitters_; }
    const std::array<Billboard, kMaxBillboards>& billboards() const { return billboards_; }
    const std::vector<ScreenSprite>& screen_sprites() const { return screen_sprites_; }  // the first is drawn first
    const EffectPictures& pictures() const { return pictures_; }

    // --- Emitters. Handle = slot + 1 ---

    // `count`: at most 32 particles; scale 0 = the size of the table, else size * scale / 102.  // [80083C44]
    s32 create_emitter(s32 type, const Vec3i& pos, s32 count, s32 scale = 0);
    s32 create_emitter(EmitterType type, const Vec3i& pos, s32 count, s32 scale = 0) {
        return create_emitter(static_cast<s32>(type), pos, count, scale);
    }
    void set_emitter_pos(s32 emitter, const Vec3i& pos);        // [80084424]
    void set_emitter_frames_left(s32 emitter, s32 frames);      // [800844A0]
    void set_emitter_color(s32 emitter, s32 r, s32 g, s32 b);   // [800844E4]
    void set_emitter_view_distance(s32 emitter, s32 distance);  // [8008545C]
    // For runs beside the original: emitters whose texture is not there yet, one bit each.
    void without_textures(u32 emitters) { without_textures_ = emitters; }
    void clear_emitters();  // [80083758]

    // --- Billboards ---

    // `owner`: the position is in the actor's space.  // [8008810C]
    s32 create_billboard(s32 type, const Vec3i& pos, EntityRef owner = {});
    s32 create_billboard(BillboardType type, const Vec3i& pos, EntityRef owner = {}) {
        return create_billboard(static_cast<s32>(type), pos, owner);
    }
    Billboard* billboard(s32 handle);                                     // [80087508] looks at the slot only
    bool set_billboard_pos(s32 handle, const Vec3i& pos);                 // [800879F0] and faces the camera again
    bool set_billboard_corner(s32 handle, u32 corner, const Vec3i& pos);  // [80087910]
    bool set_billboard_size(s32 handle, s32 size);                        // [80087A90]
    s32 billboard_size(s32 handle);                                       // [80087A58]
    bool set_billboard_color(s32 handle, s32 r, s32 g, s32 b);            // [80087CB0]
    bool billboard_color(s32 handle, s32& r, s32& g, s32& b);             // [80087C40]
    bool set_billboard_depth_bias(s32 handle, s32 bias);                  // [80087584]
    bool set_billboard_hidden(s32 handle, bool hidden);                   // [800877C4]
    bool set_billboard_stopped(s32 handle, bool stopped);                 // [80087D58]
    void destroy_billboard(s32 handle);                                   // [800878E8] the slot is free two ticks later
    s32 billboard_ending(s32 handle);                                     // [80087B2C] 0 = lives on
    // Up to four handles in the bytes of a number.
    bool set_billboards_hidden(s32 handles, bool hidden);  // [80087894]
    void destroy_billboards(s32 handles);                  // [800878C0]
    void clear_billboards();                               // [800875E0] the screen sprites too
    // Colours the three billboards in the bytes of `lights` between two colours and lets them grow.  // [800962AC]
    void blend_light_colors(u32 from, u32 to, s32 value, s32 range, s32 lights);

    // --- Sprites on the screen ---

    s32 create_screen_sprite(std::string_view texture);  // [8008A014]
    ScreenSprite* screen_sprite(s32 handle);
    void destroy_screen_sprite(s32 handle);              // [8008A0D0]
    void clear_screen_sprites();                         // [8008A0F4]
    void tint_screen(int slot, Rgb color, bool blend) {  // [8008A388] in this tick
        pictures_.tints.push_back({static_cast<s8>(slot), color, blend});
    }
    // The frame round the view while the player looks around; yaw: from his own direction.  // [80096514]
    void draw_look_frame(int slot, s32 yaw, s32 pitch) {
        pictures_.look_frames.push_back({static_cast<s8>(slot), yaw, pitch});
    }

    // --- Actors ---

    void update_shadows();                              // creates and places the shadows of all actors
    void water_ripples(const Actor& actor, s32 count);  // [8008A478] bubbles where it left the surface
    void body_effects(Actor& actor, s32 kind);          // [8008A550] smoke, steam or ripples
    s32 attach_shadow(Actor& actor);                    // [80040038] the billboard, 0 when it has one already
    void update_shadow(Actor& actor);                   // [8008A760]
    void draw_jetpack_flames(Actor& jetpack);           // [80093FF8] and the fuel gauge
    void draw_jet_flame(Actor& actor, s32 size, const Vec3s& offset);  // [800941AC]
    void update_fan(Actor& fan);                                       // [800961DC] wind and sound; kills in the blades
    void burst_bone(Actor& actor, s32 bone);                           // [80095C94] a limb is torn off
    void draw_ribbon_to_player(const Actor& from);                     // [80091198]
    s32 draw_steam_jet(Actor& actor, bool whole);                      // [80089ACC]

    // --- Meters. Nothing is shown while the player is dying, a title is on the screen or the game is paused ---

    void show_player_health(int slot) { meters_[static_cast<std::size_t>(slot)].health_timer = kHealthBarFrames; }
    void set_health_always_shown(int slot, bool shown) {
        meters_[static_cast<std::size_t>(slot)].health_always_shown = shown ? 1 : 0;
    }
    void show_boss_health(s32 health, s32 max_health);  // [8008B0C4] each frame
    void show_air(int slot);                            // [8008B2AC] each frame
    void show_fuel(int slot, s32 fuel);                 // [8008B324] each frame
    void show_lives(int slot, s32 mode);                // [8008A138]
    const PlayerMeters& meters(int slot) const { return meters_[static_cast<std::size_t>(slot)]; }

    // --- Phases ---

    // What is asked for between two pictures comes into the second, as with the drawing lists of the original: also
    // what the camera and the actors ask for after the first.
    void end_picture() { pictures_taken_ = 1; }
    void begin_tick();  // forgets the pictures that were taken; once after each
    void update();      // [80084794, 80088B58]

private:
    friend struct EffectsState;  // tests: puts the state of the original in

    // What the cameras of the players see of a point. With several players the camera decides that has the point in
    // front of it, the nearest of those.
    struct Sight {
        bool under_water = false;  // the camera is
        bool near = false;         // within the distance along each axis
        s32 depth = 0;             // 0 behind the camera, else a quarter of the distance in the view's direction
    };
    Sight sight_of(const Vec3i& pos, s32 distance) const;
    bool near_a_camera(const Vec3i& pos, s32 distance) const;
    void update_shadow_tree(EntityRef first);
    void burst_of_flame(const Matrix& place, const Vec3s& offset, s32 size);

    Emitter* emitter(s32 handle);
    void update_emitters();
    void update_emitter(Emitter& emitter);
    void show_particle(Particle& particle, const EmitterDef& def, bool dim);
    void move_particle(Particle& particle, const EmitterDef& def, bool under_water, bool slow);
    bool change_billboard_flag(s32 handle, s32 flag, bool set);    // [80087750]
    bool change_billboard_flags(s32 handles, s32 flag, bool set);  // [800877F0]
    static void free_billboard(Billboard& billboard);
    void update_billboards();
    void update_billboard(Billboard& billboard);
    void update_player_health(int slot);  // [8008AEC0]
    // True when the display of the player is hidden: its timer ends then.  // [8008A908]
    bool draw_meter(MeterBar::Kind kind, int slot, s32 segments, s32 y, s32 shift, Rgb color);
    int slot_of(const Actor& actor) const;

    World& world_;
    std::array<Emitter, kMaxEmitters> emitters_{};
    std::array<Billboard, kMaxBillboards> billboards_{};
    std::vector<ScreenSprite> screen_sprites_;
    std::array<PlayerMeters, kMaxPlayers> meters_{};
    BossMeter boss_meter_;
    s32 ribbon_time_ = 0;    // [D_800CD5EC]
    s32 ribbon_length_ = 0;  // [D_800CD5F0]
    u32 serial_ = 0;
    u32 without_textures_ = 0;
    s32 sprite_handle_ = 0;
    EffectPictures pictures_;
    u8 pictures_taken_ = 0;
};

void register_effects(World& world);
void register_fan(World& world);  // the command of the fans; needs the parts of the players and of the sound

}  // namespace blasto
