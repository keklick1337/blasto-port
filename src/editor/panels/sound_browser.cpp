#include "editor/panels/sound_browser.h"

#include "editor/panels/mod_files.h"
#include "editor/style/style.h"
#include "engine/vfs/vfs.h"
#include "formats/common/json.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace blasto::editor {

namespace {

constexpr s32 kFull = 127;
constexpr s32 kSpeechVolume = 127 * 60 / 100;  // [80073360]
constexpr u32 kSpeechFiles[2] = {kSpeechDialog, kSpeechCanned};
constexpr int kWaveColumns = 512;

std::string upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}
std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

const char* kind_name(SoundKind kind) {
    switch (kind) {
        case SoundKind::OneShot:
            return tr("panels.sounds.kind.once");
        case SoundKind::Tracked:
        case SoundKind::Tracked3:
            return tr("panels.sounds.kind.tracked");
        case SoundKind::Sequence:
            return tr("panels.sounds.kind.music");
        case SoundKind::RandomGroup:
            return tr("panels.sounds.kind.random");
        case SoundKind::Unused:
            return tr("panels.sounds.kind.unused");
        default:
            return tr("panels.sounds.kind.alias");
    }
}

std::string length_of(double seconds) {
    char text[32];
    if (seconds >= 60.0)
        std::snprintf(text, sizeof text, "%d:%04.1f", static_cast<int>(seconds) / 60, std::fmod(seconds, 60.0));
    else
        std::snprintf(text, sizeof text, "%.2f s", seconds);
    return text;
}

}  // namespace

view::SoundPlayer& SoundBrowser::player() {
    if (!player_)
        player_ = std::make_unique<view::SoundPlayer>(host_.audio(),
                                                      [this](const std::string& path) { return library_.read(path); });
    if (!tables_read_) {
        tables_read_ = true;
        levels_ = read_level_sounds(player_->read());
        for (std::size_t i = 0; i < 2; ++i) lines_[i] = read_speech(player_->read(), kSpeechFiles[i]);
    }
    return *player_;
}

void SoundBrowser::refresh() {
    stop();
    player_.reset();  // it keeps the samples it has read
    banks_.clear();
    of_no_level_.clear();
    waves_.clear();
    tables_read_ = false;
}

std::shared_ptr<const SoundBank> SoundBrowser::bank(const std::string& name) {
    const std::string file = upper(name);
    if (const auto it = banks_.find(file); it != banks_.end()) return it->second;
    return banks_[file] = read_sound_bank(player().read(), file);
}

const BankSound* SoundBrowser::resolve(std::shared_ptr<const SoundBank>& in, int number, int depth) {
    if (in == nullptr || number < 0 || static_cast<std::size_t>(number) >= in->sounds.size() || depth > 4)
        return nullptr;
    const BankSound& s = in->sounds[static_cast<std::size_t>(number)];
    switch (s.kind) {
        case SoundKind::OneShot:
        case SoundKind::Tracked:
        case SoundKind::Tracked3:
            return &s;
        case SoundKind::RandomGroup:
            return s.count == 0 ? nullptr : resolve(in, number + 1 + random_ % s.count, depth + 1);
        case SoundKind::AliasById:
        case SoundKind::AliasByIdKeep:
        case SoundKind::AliasBySlot:
        case SoundKind::AliasBySlotKeep: {
            const bool by_id = s.kind == SoundKind::AliasById || s.kind == SoundKind::AliasByIdKeep;
            // Of several banks for one slot the one that a level has together with this bank.
            std::vector<std::string> names;
            for (const LevelSounds& l : levels_)
                if (std::find(l.banks.begin(), l.banks.end(), in->id) != l.banks.end())
                    for (const u32 id : l.banks) names.push_back(id4_text(id));
            names.insert(names.end(), library_.sound_banks().begin(), library_.sound_banks().end());
            for (const std::string& name : names) {
                auto other = bank(name);
                if (other == nullptr ||
                    (by_id ? other->id != static_cast<u32>(s.alias_target) : other->slot != s.alias_target))
                    continue;
                const BankSound* found = resolve(other, s.alias_index, depth + 1);
                if (found == nullptr) continue;
                in = other;
                return found;
            }
            return nullptr;
        }
        default:
            return nullptr;
    }
}

