#include "editor/panels/panels.h"

namespace blasto::editor {

namespace {
constexpr int kCount = static_cast<int>(PanelKind::Count);
constexpr const char* kNames[kCount] = {"lua", "scripts", "textures", "models", "sounds"};
constexpr const char* kTitles[kCount] = {"panels.lua.title", "panels.scripts.title", "panels.textures.title",
                                         "panels.models.title", "panels.sounds.title"};
constexpr Icon kIcons[kCount] = {Icon::Script, Icon::Folder, Icon::Texture, Icon::Model, Icon::Sound};
}  // namespace

Panels::Panels(PanelHost& host)
    : library(host.files(), host.data()),
      lua(host, library),
      scripts(host, library),
      textures(host, library),
      models(host, library),
      sounds(host, library) {
    scripts.on_open = [this, &host](const std::string& path, int line) {
        lua.open(path, line);
        host.show_panel(PanelKind::Lua);
    };
    lua.on_where_used = [this, &host](const std::string& path) {
        (void)scripts.show(path);
        host.show_panel(PanelKind::Scripts);
    };
    models.on_picture = [this, &host](const std::string& path) {
        (void)textures.show(path);
        host.show_panel(PanelKind::Textures);
    };
    textures.on_model = [this, &host](const std::string& name) {
        (void)models.show(name);
        host.show_panel(PanelKind::Models);
    };
    sounds.on_search = [this, &host](const std::string& text) {
        const std::string words[] = {"text", text};
        (void)scripts.command(words);
        host.show_panel(PanelKind::Scripts);
    };
}

void Panels::draw(PanelKind panel) {
    switch (panel) {
        case PanelKind::Lua:
            return lua.draw();
        case PanelKind::Scripts:
            return scripts.draw();
        case PanelKind::Textures:
            return textures.draw();
        case PanelKind::Models:
            return models.draw();
        case PanelKind::Sounds:
            return sounds.draw();
        case PanelKind::Count:
            break;
    }
}

void Panels::refresh() {
    models.forget();
    library.refresh();
    lua.refresh();
    scripts.refresh();
    textures.refresh();
    sounds.refresh();
}

sh::Result<std::string> Panels::command(PanelKind panel, std::span<const std::string> words) {
    switch (panel) {
        case PanelKind::Lua:
            return lua.command(words);
        case PanelKind::Scripts:
            return scripts.command(words);
        case PanelKind::Textures:
            return textures.command(words);
        case PanelKind::Models:
            return models.command(words);
        case PanelKind::Sounds:
            return sounds.command(words);
        case PanelKind::Count:
            break;
    }
    return sh::Result<std::string>::fail("no such panel");
}

const char* Panels::name(PanelKind panel) { return kNames[static_cast<int>(panel)]; }
const char* Panels::title(PanelKind panel) { return tr(kTitles[static_cast<int>(panel)]); }
Icon Panels::icon(PanelKind panel) { return kIcons[static_cast<int>(panel)]; }

std::optional<PanelKind> Panels::from_name(std::string_view name) {
    for (int i = 0; i < kCount; ++i)
        if (name == kNames[i]) return static_cast<PanelKind>(i);
    return std::nullopt;
}

}  // namespace blasto::editor
