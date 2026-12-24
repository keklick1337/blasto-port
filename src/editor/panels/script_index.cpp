#include "editor/panels/script_index.h"

#include "editor/panels/lua_language.h"
#include "engine/script/script_state.h"
#include "engine/vfs/vfs.h"
#include "game/level/level_table.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <set>

namespace blasto::editor {

namespace {

constexpr std::int32_t kCommonFrom = 0x100000;  // addresses from here on are of the item COMMON

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string field(lua_State* L, int table, const char* key) {
    lua_getfield(L, table, key);
    const char* text = lua_tostring(L, -1);
    std::string out = text != nullptr ? text : "";
    lua_pop(L, 1);
    return out;
}

template <typename Fn>
void each_line(std::string_view text, Fn&& fn) {
    int number = 1;
    for (std::size_t begin = 0; begin <= text.size(); ++number) {
        const std::size_t end = std::min(text.find('\n', begin), text.size());
        fn(number, text.substr(begin, end - begin));
        begin = end + 1;
    }
}

std::string trimmed(std::string_view line) {
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.remove_suffix(1);
    return std::string(line);
}

}  // namespace

ScriptIndex::ScriptIndex(const sh::vfs::Vfs& files, GeometryCache& geometry, const LevelTable& levels)
    : files_(files), geometry_(geometry), levels_(levels) {
    read_by_hand("scripts/mods");
    read_by_hand("scripts/core");
    for (std::string directory : files_.list("scripts")) {
        if (directory.ends_with('/')) directory.pop_back();
        read_module("scripts/" + directory + "/");  // nothing where no module.lua is
    }
    // A second name of a script has no file of its own.
    for (ScriptInfo& s : scripts_)
        if (s.path.ends_with('/'))
            if (const ScriptInfo* other = at_address(s.start + (s.item == "COMMON" ? kCommonFrom : 0), s))
                s.path = other->path;
    for (const ScriptInfo& s : scripts_)
        if (!texts_.contains(s.path)) texts_.emplace(s.path, files_.read_text(s.path).value_or(std::string()));
}

void ScriptIndex::read_by_hand(const std::string& directory) {
    for (const std::string& file : files_.list(directory)) {
        if (!file.ends_with(".lua")) continue;
        const std::string path = directory + "/" + file;
        const auto text = files_.read_text(path);
        if (!text) continue;
        texts_[path] = *text;
        const lua::Checked checked = lua::check(*text, path);
        for (const lua::Declared& d : checked.scripts) scripts_.push_back({d.name, d.kind, "", "", path});
        // A file with a mistake still has to be found, to be repaired.
        if (checked.scripts.empty()) scripts_.push_back({file.substr(0, file.size() - 4), "", "", "", path});
    }
}

void ScriptIndex::read_module(const std::string& directory) {
    const auto text = files_.read_text(directory + "module.lua");
    if (!text) return;
    sh::script::Options options;
    options.name = "modules";
    options.log = [](int, const std::string&) {};
    sh::script::State state(std::move(options));
    if (!state.valid()) return;
    struct Target {
        std::vector<ScriptInfo>& scripts;
        const std::string& directory;
    } target{scripts_, directory};
    const luaL_Reg kFunctions[] = {
        {"module",
         [](lua_State* L) {
             auto& out = *static_cast<Target*>(lua_touserdata(L, lua_upvalueindex(1)));
             luaL_checktype(L, 1, LUA_TTABLE);
             lua_settop(L, 1);
             const std::string module = field(L, 1, "name");
             lua_getfield(L, 1, "items");
             if (!lua_istable(L, 2)) return 0;
             for (lua_Integer i = 1; lua_geti(L, 2, i) == LUA_TTABLE; ++i, lua_settop(L, 2)) {
                 const std::string item = field(L, 3, "name");
                 lua_getfield(L, 3, "scripts");
                 if (!lua_istable(L, 4)) continue;
                 for (lua_Integer n = 1; lua_geti(L, 4, n) == LUA_TTABLE; ++n, lua_settop(L, 4)) {
                     for (int k = 1; k <= 5; ++k) lua_geti(L, 5, k);
                     const auto text = [&](int at) {
                         const char* t = lua_tostring(L, at);
                         return std::string(t != nullptr ? t : "");
                     };
                     out.scripts.push_back({text(6), text(7), module, item, out.directory + text(10),
                                            static_cast<std::int32_t>(lua_tointeger(L, 8)),
                                            static_cast<std::int32_t>(lua_tointeger(L, 9))});
                 }
             }
             return 0;
         }},
        {nullptr, nullptr}};
    state.add_functions("", kFunctions, &target);
    (void)state.run(*text, directory + "module.lua");
}

const ScriptInfo* ScriptIndex::by_path(std::string_view path) const {
    const std::string low = lower(path);
    for (const ScriptInfo& s : scripts_)
        if (lower(s.path) == low && s.size > 0) return &s;
    for (const ScriptInfo& s : scripts_)
        if (lower(s.path) == low) return &s;
    return nullptr;
}

const ScriptInfo* ScriptIndex::find(std::string_view name, const ScriptInfo* from) const {
    const ScriptInfo *any = nullptr, *common = nullptr;
    for (const ScriptInfo& s : scripts_) {
        if (s.name != name) continue;
        if (s.module.empty()) return &s;  // written by hand: before all others
        if (from != nullptr && s.module == from->module) {
            if (s.item == from->item) return &s;
            if (s.item == "COMMON" && common == nullptr) common = &s;
        }
        if (any == nullptr) any = &s;
    }
    return common != nullptr ? common : any;
}

const ScriptInfo* ScriptIndex::at_address(std::int32_t address, const ScriptInfo& from) const {
    const bool common = address >= kCommonFrom;
    const std::string_view item = common ? std::string_view("COMMON") : std::string_view(from.item);
    const std::int32_t at = common ? address - kCommonFrom : address;
    for (const ScriptInfo& s : scripts_)
        if (s.module == from.module && s.item == item && at >= s.start && at < s.start + s.size) return &s;
    return nullptr;
}

const std::string& ScriptIndex::text(const std::string& path) const {
    static const std::string kNone;
    const auto it = texts_.find(path);
    return it == texts_.end() ? kNone : it->second;
}

std::vector<ScriptHit> ScriptIndex::search(std::string_view text, std::size_t limit) const {
    std::vector<ScriptHit> hits;
    if (text.empty()) return hits;
    const std::string wanted = lower(text);
    for (const auto& [path, code] : texts_) {
        each_line(code, [&](int number, std::string_view line) {
            if (hits.size() >= limit || line.size() < wanted.size()) return;
            const auto at = std::search(line.begin(), line.end(), wanted.begin(), wanted.end(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == static_cast<unsigned char>(b);
            });
            if (at != line.end()) hits.push_back({path, number, static_cast<int>(at - line.begin()), trimmed(line)});
        });
    }
    return hits;
}

void ScriptIndex::find_references() {
    references_.emplace();
    std::set<std::string_view> read;
    for (std::size_t i = 0; i < scripts_.size(); ++i) {
        const ScriptInfo& script = scripts_[i];
        if (!read.insert(script.path).second) continue;
        lua::LexState state;
        each_line(text(script.path), [&](int number, std::string_view line) {
            for (const lua::Span& s : lua::tokenize_line(line, state)) {
                if (s.kind != lua::Token::String && s.kind != lua::Token::Number) continue;
                const lua::CallAt call = lua::call_at(line, s.begin);
                if (!call.inside || call.name == nullptr || call.name->name == "script") continue;
                const auto n = static_cast<std::size_t>(call.argument);
                if (n >= call.name->parameters.size() || call.name->parameters[n].kind != "label") continue;
                std::string_view word =
                    line.substr(static_cast<std::size_t>(s.begin), static_cast<std::size_t>(s.end - s.begin));
                Reference r{.from = i, .line = number};
                if (s.kind == lua::Token::String)
                    r.name = word.size() > 2 ? word.substr(1, word.size() - 2) : "";
                else if (std::from_chars(word.data(), word.data() + word.size(), r.address).ec != std::errc())
                    continue;
                references_->push_back(std::move(r));
            }
        });
    }
}

const fmt::LevelPlacement* ScriptIndex::placement(int id) {
    return levels_.name(id).empty() ? nullptr : geometry_.placement(id).get();
}

std::vector<ScriptUse> ScriptIndex::uses(const ScriptInfo& script, bool objects) {
    if (!references_) find_references();
    std::vector<ScriptUse> found;
    const auto is_it = [&](const ScriptInfo* other) {
        return other != nullptr && other->path == script.path && other->name == script.name;
    };
    for (const Reference& r : *references_) {
        const ScriptInfo& from = scripts_[r.from];
        const bool same =
            r.address >= 0 ? is_it(at_address(r.address, from)) : r.name == script.name && is_it(find(r.name, &from));
        // Its own jumps to itself say nothing.
        if (!same || from.path == script.path) continue;
        std::string line;
        each_line(text(from.path), [&](int number, std::string_view l) {
            if (number == r.line) line = trimmed(l);
        });
        found.push_back({.by = ScriptUse::By::Script, .path = from.path, .line = r.line, .text = std::move(line)});
    }
    const bool first_of_its_name = is_it(find(script.name));
    for (const open::LevelEntry& entry : levels_.levels()) {
        const int id = entry.number;
        const std::string& level = entry.name;
        if (const auto* p = placement(id))
            for (std::size_t i = 0; i < p->placements.size(); ++i)
                if (first_of_its_name && p->placements[i].script == script.name)
                    found.push_back({.by = ScriptUse::By::Placement,
                                     .text = p->placements[i].object,
                                     .level = level,
                                     .index = static_cast<int>(i)});
        if (!objects || level.empty() || !first_of_its_name) continue;
        if (const auto geometry = geometry_.level(id))
            for (std::size_t i = 0; i < geometry->file.objects.size(); ++i)
                if (geometry->file.objects[i].script == script.name)
                    found.push_back({.by = ScriptUse::By::Object,
                                     .text = geometry->file.objects[i].name,
                                     .level = level,
                                     .index = static_cast<int>(i)});
    }
    return found;
}

std::vector<const ScriptInfo*> ScriptIndex::of_level(std::string_view level) {
    std::vector<const ScriptInfo*> found;
    const int id = levels_.number(level);
    if (id < 0) return found;
    // The script of the level itself, then those of what stands in it.
    for (const ScriptInfo& s : scripts_)
        if (s.kind == "LEVEL" && level.ends_with(s.name) && level.size() - s.name.size() <= 2) found.push_back(&s);
    if (const auto* p = placement(id)) {
        for (const fmt::Placement& one : p->placements) {
            const ScriptInfo* s = find(one.script);
            if (s != nullptr && std::find(found.begin(), found.end(), s) == found.end()) found.push_back(s);
        }
    }
    return found;
}

}  // namespace blasto::editor