std::vector<std::string> SoundBrowser::samples_of(const SoundBank& bank, const BankSound& sound) const {
    std::vector<std::string> paths;
    if (sound.program >= bank.programs.size()) return paths;
    for (const BankTone& t : bank.programs[sound.program].tones) {
        if (t.sample == 0 || sound.note < t.note_low || sound.note > t.note_high) continue;
        char name[16];
        std::snprintf(name, sizeof name, "%03d.wav", t.sample);
        const std::string path = "convert/" + bank.directory + name;
        if (std::find(paths.begin(), paths.end(), path) == paths.end()) paths.push_back(path);
    }
    return paths;
}

const SoundBrowser::Wave& SoundBrowser::wave(const std::string& path) {
    const auto [it, fresh] = waves_.try_emplace(path);
    Wave& w = it->second;
    if (!fresh) return w;
    const auto bytes = host_.files().read(path);
    if (!bytes) return w;
    const auto sound = sh::audio::load_sound(*bytes);
    if (!sound || sound.value()->frames() == 0) return w;
    const sh::audio::Sound& s = *sound.value();
    w.good = true;
    w.rate = s.rate;
    w.channels = s.channels;
    w.seconds = static_cast<double>(s.frames()) / s.rate;
    const std::size_t columns = std::min<std::size_t>(kWaveColumns, s.pcm.size());
    w.low.assign(columns, 1.f);
    w.high.assign(columns, -1.f);
    for (std::size_t i = 0; i < s.pcm.size(); ++i) {
        const std::size_t c = i * columns / s.pcm.size();
        const float v = static_cast<float>(s.pcm[i]) / 32768.f;
        w.low[c] = std::min(w.low[c], v);
        w.high[c] = std::max(w.high[c], v);
    }
    return w;
}

// --- Playing ---------------------------------------------------------------------------------------------------------

void SoundBrowser::stop() {
    if (player_) {
        for (const auto& v : voices_) player_->cut(v);
        player_->stop_music(true);
        player_->stop_speech();
    }
    for (const sh::audio::VoiceId id : raw_) host_.audio().stop(id);
    voices_.clear();
    raw_.clear();
    music_on_ = false;
    now_.clear();
}

bool SoundBrowser::playing() const {
    if (!player_) return false;
    if (music_on_ || player_->speech_playing()) return true;
    return std::any_of(voices_.begin(), voices_.end(), [&](const auto& v) { return player_->playing(v); }) ||
           std::any_of(raw_.begin(), raw_.end(), [&](const auto id) { return host_.audio().playing(id); });
}

void SoundBrowser::update(double seconds) {
    const float peak = playing() ? host_.audio().peak() : 0.f;
    meter_ = std::max(peak, meter_ - static_cast<float>(seconds) * 1.6f);
    if (!playing()) {
        now_.clear();
        voices_.clear();
        raw_.clear();
    }
}

