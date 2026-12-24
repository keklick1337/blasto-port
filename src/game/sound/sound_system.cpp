#include "game/sound/sound_system.h"

#include "engine/log/sh_log.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {
namespace {

s32 square(s32 v) { return wrap_mul(v, v); }
s32 wrapped_distance_squared(const Vec3i& a, const Vec3i& b) {
    return wrap_add(wrap_add(square(wrap_sub(a.x, b.x)), square(wrap_sub(a.y, b.y))), square(wrap_sub(a.z, b.z)));
}

bool is(const SoundState& sound, SoundKind kind) { return sound.kind == static_cast<u8>(kind); }

// Degrees from one direction to another, going the way of the sign of `direction`.  // [80075E40]
s16 turn_between(s32 direction, s32 from, s32 to) {
    s32 turn = to - from;
    if (static_cast<s16>(direction) < 0) {
        if (to > from) turn = to - (from + 360);
    } else if (to < from) {
        turn = to + 360 - from;
    }
    return static_cast<s16>(turn);
}

}  // namespace

// --- State -------------------------------------------------------------------------------------------------------

void SoundState::sync(StateIo& io) {
    io.sync(kind), io.sync(alias), io.sync(voice_slot), io.sync(program), io.sync(count), io.sync(note), io.sync(fine);
    io.sync(default_note), io.sync(volume), io.sync(default_volume), io.sync(pan), io.sync(default_pan);
    io.sync(category), io.sync(voices), io.sync(started_note), io.sync(serial), io.sync(positional);
    io.sync(full_volume), io.sync(source), io.sync(pos);
}

void LoadedBank::sync(StateIo& io) { io.sync(id), io.sync(sounds); }

void LoopSound::sync(StateIo& io) {
    io.sync(owner), io.sync(id), io.sync(bank), io.sync(sound), io.sync(frames_left), io.sync(volume_percent);
    io.sync(note_offset);
}

void SoundSystem::Fade::sync(StateIo& io) {
    io.sync(kind), io.sync(slot), io.sync(sound), io.sync(reload), io.sync(step), io.sync(count), io.sync(slow);
    io.sync(target), io.sync(turned), io.sync(stop);
}

void SoundSystem::sync(StateIo& io) {
    io.sync(banks_), io.sync(fades_), io.sync(loops_), io.sync(level_), io.sync(serial_), io.sync(reverb_);
    io.sync(music_), io.sync(speech_), io.sync(dialog_), io.sync(talkativeness_), io.sync(line_pause_);
    io.sync(line_patience_), io.sync(cues_), io.sync(cues_open_), io.sync(cutscene_), io.sync(next_cue_);
    io.sync(cutscene_playing_), io.sync(effects_paused_), io.sync(heard_while_paused_), io.sync(near_enemies_);
    io.sync(near_other_targets_), io.sync(boss_was_near_), io.sync(player_surface_), io.sync(cutscene_actors);
    for (Matrix& view : view_) {
        io.sync(view.m);
        io.sync(view.t);
    }
    if (!io.is_loading()) return;
    const auto inside = [](s32 value, std::size_t count) {
        return value >= 0 && static_cast<std::size_t>(value) < count;
    };
    if (level_ < -1 || level_ >= static_cast<s32>(levels_.size()) || music_.track < -1 ||
        music_.track >= static_cast<s32>(levels_.size()) || !inside(cues_open_, cues_.size()) ||
        !inside(cutscene_, cues_.size())) {
        io.fail();
        level_ = music_.track = -1;
        cues_open_ = cutscene_ = 0;
    }
    std::erase_if(fades_, [&](const Fade& f) {
        return !inside(f.slot, banks_.size()) ||
               !inside(f.sound, banks_[static_cast<std::size_t>(f.slot)].sounds.size());
    });
}

SoundSystem::SoundSystem(World& world) : world_(world), read_(world.data().read) {
    std::string error;
    levels_ = read_level_sounds(read_, &error);
    if (levels_.empty()) SH_LOG_WARN(AUDIO, "no sounds: %s", error.c_str());
    speech_files_[0] = read_speech(read_, kSpeechDialog, &error);
    speech_files_[1] = read_speech(read_, kSpeechCanned, &error);
    view_.fill(Matrix::identity());
}

std::shared_ptr<const SoundBank> SoundSystem::shared_bank(int slot) const {
    const u32 id = banks_[static_cast<std::size_t>(slot)].id;
    return data_of(id) != nullptr ? data_.at(id) : nullptr;
}

const SoundBank* SoundSystem::data_of(u32 id) const {
    if (id == 0) return nullptr;
    const auto it = data_.find(id);
    if (it != data_.end()) return it->second.get();
    // Banks of effects have the name of their id; the instruments of the music are listed by file name.
    std::string file = id4_text(id);
    std::string error;
    auto bank = read_sound_bank(read_, file, &error);
    if (bank == nullptr) {
        for (const LevelSounds& level : levels_) {
            auto candidate = read_sound_bank(read_, level.music_bank);
            if (candidate != nullptr && candidate->id == id) {
                bank = candidate;
                break;
            }
        }
    }
    if (bank == nullptr) SH_LOG_WARN(AUDIO, "sound bank %s: %s", file.c_str(), error.c_str());
    data_[id] = bank;
    return bank.get();
}

