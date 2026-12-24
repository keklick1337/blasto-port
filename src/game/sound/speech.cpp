// Speech from the disc: one line at a time, who says what and how often, and the voices of the cut scenes.
#include "game/script/script_events.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"

#include <algorithm>
#include <cstdlib>
#include <string_view>

namespace blasto {
namespace {

// The drive reports its place every 32 sectors.
constexpr s32 kSectorStep = 32;
constexpr s32 kSectorsPerTick = 5;
constexpr s32 kUnknownLength = 64;

constexpr u8 kCallbackNone = 0;
constexpr u8 kCallbackMouth = 1;
constexpr u8 kCallbackCue = 2;

constexpr u32 kGruntBank = 0x31306462;   // bd01
constexpr u32 kPlayerBank = 0x31306C62;  // bl01

// Lists of clips, each with a mask of those that were heard: Dialog::used[number].
struct Clips {
    int used = 0;
    std::span<const s16> list;
};
template <std::size_t N>
constexpr Clips clips(int used, const s16 (&list)[N]) {
    return {used, std::span<const s16>(list)};
}

constexpr s16 kGrunts[] = {4, 1, 2, 3, 5, 0};  // of bd01
constexpr s16 kHurtHealthy[] = {0x18, 0x19, 0x1A, 0x1B, 0x1C};
constexpr s16 kDeath[] = {0x1D, 0x1E, 0x1F, 0x20, 0x21};
constexpr s16 kLongFall[] = {0x10B, 0x10C, 0x10D, 0x10E, 0x10F, 0x110};
constexpr s16 kItemWeapon[] = {0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B};
constexpr s16 kItem3[] = {0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31};
constexpr s16 kItem1[] = {0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38};
constexpr s16 kItemHealth[] = {0x39, 0x3A, 0x3B, 0x3C, 0x3D};
constexpr s16 kItemHealthLow[] = {0x3E, 0x3F, 0x40};
constexpr s16 kItemLife[] = {0x41, 0x42, 0x43, 0x44};
constexpr s16 kItem23[] = {0x45, 0x46, 0x47, 0x48, 0x49};
constexpr s16 kKillMany[] = {0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x107};
constexpr s16 kKillFew[] = {0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E};
constexpr s16 kNoEffect[] = {0x5F, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x106, 0x108};
constexpr s16 kKillBurned[] = {0x68, 0x69, 0x6A, 0x6B};
constexpr s16 kPearlCry[] = {0x140, 0x141, 0x142, 0x143, 0x144, 0x145, 0x135, 0x136, 0x137,
                             0x138, 0x139, 0x13A, 0x13B, 0x13C, 0x13D, 0x13E, 0x13F};
constexpr s16 kEbgCry[] = {0x128, 0x129, 0x123, 0x124, 0x125, 0x126, 0x127};
constexpr s16 kEliteCry[] = {0x12A, 0x12B, 0x12C, 0x12D, 0x12E, 0x12F, 0x130, 0x131, 0x132, 0x133, 0x134};
constexpr s16 kArabCry[] = {0x11F, 0x120, 0x121, 0x122, 0x118, 0x119, 0x11A, 0x11B, 0x11C, 0x11D, 0x11E};
constexpr s16 kThreeLines[] = {0xCF, 0xD0, 0xD1};
constexpr s16 kLedge[] = {0x6C, 0x6D, 0x6E, 0x6F, 0x70};
constexpr s16 kBabeComment1[] = {0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78};
constexpr s16 kBabeComment2[] = {0x79, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86};
constexpr s16 kBabeVoice[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};
constexpr s16 kBabeVoiceSaved[] = {0x15, 0x16, 0x17};
constexpr s16 kBeamGrunts[] = {7, 8, 9, 10, 11, 12};  // of bd01
constexpr s16 kRapidFire[] = {0x87, 0x88};
constexpr s16 kLine32[] = {0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F};
constexpr s16 kLine33[] = {0x91, 0x92, 0x93};
constexpr s16 kLine34[] = {0x98, 0x99, 0x9A, 0x9B};
constexpr s16 kLine35[] = {0x9D, 0x9E, 0x9F, 0xA0, 0xA1};
constexpr s16 kLine39[] = {0xA2, 0xA3, 0xA4};
constexpr s16 kLine3A[] = {0xA5, 0xA6};
constexpr s16 kLine3B[] = {0xA9, 0xAA, 0xAB, 0xAC, 0xAD};
constexpr s16 kLine3C[] = {0xAE, 0xAF, 0xB0, 0x10A};
constexpr s16 kLine3D[] = {0xB1, 0xB2, 0xB3, 0xB4, 0xB5};
constexpr s16 kLine3E[] = {0xB6, 0xB7};
constexpr s16 kLine3F[] = {0xB8, 0xB9, 0xBA};
constexpr s16 kLine40[] = {0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC0};
constexpr s16 kLine42[] = {0x111, 0x112, 0x113, 0x114, 0x115, 0x116, 0x117};
constexpr s16 kLine44[] = {0xCA, 0xCB, 0xCC, 0xCD, 0xCE};
constexpr s16 kLine46[] = {0x95, 0x96};
constexpr s16 kLine49[] = {0xDA, 0xDB, 0xDC, 0xDD};
constexpr s16 kLine4A[] = {0xEA, 0xEB};
constexpr s16 kLine4C[] = {0xF4, 0xF5, 0xF6, 0xF8, 0xEF};
constexpr s16 kTinyBoss[] = {0x14F, 0x150, 0x151, 0x152};
constexpr s16 kCrystalBoss[] = {0x14B, 0x14C, 0x14D, 0x14E};
constexpr s16 kAntWizard[] = {0x154, 0x155};
constexpr s16 kVolumeSamples[] = {0x67, 0x106, 0x54, 0x30, 0x65};
constexpr s16 kSoundSamples[] = {28, 2, 3, 4, 5, 6, 7, 8, 20, 23};  // of bl01

// Clips to leave out after killing an enemy of a kind: flying, swimming ...
constexpr s32 kSkipKillMany[] = {0, 31, 151, 0, 31, 31};
constexpr s32 kSkipKillFew[] = {0, 67, 81, 99, 99, 99};

constexpr s32 kCutsceneLines[kCutscenes] = {0, 1, 2, 6, 3, 5, 8, 7, 9};

bool starts(std::string_view name, std::string_view prefix) { return name.starts_with(prefix); }

}  // namespace

// One attempt to say something.
struct SoundSystem::Say {
    int slot = 0;    // the player it is about: the hero that speaks, or who hears it
    s32 chance = 1;  // one of so many times
    std::span<const s16> list;
    int used = -1;             // number of the mask in Dialog::used, -1 = none
    s32 skip = 0;              // bits of the list to leave out
    bool force = false;        // without the pause between two lines
    std::optional<Vec3i> pos;  // of who speaks; without it the hero
    s32 volume = 127;
    bool queue_next = false;
    u32 file = kSpeechDialog;
};

void SpeechState::sync(StateIo& io) {
    io.sync(playing), io.sync(centred), io.sync(queue_next), io.sync(callback), io.sync(callback_position);
    io.sync(file), io.sync(line), io.sync(volume), io.sync(pan), io.sync(player), io.sync(ticks), io.sync(position);
    io.sync(length), io.sync(serial), io.sync(queue);
}

void SoundSystem::Dialog::sync(StateIo& io) {
    io.sync(used), io.sync(last_line_frame), io.sync(last_grunt_frame), io.sync(last_beam_grunt_frame);
    io.sync(last_hurt_frame), io.sync(blocked_until), io.sync(death_line), io.sync(fall_line);
    io.sync(rapid_fire_frame), io.sync(rapid_fire_count), io.sync(rapid_fire_said), io.sync(first_item_5);
    io.sync(first_teleport), io.sync(first_item_23), io.sync(line_34_first), io.sync(line_34_second);
    io.sync(line_39_count), io.sync(line_46_said), io.sync(line_46_tries), io.sync(line_47_said);
    io.sync(line_48_said);
}

// --- The disc ------------------------------------------------------------------------------------------------------

void SoundSystem::begin_line(u32 file, s32 line) {
    speech_.playing = 1;
    speech_.file = file;
    speech_.line = line;
    speech_.ticks = 0;
    speech_.position = 0;
    speech_.length = kUnknownLength;
    ++speech_.serial;
    Event& event = world_.emit(EventType::PlaySpeech);
    event.bank = file;
    event.player = static_cast<s16>(speech_.player);
    event.args[0] = line;
    event.args[1] = speech_.volume;
    event.args[2] = speech_.pan;
    event.args[3] = static_cast<s32>(speech_.serial);
}

bool SoundSystem::play_speech(u32 file, s32 line, s32 volume, s32 pan, bool queue_next) {  // [800730C8, 80097E5C]
    if (!speech_open_ || (file != kSpeechDialog && file != kSpeechCanned)) return false;
    const s32 heard = std::min(static_cast<s16>(volume) * 60 / 100, 127);
    if (heard == 0) return true;
    speech_.volume = static_cast<s16>(heard);
    speech_.pan = static_cast<s16>(pan);
    if (speech_.playing == 0) {
        begin_line(file, line);
    } else if (speech_.queue_next != 0 && speech_.queue.size() < 8) {
        speech_.queue.push_back({file, line});
    }
    // A line that finds another one playing is lost, but the caller believes that it was said: the original's way.
    speech_.queue_next = queue_next ? 1 : 0;
    return true;
}

void SoundSystem::stop_speech() {
    if (speech_.playing != 0) world_.emit(EventType::StopSpeech);
    speech_.playing = 0;
    speech_.queue.clear();
}

void SoundSystem::stop_centred_speech() {
    if (speech_.playing != 0 && speech_.centred != 0) stop_speech();
}

void SoundSystem::update_speech() {
    if (speech_.playing != 0) {
        ++speech_.ticks;
        while (speech_.playing != 0 && speech_.ticks * kSectorsPerTick >= speech_.position + kSectorStep) {
            speech_.position += kSectorStep;
            if (speech_.length < speech_.position) {
                if (speech_.queue.empty() || !speech_open_) {
                    speech_.playing = 0;
                    speech_.queue.clear();
                } else {
                    const SpeechState::Waiting next = speech_.queue.front();
                    speech_.queue.erase(speech_.queue.begin());
                    begin_line(next.file, next.line);
                }
            } else if (speech_.position == kSectorStep) {
                const SpeechLine* line = speech_line(speech_.file, speech_.line);
                if (line != nullptr) speech_.length = line->sectors;
            }
        }
    }
    if (speech_.callback == kCallbackNone) return;
    if (speech_.playing != 0 && (speech_.callback_position == -1 || speech_.position < speech_.callback_position))
        return;
    const u8 callback = speech_.callback;
    speech_.callback = kCallbackNone;
    if (callback == kCallbackMouth)
        speech_ended();
    else
        reach_cue(speech_.playing == 0);
}

void SoundSystem::speech_ended() {  // [800794B0]
    speech_.centred = 0;
    const s32 none[] = {0};
    world_.scripts().raise_event(world_.player(speech_.player).actor, script_event::speech_state, none);
}

// --- Cut scenes ----------------------------------------------------------------------------------------------------

void SoundSystem::begin_cutscene_cues(s32 number) {
    if (number < 0 || number >= kCutscenes) return;
    cues_open_ = number;
    cues_[static_cast<std::size_t>(number)].clear();
}

void SoundSystem::add_cutscene_cue(const CutsceneCue& cue) {
    cues_[static_cast<std::size_t>(cues_open_)].push_back(cue);
}

bool SoundSystem::play_cutscene(s32 number) {
    if (number < 0 || number >= kCutscenes) return false;
    const std::vector<CutsceneCue>& cues = cutscene_cues(number);
    if (!play_speech(kSpeechCanned, kCutsceneLines[number])) return false;
    cutscene_ = number;
    next_cue_ = 0;
    speech_.callback = kCallbackCue;
    speech_.callback_position = cues.empty() ? -1 : cues[0].position;
    cutscene_playing_ = 1;
    if (const SoundState* music = music_sound()) fade_music(music->default_volume * 65 / 100, 10, 2);
    Event& event = world_.emit(EventType::PlayCutscene);
    event.args[0] = number;
    return true;
}

void SoundSystem::reach_cue(bool at_end) {  // [800983BC]
    const std::vector<CutsceneCue>& cues = cutscene_cues(cutscene_);
    const s32 position = speech_.callback_position;
    while (next_cue_ < static_cast<s32>(cues.size())) {
        const CutsceneCue cue = cues[static_cast<std::size_t>(next_cue_)];
        if (!at_end && cue.position != position) {
            speech_.callback = kCallbackCue;
            speech_.callback_position = cue.position;
            return;
        }
        const s32 values[] = {cue.kind, cue.value};
        world_.scripts().raise_event(EntityRef{}, script_event::cutscene_cue, values);
        ++next_cue_;
    }
    cutscene_playing_ = 0;
    fade_music(kSoundDefault, 60, 2);
}

// --- Chance and choice ---------------------------------------------------------------------------------------------

void SoundSystem::set_talkativeness(s32 value) {
    talkativeness_ = value;
    line_patience_ = (11 - value) * 600;
    line_pause_ = ((12 - value) >> 2) * 180;
}

// One that was not heard yet; when all were, they start anew.  // [80078B90]
s32 SoundSystem::choose(s32 count, s32& used, s32 skip) {
    s32 i = world_.random().below(count);
    const s32 start = i;
    s32 heard = used;
    int rounds = 0;
    while (((heard >> i) & 1) != 0 || ((skip >> i) & 1) != 0) {
        if (++i >= count) i = 0;
        if (i != start) continue;
        if (skip == 0 || ++rounds > 1) {
            used = 0;
            break;
        }
        used &= skip;
        heard = used;
    }
    return i;
}

s32 SoundSystem::say(const Say& line) {  // [80078480]
    if (talkativeness_ == 0) return 1;
    const s32 frame = world_.game().frame;
    s32 chance = line.chance;
    if (!line.pos) {
        if (frame < dialog_.last_line_frame) dialog_.last_line_frame = 0;
        s32 since = frame - dialog_.last_line_frame;
        if (!line.force && since < line_pause_) return -1;
        chance *= (11 - talkativeness_) * 3 / 10 + 1;
        if (since > line_patience_) {
            since -= line_patience_;
            chance >>= (since / ((10 - talkativeness_) * 30 + 150)) & 31;
        }
    }
    if (chance != 0 && world_.random().below(chance) != 0) return -1;
    const auto count = static_cast<s32>(line.list.size());
    s32 nobody = 0;
    s32& used = line.used >= 0 ? dialog_.used[static_cast<std::size_t>(line.used)] : nobody;
    const s32 n = count >= 2 ? choose(count, used, line.skip) : 0;
    const s32 clip = line.list[static_cast<std::size_t>(n)];
    if (!line.pos) {
        speech_.player = line.slot;
        if (!play_speech(line.file, clip, line.volume, 0, line.queue_next)) return -1;
        speech_.callback = kCallbackMouth;
        speech_.callback_position = -1;
        speech_.centred = 1;
        world_.scripts().raise_event(world_.player(line.slot).actor, script_event::speech_state, 0x14);
        if (!line.force) dialog_.last_line_frame = frame;
    } else {
        const int listener = world_.nearest_player(*line.pos);
        const Actor* body = world_.actor(world_.player(listener).actor);
        const Vec3i to = body != nullptr ? body->pos : *line.pos;
        const s32 x = wrap_sub(line.pos->x, to.x), y = wrap_sub(line.pos->y, to.y), z = wrap_sub(line.pos->z, to.z);
        const s32 distance = wrap_add(wrap_add(wrap_mul(x, x), wrap_mul(y, y)), wrap_mul(z, z));
        const s32 pan = bearing(listener, *line.pos);
        const s32 volume = attenuate(distance, line.volume);
        if (speech_.playing != 0) return -1;
        speech_.player = listener;
        if (!play_speech(line.file, clip, volume, pan, true)) return -1;
        speech_.centred = 0;
    }
    if (count >= 2) used |= 1 << n;
    return n;
}

void SoundSystem::grunt(s32 chance, s32 skip) {  // [80078824]
    const s32 frame = world_.game().frame;
    if (frame < dialog_.last_grunt_frame) dialog_.last_grunt_frame = 0;
    s32 since = frame - dialog_.last_grunt_frame;
    if (since < 15) return;
    if (line_patience_ < since) {
        since -= line_patience_;
        chance >>= (since / 150) & 31;
    }
    if (chance != 0 && world_.random().below(chance) != 0) return;
    s32& used = dialog_.used[0];
    const s32 n = choose(static_cast<s32>(std::size(kGrunts)), used, skip);
    stop_centred_speech();
    play(kGruntBank, kGrunts[n]);
    used |= 1 << n;
    dialog_.last_grunt_frame = frame;
}

bool SoundSystem::hero_can_talk(int slot) const {
    return world_.player(slot).movement_mode != static_cast<s32>(MovementMode::UnderWater) &&
           dialog_.blocked_until <= world_.game().frame;
}

// --- The hero -------------------------------------------------------------------------------------------------------

void SoundSystem::voice_hurt(int slot, s32 damage_type, s32 health) {
    if (dialog_.death_line != 0 && speech_.centred != 0) return;
    dialog_.death_line = 0;
    if (links.player_dying && links.player_dying(slot)) return;
    const PlayerState& player = world_.player(slot);
    if (player.invulnerable != 0 || player.controls_locked != 0 ||
        player.movement_mode == static_cast<s32>(MovementMode::UnderWater) || cutscene_playing_ != 0) {
        return;
    }
    const s32 frame = world_.game().frame;
    if (health <= 0) {
        if (speech_.playing != 0) stop_speech();
        const Clips list = clips(1, kDeath);
        say({.slot = slot, .list = list.list, .used = list.used, .force = true, .queue_next = true});
        dialog_.death_line = 1;
        return;
    }
    bool more = true;
    s32 skip = 0;
    if (damage_type == 0xC || damage_type == 0x65) {
        s16 clip = 0x23;
        s32 chance = 5;
        if (damage_type == 0xC) {
            clip = (world_.random().next() & 1) != 0 ? s16{0x22} : s16{0x23};
            chance = 10;
        }
        if (say({.slot = slot, .chance = chance, .list = {&clip, 1}}) != -1) {
            dialog_.last_hurt_frame = frame;
            more = false;
        } else if (static_cast<u32>(frame - dialog_.last_hurt_frame) >= 0x5B) {
            skip = 1;  // not the first of the grunts
        }
    }
    if (!more) return;
    const Actor* body = world_.actor(player.actor);
    if (body != nullptr && body->health >= 4001 &&
        say({.slot = slot, .chance = 20, .list = kHurtHealthy, .used = 2}) != -1) {
        return;
    }
    grunt(2, skip);
    dialog_.blocked_until = frame + 25;
}

void SoundSystem::voice_long_fall(int slot) {
    if (say({.slot = slot, .list = kLongFall, .used = 3, .force = true, .queue_next = true}) != -1) {
        dialog_.fall_line = 1;
    }
}

void SoundSystem::voice_pickup(int slot, s32 item) {
    if (!hero_can_talk(slot)) return;
    dialog_.death_line = 0;
    const Actor* body = world_.actor(world_.player(slot).actor);
    const bool weak = body != nullptr && body->health < 1500;
    switch (item) {
        case 1:
            say({.slot = slot, .chance = 2, .list = kItem1, .used = 4});
            break;
        case 5:
            if (dialog_.first_item_5 != 0) break;
            dialog_.first_item_5 = 1;
            play_speech(kSpeechDialog, 0x4A);
            break;
        case 3:
            say({.slot = slot, .chance = 2, .list = kItem3, .used = 5});
            break;
        case 2:
        case 4:
        case 7:
            say({.slot = slot, .chance = 2, .list = kItemWeapon, .used = 6});
            break;
        case 19:
            if (weak)
                say({.slot = slot, .chance = 1, .list = kItemHealthLow, .used = 7, .force = true});
            else
                say({.slot = slot, .chance = 3, .list = kItemHealth, .used = 8});
            break;
        case 20:
            if (weak && world_.player(slot).lives < 2) {
                say({.slot = slot, .chance = 2, .list = kItemHealthLow, .used = 7, .force = true});
            } else {
                say({.slot = slot, .chance = 3, .list = kItemLife, .used = 9});
            }
            break;
        case 22:
            say({.slot = slot, .chance = 1, .list = kItemLife, .used = 9, .force = true});
            break;
        case 23:
            if (dialog_.first_item_23 == 0) {
                const s16 clip = 0x109;
                dialog_.first_item_23 = say({.slot = slot, .list = {&clip, 1}, .force = true}) + 1;
            } else {
                say({.slot = slot, .chance = 2, .list = kItem23, .used = 10, .force = true});
            }
            break;
        default:
            break;
    }
}

void SoundSystem::voice_first_teleport(int slot) {
    if (dialog_.first_teleport != 0 ||
        world_.player(slot).movement_mode == static_cast<s32>(MovementMode::UnderWater) ||
        dialog_.blocked_until >= world_.game().frame) {
        return;
    }
    dialog_.first_teleport = 1;
    play_speech(kSpeechDialog, 0x4B);
}

void SoundSystem::voice_enemy(int slot, const Actor& enemy, s32 reason) {
    const bool cry = reason == kVoiceEnemyCry || reason == kVoiceEnemyCryAll;
    if (world_.player(slot).movement_mode == static_cast<s32>(MovementMode::UnderWater)) return;
    if (dialog_.blocked_until > world_.game().frame && !cry) return;
    dialog_.death_line = 0;
    if (enemy.collision_kind != 2 && (enemy.flags & 0x200) == 0) return;
    const Model* model = world_.model(enemy.model);
    const std::string_view name = model != nullptr ? model->name.view() : std::string_view{};
    if (!cry && name == "ARABKFC") return;
    if (cry) {
        const bool pearl = starts(name, "PEAR") || name == "SCUBALD" || starts(name, "HOVE");
        s32 skip = 0;
        if (reason == kVoiceEnemyCry) skip = pearl ? 0x3F : starts(name, "ARAB") ? 0xF : 0;
        Say line{.slot = slot, .skip = skip, .force = true, .pos = enemy.pos};
        if (pearl)
            line.list = kPearlCry, line.used = 11, line.volume = 127;
        else if (starts(name, "EBG"))
            line.list = kEbgCry, line.used = 12, line.volume = 100;
        else if (starts(name, "ELIT"))
            line.list = kEliteCry, line.used = 13, line.volume = 110;
        else if (starts(name, "ARAB"))
            line.list = kArabCry, line.used = 14, line.volume = 120;
        else
            return;
        say(line);
        return;
    }
    const bool few = near_enemies_ < 2;
    if (reason == kVoiceNoEffect) {
        say({.slot = slot, .chance = few ? 4 : 9, .list = kNoEffect, .used = 15});
        return;
    }
    if (reason == kVoiceThreeLines) {
        if (dialog_.used[16] == 7) return;
        say({.slot = slot, .chance = 20, .list = kThreeLines, .used = 16});
        return;
    }
    if (reason == 3) {
        const bool other = starts(name, "EYEB") || starts(name, "FLY") || name == "SAUCER" || starts(name, "FISH") ||
                           starts(name, "TANK");
        say({.slot = slot, .chance = few ? 4 : 8, .list = kKillBurned, .used = 17, .skip = other ? 3 : 0});
        return;
    }
    int kind = 0;
    if (reason == 6) {
        kind = 3;
        if (starts(name, "EYEB") || name == "SAUCER" || starts(name, "TANK"))
            kind = 4;
        else if (name == "FLY" || starts(name, "FISH"))
            kind = 5;
    } else if (starts(name, "EYEB") || starts(name, "SAUC") || starts(name, "TANK")) {
        kind = 1;
    } else if (name == "FLY" || starts(name, "JELL") || name == "ANT" || name == "ARAB" || starts(name, "FISH")) {
        kind = 2;
    }
    if (few)
        say({.slot = slot, .chance = 4, .list = kKillFew, .used = 18, .skip = kSkipKillFew[kind]});
    else
        say({.slot = slot, .chance = 8, .list = kKillMany, .used = 19, .skip = kSkipKillMany[kind]});
}

void SoundSystem::voice_ledge(int slot) {
    if (!hero_can_talk(slot)) return;
    dialog_.death_line = 0;
    say({.slot = slot, .chance = near_enemies_ == 0 ? 10 : 30, .list = kLedge, .used = 20});
}

s32 SoundSystem::voice_babe_comment(int slot, s32 kind) {
    if (!hero_can_talk(slot)) return 0;
    dialog_.death_line = 0;
    s32 said = 0;
    if (kind == 1)
        said = say({.slot = slot, .list = kBabeComment1, .used = 21, .force = true});
    else if (kind == 2)
        said = say({.slot = slot, .list = kBabeComment2, .used = 22, .force = true});
    return said + 1;
}

void SoundSystem::voice_rapid_fire(int slot) {
    if (!hero_can_talk(slot)) return;
    dialog_.death_line = 0;
    const s32 frame = world_.game().frame;
    if ((dialog_.rapid_fire_said == 0 || frame >= dialog_.rapid_fire_said + 18000) && near_enemies_ == 0 &&
        near_other_targets_ == 0 && frame <= dialog_.rapid_fire_frame + 60 && frame >= dialog_.rapid_fire_frame) {
        if (++dialog_.rapid_fire_count >= 11) {
            if (say({.slot = slot, .chance = 30, .list = kRapidFire, .used = 23}) != -1)
                dialog_.rapid_fire_said = frame;
            dialog_.rapid_fire_count = 0;
        }
    } else {
        dialog_.rapid_fire_count = 0;
    }
    dialog_.rapid_fire_frame = frame;
}

s32 SoundSystem::voice_event_line(int slot, s32 number, s32 yaw) {
    const PlayerState& player = world_.player(slot);
    if (player.movement_mode == static_cast<s32>(MovementMode::UnderWater)) return -1;
    dialog_.death_line = 0;
    const Actor* body = world_.actor(player.actor);
    s32 turn = (body != nullptr ? body->rot.y : 0) - yaw;  // [80041810]
    if (turn > 2048) turn -= 4096;
    if (turn < -2048) turn += 4096;
    if (std::abs(turn) >= 701) return -1;

    const auto one = [&](s16 clip, bool force = true) {
        return say({.slot = slot, .list = {&clip, 1}, .force = force});
    };
    const auto any = [&](std::span<const s16> list, int used, bool force = true, s32 chance = 1) {
        return say({.slot = slot, .chance = chance, .list = list, .used = used, .force = force});
    };
    s32 said = -1;
    GameState& game = world_.game();
    switch (number) {
        case 0x32:
            return any(kLine32, 24);
        case 0x33:
            set_music_variable(7, 1);
            said = any(kLine33, 25);
            if (said != -1) dialog_.death_line = 1;
            return said;
        case 0x34:
            if (dialog_.line_34_first == 0) {
                said = one(0x94);
                dialog_.line_34_first = 1;
            } else if (dialog_.line_34_second == 0 && links.current_weapon && links.current_weapon(slot) == 8) {
                said = any(kLine34, 26);
                dialog_.line_34_second = 1;
            }
            return said;
        case 0x35:
            return any(kLine35, 27);
        case 0x36:
            return near_enemies_ == 0 ? one(0xC5) : -1;
        case 0x37:
            return one(0xC1);
        case 0x38:
            return one(0xC2);
        case 0x39:
            if (dialog_.line_39_count == 3) return 1;
            said = any(kLine39, 28, false);
            if (said != -1) ++dialog_.line_39_count;
            return said;
        case 0x3A:
            return any(kLine3A, 29);
        case 0x3B:
            return any(kLine3B, 30);
        case 0x3C:
            return any(kLine3C, 31);
        case 0x3D:
            return any(kLine3D, 32);
        case 0x3E:
            return any(kLine3E, 33);
        case 0x3F:
            return any(kLine3F, 34);
        case 0x40:
            return near_enemies_ == 0 ? any(kLine40, 35, false) : -1;
        case 0x41:
            return near_enemies_ == 0 && voice_babe_comment(slot, 1) != 0 ? 1 : -1;
        case 0x42:
            if (dialog_.fall_line != 0) {
                dialog_.fall_line = 0;
                return 1;
            }
            return say({.slot = slot, .list = kLine42, .used = 36, .force = true, .volume = 0x46, .queue_next = true});
        case 0x43:
            return voice_babe_comment(slot, 3);
        case 0x44:
            return any(kLine44, 37, false, 7);
        case 0x45:
            return one(0x9C);
        case 0x46:
            if (dialog_.line_46_tries >= 6) {
                dialog_.line_46_tries = -15;
                if (dialog_.line_46_said < 2) {
                    said = any(kLine46, 38, true, dialog_.line_46_said * 4 + 1);
                    if (said != -1) ++dialog_.line_46_said;
                } else {
                    said = 1;
                }
            }
            ++dialog_.line_46_tries;
            return said;
        case 0x47:
            if (dialog_.line_47_said != 0 || (dialog_.line_46_said == 0 && dialog_.line_46_tries == 0)) return 1;
            said = one(0x97);
            if (said != -1) dialog_.death_line = dialog_.line_47_said = 1;
            return said;
        case 0x48:
            if (dialog_.line_48_said != 0) return 1;
            said = one(0xD2, false);
            if (said != -1) dialog_.line_48_said = 1;
            return said;
        case 0x49:
            return any(kLine49, 39);
        case 0x4A:
            return any(kLine4A, 40, false, 140);
        case 0x4B: {
            const s16 clip = 0x14A;
            return say({.slot = slot,
                        .list = {&clip, 1},
                        .force = true,
                        .pos = body != nullptr ? body->pos : Vec3i{},
                        .volume = 0x46});
        }
        case 0x4C:
            return any(kLine4C, 41);
        case 0x4D: {
            const s16 clip = 4;
            return say({.slot = slot, .list = {&clip, 1}, .force = true, .file = kSpeechCanned});
        }
        case 0xC8:
            voice_long_fall(slot);
            return dialog_.fall_line != 0 ? 1 : -1;
        case 0xCB:
            return one((world_.random().next() & 1) != 0 ? s16{0xC6} : s16{0xC7});
        case 0x3E8:
            game.seamless_level_change = 1;
            game.next_level = 1;
            game.level_to_unload = 7;
            return 1;
        case 0x3E9:
            fade_out_music();
            return 1;
        case 0x3EA:
            play_music("DESERT1");
            return -1;
        case 0x7D0:
            stop_centred_speech();
            return -1;
        default:
            return -1;
    }
}

void SoundSystem::voice_volume_sample() {
    if (speech_.playing != 0) return;
    s32& used = dialog_.used[42];
    const s32 n = choose(static_cast<s32>(std::size(kVolumeSamples)), used, 0);
    play_speech(kSpeechDialog, kVolumeSamples[n]);
    used |= 1 << n;
}

void SoundSystem::sound_volume_sample() {
    // The original does not note what was heard, so a sample may come twice.
    s32 used = 0;
    play(kPlayerBank, kSoundSamples[choose(static_cast<s32>(std::size(kSoundSamples)), used, 0)]);
}

// --- Others --------------------------------------------------------------------------------------------------------

s32 SoundSystem::voice_babe(s32 kind, const Vec3i& pos) {
    if (kind == 2)
        say({.list = kBabeVoice, .used = 43, .force = true, .pos = pos, .volume = 0x46});
    else if (kind != 3)
        return -1;
    return say({.list = kBabeVoiceSaved, .used = 44, .force = true, .pos = pos, .volume = 0x46});
}

void SoundSystem::voice_beam_grunt(const Vec3i& pos) {
    const s32 frame = world_.game().frame;
    if (frame <= dialog_.last_beam_grunt_frame + 45 && frame >= dialog_.last_beam_grunt_frame) return;
    if (world_.random().below(3) == 0) {  // [800789D4]
        s32& used = dialog_.used[45];
        const s32 n = choose(static_cast<s32>(std::size(kBeamGrunts)), used, 0);
        place_at(pos, kGruntBank, kBeamGrunts[n]);
        play(kGruntBank, kBeamGrunts[n]);
        used |= 1 << n;
        dialog_.last_grunt_frame = frame;
    }
    dialog_.last_beam_grunt_frame = frame;
}

void SoundSystem::voice_tiny_boss(const Vec3i& pos) {
    say({.list = kTinyBoss, .used = 46, .force = true, .pos = pos, .volume = 0x8C});
}

void SoundSystem::voice_crystal_boss(const Vec3i& pos) {
    say({.list = kCrystalBoss, .used = 47, .force = true, .pos = pos, .volume = 0xB1});
}

void SoundSystem::voice_ant_wizard(const Vec3i& pos) {
    say({.list = kAntWizard, .used = 48, .force = true, .pos = pos, .volume = 100});
}

}  // namespace blasto
