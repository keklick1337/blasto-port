#pragma once

#include "game/math/fixed.h"
#include "game/sound/cutscene_cue.h"
#include "game/sound/sound_data.h"
#include "game/world.h"

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

// Sound, music and speech as the simulation knows them: what plays, how loud, from where, and when it ends. Nothing
// here makes a noise: src/view/sound/ reads this state and the PlaySound events after each tick.
//
//   SoundSystem& sounds = world.system<SoundSystem>();
//   sounds.play(id4("bl01"), 0x27);                       a sound with the volume it had last
//   sounds.play_on_actor(&actor, sounds.enemy_bank(), 5);  volume and pan from the actor's place
//   sounds.start_loop(actor.self, id4("amfx"), 12, 1);     follows the actor until stop_loop(actor.self, 1)
//
// Sounds are named by the four characters of their bank and their number in it. A sound of a bank that the level does
// not have answers -1 and is not heard.
//
// The volumes the player sets do not reach the simulation: it counts with full volume, so that two machines with
// other settings agree. (The original does not start a line of speech at volume 0; here it runs unheard.)
namespace blasto {

// For a volume, a pan or a note instead of a number.
constexpr s32 kSoundDefault = -1;      // as the bank says
constexpr s32 kSoundKeep = -2;         // as it was set last
constexpr s32 kSoundFadeAndStop = -3;  // a volume to fade to: to silence, then the sound ends

enum class SoundCategory : u8 { Effects = 0, Music = 1, Speech = 2 };

// A sound of a loaded bank: the bank's numbers, and those the game changed.
struct SoundState {
    u8 kind = 0;        // SoundKind; an alias has the kind of its target
    u8 alias = 0;       // SoundKind of the entry itself when it is an alias, else 0
    u8 voice_slot = 0;  // slot of the bank that has the program
    u8 program = 0;
    u8 count = 0;           // RandomGroup: sounds of the group; Sequence: the first section
    u8 note = 0, fine = 0;  // now
    u8 default_note = 0;
    u8 volume = 0;  // now, 0..127
    u8 default_volume = 0;
    s16 pan = 0;  // now, degrees: 0 ahead, 90 right, 180 behind
    s16 default_pan = 0;
    u8 category = 0;      // SoundCategory
    s8 voices = -1;       // Tracked: voices since it was started, -1 = silent. Stays when the sample is over
    u8 started_note = 0;  // Tracked: note it was started with
    u32 serial = 0;       // Tracked: number of its last start, counted over all sounds; 0 = never
    // Where the volume and pan came from, for a listener other than the one they were worked out for.
    u8 positional = 0;   // 1 = the next three are valid
    u8 full_volume = 0;  // volume before the distance
    EntityRef source{};
    Vec3i pos{};
    void sync(StateIo& io);
};

struct LoadedBank {
    u32 id = 0;  // 0 = free
    std::vector<SoundState> sounds;
    void sync(StateIo& io);
};

// The music that plays, for the sequencer of the view.
struct MusicState {
    s32 track = -1;      // row of the level table whose music is loaded, -1 = none
    u8 loaded = 0;       // 1 = the track is there
    u8 playing = 0;      // 1 = started and not stopped
    u8 paused = 0;       // 1 = stands still
    u8 faded_out = 0;    // fade_out_music has been called; the next one does nothing
    u8 needs_start = 0;  // loaded, but not started
    u8 started = 0;      // 0 while its volume was 0 since the start: it begins when it can be heard
    u32 serial = 0;      // counts the starts: another number is a start from the first bar
    s32 sound = 0;       // number of the music in its bank
    s32 danger = 0;      // 0..100: chooses the layers
    u8 boss_near = 0;    // the end boss of CITY1 is near: variable 7 becomes 1 when it is 0
    struct Variable {
        u8 value = 0;
        u32 serial = 0;  // counts the writes; the music itself changes the variables too
        void sync(StateIo& io) { io.sync(value), io.sync(serial); }
    };
    std::array<Variable, 8> variables{};
    void sync(StateIo& io);
};

// The voice of the disc: one line at a time.
struct SpeechState {
    u8 playing = 0;
    u8 centred = 0;              // the hero's own line; 0 = a voice in the world, or none
    u8 queue_next = 0;           // the running line lets the next one wait behind it
    u8 callback = 0;             // what happens at the end: 1 the hero's mouth closes, 2 cut scene
    s32 callback_position = -1;  // sectors; -1 = the end of the line
    u32 file = 0;                // kSpeechDialog, kSpeechCanned
    s32 line = 0;
    s16 volume = 0;    // 0..127 after the 60 % of the original
    s16 pan = 0;       // degrees
    s32 player = 0;    // whose line it is
    s32 ticks = 0;     // since the line began
    s32 position = 0;  // sectors at 150 a second, in steps of 32 as the original sees them
    s32 length = 0;    // sectors
    u32 serial = 0;    // counts the lines
    struct Waiting {
        u32 file = 0;
        s32 line = 0;
        void sync(StateIo& io) { io.sync(file), io.sync(line); }
    };
    std::vector<Waiting> queue;
    void sync(StateIo& io);
};

// A sound that belongs to an actor, a level or a tagged object and ends with it.
struct LoopSound {
    EntityRef owner{};
    s32 id = 0;  // chosen by who started it; kLoopDoppler: the note follows the speed
    u32 bank = 0;
    s32 sound = 0;
    s32 frames_left = -1;    // -1 = without end
    s32 volume_percent = 0;  // added to its volume
    s32 note_offset = 0;
    void sync(StateIo& io);
};
constexpr s32 kLoopDoppler = 0x29A;

struct ReverbState {
    s32 type = 0;   // 0 off, 1 room, 2..4 studios, 5 hall
    s32 depth = 0;  // 0..127
    u8 on = 0;
    void sync(StateIo& io) { io.sync(type), io.sync(depth), io.sync(on); }
};

// Reasons for voice_enemy besides the damage types.
enum EnemyVoice : s32 {
    kVoiceNoEffect = -2,  // the shot did nothing: the hero complains
    kVoiceEnemyCry = -3,  // an enemy's line without the last clips of its set
    kVoiceEnemyCryAll = -4,
    kVoiceThreeLines = -5,
};

// What the sounds ask of other parts of the game; without an answer they do without.
struct SoundLinks {
    std::function<bool(int slot)> player_dying;          // D_800CCD08
    std::function<s32(int slot)> current_weapon;         // D_800CD432
    std::function<u16(const Actor& actor)> floor_flags;  // [80083364] flags of the polygon it stands on
};

class SoundSystem : public System {
public:
    explicit SoundSystem(World& world);
    SoundLinks links;

