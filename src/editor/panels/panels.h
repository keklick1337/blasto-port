// All panels over one library, connected with each other. host.h says how a program shows them.
#pragma once

#include "editor/panels/host.h"
#include "editor/panels/library.h"
#include "editor/panels/lua_editor.h"
#include "editor/panels/model_viewer.h"
#include "editor/panels/script_browser.h"
#include "editor/panels/sound_browser.h"
#include "editor/panels/texture_browser.h"
#include "editor/style/style.h"

#include <optional>
#include <string>
#include <string_view>

namespace blasto::editor {

class Panels {
public:
    explicit Panels(PanelHost& host);

    Library library;
    LuaEditor lua;
    ScriptBrowser scripts;
    TextureBrowser textures;
    ModelViewer models;
    SoundBrowser sounds;

    void draw(PanelKind panel);
    void update(double seconds) { sounds.update(seconds); }
    // Files changed: everything is read again when it is shown next. Texts that are being edited stay.
    void refresh();
    bool unsaved() const { return lua.unsaved(); }
    // "show BLASTO" to one of them, see each command().
    sh::Result<std::string> command(PanelKind panel, std::span<const std::string> words);

    static const char* name(PanelKind panel);   // "lua": for the console and settings
    static const char* title(PanelKind panel);  // in the player's language
    static Icon icon(PanelKind panel);
    static std::optional<PanelKind> from_name(std::string_view name);
};

}  // namespace blasto::editor