int SoundSystem::slot_of(u32 id) const {
    if (id == 0) return -1;
    for (int slot = 0; slot < kBankSlots; ++slot) {
        if (banks_[static_cast<std::size_t>(slot)].id == id) return slot;
    }
    return -1;
}

SoundState* SoundSystem::state(int slot, s32 sound) {
    if (slot < 0 || slot >= kBankSlots) return nullptr;
    LoadedBank& bank = banks_[static_cast<std::size_t>(slot)];
    if (bank.id == 0 || sound < 0 || sound >= static_cast<s32>(bank.sounds.size())) return nullptr;
    return &bank.sounds[static_cast<std::size_t>(sound)];
}

const SpeechLine* SoundSystem::speech_line(u32 file, s32 line) const {
    const SpeechFile& speech = speech_files_[file == kSpeechCanned ? 1 : 0];
    if (line < 0 || line >= static_cast<s32>(speech.lines.size())) return nullptr;
    return &speech.lines[static_cast<std::size_t>(line)];
}

// --- Banks --------------------------------------------------------------------------------------------------------

s32 SoundSystem::find_level(std::string_view name) const {  // [80079364]
    for (std::size_t i = 0; i < levels_.size(); ++i) {
        if (levels_[i].level == name) return static_cast<s32>(i);
    }
    return -1;
}

void SoundSystem::open_bank(u32 id, std::string_view file) {
    if (!data_.contains(id) && !file.empty()) data_[id] = read_sound_bank(read_, file);
    const SoundBank* data = data_of(id);
    if (data == nullptr) return;
    int slot = data->slot;
    if (slot < 0 || slot >= kBankSlots) {
        for (slot = 8; slot < kBankSlots && banks_[static_cast<std::size_t>(slot)].id != 0; ++slot) {
        }
        if (slot == kBankSlots) return;
    }
    if (banks_[static_cast<std::size_t>(slot)].id != 0) close_bank(slot);
    LoadedBank& bank = banks_[static_cast<std::size_t>(slot)];
    bank.id = id;
    bank.sounds.assign(data->sounds.size(), SoundState{});
    for (std::size_t i = 0; i < data->sounds.size(); ++i) {
        const BankSound& from = data->sounds[i];
        SoundState& to = bank.sounds[i];
        to.kind = static_cast<u8>(from.kind);
        const bool alias = from.kind >= SoundKind::AliasById && from.kind <= SoundKind::AliasBySlotKeep;
        to.alias = alias ? to.kind : u8{0};
        to.voice_slot = static_cast<u8>(slot);
        to.program = from.program;
        to.count = from.kind == SoundKind::Sequence ? static_cast<u8>(from.sequence) : from.count;
        to.note = to.default_note = from.note;
        to.fine = from.fine;
        to.volume = to.default_volume = from.volume;
        to.pan = to.default_pan = from.pan;
        to.category = from.category;
    }
}

void SoundSystem::close_bank(int slot) {  // [80071CDC]
    LoadedBank& bank = banks_[static_cast<std::size_t>(slot)];
    for (std::size_t i = 0; i < bank.sounds.size(); ++i) {
        const SoundState& sound = bank.sounds[i];
        if ((is(sound, SoundKind::Tracked) || is(sound, SoundKind::Tracked3)) && sound.voices != -1) {
            stop_in(slot, static_cast<s32>(i));
        }
    }
    std::erase_if(fades_, [slot](const Fade& fade) { return fade.slot == slot; });
    bank = LoadedBank{};
}

// Aliases take the program (and, unless they keep their own, the present volume and note) of what they stand for. Done
// for all banks whenever one was loaded, in the order of the slots.  // [80071508]
void SoundSystem::link_banks() {
    for (LoadedBank& bank : banks_) {
        const SoundBank* data = data_of(bank.id);
        if (data == nullptr) continue;
        for (std::size_t i = 0; i < bank.sounds.size() && i < data->sounds.size(); ++i) {
            SoundState& sound = bank.sounds[i];
            if (sound.alias == 0) continue;
            const auto alias = static_cast<SoundKind>(sound.alias);
            const bool by_id = alias == SoundKind::AliasById || alias == SoundKind::AliasByIdKeep;
            const s32 target = data->sounds[i].alias_target;
            const int slot = by_id ? slot_of(static_cast<u32>(target)) : target;
            const SoundState* from = state(slot, data->sounds[i].alias_index);
            if (from == nullptr) continue;
            sound.kind = from->kind;
            sound.voice_slot = static_cast<u8>(slot);
            sound.program = from->program;
            sound.count = from->count;
            if (alias == SoundKind::AliasById || alias == SoundKind::AliasBySlot) {
                sound.note = from->note;
                sound.default_note = from->default_note;
                sound.fine = from->fine;
                sound.volume = from->volume;
                sound.default_volume = from->default_volume;
                sound.pan = from->pan;
                sound.default_pan = from->default_pan;
                sound.category = from->category;
            }
        }
    }
}