    // --- Sounds ----------------------------------------------------------------------------------------------------
    // The number of the sound that started (a random group chooses one) or -1. A tracked sound that already plays
    // only takes the volume and pan.  // [80073464]
    s32 play(u32 bank, s32 sound, s32 volume = kSoundKeep, s32 pan = kSoundKeep);
    s32 play_on_actor(const Actor* actor, u32 bank, s32 sound);  // [80078204] null: without a place
    s32 play_at(const Vec3i& pos, u32 bank, s32 sound);          // [80080FF8]
    // A step or a fall. `step`: 0x100 left, 0x200 right, 0x400 landing, 0x500 falling dead, + kind of the floor (0:
    // the level's own). `actor` null: the player, without a place.  // [80078260]
    s32 play_footstep(Actor* actor, u32 bank, s32 step, int slot = 0);
    void stop(u32 bank, s32 sound);  // [80075468]
    // mode 3 takes over the speed of a running fade, others start at the present volume.  // [800744B0]
    void fade_volume(u32 bank, s32 sound, s32 volume, s32 frames, s32 mode = 2);
    void slide_note(u32 bank, s32 sound, s32 note, s32 frames, s32 mode = 2);             // [8007514C]
    void slide_pan(u32 bank, s32 sound, s32 degrees, s32 direction = 1, s32 frames = 0);  // [80074C68]
    s32 volume(u32 bank, s32 sound, s32 which = kSoundKeep) const;                        // [80074638] or kSoundDefault
    s32 note(u32 bank, s32 sound, s32 which = kSoundKeep) const;                          // [800752C4]
    // Volume and pan from a place; `percent` is added to the volume.
    void place_on_actor(const Actor& actor, u32 bank, s32 sound, s32 percent = 0);  // [80078044]
    void place_at(const Vec3i& pos, u32 bank, s32 sound);                           // [80077F74, 80077FF0]
    void stop_all_voices();                                                         // [8007987C]

