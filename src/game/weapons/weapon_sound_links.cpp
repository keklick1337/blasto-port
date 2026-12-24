#include "game/weapons/weapon_sound_links.h"

#include "game/sound/sound_system.h"

namespace blasto {
namespace {

SoundSystem* sounds(World& world) { return world.find_system<SoundSystem>(); }

}  // namespace

s32 WeaponSoundLinks::level_bank() {
    SoundSystem* s = sounds(sound_world_);
    return s != nullptr ? static_cast<s32>(s->main_bank()) : 0;
}
s32 WeaponSoundLinks::enemy_bank() {
    SoundSystem* s = sounds(sound_world_);
    return s != nullptr ? static_cast<s32>(s->enemy_bank()) : 0;
}
s32 WeaponSoundLinks::play(s32 bank, s32 sound, s32 volume, s32 pan) {
    SoundSystem* s = sounds(sound_world_);
    return s != nullptr ? s->play(static_cast<u32>(bank), sound, volume, pan) : -1;
}
void WeaponSoundLinks::play_at(const Actor* actor, s32 bank, s32 sound) {
    if (SoundSystem* s = sounds(sound_world_)) s->play_on_actor(actor, static_cast<u32>(bank), sound);
}
void WeaponSoundLinks::place_sound(const Actor& actor, s32 bank, s32 sound, s32 volume_change) {
    if (SoundSystem* s = sounds(sound_world_)) s->place_on_actor(actor, static_cast<u32>(bank), sound, volume_change);
}
void WeaponSoundLinks::loop_on_actor(Actor& actor, s32 bank, s32 sound, s32 id, s32 frames) {
    SoundSystem* s = sounds(sound_world_);
    if (s == nullptr) return;
    if (LoopSound* loop = s->start_loop(actor.self, static_cast<u32>(bank), sound, id)) loop->frames_left = frames;
}
void WeaponSoundLinks::stop_sound(s32 bank, s32 sound) {
    if (SoundSystem* s = sounds(sound_world_)) s->stop(static_cast<u32>(bank), sound);
}
s32 WeaponSoundLinks::get_pitch(s32 bank, s32 sound) {
    SoundSystem* s = sounds(sound_world_);
    return s != nullptr ? s->note(static_cast<u32>(bank), sound, kSoundDefault) : 60;
}
void WeaponSoundLinks::set_pitch(s32 bank, s32 sound, s32 pitch, s32 frames) {
    if (SoundSystem* s = sounds(sound_world_)) s->slide_note(static_cast<u32>(bank), sound, pitch, frames);
}
s32 WeaponSoundLinks::get_volume(s32 bank, s32 sound) {
    SoundSystem* s = sounds(sound_world_);
    return s != nullptr ? s->volume(static_cast<u32>(bank), sound, kSoundDefault) : 127;
}
void WeaponSoundLinks::fade_sound(s32 bank, s32 sound, s32 volume, s32 frames) {
    if (SoundSystem* s = sounds(sound_world_)) s->fade_volume(static_cast<u32>(bank), sound, volume, frames);
}
void WeaponSoundLinks::interrupt_speech() {
    if (SoundSystem* s = sounds(sound_world_)) s->stop_centred_speech();
}
void WeaponSoundLinks::remark_player_hit(int slot, s32 weapon, s32 health_left) {
    if (SoundSystem* s = sounds(sound_world_)) s->voice_hurt(slot, weapon, health_left);
}
void WeaponSoundLinks::remark_enemy_hit(int slot, s32 how, const Actor& enemy) {
    if (SoundSystem* s = sounds(sound_world_)) s->voice_enemy(slot, enemy, how);
}
void WeaponSoundLinks::remark_shooting(int slot) {
    if (SoundSystem* s = sounds(sound_world_)) s->voice_rapid_fire(slot);
}
void WeaponSoundLinks::remark_pickup(int slot, s32 what) {
    if (SoundSystem* s = sounds(sound_world_)) s->voice_pickup(slot, what);
}
void WeaponSoundLinks::remark_situation(int slot, s32 number, s32 yaw) {
    if (SoundSystem* s = sounds(sound_world_)) s->voice_event_line(slot, number, yaw);
}

}  // namespace blasto