void SoundSystem::set_reverb(s32 type, s32 depth) {  // [80075500]
    if (type == -1) {
        reverb_.on = 0;
        return;
    }
    reverb_.type = type;
    reverb_.depth = depth;
    reverb_.on = 1;
}

void SoundSystem::load_level_sounds(std::string_view level) {  // [8007629C]
    const s32 wanted = find_level(level);
    if (wanted == -1) return;
    reverb_.on = 0;
    const std::vector<u32>& banks = levels_[static_cast<std::size_t>(wanted)].banks;
    const auto has = [](const std::vector<u32>& list, u32 id) { return std::ranges::find(list, id) != list.end(); };
    if (level_ != -1) {
        for (const u32 id : levels_[static_cast<std::size_t>(level_)].banks) {
            const int slot = slot_of(id);
            if (slot >= 0 && !has(banks, id)) close_bank(slot);
        }
    }
    bool loaded = false;
    for (const u32 id : banks) {
        if (slot_of(id) >= 0) continue;
        open_bank(id, {});
        loaded = true;
    }
    // A level with the same banks keeps the row of the one before, and with it the floor of the steps and the reverb,
    // which comes back with the music.
    if (!loaded) return;
    level_ = wanted;
    link_banks();
    const LevelSounds& row = levels_[static_cast<std::size_t>(level_)];
    set_reverb(row.reverb_type, row.reverb_depth);
    Event& event = world_.emit(EventType::LoadLevelSounds);
    event.name = Name8(level);
}

u32 SoundSystem::main_bank() const {
    if (level_ == -1) return 0;
    const auto& banks = levels_[static_cast<std::size_t>(level_)].banks;
    return banks.empty() ? 0 : banks[0];
}
u32 SoundSystem::enemy_bank() const {
    if (level_ == -1) return 0;
    const auto& banks = levels_[static_cast<std::size_t>(level_)].banks;
    return banks.size() > 2 ? banks[2] : 0;
}
u32 SoundSystem::ambient_bank() const {
    if (level_ == -1) return 0;
    const auto& banks = levels_[static_cast<std::size_t>(level_)].banks;
    return banks.size() > 4 ? banks[4] : 0;
}

// --- Playing ------------------------------------------------------------------------------------------------------

s32 SoundSystem::play_in(int slot, s32 number, s16 volume, s16 pan) {  // [80072BDC]
    SoundState* sound = state(slot, number);
    if (sound == nullptr || banks_[sound->voice_slot % kBankSlots].id == 0) return -1;
    if (is(*sound, SoundKind::RandomGroup)) {
        for (s32 i = 1; i <= sound->count; ++i) {
            const SoundState* member = state(slot, number + i);
            if (member != nullptr && member->voices == -1) return play_in(slot, number + i, volume, pan);
        }
        return -1;
    }
    if (volume != kSoundKeep) {
        sound->volume = volume == kSoundDefault ? sound->default_volume : static_cast<u8>(volume);
        sound->positional = 0;
    }
    if (pan != kSoundKeep) sound->pan = pan == kSoundDefault ? sound->default_pan : pan;

    switch (static_cast<SoundKind>(sound->kind)) {
        case SoundKind::OneShot:
            if (sound->volume == 0) return number;
            break;
        case SoundKind::Tracked: {
            if (sound->voices != -1) return -1;
            s8 voices = 0;
            const SoundBank* data = bank_data(sound->voice_slot);
            if (data != nullptr && sound->program < data->programs.size()) {
                for (const BankTone& tone : data->programs[sound->program].tones) {
                    if (tone.note_low <= sound->note && sound->note <= tone.note_high && voices < 24) ++voices;
                }
            }
            sound->voices = voices == 0 ? s8{-1} : voices;
            sound->started_note = sound->note;
            if (voices == 0) return number;
            sound->serial = ++serial_;
            break;
        }
        default:
            return -1;
    }
    Event& event = world_.emit(EventType::PlaySound);
    event.bank = banks_[static_cast<std::size_t>(slot)].id;
    event.args[0] = number;
    event.args[1] = sound->volume;
    event.args[2] = sound->pan;
    event.args[3] = is(*sound, SoundKind::Tracked) ? static_cast<s32>(sound->serial) : 0;
    event.args[4] = sound->note << 8 | sound->fine;
    event.args[5] = sound->positional != 0 ? sound->full_volume : -1;
    event.entity = sound->positional != 0 ? sound->source : EntityRef{};
    event.pos = sound->positional != 0 ? sound->pos : Vec3i{};
    return number;
}

s32 SoundSystem::play(u32 bank, s32 sound, s32 volume, s32 pan) {
    const int slot = slot_of(bank);
    if (slot < 0) return -1;
    return play_in(slot, static_cast<s16>(sound), static_cast<s16>(volume), static_cast<s16>(pan));
}