    // --- Sounds that stay with their owner --------------------------------------------------------------------------
    // The running one when the owner has this id already. Null when the sound could not start.  // [8003CB50]
    LoopSound* start_loop(EntityRef owner, u32 bank, s32 sound, s32 id);
    LoopSound* find_loop(EntityRef owner, s32 id);  // [8003EDE4]
    void stop_loop(EntityRef owner, s32 id);        // [8003CA10]
    void stop_loops(EntityRef owner);               // [8003CAF4]

    // --- Banks of the level -----------------------------------------------------------------------------------------
    // By the name of a row of the level table; unknown names change nothing. Loads at once.  // [80076698]
    void load_level_sounds(std::string_view level);
    u32 main_bank() const;     // [8007798C] amfx
    u32 enemy_bank() const;    // [80077904] en01..en04, enrb
    u32 ambient_bank() const;  // [8007793C] am01..am03, amvt

    // --- Music -----------------------------------------------------------------------------------------------------
    void play_music(std::string_view level);           // [80076C68] fades in when it is already there
    void load_music(std::string_view level);           // [80076C94] the same without the start
    void start_music();                                // [800790A4] what load_music loaded, or fades in
    void stop_music();                                 // [800738D0]
    void fade_out_music(s32 frames = -1);              // [80077780] -1 = 90
    void fade_in_music(s32 frames = -1);               // [8007784C]
    void set_music_variable(s32 variable, s32 value);  // [80097BDC]

    // --- Speech ----------------------------------------------------------------------------------------------------
    // True when the line plays or waits. `queue_next` as in SpeechState.  // [80073360]
    bool play_speech(u32 file, s32 line, s32 volume = 127, s32 pan = 0, bool queue_next = false);
    // The original opens the files of the speech with the first level that has music of its own; nothing is said
    // before.
    void open_speech(bool open) { speech_open_ = open; }
    void stop_speech();                                           // [80097F9C]
    void stop_centred_speech();                                   // only the hero's own line
    bool speech_playing() const { return speech_.playing != 0; }  // [80097FE0]
    // How much the hero talks, 0 (never) .. 10: an option of the game, the same for all players.  // [800794E8]
    void set_talkativeness(s32 value);
    s32 talkativeness() const { return talkativeness_; }

    // What the hero says, each with its own chance and pause. `slot`: which player.
    void voice_hurt(int slot, s32 damage_type, s32 health);      // [80098ED4]
    void voice_long_fall(int slot);                              // [800991F8]
    void voice_pickup(int slot, s32 item);                       // [8009927C]
    void voice_first_teleport(int slot);                         // [800995C4]
    void voice_enemy(int slot, const Actor& enemy, s32 reason);  // [80099670] damage type or EnemyVoice
    void voice_ledge(int slot);                                  // [80099DF8]
    s32 voice_babe_comment(int slot, s32 kind);                  // [80099EA4]
    void voice_rapid_fire(int slot);                             // [8009A178]
    s32 voice_event_line(int slot, s32 line, s32 yaw);           // [8009A4B0]
    void voice_volume_sample();                                  // [8009B2A8] the options screen
    void sound_volume_sample();                                  // [80079574]
    // What others say, at their place.
    s32 voice_babe(s32 kind, const Vec3i& pos);  // [80099FAC]
    void voice_beam_grunt(const Vec3i& pos);     // [8009A0D0]
    void voice_tiny_boss(const Vec3i& pos);      // [8009A2D4]
    void voice_crystal_boss(const Vec3i& pos);   // [8009A3B0]
    void voice_ant_wizard(const Vec3i& pos);     // [8009A430]

