#pragma once

#include "game/actors/actor_links.h"
#include "game/actors/characters.h"
#include "game/actors/models.h"
#include "game/math/fixed.h"
#include "game/world.h"

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string_view>

namespace blasto {

// The mesh an actor has for itself, taken from its model: frozen in a pose, tinted, broken apart (Actor + 74). Drawn
// instead of the model, in the space of the actor.
struct OwnMesh {
    struct Triangle {
        std::array<Vec3s, 3> corners{};
        std::array<u32, 3> colors{};  // r | g << 8 | b << 16
        std::array<u8, 6> uv{};       // u v of each corner
        s16 texture = -1;             // -1 = untextured, else into the textures of the model
        u8 translucent = 0;
        void sync(StateIo& io) {
            io.sync(corners), io.sync(colors), io.sync(uv), io.sync(texture), io.sync(translucent);
        }
    };
    std::vector<Triangle> triangles;
    void sync(StateIo& io) { io.sync(triangles); }
};

// One of the sets of animations a player's model can be given (AnimBank, D_801F4130).
struct AnimBank {
    s32 character = -1;  // definition with the ranges
    s32 variant = -1;    // loaded one; -1 none, ~variant while it is loading
    s32 locked = 0;
    s32 ticks_to_load = 0;  // port: counts down while loading
    void sync(StateIo& io) { io.sync(character), io.sync(variant), io.sync(locked), io.sync(ticks_to_load); }
};
constexpr s32 kAnimBanks = 14;

// Frames of another file that lie in the player's own frames: which file and where.
struct FrameArea {
    Name8 file{};  // empty: the frames of the model itself
    s32 first_in_file = 0;
    void sync(StateIo& io) { io.sync(file), io.sync(first_in_file); }
};

struct PlayerAnimSets {
    std::array<AnimBank, kAnimBanks> banks{};
    std::array<FrameArea, 4> areas{};
    void sync(StateIo& io) { io.sync(banks), io.sync(areas); }
};

// Actor::turn_target, look_target, second_look_target besides an actor.
constexpr s32 kTargetPoint = 0;   // the point beside it
constexpr s32 kTargetAngles = 1;  // pitch and yaw in x and y of the point

constexpr s32 kShadowWanted = 0x29A;  // Actor::shadow before its billboard exists

// The part of the game that makes, animates and frees actors and knows their kinds.
class ActorSystem : public System {
public:
    explicit ActorSystem(World& world);
    void sync(StateIo& io) override;

    // --- Models ---
    ModelFiles& files() { return files_; }
    // The model with a name, loaded when it is not yet there; null when no file and no loaded level has it. Models with
    // bones win over rigid ones, objects of the levels over files.  // [8003DEC4]
    Model* find_model(std::string_view name);
    ModelData data(const Model& model);
    ModelData data(const Actor& actor);  // empty without a model
    void set_level_objects(LevelObjectSource source) { level_objects_ = std::move(source); }
    // Forgets the models of a level that goes away; its actors are gone by then.
    void free_level_models(const LevelInstance& level);
    // Forgets the models nobody has used for some ticks.  // [8003C3A8]
    void free_unused_models(s32 ticks);
    std::string_view model_name(const Actor& actor);  // "" without a model
    s32 model_name_number(const Actor& actor);        // [8003ED60] number in the name; 0 none, 2 without a model
    // For the parts that put scripts on the polygons of a new actor's rigid model.
    void on_rigid_actor(std::function<void(World&, Actor&, const fmt::StaticModel&)> callback) {
        rigid_actor_.push_back(std::move(callback));
    }