void SoundSystem::stop_in(int slot, s32 number) {  // [80075324]
    SoundState* sound = state(slot, number);
    if (sound == nullptr) return;
    if (is(*sound, SoundKind::Tracked) && sound->voices != -1) {
        sound->voices = -1;
        finish_fades(slot, number);
        Event& event = world_.emit(EventType::StopSound);
        event.bank = banks_[static_cast<std::size_t>(slot)].id;
        event.args[0] = number;
    } else if (is(*sound, SoundKind::Sequence)) {
        stop_music();
    }
}

void SoundSystem::stop(u32 bank, s32 sound) { stop_in(slot_of(bank), static_cast<s16>(sound)); }

void SoundSystem::stop_all_voices() { world_.emit(EventType::StopAllSounds); }

s32 SoundSystem::volume(u32 bank, s32 number, s32 which) const {  // [8007452C]
    const int slot = slot_of(bank);
    if (slot < 0) return 0;
    if (static_cast<s16>(number) == -1) return -1;
    auto* self = const_cast<SoundSystem*>(this);
    const SoundState* sound = self->state(slot, static_cast<s16>(number));
    if (sound == nullptr) return 0;
    if (is(*sound, SoundKind::RandomGroup)) {
        sound = self->state(slot, static_cast<s16>(number) + 1);
        which = kSoundDefault;
        if (sound == nullptr) return 0;
    }
    if (which == kSoundKeep) return sound->volume;
    return which == kSoundDefault ? sound->default_volume : 0;
}

s32 SoundSystem::note(u32 bank, s32 number, s32 which) const {  // [800751C8]
    const int slot = slot_of(bank);
    if (slot < 0) return 0;
    if (static_cast<s16>(number) == -1) return -1;
    auto* self = const_cast<SoundSystem*>(this);
    const SoundState* sound = self->state(slot, static_cast<s16>(number));
    if (sound == nullptr) return 0;
    if (is(*sound, SoundKind::RandomGroup)) {
        sound = self->state(slot, static_cast<s16>(number) + 1);
        which = kSoundDefault;
        if (sound == nullptr) return 0;
    }
    if (which == kSoundKeep) return sound->note;
    return which == kSoundDefault ? sound->default_note : 0;
}

// --- Changes over time --------------------------------------------------------------------------------------------

SoundSystem::Fade* SoundSystem::find_fade(FadeKind kind, int slot, s32 sound) {
    for (Fade& fade : fades_) {
        if (fade.kind == kind && fade.slot == slot && fade.sound == sound) return &fade;
    }
    return nullptr;
}

SoundSystem::Fade* SoundSystem::make_fade(FadeKind kind, int slot, s32 sound) {
    if (Fade* fade = find_fade(kind, slot, sound)) return fade;
    Fade& fade = fades_.emplace_back();
    fade.kind = kind;
    fade.slot = slot;
    fade.sound = sound;
    return &fade;
}

void SoundSystem::remove_fade(const Fade* fade) {
    if (fade != nullptr) fades_.erase(fades_.begin() + (fade - fades_.data()));
}

void SoundSystem::finish_fades(int slot, s32 number) {  // [80076194]
    SoundState* sound = state(slot, number);
    if (sound == nullptr) return;
    if (const Fade* fade = find_fade(FadeKind::Volume, slot, number)) {
        sound->volume = static_cast<u8>(fade->target);
        remove_fade(fade);
    }
    if (const Fade* fade = find_fade(FadeKind::Pan, slot, number)) {
        sound->pan = fade->target;
        remove_fade(fade);
    }
    if (const Fade* fade = find_fade(FadeKind::Note, slot, number)) {
        sound->note = static_cast<u8>(fade->target >> 8);
        sound->fine = static_cast<u8>(fade->target);
        remove_fade(fade);
    }
}

namespace {

// Either `step` per frame, or one step every `reload` frames when there are more frames than steps.
template <class Fade>
void set_speed(Fade& fade, s32 difference, s32 frames) {
    if (frames > std::abs(difference)) {
        fade.reload = static_cast<s16>(std::abs(frames / difference));
        fade.slow = 1;
        fade.count = fade.reload;
        fade.step = difference < 0 ? s16{-1} : s16{1};
    } else {
        fade.slow = 0;
        fade.step = static_cast<s16>(difference / frames);
    }
}

}  // namespace