bool SoundBrowser::play_sound(std::string_view name, int number) {
    stop();
    view::SoundPlayer& p = player();
    auto from = bank(std::string(name));
    if (from == nullptr || number < 0 || static_cast<std::size_t>(number) >= from->sounds.size()) return false;
    const BankSound own = from->sounds[static_cast<std::size_t>(number)];
    if (own.kind == SoundKind::Sequence) return play_music(name);
    const BankSound* s = resolve(from, number);
    ++random_;
    if (s == nullptr) return false;
    BankSound heard = *s;
    // "Keep": the other one's sound with the volume and the note of this entry.
    if (own.kind == SoundKind::AliasByIdKeep || own.kind == SoundKind::AliasBySlotKeep) {
        heard.volume = own.volume;
        heard.note = own.note;
        heard.fine = own.fine;
        heard.pan = own.pan;
    }
    const bool tracked = heard.kind != SoundKind::OneShot;
    auto voices = p.start(from, heard.program, heard.note, heard.fine,
                          view::place(static_cast<s32>(static_cast<float>(heard.volume) * volume_), heard.pan, kFull,
                                      host_.audio().mono()),
                          tracked, sh::audio::Group::Interface);
    if (!voices) return false;
    voices_.push_back(std::move(voices));
    now_ = lower(name) + " " + std::to_string(number);
    return true;
}

std::pair<std::string, s32> SoundBrowser::instruments_of(const std::string& music) {
    for (const LevelSounds& l : levels_)
        if (l.music == music) return {l.music_bank, l.first_sound};
    if (const auto known = of_no_level_.find(music); known != of_no_level_.end()) return known->second;
    // The notes name the bank by its number, and a sound of that bank starts a music.
    const auto text = library_.read("music/" + music + ".json");
    const auto parsed = text ? sh::json::parse(*text) : sh::Result<sh::json::Value>::fail("");
    const sh::json::Value* named = parsed ? parsed.value().find("bank") : nullptr;
    if (named != nullptr && named->is_string())
        for (const std::string& name : library_.sound_banks()) {
            const auto b = bank(name);
            if (b == nullptr || id4_text(b->id) != named->string()) continue;
            for (std::size_t i = 0; i < b->sounds.size(); ++i)
                if (b->sounds[i].kind == SoundKind::Sequence) return of_no_level_[music] = {name, static_cast<s32>(i)};
        }
    return of_no_level_[music] = {music, 0};
}

bool SoundBrowser::play_music(std::string_view name) {
    stop();
    view::SoundPlayer& p = player();
    const std::string wanted = upper(name);
    const auto [instruments, first] = instruments_of(wanted);
    const auto from = bank(instruments);
    const auto track = read_music(p.read(), wanted);
    if (from == nullptr || track == nullptr || static_cast<std::size_t>(first) >= from->sounds.size()) return false;
    const BankSound& entry = from->sounds[static_cast<std::size_t>(first)];
    p.forget_music_variables();
    music_volume_ = entry.volume;
    p.set_music_volume(view::place(static_cast<s32>(static_cast<float>(entry.volume) * volume_), entry.pan, kFull,
                                   host_.audio().mono()));
    p.play_music(from, track, std::max(entry.sequence, 0), entry.program);
    music_on_ = true;
    now_ = wanted;
    return true;
}

bool SoundBrowser::play_speech(int line) {
    stop();
    view::SoundPlayer& p = player();
    const auto& lines = lines_[speech_].lines;
    if (line < 0 || static_cast<std::size_t>(line) >= lines.size()) return false;
    p.play_speech(
        lines[static_cast<std::size_t>(line)].file,
        view::place(static_cast<s32>(static_cast<float>(kSpeechVolume) * volume_), 0, kFull, host_.audio().mono()));
    now_ = lines[static_cast<std::size_t>(line)].file;
    return true;
}

void SoundBrowser::play_file(const std::string& path) {
    stop();
    (void)player();
    const auto bytes = host_.files().read(path);
    if (!bytes) return;
    if (const auto sound = sh::audio::load_sound(*bytes)) {
        raw_.push_back(host_.audio().play(sound.value(),
                                          {.volume = volume_, .group = sh::audio::Group::Interface, .loop = false}));
        now_ = path.substr(path.rfind('/') + 1);
    }
}

