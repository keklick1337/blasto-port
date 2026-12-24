#pragma once

#include "game/world.h"

#include <array>
#include <memory>
#include <optional>
#include <string_view>

namespace blasto {

class PlayerLinks;

// A dangerous surface: PlayerBody::hazard.
enum class HazardType : s32 { None = 0, Fire = 1, LavaWall = 2, Deadly = 3 };

// Camera modes: script_short_a of the camera actor.
enum class CameraMode : s16 {
    Right = 0,  // looks at the player from the side
    Follow = 1,
    Left = 2,
    Circle = 3,         // turns round the player
    Look = 4,           // the player looks around, L1 or the right stick
    Swim = 5,           // behind the player, tilts with him
    CircleTurning = 6,  // like Circle; the player's yaw comes from param_a of the camera
    Locked = 7,         // keeps the view the player chose
    Follow8 = 8,
    Scripted = 9,  // moves to the actor in object_a of the camera
    Near = 10,
    Death = 11,  // does not follow: watches the player fall
};

// PlayerBody::camera_view: what the player's own view turned the camera like in the last tick (free_view.h).
enum class CameraView : s32 { None = 0, Walking = 1, Swimming = 2 };
constexpr s32 kHighestArm = 0x100;  // looking up further does not take the eye into the ground

// State of one player and his camera besides Actor and PlayerState; body_fields.def says what the fields mean.
struct PlayerBody {
#define BL_BODY(address, type, name, meaning) type name{};
#include "game/player/body_fields.def"
    EntityRef used_level{};  // level of used_triangle [800CCD1C]

    // The view of PlayerInput::has_view (modern_controls.cpp). Pitch: up is positive, 0 looks as the original does.
    s32 view_active = 0;
    s32 view_yaw = 0, view_pitch = 0;
    s32 view_exact_aim = 0;   // 1 = shots go where the crosshair is, the original's search for a target is off
    s32 view_turned_yaw = 0;  // sum of all turns by the player, 0..4095
    s32 view_aim_frames = 0;  // above 0 he faces where the view looks
    s32 view_jump_frames = 0;  // above 0 a jump was asked for in the air: it comes when he lands
    s32 camera_view = 0;       // CameraView
    s32 camera_view_pitch = 0, camera_turned_yaw = 0;  // view_pitch and view_turned_yaw the camera was set with

    // A number of body_fields.def by its name, for the tests; null when there is none.
    s32* find(std::string_view name);
};

// The players: buttons, movement, state, camera. The movement of all actors runs here too, because the original does
// both in one pass.
class PlayerSystem : public System {
public:
    explicit PlayerSystem(World& world);
    ~PlayerSystem() override;

    PlayerBody& body(int slot) { return bodies_[static_cast<std::size_t>(slot)]; }
    const PlayerBody& body(int slot) const { return bodies_[static_cast<std::size_t>(slot)]; }

    // Creates the camera and the player's actor and connects the slot; the caller gives the actor its model.
    // [part of 80038ADC]
    void create_player(int slot);
    // Brings one more player into the running game, beside the first who plays: full health, the pistol, new lives and
    // a jetpack where that one flies. False when the slot is taken or nobody plays.
    bool join(int slot);
    // Takes a player out of the game with what he wears; the last one stays.
    bool leave(int slot);
    // A level is about to go while somebody else has gone on already: who is still in it is set beside him. With one
    // player, or with all of them in it, nothing happens.
    void fetch_from(EntityRef level);
    // Puts a player's state back when a level begins, before and after he is placed at the start.  // [part of
    // 80038E14]
    void begin_level();
    void place_at_start();
    void spread();  // the players beside the first one

    void sync(StateIo& io) override;

    // What the player's code asks of other parts; tests put recorded answers of the original here.
    PlayerLinks& links() { return *links_; }
    void set_links(std::unique_ptr<PlayerLinks> links);

private:
    Vec3i place_beside(const Actor& player, const Vec3i& pos, int slot);

    World& world_;
    std::array<PlayerBody, kMaxPlayers> bodies_{};
    std::unique_ptr<PlayerLinks> links_;
};

void register_player(World& world);

// --- For other parts -------------------------------------------------------------------------------------------------

// Health goes down by `amount`; raises event 5 (hurt) or 2 (killed) with the attacker.  // [80060EC4]
void damage_actor(World& world, Actor& actor, EntityRef attacker, s32 amount);
// Starts the death of a player with an animation of a set; a negative animation dies without one after that many
// frames.  // [8004127C]
s32 kill_player(World& world, int slot, s32 anim_set, s32 anim);
// Sets the player back to a safe place (reason & 4E: after a death) or to the start of the level.  // [80040DA0]
void respawn_player(World& world, int slot, s32 reason);
// Asks for the end of the life or the level; 4 died, 8 fell, 10 drowned ...  // [80066900]
void request_game_exit(World& world, int slot, s32 reason);

// To the nearest player; an attached actor counts from where it is in the world.  // [8005EE74]
s32 player_distance_squared(const World& world, const Actor& actor);
// Moves, collides and updates all actors.  // [80041854]
void update_actors(World& world);

}  // namespace blasto
