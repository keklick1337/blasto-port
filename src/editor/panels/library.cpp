#include "editor/panels/library.h"

#include "engine/vfs/vfs.h"
#include "formats/common/json.h"
#include "game/actors/anim.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <set>

namespace blasto::editor {

namespace {

std::string upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

}  // namespace

Library::Library(const sh::vfs::Vfs& files, DataSource data) : files_(files), data_(std::move(data)) {}

Library::Library(const sh::vfs::Vfs& files) : files_(files) {
    data_.read = [&files](const std::string& path) {
        auto text = files.read_text(path);
        return text ? text : files.read_text("convert/" + path);
    };
    data_.list = [&files](const std::string& directory) {
        std::set<std::string> names;
        for (const std::string& root : {directory, "convert/" + directory})
            for (std::string& name : files.list(root)) names.insert(std::move(name));
        return std::vector<std::string>(names.begin(), names.end());
    };
}

void Library::refresh() {
    scripts_.reset();
    geometry_.reset();
    level_table_.reset();
    model_files_.reset();
    pictures_.reset();
    models_.reset();
    levels_.reset();
    banks_.reset();
    music_.reset();
    content_.reset();
    ++revision_;
}

GeometryCache& Library::geometry() {
    if (!geometry_) geometry_ = std::make_unique<GeometryCache>(data_, level_table());
    return *geometry_;
}

const LevelTable& Library::level_table() {
    if (!level_table_) level_table_ = std::make_unique<LevelTable>(data_);
    return *level_table_;
}

ModelFiles& Library::model_files() {
    if (!model_files_) model_files_ = std::make_unique<ModelFiles>(data_);
    return *model_files_;
}

ScriptIndex& Library::scripts() {
    if (!scripts_) scripts_ = std::make_unique<ScriptIndex>(files_, geometry(), level_table());
    return *scripts_;
}

const std::vector<PictureInfo>& Library::pictures() {
    if (pictures_) return *pictures_;
    pictures_.emplace();
    const auto text = files_.read_text("convert/textures/index.json");
    if (!text) return *pictures_;
    const auto parsed = sh::json::parse(*text);
    if (!parsed) return *pictures_;
    for (const sh::json::Value& item : parsed.value().array()) {
        const auto word = [&](const char* key) {
            const auto* v = item.find(key);
            return v != nullptr && v->is_string() ? v->string() : std::string();
        };
        const auto number = [&](const char* key) {
            const auto* v = item.find(key);
            return v != nullptr && v->is_integer() ? static_cast<int>(v->integer()) : 0;
        };
        const auto flag = [&](const char* key) {
            const auto* v = item.find(key);
            return v != nullptr && v->is_bool() && v->boolean();
        };
        PictureInfo p;
        p.path = word("path");
        if (p.path.empty()) continue;
        p.source = word("source");
        p.name = word("name");
        p.width = number("width");
        p.height = number("height");
        p.bits = number("bits");
        p.palettes = number("palettes");
        p.holes = flag("holes");
        p.translucent = flag("translucent");
        p.solid = flag("solid");
        // "LEVEL1/BLF/SPORT1/rock": the kind, then for levels and models whose it is.
        const std::size_t kind = p.path.find('/') + 1, after = p.path.find('/', kind);
        if (after != std::string::npos) p.kind = p.path.substr(kind, after - kind);
        const bool owned = p.kind == "BLF" || p.kind == "BOF" || p.kind == "BLO" || p.kind == "PRELOAD";
        if (const std::size_t end = after == std::string::npos ? after : p.path.find('/', after + 1);
            owned && end != std::string::npos)
            p.owner = p.path.substr(after + 1, end - after - 1);
        pictures_->push_back(std::move(p));
    }
    std::stable_sort(pictures_->begin(), pictures_->end(),
                     [](const auto& a, const auto& b) { return a.path < b.path; });
    return *pictures_;
}

const PictureInfo* Library::picture(std::string_view path) {
    const std::string wanted = upper(path);
    for (const PictureInfo& p : pictures())
        if (p.path.size() == path.size() && upper(p.path) == wanted) return &p;
    return nullptr;
}

std::vector<std::string> Library::names_in(const std::string& directory, std::string_view extension) const {
    std::vector<std::string> names;
    for (const std::string& file : files_.list(directory))
        if (file.size() > extension.size() && upper(file).ends_with(extension))
            names.push_back(upper(file.substr(0, file.size() - extension.size())));
    return names;
}

const std::vector<ModelInfo>& Library::models() {
    if (models_) return *models_;
    std::set<std::string> bodies, objects;
    for (const char* directory : {"convert/raw/LEVEL1/BOF", "convert/raw/LEVEL1/PRELOAD"})
        for (std::string& name : names_in(directory, ".BOF")) bodies.insert(std::move(name));
    for (const char* directory : {"convert/raw/LEVEL1/BLO", "convert/raw/LEVEL1/PRELOAD"})
        for (std::string& name : names_in(directory, ".BLO")) objects.insert(std::move(name));
    // Of a mod: a model that is not on the disc.
    for (const std::string& name : names_in("convert/models", ".GLB")) {
        if (bodies.contains(name) || objects.contains(name)) continue;
        (model_files().skin(model_key(name)) != nullptr ? bodies : objects).insert(name);
    }
    models_.emplace();
    // A few old files on the disc have a version the game refuses.
    for (const std::string& name : bodies)
        if (model_files().skin(model_key(name)) != nullptr) models_->push_back({.name = name, .bones = true});
    for (const std::string& name : objects) models_->push_back({.name = name});
    if (const auto text = read("scripts/chardef/common/chardef.lua")) {
        for (CharacterClips& c : editor::read_clips(*text)) {
            for (ModelInfo& m : *models_) {
                if (!m.bones || m.name != upper(c.character)) continue;
                m.clips = std::move(c.clips);
                m.speed = c.speed;
                break;
            }
        }
    }
    return *models_;
}

const ModelInfo* Library::model(std::string_view name) {
    const std::string wanted = upper(name);
    for (const ModelInfo& m : models())
        if (m.name == wanted) return &m;
    return nullptr;
}

std::vector<ModelInfo> Library::objects_of(std::string_view level) {
    std::vector<ModelInfo> found;
    if (const auto geometry = this->geometry().level(level_table().number(level)))
        for (const fmt::LevelObject& o : geometry->file.objects)
            found.push_back({.name = std::string(level) + "/" + o.name, .level = std::string(level)});
    return found;
}

const std::vector<std::string>& Library::levels() {
    if (levels_) return *levels_;
    levels_.emplace();
    for (const open::LevelEntry& level : level_table().levels()) {
        const std::string& name = level.name;
        if (files_.exists("convert/raw/LEVEL1/BLF/" + name + ".BLF") ||
            files_.exists("convert/levels/" + name + ".glb"))
            levels_->push_back(name);
    }
    return *levels_;
}

const std::vector<std::string>& Library::sound_banks() {
    if (!banks_) banks_ = names_in("convert/sounds", ".JSON");
    return *banks_;
}

const std::vector<std::string>& Library::music() {
    if (!music_) music_ = names_in("convert/music", ".JSON");
    return *music_;
}

const lua::Content& Library::content() {
    if (content_) return *content_;
    content_.emplace();
    std::set<std::string> names;
    for (const ScriptInfo& s : scripts().all()) names.insert(s.name);
    content_->scripts.assign(names.begin(), names.end());
    content_->levels = levels();
    for (std::string bank : sound_banks()) {
        for (char& c : bank)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));  // as scripts write them
        content_->banks.push_back(std::move(bank));
    }
    for (const ModelInfo& m : models()) content_->models.push_back(m.name);
    return *content_;
}