sh::Result<void> SoundBrowser::replace(const std::string& path, const std::filesystem::path& wav) {
    using R = sh::Result<void>;
    const auto bytes = read_whole_file(wav);
    if (!bytes) return R::fail(bytes.error());
    if (const auto sound = sh::audio::load_sound(bytes_of(bytes.value())); !sound)
        return R::fail(tr("panels.sounds.not_wav", {wav.filename().string(), sound.error()}));
    if (auto written = save_to_mod(host_, path, bytes_of(bytes.value())); !written) return written;
    refresh();
    host_.notify(tr("panels.saved", {path.substr(path.rfind('/') + 1)}), ToastKind::Success);
    return R::ok();
}

void SoundBrowser::export_file(const std::string& path) {
    const auto bytes = host_.files().read(path);
    if (!bytes) return;
    const auto file = host_.export_dir() / path.substr(8);  // without convert/
    if (const auto written = write_whole_file(file, *bytes); !written)
        host_.notify(written.error(), ToastKind::Error);
    else
        host_.notify(tr("panels.exported", {file.string()}), ToastKind::Success);
}

bool SoundBrowser::show(std::string_view name, int number) {
    const auto b = bank(std::string(name));
    if (b == nullptr || number < 0 || static_cast<std::size_t>(number) >= b->sounds.size()) return false;
    list_ = List::Sounds;
    bank_ = upper(name);
    sound_ = number;
    return scroll_ = true;
}

// --- The interface ---------------------------------------------------------------------------------------------------

void SoundBrowser::draw_wave(const Wave& w, float width, float height) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::Dummy({width, height});
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(at, {at.x + width, at.y + height}, style::kField, style::px(3));
    const float middle = at.y + height * 0.5f;
    list->AddLine({at.x, middle}, {at.x + width, middle}, style::kBorder);
    if (!w.good) return;
    for (float x = 0.f; x < width; x += 1.f) {
        const auto c =
            std::min(w.low.size() - 1, static_cast<std::size_t>(x / width * static_cast<float>(w.low.size())));
        list->AddLine({at.x + x, middle - w.high[c] * height * 0.48f},
                      {at.x + x, middle - w.low[c] * height * 0.48f + 1.f}, style::kAccent);
    }
}