    // --- Cut scenes --------------------------------------------------------------------------------------------------
    bool play_cutscene(s32 number);  // [8009858C]
    // The tables are filled one after the other: begin, then the cues in the order of their positions.
    void begin_cutscene_cues(s32 number);  // [8007C718]
    void add_cutscene_cue(const CutsceneCue& cue);
    const std::vector<CutsceneCue>& cutscene_cues(s32 number) const { return cues_[static_cast<std::size_t>(number)]; }
    bool cutscene_playing() const { return cutscene_playing_ != 0; }
    std::array<EntityRef, 16> cutscene_actors{};  // [D_801F9A80]

    // --- Pause -----------------------------------------------------------------------------------------------------
    // Sound stands still while GameState::paused, except on the screens where the volumes are set.
    void set_heard_while_paused(bool heard) { heard_while_paused_ = heard ? 1 : 0; }
    bool effects_paused() const { return effects_paused_ != 0; }

    // --- Counting for others ---------------------------------------------------------------------------------------
    s32 near_enemies() const { return near_enemies_; }              // D_800CD12C
    s32 near_other_targets() const { return near_other_targets_; }  // D_800CD134
    // Volume of a sound `distance_squared` away.  // [80077DA0]
    s32 attenuate(s32 distance_squared, s32 volume) const;
    // Direction of a point from a player's camera, degrees: 0 ahead, 90 right.  // [80086944]
    s32 bearing(int slot, const Vec3i& pos) const;

    // --- For the view ----------------------------------------------------------------------------------------------
    static constexpr int kBankSlots = 16;
    const std::array<LoadedBank, kBankSlots>& banks() const { return banks_; }
    const SoundBank* bank_data(int slot) const { return data_of(banks_[static_cast<std::size_t>(slot)].id); }
    std::shared_ptr<const SoundBank> shared_bank(int slot) const;  // null: the slot is free
    const std::vector<LevelSounds>& levels() const { return levels_; }
    s32 level_sounds() const { return level_; }  // row of levels(), -1 = none
    const MusicState& music() const { return music_; }
    // Volume, pan and paused of the music now.
    const SoundState* music_sound() const;
    const SpeechState& speech() const { return speech_; }
    const SpeechLine* speech_line(u32 file, s32 line) const;
    const ReverbState& reverb() const { return reverb_; }
    const std::vector<LoopSound>& loops() const { return loops_; }

    void sync(StateIo& io) override;

private:
    friend void register_sound(World& world);

    // A change of a sound that takes several frames.  // [80071F8C]
    enum class FadeKind : u8 { Note = 0, Pan = 3, Volume = 4, MusicVolume = 10 };
    struct Fade {
        FadeKind kind = FadeKind::Note;
        s32 slot = 0;
        s32 sound = 0;
        s16 reload = 0, step = 0, count = 0, slow = 0, target = 0, turned = 0, stop = 0;
        void sync(StateIo& io);
    };