std::vector<Clip> clips_in(const ModelInfo& model, const fmt::SkinModel& file) {
    std::vector<Clip> out;
    for (Clip c : model.clips) {
        if (c.first >= file.frame_count)
            for (const FrameSpan& area : anim_set_areas())
                if (c.first >= area.first && c.first < area.first + area.count)
                    c.first -= area.first, c.last -= area.first;
        if (c.first < 0 || c.first >= file.frame_count) continue;
        c.last = std::clamp(c.last, c.first, file.frame_count - 1);
        const auto same = [&](const Clip& o) { return o.number == c.number && o.first == c.first && o.last == c.last; };
        if (std::none_of(out.begin(), out.end(), same)) out.push_back(c);
    }
    return out;
}

std::vector<CharacterClips> read_clips(std::string_view text) {
    std::vector<CharacterClips> out;
    for (std::size_t begin = 0; begin < text.size();) {
        const std::size_t end = std::min(text.find('\n', begin), text.size());
        const std::string_view line = text.substr(begin, end - begin);
        begin = end + 1;
        const auto numbers = [&](std::string_view command, auto&... values) {
            const std::size_t at = line.find(command);
            if (at == std::string_view::npos) return false;
            const char* p = line.data() + at + command.size();
            const char* const last = line.data() + line.size();
            const auto one = [&](int& value) {
                while (p < last && (*p == ' ' || *p == ',')) ++p;
                const auto [next, error] = std::from_chars(p, last, value);
                p = next;
                return error == std::errc();
            };
            return (one(values) && ...);
        };
        constexpr std::string_view kBegin = "begin_character(\"";
        if (const std::size_t at = line.find(kBegin); at != std::string_view::npos) {
            const std::size_t from = at + kBegin.size(), to = std::min(line.find('"', from), line.size());
            out.push_back({.character = std::string(line.substr(from, to - from))});
        }
        if (out.empty()) continue;
        Clip clip;
        int speed = 0;
        if (numbers("add_character_animation(", clip.number, clip.first, clip.last))
            out.back().clips.push_back(clip);
        else if (numbers("set_character_anim_speed(", speed))
            out.back().speed = speed;
    }
    return out;
}

}  // namespace blasto::editor