void SoundBrowser::draw_sample(const std::string& path) {
    ImGui::PushID(path.c_str());
    const Wave& w = wave(path);
    const bool mine = is_in_mod(host_, path);
    style::path_text(path.substr(8));
    draw_wave(w, ImGui::GetContentRegionAvail().x, style::px(54));
    const std::string facts = w.good ? length_of(w.seconds) + ", " + std::to_string(w.rate) + " Hz" +
                                           (mine ? std::string(", ") + tr("panels.from_my_mod") : "")
                                     : std::string(tr("panels.sounds.unreadable"));
    style::note("%s", facts.c_str());
    if (style::flow(tr_id("panels.sounds.play_file", "raw").c_str(),
                    {.icon = Icon::Play, .tip = tr("panels.sounds.play_file.tip")}, true))
        play_file(path);
    if (style::flow(tr_id("panels.sounds.replace", "replace").c_str(),
                    {.icon = Icon::Replace,
                     .tip = tr("panels.sounds.replace.tip"),
                     .blocked = host_.mod() ? nullptr : tr("panels.no_mod")})) {
        const bool asked = host_.choose_file("wav", [this, path](std::filesystem::path file) {
            if (const auto done = replace(path, file); !done) host_.notify(done.error(), ToastKind::Error);
        });
        if (!asked) ask_path_ = path;
    }
    if (mine && style::flow(tr_id("panels.restore", "restore").c_str(),
                            {.icon = Icon::Reset, .tip = tr("panels.restore.tip")})) {
        if (const auto removed = remove_from_mod(host_, path); !removed)
            host_.notify(removed.error(), ToastKind::Error);
        refresh();
        ImGui::PopID();
        return;
    }
    if (!host_.export_dir().empty() && style::flow(tr_id("panels.export", "export").c_str(), {.icon = Icon::Export}))
        export_file(path);
    if (ask_path_ == path) {
        ImGui::SetNextItemWidth(-style::px(90));
        const bool entered = ImGui::InputTextWithHint("##file", tr("panels.path_of", {"WAV"}).c_str(), path_,
                                                      sizeof path_, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (style::button(tr_id("panels.take", "take").c_str(), {.width = -1.f}) || entered) {
            if (const auto done = replace(path, std::filesystem::path(reinterpret_cast<const char8_t*>(path_))); !done)
                host_.notify(done.error(), ToastKind::Error);
            else
                ask_path_.clear();
        }
    }
    ImGui::Spacing();
    ImGui::PopID();
}

void SoundBrowser::draw_controls() {
    const style::Segment lists[] = {{.label = tr("panels.sounds.effects"), .icon = Icon::Sound},
                                    {.label = tr("panels.sounds.music"), .icon = Icon::Music},
                                    {.label = tr("panels.sounds.speech"), .icon = Icon::Speech}};
    if (const int now = style::segmented("##lists", lists, static_cast<int>(list_)); now >= 0)
        list_ = static_cast<List>(now);
    ImGui::SameLine(0.f, style::px(12));
    if (style::button(tr_id("panels.sounds.stop", "stop").c_str(),
                      {.icon = Icon::Stop, .blocked = playing() ? nullptr : tr("panels.sounds.silent")}))
        stop();
    ImGui::SameLine(0.f, style::px(12));
    // The level meter, with what is heard in it.
    const float height = ImGui::GetFrameHeight(),
                width = std::max(style::px(60),
                                 ImGui::GetContentRegionAvail().x - style::px(110) - ImGui::GetStyle().ItemSpacing.x);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::Dummy({width, height});
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(at, {at.x + width, at.y + height}, style::kField, style::px(3));
    const float level = std::clamp(meter_, 0.f, 1.f) * width;
    if (level > 1.f)
        list->AddRectFilled(at, {at.x + level, at.y + height},
                            meter_ > 0.97f ? style::kDanger : IM_COL32(0x35, 0x6B, 0x3A, 255), style::px(3));
    if (!now_.empty())
        list->AddText({at.x + style::px(8), at.y + (height - ImGui::GetTextLineHeight()) * 0.5f}, style::kText,
                      style::shortened(now_, width - style::px(16)).c_str());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.f);
    float percent = volume_ * 100.f;
    if (ImGui::SliderFloat("##volume", &percent, 0.f, 100.f, "%.0f%%")) {
        volume_ = percent / 100.f;
        if (music_on_ && player_)
            player_->set_music_volume(view::place(static_cast<s32>(static_cast<float>(music_volume_) * volume_), 0,
                                                  kFull, host_.audio().mono()));
    }
    style::item_tip(tr("panels.sounds.volume.tip"));
}

