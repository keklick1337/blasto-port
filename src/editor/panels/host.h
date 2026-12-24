// What the panels of the editor need from the program they are shown in, and nothing of the map editor.
//
// The panels: LuaEditor, ScriptBrowser, TextureBrowser, ModelViewer, SoundBrowser. Each has
//
//     void draw();                                    // its content; the caller makes the window around it
//     sh::Result<std::string> command(words);         // the same things by words: the console, tests, pictures
//
// and calls of its own to lead it somewhere: lua.open(path, line), textures.show(path), models.show(name). class Panels
// (panels.h) makes all five over one Library (library.h: what the disc and the mods have) and connects them: a script
// found in the browser opens in the editor, a model's picture in the texture browser. A panel loads what it shows when
// it is drawn first and keeps it until refresh().
//
// To show them in a program:
//
//     class MyHost final : public PanelHost { ... };            // src/editor/ui/panel_windows.cpp is a complete one
//     Panels panels(my_host);
//     every frame:  style::use(...);                            // before ImGui::NewFrame(), see style.h
//                   if (ImGui::Begin(...)) panels.draw(PanelKind::Lua);  ImGui::End();   // or panels.lua.draw()
//                   panels.update(seconds);                     // once: what goes on without being seen (sounds)
//     when the player's mods or a file changed:  panels.refresh();
//     before the program ends or the level is closed:  panels.unsaved() says whether a script was not saved.
//
// draw() must run between Renderer::begin_frame() and end_frame(): the model viewer draws its picture there. Everything
// runs on the main thread. PanelHost must outlive the panels, and the panels end before the renderer and the mixer.
//
// Files are read through the VFS (host.files()), so the player's mods show as in the game. The only place that is
// written is the folder of the mod being edited (host.mod()), always through save_to_mod() below: whole files, first
// beside their place and then renamed, never outside of that folder. Exports go to host.export_dir().
#pragma once

#include "editor/style/toasts.h"
#include "formats/common/status.h"
#include "game/world.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sh::audio {
class Mixer;
}
namespace sh::frame {
class Renderer;
}
namespace sh::vfs {
class Vfs;
}
namespace blasto::view {
class TextureStore;
}

namespace blasto::editor {

struct EditedMod {
    std::string id, name;
    std::filesystem::path root;  // the folder with mod.json; its paths are those below gamedata/
};

enum class PanelKind : int { Lua, Scripts, Textures, Models, Sounds, Count };

class PanelHost {
public:
    virtual ~PanelHost() = default;

    // --- needed ---
    virtual const sh::vfs::Vfs& files() const = 0;
    virtual DataSource data() const = 0;  // the same files as a world reads them
    virtual sh::frame::Renderer& renderer() = 0;
    virtual view::TextureStore& textures() = 0;
    virtual sh::audio::Mixer& audio() = 0;
    // The mod that takes what is written; none: the panels only show.
    virtual std::optional<EditedMod> mod() const = 0;
    // Files of the mod were written or removed (paths below gamedata/). The program makes them visible: the registry's
    // index, pictures and texts again. Scripts take effect with reload_level().
    virtual void files_written(std::span<const std::string> paths) = 0;
    // The level being played begins again with the files as they are now.
    virtual void reload_level() = 0;
    // A line for the user.
    virtual void notify(const std::string& text, ToastKind kind = ToastKind::Info) = 0;

    // --- with a default ---
    // Name of the level being played or edited ("SPORT1"), "" for none: its things come first in the lists.
    virtual std::string level() const { return {}; }
    // The user wants to write and there is no mod: let him choose or make one.
    virtual void choose_mod() {}
    // Where exports go; empty: export is not offered.
    virtual std::filesystem::path export_dir() const { return {}; }
    // Asks for a file of these kinds ("png"); the answer may come later, in `answer`. The default has no dialog: the
    // panels then offer a field for a path.
    virtual bool choose_file(std::string_view /*extension*/, std::function<void(std::filesystem::path)> /*answer*/) {
        return false;
    }

    // One panel leads to another (a script to the script editor): its window opens and comes to the front.
    virtual void show_panel(PanelKind /*panel*/) {}

    // --- doors to the map editor; a button for a door is shown only when `can` says so ---
    enum class Door {
        UseTexture,     // argument: path below convert/textures without .png, "LEVEL1/BLF/SPORT1/ROCK"
        PlaceModel,     // name of a model, "BLASTO"
        GoToPlacement,  // "SPORT1:12": level and index of the placement in its list
    };
    virtual bool can(Door /*door*/) const { return false; }
    virtual void go(Door /*door*/, const std::string& /*argument*/) {}
};

// Writes `bytes` as `path` (below gamedata/) of the mod being edited and tells the host. A script also switches the
// mod's "scripts" on in mod.json. The error is for the user.
sh::Result<void> save_to_mod(PanelHost& host, const std::string& path, std::span<const std::uint8_t> bytes);
sh::Result<void> save_to_mod(PanelHost& host, const std::string& path, std::string_view text);
// Removes the mod's copy, so that the file below it shows again.
sh::Result<void> remove_from_mod(PanelHost& host, const std::string& path);
// Whether the file the game reads is the copy of the mod being edited.
bool is_in_mod(const PanelHost& host, const std::string& path);

}  // namespace blasto::editor