void SoundSystem::fade_volume_in(int slot, s32 number, s16 volume, s16 frames, s16 mode) {  // [80073EAC]
    SoundState* sound = state(slot, number);
    if (sound == nullptr) return;
    if (volume == kSoundDefault) volume = sound->default_volume;
    const bool stop = volume == kSoundFadeAndStop;
    if (stop) volume = 0;
    if (is(*sound, SoundKind::RandomGroup)) {
        for (s32 i = 1; i <= sound->count; ++i) {
            const SoundState* member = state(slot, number + i);
            if (member != nullptr && member->voices == -1) fade_volume_in(slot, number + i, volume, 0, 2);
        }
        return;
    }
    if (is(*sound, SoundKind::Sequence)) {
        fade_music(stop ? kSoundFadeAndStop : volume, frames, mode);
        return;
    }
    if (!is(*sound, SoundKind::OneShot) && !is(*sound, SoundKind::Tracked)) return;
    if (is(*sound, SoundKind::OneShot) || sound->voices == -1) {
        sound->volume = static_cast<u8>(volume);
        return;
    }
    if (frames == 0) {
        remove_fade(find_fade(FadeKind::Volume, slot, number));
        sound->volume = static_cast<u8>(volume);
        if (stop) stop_in(slot, number);
        return;
    }
    const s16 difference = static_cast<s16>(volume - sound->volume);
    if (difference == 0) return;
    Fade* fade = find_fade(FadeKind::Volume, slot, number);
    if (mode == 3 && fade != nullptr) {
        const s16 rest = static_cast<s16>(volume - fade->target);
        if (rest == 0) {
            sound->volume = static_cast<u8>(volume);
            remove_fade(fade);
            if (stop) stop_in(slot, number);
            return;
        }
        frames = static_cast<s16>(std::abs(difference * frames / rest));
        if (frames <= 0) frames = 1;
    }
    if (fade == nullptr) fade = make_fade(FadeKind::Volume, slot, number);
    set_speed(*fade, difference, frames);
    fade->target = volume;
    fade->stop = stop ? 1 : 0;
}

void SoundSystem::fade_volume(u32 bank, s32 sound, s32 volume, s32 frames, s32 mode) {
    fade_volume_in(slot_of(bank), static_cast<s16>(sound), static_cast<s16>(volume), static_cast<s16>(frames),
                   static_cast<s16>(mode));
}

void SoundSystem::slide_note_in(int slot, s32 number, s16 note, s16 frames, s16 mode) {  // [80074CE4]
    SoundState* sound = state(slot, number);
    if (sound == nullptr) return;
    if (is(*sound, SoundKind::RandomGroup)) {
        for (s32 i = 1; i <= sound->count; ++i) {
            const SoundState* member = state(slot, number + i);
            if (member != nullptr && member->voices == -1) slide_note_in(slot, number + i, note, 0, 2);
        }
        return;
    }
    if (note == kSoundDefault) note = sound->default_note;
    if (note >= 0x80) note = 0x7F;
    if (!is(*sound, SoundKind::OneShot) && !is(*sound, SoundKind::Tracked)) return;
    if (is(*sound, SoundKind::OneShot) || sound->voices == -1) {
        sound->note = static_cast<u8>(note);
        return;
    }
    Fade* fade = find_fade(FadeKind::Note, slot, number);
    if (frames == 0) {
        remove_fade(fade);
        sound->note = static_cast<u8>(note);
        return;
    }
    const s32 difference = note * 127 - (sound->note * 127 + sound->fine);
    if (difference == 0) {
        remove_fade(fade);
        return;
    }
    if (mode == 3 && fade != nullptr) {
        const s32 rest = note * 127 - ((fade->target >> 8) * 127 + (fade->target & 0xFF));
        frames = rest == 0 ? s16{1} : static_cast<s16>(std::abs(difference * frames / rest));
        if (frames <= 0) frames = 1;
    }
    if (fade == nullptr) fade = make_fade(FadeKind::Note, slot, number);
    set_speed(*fade, difference, frames);
    fade->target = static_cast<s16>(sound->fine | note << 8);
}

void SoundSystem::slide_note(u32 bank, s32 sound, s32 note, s32 frames, s32 mode) {
    slide_note_in(slot_of(bank), static_cast<s16>(sound), static_cast<s16>(note), static_cast<s16>(frames),
                  static_cast<s16>(mode));
}

void SoundSystem::slide_pan_in(int slot, s32 number, s16 degrees, s16 direction, s16 frames) {  // [80074808]
    SoundState* sound = state(slot, number);
    if (sound == nullptr) return;
    if (degrees == kSoundDefault) degrees = sound->default_pan;
    if (is(*sound, SoundKind::RandomGroup)) {
        for (s32 i = 1; i <= sound->count; ++i) {
            const SoundState* member = state(slot, number + i);
            if (member != nullptr && member->voices == -1) slide_pan_in(slot, number + i, degrees, 1, 0);
        }
        return;
    }
    if (!is(*sound, SoundKind::OneShot) && !is(*sound, SoundKind::Tracked)) return;
    if (is(*sound, SoundKind::OneShot) || sound->voices == -1 || frames == 0) {
        sound->pan = degrees;
        return;
    }
    const s16 turn = turn_between(direction, sound->pan, degrees);
    if (turn == 0) return;
    Fade& fade = *make_fade(FadeKind::Pan, slot, number);
    set_speed(fade, turn, frames);
    if (fade.slow != 0) fade.step = direction;
    fade.target = degrees;
    fade.turned = static_cast<s16>(-turn);
}

void SoundSystem::slide_pan(u32 bank, s32 sound, s32 degrees, s32 direction, s32 frames) {
    slide_pan_in(slot_of(bank), static_cast<s16>(sound), static_cast<s16>(degrees), static_cast<s16>(direction),
                 static_cast<s16>(frames));
}

