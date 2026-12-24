#include "editor/ui/panel_windows.h"

#include "editor/editor.h"
#include "editor/ui/workspace.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace blasto::editor {

PanelWindows::PanelWindows(Editor& editor) : e_(editor), panels_(std::make_unique<Panels>(*this)) {}

void PanelWindows::between_pictures() {
    if (std::exchange(scripts_changed_, false)) e_.read_knowledge_again();
    if (std::exchange(read_again_, false)) panels_->refresh();
    if (std::exchange(play_, false)) e_.play(true);
}

const sh::vfs::Vfs& PanelWindows::files() const { return e_.host.files(); }
DataSource PanelWindows::data() const { return e_.host.data(); }
sh::frame::Renderer& PanelWindows::renderer() { return e_.host.renderer(); }
view::TextureStore& PanelWindows::textures() { return e_.host.textures(); }
sh::audio::Mixer& PanelWindows::audio() { return e_.host.audio(); }

std::optional<EditedMod> PanelWindows::mod() const {
    if (e_.mod().id.empty()) return std::nullopt;
    return EditedMod{e_.mod().id, e_.mod().name, e_.mod().root};
}

void PanelWindows::files_written(std::span<const std::string> paths) {
    e_.files_written();
    scripts_changed_ |= std::ranges::any_of(paths, [](const std::string& path) { return path.ends_with(".lua"); });
}

void PanelWindows::notify(const std::string& text, ToastKind kind) { e_.toast(text, kind); }
std::string PanelWindows::level() const { return e_.level() != nullptr ? e_.level()->doc->name() : std::string(); }
void PanelWindows::choose_mod() { e_.workspace_->ask_for_mod(); }
std::filesystem::path PanelWindows::export_dir() const { return e_.host.user_dir() / "exports"; }

bool PanelWindows::choose_file(std::string_view extension, std::function<void(std::filesystem::path)> answer) {
    return e_.host.choose_file(std::string(extension), std::move(answer));
}

void PanelWindows::show_panel(PanelKind panel) { e_.workspace_->show_window(Workspace::window_of(panel)); }

bool PanelWindows::can(Door) const { return e_.level() != nullptr; }

void PanelWindows::go(Door door, const std::string& argument) {
    if (e_.level() == nullptr) return;
    switch (door) {
        case Door::UseTexture:
            return use_texture(argument);
        case Door::PlaceModel:
            return place_model(argument);
        case Door::GoToPlacement: {
            const std::size_t colon = argument.find(':');
            int index = -1;
            if (colon != std::string::npos)
                std::from_chars(argument.data() + colon + 1, argument.data() + argument.size(), index);
            return go_to_placement(argument.substr(0, colon), index);
        }
    }
}

// On the chosen faces, and in the hand of the Paint tool for more of them.
void PanelWindows::use_texture(const std::string& path) {
    if (!path.starts_with("LEVEL1/BLF/")) return e_.toast(tr("editor.texture.not_of_a_level"), ToastKind::Error);
    // The file has other letters in its name where the level's name has some no file can have.
    const auto& all = e_.workspace_->all_pictures();
    const auto known = std::ranges::find(all, path, &Workspace::Picture::path);
    e_.texture = known != all.end() ? known->name : path.substr(path.rfind('/') + 1);
    if (!e_.level()->chosen.no_geometry()) {
        (void)e_.run_action("paint_chosen");
        return;
    }
    e_.set_mode(Mode::Faces);
    e_.tool = Tool::Paint;
    e_.toast(tr("editor.texture.in_hand", {e_.texture}));
}

void PanelWindows::place_model(const std::string& name) {
    e_.set_mode(Mode::Things);
    e_.to_place = name;
    e_.place_script.clear();
    e_.place_what = Kind::Placement;
    e_.tool = Tool::Place;
    e_.toast(tr("editor.place.in_hand", {name}));
}

void PanelWindows::go_to_placement(const std::string& level, int index) {
    if (const auto opened = e_.open(level); !opened) return e_.toast(opened.error(), ToastKind::Error);
    const OpenLevel& l = *e_.level();
    // The number is that of the file; steps since it was read or saved may have changed the list.
    if (index < 0 || static_cast<std::size_t>(index) >= l.placements_in_file.size() ||
        !l.doc->placements().has(l.placements_in_file[static_cast<std::size_t>(index)]))
        return e_.toast(tr("editor.placement.gone", {level, std::to_string(index)}), ToastKind::Error);
    e_.set_mode(Mode::Things);
    e_.choose(Ref{Kind::Placement, l.placements_in_file[static_cast<std::size_t>(index)]});
    e_.focus();
}

}  // namespace blasto::editor
