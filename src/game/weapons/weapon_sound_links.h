#pragma once

#include "game/weapons/weapon_links.h"

namespace blasto {

// The half of the standard links that goes to the sound part.
class WeaponSoundLinks : public WeaponLinks {
public:
    explicit WeaponSoundLinks(World& world) : sound_world_(world) {}

    s32 level_bank() override;
    s32 enemy_bank() override;
    s32 play(s32 bank, s32 sound, s32 volume, s32 pan) override;
    void play_at(const Actor* actor, s32 bank, s32 sound) override;
    void place_sound(const Actor& actor, s32 bank, s32 sound, s32 volume_change) override;
    void loop_on_actor(Actor& actor, s32 bank, s32 sound, s32 id, s32 frames) override;
    void stop_sound(s32 bank, s32 sound) override;
    s32 get_pitch(s32 bank, s32 sound) override;
    void set_pitch(s32 bank, s32 sound, s32 pitch, s32 frames) override;
    s32 get_volume(s32 bank, s32 sound) override;
    void fade_sound(s32 bank, s32 sound, s32 volume, s32 frames) override;
    void interrupt_speech() override;
    void remark_player_hit(int slot, s32 weapon, s32 health_left) override;
    void remark_enemy_hit(int slot, s32 how, const Actor& enemy) override;
    void remark_shooting(int slot) override;
    void remark_pickup(int slot, s32 what) override;
    void remark_situation(int slot, s32 number, s32 yaw) override;

private:
    World& sound_world_;
};

}  // namespace blasto
