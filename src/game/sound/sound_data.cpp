#include "game/sound/sound_data.h"

#include "formats/common/json.h"
#include "game/events.h"

#include <cmath>
#include <cstdio>

namespace blasto {
namespace {

using sh::json::Value;

std::optional<Value> read_json(const ReadFile& read, const std::string& path, std::string* error) {
    const std::optional<std::string> text = read ? read(path) : std::nullopt;
    if (!text) {
        if (error) *error = path + ": not found";
        return std::nullopt;
    }
    auto parsed = sh::json::parse(*text);
    if (!parsed) {
        if (error) *error = path + ": " + parsed.error();
        return std::nullopt;
    }
    return std::move(parsed).value();
}

s32 number(const Value& object, std::string_view key, s32 fallback = 0) {
    const Value* value = object.find(key);
    return value != nullptr && value->is_number() ? static_cast<s32>(value->number()) : fallback;
}
std::string text(const Value& object, std::string_view key) {
    const Value* value = object.find(key);
    return value != nullptr && value->is_string() ? value->string() : std::string{};
}
const std::vector<Value>& list(const Value& object, std::string_view key) {
    static const std::vector<Value> kEmpty;
    const Value* value = object.find(key);
    return value != nullptr && value->is_array() ? value->array() : kEmpty;
}

SoundKind sound_kind(std::string_view name) {
    if (name == "one_shot") return SoundKind::OneShot;
    if (name == "tracked") return SoundKind::Tracked;
    if (name == "tracked3") return SoundKind::Tracked3;
    if (name == "sequence") return SoundKind::Sequence;
    if (name == "alias_by_id") return SoundKind::AliasById;
    if (name == "alias_by_id_keep") return SoundKind::AliasByIdKeep;
    if (name == "alias_by_slot") return SoundKind::AliasBySlot;
    if (name == "alias_by_slot_keep") return SoundKind::AliasBySlotKeep;
    if (name == "random_group") return SoundKind::RandomGroup;
    return SoundKind::Unused;
}

u8 byte(s32 value) { return static_cast<u8>(value); }

}  // namespace

std::string id4_text(u32 id) {
    std::string out;
    for (int i = 0; i < 4; ++i) {
        const char c = static_cast<char>(id >> (8 * i));
        if (c != '\0') out += c;
    }
    return out;
}

std::vector<LevelSounds> read_level_sounds(const ReadFile& read, std::string* error) {
    std::vector<LevelSounds> levels;
    const auto root = read_json(read, "tables/songs.json", error);
    if (!root || !root->is_array()) return levels;
    for (const Value& row : root->array()) {
        LevelSounds& level = levels.emplace_back();
        level.level = text(row, "level");
        for (const Value& bank : list(row, "banks")) level.banks.push_back(id4(bank.string()));
        level.music = text(row, "music");
        level.music_bank = text(row, "music_bank");
        level.first_sound = number(row, "first_sound");
        level.reverb_type = number(row, "reverb_type");
        level.reverb_depth = number(row, "reverb_depth");
        level.surface = number(row, "ambient");
    }
    return levels;
}

std::shared_ptr<const SoundBank> read_sound_bank(const ReadFile& read, std::string_view file_name, std::string* error) {
    std::string name(file_name);
    for (char& c : name) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
    const auto root = read_json(read, "sounds/" + name + ".json", error);
    if (!root) return nullptr;
    auto bank = std::make_shared<SoundBank>();
    bank->id = id4(text(*root, "id"));
    bank->directory = "sounds/" + name + "/";
    bank->slot = number(*root, "slot", -1);
    bank->volume = byte(number(*root, "volume", 127));
    bank->pan = byte(number(*root, "pan", 64));
    for (const Value& in : list(*root, "programs")) {
        BankProgram& program = bank->programs.emplace_back();
        program.volume = byte(number(in, "volume"));
        program.pan = byte(number(in, "pan", 64));
        for (const Value& t : list(in, "tones")) {
            BankTone& tone = program.tones.emplace_back();
            tone.sample = number(t, "sample");
            tone.volume = byte(number(t, "volume"));
            tone.pan = byte(number(t, "pan", 64));
            tone.centre_note = byte(number(t, "centre_note", 60));
            tone.fine_tune = byte(number(t, "fine_tune"));
            tone.note_low = byte(number(t, "note_low"));
            tone.note_high = byte(number(t, "note_high", 127));
            tone.bend_low = byte(number(t, "bend_low"));
            tone.bend_high = byte(number(t, "bend_high"));
            tone.mode = byte(number(t, "mode"));
            tone.priority = byte(number(t, "priority"));
            tone.adsr1 = static_cast<u16>(number(t, "adsr1"));
            tone.adsr2 = static_cast<u16>(number(t, "adsr2"));
        }
    }
    for (const Value& in : list(*root, "sounds")) {
        BankSound& sound = bank->sounds.emplace_back();
        sound.kind = sound_kind(text(in, "kind"));
        sound.program = byte(number(in, "program"));
        sound.note = byte(number(in, "note"));
        sound.fine = byte(number(in, "fine"));
        sound.count = byte(number(in, "count"));
        sound.alias_index = byte(number(in, "index"));
        sound.alias_target = in.find("bank") != nullptr ? static_cast<s32>(id4(text(in, "bank"))) : number(in, "slot");
        sound.sequence = number(in, "sequence");
        sound.volume = byte(number(in, "volume"));
        sound.pan = static_cast<s16>(number(in, "pan_degrees"));
        sound.category = byte(number(in, "category"));
        if (sound.category > 2) sound.category = 0;
    }
    return bank;
}

std::shared_ptr<const MusicTrack> read_music(const ReadFile& read, std::string_view name, std::string* error) {
    const auto root = read_json(read, "music/" + std::string(name) + ".json", error);
    if (!root) return nullptr;
    static constexpr std::array<std::string_view, 9> kKinds = {"off",   "on",         "control",  "program", "bend",
                                                               "tempo", "loop_start", "loop_end", "marker"};
    auto track = std::make_shared<MusicTrack>();
    track->id = id4(text(*root, "id"));
    for (const Value& in : list(*root, "sequences")) {
        MusicSection& section = track->sections.emplace_back();
        section.ticks_per_quarter = number(in, "ticks_per_quarter", 480);
        section.tempo = number(in, "tempo", 500000);
        section.length = number(in, "length");
        for (const Value& e : list(in, "events")) {
            const auto& fields = e.array();
            if (fields.size() < 3 || !fields[1].is_string()) continue;
            MusicEvent event;
            event.tick = static_cast<s32>(fields[0].integer());
            for (std::size_t k = 0; k < kKinds.size(); ++k) {
                if (fields[1].string() == kKinds[k]) event.kind = static_cast<MusicEvent::Kind>(k);
            }
            event.channel = byte(static_cast<s32>(fields[2].integer()) & 0xF);
            if (fields.size() > 3) event.a = static_cast<s32>(fields[3].integer());
            if (fields.size() > 4) event.b = static_cast<s32>(fields[4].integer());
            section.events.push_back(event);
        }
    }
    return track;
}

SpeechFile read_speech(const ReadFile& read, u32 id, std::string* error) {
    SpeechFile file;
    file.id = id;
    const auto root = read_json(read, id == kSpeechDialog ? "speech/MAINDIAG.json" : "speech/CANNED.json", error);
    if (!root) return file;
    for (const Value& in : list(*root, "lines")) {
        const Value* seconds = in.find("seconds");
        SpeechLine& line = file.lines.emplace_back();
        line.file = text(in, "file");
        line.sectors = seconds != nullptr ? static_cast<s32>(std::lround(seconds->number() * 150.0)) : 0;
    }
    return file;
}

}  // namespace blasto
