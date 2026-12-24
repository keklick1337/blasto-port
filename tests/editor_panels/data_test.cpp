// With what an import made of the player's disc: every script, picture, model and sound is found by the panels' lists.
#include "editor/panels/library.h"
#include "engine/vfs/vfs.h"
#include "formats/png/sh_png.h"
#include "framework/disc_data.h"
#include "framework/sh_test.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <set>

using namespace blasto;
using namespace blasto::editor;

namespace {

sh::vfs::Vfs& files() {
    static sh::vfs::Vfs vfs;
    static bool made = false;
    if (!made) {
        const auto root = test::imported_data(BLASTO_WORK_DIR);
        if (root.empty()) SH_SKIP("BLASTO_DATA is not set");
        // The import is a folder `convert`, or stands in for one.
        vfs.add_layer(sh::vfs::make_lookup_layer(
                          "data",
                          [root](std::string_view path) -> std::optional<std::filesystem::path> {
                              if (!path.starts_with("convert/") && !path.starts_with("scripts/")) return std::nullopt;
                              const auto file = test::data_file(root, path);
                              std::error_code ec;
                              return std::filesystem::is_regular_file(file, ec) ? std::optional(file) : std::nullopt;
                          },
                          [root](std::string_view dir) {
                              std::vector<std::string> names;
                              if (!dir.starts_with("convert/") && !dir.starts_with("scripts")) return names;
                              const auto place = dir.starts_with("scripts") ? std::filesystem::path(BL_GAMEDATA) / dir
                                                                            : test::data_file(root, dir);
                              std::error_code ec;
                              for (const auto& e : std::filesystem::directory_iterator(place, ec))
                                  names.push_back(e.path().filename().string() + (e.is_directory() ? "/" : ""));
                              return names;
                          }),
                      0);
        made = true;
    }
    return vfs;
}

class Watch {
public:
    explicit Watch(const char* what) : what_(what) {}
    ~Watch() {
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began_).count();
        std::printf("     %s: %.0f ms\n", what_, ms);
    }

private:
    const char* what_;
    std::chrono::steady_clock::time_point began_ = std::chrono::steady_clock::now();
};

}  // namespace

SH_TEST(every_script_opens_and_is_understood) {
    Library library(files());
    std::set<std::string> paths, unknown;
    {
        const Watch watch("the index");
        SH_CHECK(library.scripts().all().size() > 480);
    }
    {
        const Watch watch("all checked");
        for (const ScriptInfo& s : library.scripts().all()) {
            const std::string& text = library.scripts().text(s.path);
            SH_CHECK(!text.empty());
            if (!paths.insert(s.path).second) continue;
            const lua::Checked checked = lua::check(text, s.path);
            if (!checked.ok())
                std::printf("     %s:%d: %s\n", s.path.c_str(), checked.problems[0].line,
                            checked.problems[0].text.c_str());
            SH_CHECK(checked.ok());
            SH_CHECK(std::any_of(checked.scripts.begin(), checked.scripts.end(),
                                 [&](const auto& d) { return d.name == s.name || s.size == 0; }));
            for (const auto& p : checked.problems)
                if (!p.error) unknown.insert(p.text);
        }
    }
    for (const std::string& word : unknown) std::printf("     not known: %s\n", word.c_str());
    SH_CHECK(unknown.empty());
}

SH_TEST(what_starts_a_script_is_found) {
    Library library(files());
    ScriptIndex& scripts = library.scripts();
    const ScriptInfo* script = scripts.find("ENDPLAT");
    SH_CHECK(script != nullptr);
    if (script == nullptr) return;
    int used = 0, placed = 0, objects = 0, alone = 0;
    {
        const Watch watch("uses of one, with the objects of all levels");
        for (const ScriptUse& u : scripts.uses(*script, true)) objects += u.by == ScriptUse::By::Object;
    }
    {
        const Watch watch("uses of all");
        for (const ScriptInfo& s : scripts.all()) {
            const auto uses = scripts.uses(s);
            for (const ScriptUse& u : uses) {
                (u.by == ScriptUse::By::Script ? used : placed)++;
                if (u.by == ScriptUse::By::Script) SH_CHECK(!u.text.empty() && u.line > 0 && u.path != s.path);
            }
            alone += uses.empty();
        }
    }
    std::printf("     %d commands, %d placements; ENDPLAT on %d objects; %d of %zu started by neither\n", used, placed,
                objects, alone, scripts.all().size());
    SH_CHECK(used > 300 && placed > 300);
    SH_CHECK(!scripts.search("set_anim(").empty() && scripts.search("no such text anywhere").empty());
    int levels = 0;
    for (const std::string& level : library.levels()) levels += !scripts.of_level(level).empty();
    SH_CHECK(library.levels().size() > 30 && levels > 15);
}

SH_TEST(every_model_and_picture_is_listed) {
    Library library(files());
    int bodies = 0, objects = 0, with_clips = 0, clips = 0;
    for (const ModelInfo& m : library.models()) {
        (m.bones ? bodies : objects)++;
        with_clips += !m.clips.empty();
        if (!m.bones) {
            SH_CHECK(library.model_files().rigid(model_key(m.name)) != nullptr);
            continue;
        }
        const fmt::SkinModel* skin = library.model_files().skin(model_key(m.name));
        if (skin == nullptr) {
            std::printf("     no model: %s\n", m.name.c_str());
            continue;
        }
        const auto shown = clips_in(m, *skin);
        clips += static_cast<int>(shown.size());
        for (const Clip& c : shown) SH_CHECK(c.first >= 0 && c.last >= c.first && c.last < skin->frame_count);
        if (shown.size() < m.clips.size())
            std::printf("     %s: %zu of %zu clips differ and are in its file\n", m.name.c_str(), shown.size(),
                        m.clips.size());
    }
    std::printf("     %d bodies, %d objects, %d with %d clips, %zu pictures\n", bodies, objects, with_clips, clips,
                library.pictures().size());
    SH_CHECK(bodies > 80 && objects > 60 && with_clips > 30);
    SH_CHECK(library.pictures().size() > 1700);
    for (const PictureInfo& p : library.pictures())
        SH_CHECK(files().exists("convert/textures/" + p.path + ".png") && !p.kind.empty());
    std::set<std::string> kinds;
    for (const PictureInfo& p : library.pictures()) kinds.insert(p.kind);
    for (const std::string& k : kinds) std::printf("     %s", k.c_str());
    std::printf("\n");
    SH_CHECK(library.sound_banks().size() > 10 && library.music().size() == 15);
    SH_CHECK(library.objects_of("SPORT1").size() > 5);
}

SH_TEST(every_picture_is_read) {
    Library library(files());
    const Watch watch("all pictures");
    int read = 0;
    for (const PictureInfo& p : library.pictures()) {
        const auto text = library.read("textures/" + p.path + ".png");
        SH_CHECK(text.has_value());
        if (!text) continue;
        const auto image = sh::png::decode_rgba8({reinterpret_cast<const std::uint8_t*>(text->data()), text->size()});
        SH_CHECK(image && static_cast<int>(image.value().width) == p.width &&
                 static_cast<int>(image.value().height) == p.height);
        ++read;
    }
    SH_CHECK(read == static_cast<int>(library.pictures().size()));
}