void SoundBrowser::draw_sounds() {
    (void)player();
    const float width = ImGui::GetContentRegionAvail().x;
    if (bank_.empty()) bank_ = "AMFX";
    // Banks: those of the level at hand first.
    if (ImGui::BeginChild("##banks", {std::min(style::px(130), width * 0.25f), 0.f}, ImGuiChildFlags_Borders)) {
        std::vector<std::string> here;
        for (const LevelSounds& l : levels_)
            if (l.level == host_.level())
                for (const u32 id : l.banks) here.push_back(upper(id4_text(id)));
        const auto one = [&](const std::string& name) {
            if (ImGui::Selectable(name.c_str(), name == bank_)) bank_ = name, sound_ = -1;
        };
        if (!here.empty()) {
            style::note("%s", host_.level().c_str());
            for (const std::string& name : here) one(name);
            ImGui::Separator();
        }
        for (const std::string& name : library_.sound_banks()) {
            // The instruments of the music are under "Music".
            const bool music =
                std::any_of(levels_.begin(), levels_.end(), [&](const LevelSounds& l) { return l.music_bank == name; });
            if (!music && std::find(here.begin(), here.end(), name) == here.end()) one(name);
        }
    }
    ImGui::EndChild();
    ImGui::SameLine();
    const auto b = bank(bank_);
    if (b == nullptr) return style::problem("%s", tr("panels.sounds.unreadable"));
    const float side = width > style::px(620) ? style::px(290) : 0.f;
    const float table_height = side > 0.f ? 0.f : ImGui::GetContentRegionAvail().y * 0.55f;
    if (ImGui::BeginChild("##sounds_side", {side > 0.f ? -side - ImGui::GetStyle().ItemSpacing.x : 0.f, 0.f})) {
        if (ImGui::BeginTable("##sounds", 5,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter |
                                  ImGuiTableFlags_SizingFixedFit,
                              {0.f, table_height})) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("##play");
            ImGui::TableSetupColumn("#");
            ImGui::TableSetupColumn(tr("panels.sounds.kind"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(tr("panels.sounds.note"));
            ImGui::TableSetupColumn(tr("panels.sounds.volume"));
            ImGui::TableHeadersRow();
            for (int i = 0; i < static_cast<int>(b->sounds.size()); ++i) {
                const BankSound& s = b->sounds[static_cast<std::size_t>(i)];
                ImGui::PushID(i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                const bool sounds = s.kind != SoundKind::Unused;
                if (sounds && style::icon_button("##play", Icon::Play, false, tr("panels.sounds.play"))) {
                    sound_ = i;
                    if (!play_sound(bank_, i)) host_.notify(tr("panels.sounds.nothing"), ToastKind::Error);
                }
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (ImGui::Selectable(std::to_string(i).c_str(), i == sound_,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap |
                                          ImGuiSelectableFlags_AllowDoubleClick)) {
                    sound_ = i;
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && sounds) (void)play_sound(bank_, i);
                }
                if (i == sound_ && scroll_) {
                    ImGui::SetScrollHereY();
                    scroll_ = false;
                }
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (sounds)
                    ImGui::TextUnformatted(kind_name(s.kind));
                else
                    ImGui::TextColored(style::vec(style::kDisabled), "%s", kind_name(s.kind));
                const bool own =
                    s.kind == SoundKind::OneShot || s.kind == SoundKind::Tracked || s.kind == SoundKind::Tracked3;
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (own) ImGui::Text("%d", s.note);
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (own) ImGui::Text("%d", s.volume);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    if (side > 0.f) {
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##sound", {}, ImGuiChildFlags_Borders);
    }
    if (sound_ < 0 || static_cast<std::size_t>(sound_) >= b->sounds.size()) {
        ImGui::PushTextWrapPos();
        style::note("%s", tr("panels.sounds.choose"));
        ImGui::PopTextWrapPos();
    } else {
        {
            const style::Font strong(style::Face::Strong);
            ImGui::Text("%s %d", lower(bank_).c_str(), sound_);
        }
        const std::string call = "play_sound(\"" + lower(bank_) + "\", " + std::to_string(sound_);
        if (style::flow(tr_id("panels.sounds.play", "play_it").c_str(),
                        {.weight = style::Weight::Primary, .icon = Icon::Play}, true))
            (void)play_sound(bank_, sound_);
        if (on_search && style::flow(tr_id("panels.sounds.in_scripts", "scripts").c_str(),
                                     {.icon = Icon::Search, .tip = tr("panels.sounds.in_scripts.tip")}))
            on_search(call);
        auto from = b;
        if (const BankSound* s = resolve(from, sound_)) {
            if (from != b)
                style::value_row(tr("panels.sounds.taken_from"),
                                 id4_text(from->id) + " " + std::to_string(s - from->sounds.data()));
            const auto paths = samples_of(*from, *s);
            if (paths.empty())
                style::note("%s", tr("panels.sounds.nothing"));
            else if (style::section(tr("panels.sounds.samples")))
                for (const std::string& path : paths) draw_sample(path);
        } else {
            style::note("%s", tr("panels.sounds.nothing"));
        }
    }
    ImGui::EndChild();
}

void SoundBrowser::draw_music() {
    (void)player();
    const float side = ImGui::GetContentRegionAvail().x > style::px(560) ? style::px(290) : 0.f;
    if (ImGui::BeginChild("##tracks", {side > 0.f ? -side - ImGui::GetStyle().ItemSpacing.x : 0.f,
                                       side > 0.f ? 0.f : ImGui::GetContentRegionAvail().y * 0.5f})) {
        if (ImGui::BeginTable("##music", 3,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter |
                                  ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("##play");
            ImGui::TableSetupColumn(tr("panels.sounds.track"));
            ImGui::TableSetupColumn(tr("panels.sounds.of_levels"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();
            for (const std::string& name : library_.music()) {
                ImGui::PushID(name.c_str());
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                const bool on = music_on_ && now_ == name;
                if (style::icon_button("##play", on ? Icon::Stop : Icon::Play, on,
                                       tr(on ? "panels.sounds.stop" : "panels.sounds.play"))) {
                    track_ = name;
                    if (on)
                        stop();
                    else if (!play_music(name))
                        host_.notify(tr("panels.sounds.nothing"), ToastKind::Error);
                }
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (ImGui::Selectable(name.c_str(), name == track_,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap |
                                          ImGuiSelectableFlags_AllowDoubleClick)) {
                    track_ = name;
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) (void)play_music(name);
                }
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                std::string of;
                for (const LevelSounds& l : levels_)
                    if (l.music == name && l.level != "DEFAULT") of += (of.empty() ? "" : ", ") + l.level;
                ImGui::TextColored(style::vec(style::kSecondary), "%s",
                                   style::shortened(of, ImGui::GetContentRegionAvail().x).c_str());
                if (ImGui::IsItemHovered() && !of.empty()) style::item_tip(of.c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
    if (side > 0.f) ImGui::SameLine();
    if (ImGui::BeginChild("##instruments", {}, ImGuiChildFlags_Borders)) {
        ImGui::PushTextWrapPos();
        style::note("%s", tr("panels.sounds.music.note"));
        ImGui::PopTextWrapPos();
        const std::string instruments = instruments_of(track_).first;
        if (const auto b = track_.empty() ? nullptr : bank(instruments)) {
            if (style::section((tr("panels.sounds.instruments", {instruments}) + "###instruments").c_str())) {
                std::vector<int> samples;
                for (const BankProgram& p : b->programs)
                    for (const BankTone& t : p.tones)
                        if (t.sample != 0 && std::find(samples.begin(), samples.end(), t.sample) == samples.end())
                            samples.push_back(t.sample);
                std::sort(samples.begin(), samples.end());
                for (const int n : samples) {
                    char name[16];
                    std::snprintf(name, sizeof name, "%03d.wav", n);
                    draw_sample("convert/" + b->directory + name);
                }
            }
        }
    }
    ImGui::EndChild();
}

void SoundBrowser::draw_speech() {
    (void)player();
    const style::Segment which[] = {{.label = tr("panels.sounds.dialog"), .tip = tr("panels.sounds.dialog.tip")},
                                    {.label = tr("panels.sounds.canned"), .tip = tr("panels.sounds.canned.tip")}};
    if (const int now = style::segmented("##which", which, speech_); now >= 0) speech_ = now, line_ = -1;
    const auto& lines = lines_[speech_].lines;
    const float side = ImGui::GetContentRegionAvail().x > style::px(560) ? style::px(290) : 0.f;
    if (ImGui::BeginChild("##lines", {side > 0.f ? -side - ImGui::GetStyle().ItemSpacing.x : 0.f,
                                      side > 0.f ? 0.f : ImGui::GetContentRegionAvail().y * 0.55f})) {
        if (ImGui::BeginTable("##speech", 4,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter |
                                  ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("##play");
            ImGui::TableSetupColumn("#");
            ImGui::TableSetupColumn(tr("panels.file"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(tr("panels.sounds.length"));
            ImGui::TableHeadersRow();
            ImGuiListClipper clip;
            clip.Begin(static_cast<int>(lines.size()));
            while (clip.Step()) {
                for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
                    const SpeechLine& l = lines[static_cast<std::size_t>(i)];
                    ImGui::PushID(i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    if (style::icon_button("##play", Icon::Play, false, tr("panels.sounds.play")))
                        line_ = i, (void)play_speech(i);
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    if (ImGui::Selectable(std::to_string(i).c_str(), i == line_,
                                          ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap |
                                              ImGuiSelectableFlags_AllowDoubleClick)) {
                        line_ = i;
                        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) (void)play_speech(i);
                    }
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(l.file.c_str());
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(length_of(l.sectors / 150.0).c_str());
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
    if (side > 0.f) ImGui::SameLine();
    if (ImGui::BeginChild("##line", {}, ImGuiChildFlags_Borders)) {
        if (line_ >= 0 && static_cast<std::size_t>(line_) < lines.size()) {
            if (style::button(tr_id("panels.sounds.play", "play_it").c_str(),
                              {.weight = style::Weight::Primary, .icon = Icon::Play}))
                (void)play_speech(line_);
            draw_sample("convert/speech/" + std::string(lines[static_cast<std::size_t>(line_)].file));
        } else {
            ImGui::PushTextWrapPos();
            style::note("%s", tr("panels.sounds.choose"));
            ImGui::PopTextWrapPos();
        }
    }
    ImGui::EndChild();
}

void SoundBrowser::draw() {
    ImGui::PushID("sound_browser");
    draw_controls();
    ImGui::Spacing();
    switch (list_) {
        case List::Sounds:
            draw_sounds();
            break;
        case List::Music:
            draw_music();
            break;
        case List::Speech:
            draw_speech();
            break;
    }
    ImGui::PopID();
}

sh::Result<std::string> SoundBrowser::command(std::span<const std::string> words) {
    using R = sh::Result<std::string>;
    const std::string what = words.empty() ? "" : words[0], a = words.size() > 1 ? words[1] : "",
                      b = words.size() > 2 ? words[2] : "";
    const auto number = [](const std::string& w) {
        int value = -1;
        (void)std::from_chars(w.data(), w.data() + w.size(), value);
        return value;
    };
    const auto told = [&](bool good) { return good ? R::ok(now_) : R::fail("nothing to hear"); };
    if (what == "show") return show(a, number(b)) ? R::ok("") : R::fail("no such sound");
    if (what == "list")
        return list_ = a == "music" ? List::Music : a == "speech" ? List::Speech : List::Sounds, R::ok("");
    if (what == "play") return show(a, number(b)), told(play_sound(a, number(b)));
    if (what == "music") return list_ = List::Music, track_ = upper(a), told(play_music(a));
    if (what == "speech") {
        list_ = List::Speech;
        speech_ = b == "canned" ? 1 : 0;
        return line_ = number(a), told(play_speech(line_));
    }
    if (what == "stop") return stop(), R::ok("");
    if (what == "replace") {
        const auto done = replace(a, b);
        return done ? R::ok(a) : R::fail(done.error());
    }
    if (what == "state") {
        char text[96];
        std::snprintf(text, sizeof text, "%s peak %.3f", playing() ? now_.c_str() : "silent",
                      static_cast<double>(host_.audio().peak()));
        return R::ok(text);
    }
    return R::fail(
        "show BANK N, list sounds|music|speech, play BANK N, music NAME, speech N [canned], stop, replace PATH FILE, "
        "state");
}

}  // namespace blasto::editor