    // --- Life ---
    // An actor with a model ("" = none), its sizes and its character.  // [8003F728]
    Actor& create(std::string_view model, Actor* parent = nullptr);
    // An actor at the place of `creator` with the generic update and its script.  // [8005F288]
    Actor& spawn(Actor* creator, std::string_view model, Name8 script);
    // An actor attached to `parent`.  // [80064EBC]
    Actor& spawn_attached(Actor& parent, std::string_view model, Name8 script);
    void detach(Actor& actor);  // [80066300] a child becomes a root actor where it is
    // Lets a bone of `holder` carry the actor (slot 0 gun, 1 jetpack).  // [8006500C]
    void attach_to_bone(Actor& actor, Actor* holder, s32 bone, s32 slot);
    void set_skin(Actor& actor, std::string_view model);  // [80066A44]
    void apply_character_defaults(Actor& actor);          // [8005DA28]
    // Removes an actor for good: sets the flag it leaves behind and says when its placement may bring it back (below 0:
    // never).  // [8005F16C]
    void remove_for_good(Actor& actor, s32 respawn_ticks);
    // Hides one bone, as after a shot into the head.  // [part of 80095C94]
    void hide_bone(Actor& actor, s32 bone);

    // --- Characters ---
    s32 find_character(std::string_view name) const;  // [8007A73C] -1 = none
    s32 create_character(Name8 name);                 // [8007B818]
    CharacterDef* character(s32 index);
    CharacterDef* character(const Actor& actor) { return character(actor.character_id); }
    const std::vector<CharacterDef>& characters() const { return characters_; }

    // --- Animation ---
    PlayerAnimSets& anim_sets(int slot) { return anim_sets_[static_cast<std::size_t>(slot)]; }
    const PlayerAnimSets& anim_sets(int slot) const { return anim_sets_[static_cast<std::size_t>(slot)]; }
    // The data of a frame of an actor: from its model, or from the set a player has loaded there.
    fmt::BoneKey frame_key(const Actor& actor, const fmt::SkinModel& skin, s32 frame, std::size_t bone);

    // --- Meshes of single actors ---
    const OwnMesh* own_mesh(EntityRef actor_or_model) const;
    void freeze_pose(Actor& actor);                                     // [8005045C]
    void restore_mesh(Actor& actor);                                    // [80086430]
    void forget_mesh(EntityRef model) { own_meshes_.erase(model.id); }  // of a rigid model
    // The mesh the commands change: the actor's own, else the one of its rigid model, which all actors with that model
    // share. Null when it has neither.
    OwnMesh* editable_mesh(Actor& actor);
    // One step of breaking apart, with the arguments of the command; true when all pieces lie still.  // [80085E34]
    bool shatter(Actor& actor, s32 mode, s32 speed, s32 floor_or_x, s32 z);
    void tint_mesh(Actor& actor, s32 r, s32 g, s32 b, s32 blend);  // [80085CE4]

    // What this part asks of the others; tests put recorded answers of the original here.
    ActorLinks& links() { return *links_; }
    void set_links(std::unique_ptr<ActorLinks> links) { links_ = std::move(links); }

    // How far the aim of enemies is off while a player is invisible, drawn anew every 32 ticks: by turning, turning
    // with pitch, looking, second look.  // [D_800CCDBC .. D_800CCDC8]
    std::array<s32, 4> aim_errors{};
    s32 last_floor_surface = 0;  // [D_800CCDCC] for steps of an actor with no floor below it

    // Once per tick, in the phase Animation.
    void tick();

private:
    // The view of every player: how the actor lies in it.
    using VisibilityFrame = std::array<Matrix, kMaxPlayers>;

    void start_script(Actor& actor, Name8 script);
    void advance_loading();
    void update_visibility(Actor* first, const VisibilityFrame* parent);
    OwnMesh mesh_of(const fmt::StaticModel& model);

    World& world_;
    ModelFiles files_;
    LevelObjectSource level_objects_;
    std::vector<std::function<void(World&, Actor&, const fmt::StaticModel&)>> rigid_actor_;
    std::vector<CharacterDef> characters_;
    std::array<PlayerAnimSets, kMaxPlayers> anim_sets_{};
    std::map<s32, OwnMesh> own_meshes_;  // by EntityRef::id of the actor or the rigid model
    std::unique_ptr<ActorLinks> links_;
};

inline ActorSystem& actors(World& world) { return world.system<ActorSystem>(); }

// The senses, turning, animation and events of every actor that has the generic update.  // [8004BE64, 8004BE8C]
void update_generic_actor(World& world, Actor& actor);

void register_actors(World& world);

}  // namespace blasto