    // The remembered choices and pauses of the voices.
    struct Dialog {
        std::array<s32, 49> used{};     // clips of each list that have been heard
        s32 last_line_frame = 0;        // [D_800CD13C]
        s32 last_grunt_frame = 0;       // [D_800CD138]
        s32 last_beam_grunt_frame = 0;  // [D_800CD7F0]
        s32 last_hurt_frame = 0;        // [D_800CD6F0]
        s32 blocked_until = 0;          // [D_800CD6E0]
        s32 death_line = 0;             // [D_800CD6DC]
        s32 fall_line = 0;              // [D_800CD6F8]
        s32 rapid_fire_frame = 0;       // [D_800CD7FC]
        s32 rapid_fire_count = 0;       // [D_800CD800]
        s32 rapid_fire_said = 0;        // [D_800CD804]
        s16 first_item_5 = 0;           // [D_800CD72C]
        s16 first_teleport = 0;         // [D_800CD72E]
        s32 first_item_23 = 0;          // [D_800CD728]
        s32 line_34_first = 0;          // [D_800CD818]
        s32 line_34_second = 0;         // [D_800CD81C]
        s32 line_39_count = 0;          // [D_800CD83C]
        s32 line_46_said = 0;           // [D_800CD88C]
        s32 line_46_tries = 0;          // [D_800CD890]
        s32 line_47_said = 0;           // [D_800CD898]
        s32 line_48_said = 0;           // [D_800CD8B4]
        void sync(StateIo& io);
    };
    // sound_system.cpp
    SoundBank const* data_of(u32 id) const;
    int slot_of(u32 id) const;  // -1 = not loaded
    SoundState* state(int slot, s32 sound);
    s32 play_in(int slot, s32 sound, s16 volume, s16 pan);
    void stop_in(int slot, s32 sound);
    void fade_volume_in(int slot, s32 sound, s16 volume, s16 frames, s16 mode);
    void slide_note_in(int slot, s32 sound, s16 note, s16 frames, s16 mode);
    void slide_pan_in(int slot, s32 sound, s16 degrees, s16 direction, s16 frames);
    void set_distance_volume(u32 bank, s32 sound, s32 distance_squared, s32 percent, const Vec3i* pos,
                             EntityRef source);
    Fade* find_fade(FadeKind kind, int slot, s32 sound);
    Fade* make_fade(FadeKind kind, int slot, s32 sound);
    void remove_fade(const Fade* fade);
    void finish_fades(int slot, s32 sound);
    void update_fades();
    void update_loops();
    void update_loops_of(const Actor& actor);
    void drop_orphans();
    void open_bank(u32 id, std::string_view file);
    void close_bank(int slot);
    void link_banks();
    void set_reverb(s32 type, s32 depth);
    s32 find_level(std::string_view name) const;

    // music.cpp
    void change_music(s32 track, bool start);
    void begin_music(s32 volume);
    void try_music();
    void fade_music(s32 volume, s32 frames, s32 mode);
    void music_volume_changed();
    void pause_music(bool paused);
    void update_danger();
    void update_pause();

    // speech.cpp
    void begin_line(u32 file, s32 line);
    void update_speech();
    void speech_ended();
    void reach_cue(bool at_end);
    struct Say;
    s32 say(const Say& line);
    void grunt(s32 chance, s32 skip);
    s32 choose(s32 count, s32& used, s32 skip);
    bool hero_can_talk(int slot) const;

    World& world_;
    ReadFile read_;
    std::vector<LevelSounds> levels_;
    std::array<SpeechFile, 2> speech_files_;
    mutable std::map<u32, std::shared_ptr<const SoundBank>> data_;  // every bank that was ever loaded
    std::map<u32, std::string> bank_files_;                         // file name of the banks of music by id

    std::array<LoadedBank, kBankSlots> banks_{};
    std::vector<Fade> fades_;
    std::vector<LoopSound> loops_;
    s32 level_ = -1;
    u32 serial_ = 0;
    ReverbState reverb_;
    MusicState music_;
    SpeechState speech_;
    bool speech_open_ = true;  // of the run, not of the world
    Dialog dialog_;
    s32 talkativeness_ = 10;
    s32 line_pause_ = 180;     // [D_800CD140] frames between two lines
    s32 line_patience_ = 600;  // [D_800CD144] after so many without one the chance grows
    std::array<std::vector<CutsceneCue>, kCutscenes> cues_{};
    s32 cues_open_ = 0;  // the table that is being filled
    s32 cutscene_ = 0;   // the one that plays
    s32 next_cue_ = 0;
    u8 cutscene_playing_ = 0;
    u8 effects_paused_ = 0;
    u8 heard_while_paused_ = 0;
    s32 near_enemies_ = 0;
    s32 near_other_targets_ = 0;
    u8 boss_was_near_ = 0;
    s16 player_surface_ = -1;                 // [D_800CD1AE] floor of the last step without an actor
    std::array<Matrix, kMaxPlayers> view_{};  // [D_801F4788] of each player's camera, since the input was read
};

void register_sound_commands(World& world);  // sound_commands.cpp, part of register_sound

// Adds the system, its phases and its commands. Comes after the parts that move and draw the actors.
void register_sound(World& world);

}  // namespace blasto