void SoundSystem::update_fades() {  // [80071F8C]
    std::size_t i = 0;
    while (i < fades_.size()) {
        Fade& fade = fades_[i];
        if (fade.slow == 1) {
            // The original leaves the whole list here, so a slow fade holds up those behind it.
            if (--fade.count != -1) break;
            fade.count = fade.reload;
        }
        SoundState* sound = state(fade.slot, fade.sound);
        if (sound == nullptr) {
            fades_.erase(fades_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        const bool sounding = sound->voices != -1;
        bool done = false;
        const auto stepped_volume = [&] {
            const s16 next = static_cast<s16>(sound->volume + fade.step);
            const bool past = (fade.step > 0 && next > fade.target) || (fade.step < 0 && next < fade.target);
            return past ? fade.target : next;
        };
        switch (fade.kind) {
            case FadeKind::Note: {
                const s32 target_note = fade.target >> 8;
                const s32 target_fine = fade.target & 0xFF;
                if (sounding) {
                    s32 note = sound->note;
                    s32 fine = sound->fine + fade.step;
                    if (note == target_note) {
                        if ((fade.step < 0 && fine < target_fine) || (fade.step > 0 && target_fine < fine)) {
                            fine = target_fine;
                        }
                    } else {
                        if (fine >= 0x80) {
                            ++note;
                            fine = 0;
                        }
                        if (fine < 0) {
                            --note;
                            fine = note != target_note ? 0x7F : 0;
                        }
                    }
                    sound->note = static_cast<u8>(note);
                    sound->fine = static_cast<u8>(fine);
                } else {
                    sound->note = static_cast<u8>(target_note);
                    sound->fine = static_cast<u8>(target_fine);
                }
                done = sound->note == static_cast<u8>(target_note) && sound->fine == target_fine;
                break;
            }
            case FadeKind::Pan:
                if (sounding) {
                    sound->pan = static_cast<s16>(sound->pan + fade.step);
                    fade.turned = static_cast<s16>(fade.turned + fade.step);
                    if (sound->pan < 0)
                        sound->pan = static_cast<s16>(sound->pan + 360);
                    else if (sound->pan > 360)
                        sound->pan = static_cast<s16>(sound->pan - 360);
                    if ((fade.step > 0 && fade.turned > 0) || (fade.step < 0 && fade.turned < 0)) {
                        sound->pan = fade.target;
                    }
                } else {
                    sound->pan = fade.target;
                }
                done = sound->pan == fade.target;
                break;
            case FadeKind::Volume:
                sound->volume = static_cast<u8>(sounding ? stepped_volume() : fade.target);
                done = sound->volume == fade.target;
                break;
            case FadeKind::MusicVolume:
                if (music_.playing != 0) {
                    sound->volume = static_cast<u8>(stepped_volume());
                    music_volume_changed();
                } else {
                    sound->volume = static_cast<u8>(fade.target);
                }
                done = sound->volume == fade.target;
                break;
        }
        if (!done) {
            ++i;
            continue;
        }
        const Fade ended = fade;
        fades_.erase(fades_.begin() + static_cast<std::ptrdiff_t>(i));
        if (ended.stop != 0) {
            if (ended.kind == FadeKind::MusicVolume)
                stop_music();
            else
                stop_in(ended.slot, ended.sound);
        }
    }
}

// --- Sounds with a place ------------------------------------------------------------------------------------------

s32 SoundSystem::attenuate(s32 distance_squared, s32 volume) const {
    s32 range = world_.game().hearing_range;
    if (range == 0) range = 0xED8;
    s32 distance = (csqrt(distance_squared) >> 6) - 700;
    if (distance <= 0) distance = 1;
    const s32 result = std::min(wrap_mul(volume, range) / distance, volume);
    return std::max(result, 0);
}

s32 SoundSystem::bearing(int slot, const Vec3i& pos) const {
    const Vec3i& camera = world_.player(slot).camera_pos;
    const Vec3s v{static_cast<s16>(pos.x - camera.x), static_cast<s16>(pos.y - camera.y),
                  static_cast<s16>(pos.z - camera.z)};
    const Vec3i seen = transform(view_[static_cast<std::size_t>(slot)], v);
    const s32 sum = std::abs(seen.x) + std::abs(seen.z);
    if (sum == 0) return 0;
    s32 degrees = seen.x * 90 / sum;
    if (degrees < 0)
        degrees = seen.z < 0 ? 180 - degrees : degrees + 360;
    else if (seen.z < 0)
        degrees = 180 - degrees;
    return degrees;
}

void SoundSystem::set_distance_volume(u32 bank, s32 number, s32 distance, s32 percent, const Vec3i* pos,
                                      EntityRef source) {  // [80077EA4]
    const s32 full = static_cast<s16>(volume(bank, number, kSoundDefault));
    s32 heard = attenuate(distance, full);
    heard += percent * heard / 100;
    heard = std::clamp(heard, 0, 0x7F);
    fade_volume(bank, number, heard, 0, 2);
    if (pos == nullptr) return;
    const int slot = slot_of(bank);
    SoundState* sound = state(slot, static_cast<s16>(number));
    if (sound == nullptr) return;
    const s32 members = is(*sound, SoundKind::RandomGroup) ? sound->count : 0;
    for (s32 i = 0; i <= members; ++i) {
        SoundState* member = state(slot, static_cast<s16>(number) + i);
        if (member == nullptr) break;
        member->positional = 1;
        member->full_volume = static_cast<u8>(std::clamp(full + percent * full / 100, 0, 0x7F));
        member->source = source;
        member->pos = *pos;
    }
}

void SoundSystem::place_on_actor(const Actor& actor, u32 bank, s32 sound, s32 percent) {
    slide_pan(bank, sound, bearing(world_.nearest_player(actor.pos), actor.pos));
    set_distance_volume(bank, sound, actor.camera_distance_squared, percent, &actor.pos, actor.self);
}

void SoundSystem::place_at(const Vec3i& pos, u32 bank, s32 sound) {
    const int slot = world_.nearest_player(pos);
    slide_pan(bank, sound, bearing(slot, pos));
    const Actor* body = world_.actor(world_.player(slot).actor);
    set_distance_volume(bank, sound, wrapped_distance_squared(pos, body != nullptr ? body->pos : pos), 0, &pos, {});
}

s32 SoundSystem::play_on_actor(const Actor* actor, u32 bank, s32 sound) {
    if (actor != nullptr) place_on_actor(*actor, bank, sound);
    return play(bank, sound);
}

s32 SoundSystem::play_at(const Vec3i& pos, u32 bank, s32 sound) {
    place_at(pos, bank, sound);
    return play(bank, sound);
}

s32 SoundSystem::play_footstep(Actor* actor, u32 bank, s32 step, int slot) {  // [80078260]
    s32 surface = step & 0xF;
    if (surface == 0 || surface == 10 || surface == 6 || surface == 4) {
        surface = actor != nullptr ? actor->step_surface : player_surface_;
        if (surface == -1) surface = level_ == -1 ? 2 : levels_[static_cast<std::size_t>(level_)].surface;
    }
    if (surface == 11 && links.floor_flags && level_ != -1 &&
        levels_[static_cast<std::size_t>(level_)].level == "DESERT1") {
        const Actor* walker = actor != nullptr ? actor : world_.actor(world_.player(slot).actor);
        if (walker != nullptr && (links.floor_flags(*walker) & 0x200) != 0) surface = 3;
    }
    s32 sound = 0;
    switch (surface) {
        case 0:
        case 1:
        case 2:
            sound = 0x30;
            break;
        case 3:
            sound = 0x19;
            break;
        case 5:
        case 7:
            sound = 0x14;
            break;
        case 8:
        case 9:
            sound = 0xF;
            break;
        case 12:
        case 13:
            sound = 0xA;
            break;
        default:
            return -1;
    }
    sound += (step >> 8) - 1;
    if (actor != nullptr) {
        place_on_actor(*actor, bank, sound);
    } else {
        fade_volume(bank, sound, kSoundDefault, 0, 0);
        slide_pan(bank, sound, kSoundDefault);
    }
    const s32 played = play(bank, sound);
    if (surface != 5 && surface != 7) {
        if (actor != nullptr)
            actor->step_surface = static_cast<s16>(surface);
        else
            player_surface_ = static_cast<s16>(surface);
    }
    return played;
}

// --- Sounds that stay with their owner ----------------------------------------------------------------------------

LoopSound* SoundSystem::find_loop(EntityRef owner, s32 id) {
    const auto it = std::ranges::find_if(loops_, [&](const LoopSound& l) { return l.owner == owner && l.id == id; });
    return it == loops_.end() ? nullptr : &*it;
}

LoopSound* SoundSystem::start_loop(EntityRef owner, u32 bank, s32 sound, s32 id) {
    if (LoopSound* running = find_loop(owner, id)) return running;
    set_distance_volume(bank, static_cast<s16>(sound), 0xFFFF, 0, nullptr, {});
    const s32 started = play(bank, sound);
    if (started == -1) return nullptr;
    LoopSound& loop = loops_.emplace_back();
    loop.owner = owner;
    loop.id = id;
    loop.bank = bank;
    loop.sound = started;
    return &loop;
}

void SoundSystem::stop_loop(EntityRef owner, s32 id) {
    const auto it = std::ranges::find_if(loops_, [&](const LoopSound& l) { return l.owner == owner && l.id == id; });
    if (it == loops_.end()) return;
    stop(it->bank, it->sound);
    loops_.erase(it);
}

void SoundSystem::stop_loops(EntityRef owner) {
    std::erase_if(loops_, [&](const LoopSound& loop) {
        if (loop.owner != owner) return false;
        stop(loop.bank, loop.sound);
        return true;
    });
}

void SoundSystem::drop_orphans() {
    std::erase_if(loops_, [&](const LoopSound& loop) {
        if (!loop.owner || world_.exists(loop.owner)) return false;
        stop(loop.bank, loop.sound);
        return true;
    });
}

void SoundSystem::update_loops_of(const Actor& actor) {  // [8003E3A8]
    if (world_.player_slot_of(actor.self) >= 0) {
        std::erase_if(loops_, [&](LoopSound& loop) {
            if (loop.owner != actor.self || loop.frames_left == -1 || --loop.frames_left != 0) return false;
            stop(loop.bank, loop.sound);
            return true;
        });
        return;
    }
    const Actor* root = &actor;
    while (const Actor* parent = world_.actor(root->parent)) root = parent;
    // Newest first, like the list of the original: of two owners of one sound the older one decides.
    for (std::size_t i = loops_.size(); i-- > 0;) {
        LoopSound& loop = loops_[i];
        if (loop.owner != actor.self) continue;
        if (loop.frames_left != -1 && --loop.frames_left == 0) {
            stop(loop.bank, loop.sound);
            loops_.erase(loops_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        place_on_actor(*root, loop.bank, loop.sound, loop.volume_percent);
        const s32 own = static_cast<s16>(note(loop.bank, loop.sound, kSoundDefault));
        if (loop.id == kLoopDoppler) {  // [800780B8]
            s32 speed = (csqrt(root->prev_camera_distance_squared) >> 6) - (csqrt(root->camera_distance_squared) >> 6);
            s32 heard = own;
            if (std::abs(speed) >= 5) {
                speed = std::clamp(speed, -100, 100);
                heard = own + (speed < 0 ? 2 : 1) * (speed * 2) / 100;
            }
            slide_note(loop.bank, loop.sound, std::clamp(heard + loop.note_offset, 0, 0x7F), 5, 2);
        } else if (loop.note_offset != 0) {
            slide_note(loop.bank, loop.sound, std::clamp<s32>(static_cast<s16>(own + loop.note_offset), 0, 0x7F), 5, 2);
        }
    }
}

void SoundSystem::update_loops() {
    drop_orphans();
    if (loops_.empty() || world_.game().paused != 0) return;
    // In the order the actors are drawn: an actor, its children, then its siblings.
    std::vector<EntityRef> open{world_.game().root_actors};
    while (!open.empty()) {
        const Actor* actor = world_.actor(open.back());
        open.pop_back();
        if (actor == nullptr) continue;
        if (actor->being_removed == 0) update_loops_of(*actor);
        open.push_back(actor->next_sibling);
        open.push_back(actor->first_child);
    }
}

namespace {

// The parts a small test leaves out are not asked.
void connect_parts(World& world, SoundSystem& sounds) {
    if (LevelSystem* levels = world.find_system<LevelSystem>()) {
        levels->on_audio([&sounds](World&, const LevelInstance&, const LevelAudio& audio) {
            if (!audio.sounds.empty()) sounds.load_level_sounds(audio.sounds);
            if (audio.music.empty()) return;
            if (audio.start_music) {
                sounds.play_music(audio.music);
            } else {
                sounds.load_music(audio.music);
            }
        });
    }
    if (const PlayerSystem* players = world.find_system<PlayerSystem>()) {
        sounds.links.player_dying = [players](int slot) { return players->body(slot).death != 0; };
    }
    if (const Weapons* weapons = world.find_system<Weapons>()) {
        sounds.links.current_weapon = [weapons](int slot) -> s32 { return weapons->player(slot).special_weapon; };
    }
    if (CollisionSystem* contacts = world.find_system<CollisionSystem>()) {
        sounds.links.floor_flags = [contacts](const Actor& actor) -> u16 {
            if ((actor.contact_flags & 0x400) == 0) return 0;
            const TriangleRef floor = contacts->contact_triangle(actor, CollisionSystem::Contact::Ground);
            return floor.triangle != nullptr ? floor.triangle->flags : u16{0};
        };
    }
}

}  // namespace

void register_sound(World& world) {
    SoundSystem& sounds = world.add_system<SoundSystem>(world);
    connect_parts(world, sounds);
    world.on_phase(Phase::Portals, [&sounds](World&) {  // [80071F8C]
        sounds.drop_orphans();
        sounds.update_fades();
        sounds.update_speech();
    });
    world.on_phase(Phase::Status, [&sounds](World& w) {
        for (int slot = 0; slot < kMaxPlayers; ++slot) {  // [8003AC8C]
            const PlayerState& player = w.player(slot);
            if (player.connected == 0) continue;
            Matrix view = rot_matrix_yxz(player.camera_rot);
            scale_matrix(view, player.view_scale);
            sounds.view_[static_cast<std::size_t>(slot)] = transpose(view);
        }
        sounds.update_pause();
    });
    world.on_phase(Phase::Animation, [&sounds](World&) { sounds.update_loops(); });
    world.on_phase(Phase::Effects, [&sounds](World&) { sounds.update_danger(); });
    world.on_actor_freed([&sounds](World&, Actor& actor) { sounds.stop_loops(actor.self); });
    register_sound_commands(world);
}

}  // namespace blasto
