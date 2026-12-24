// The panels (scripts, textures, models, sounds) as windows of the level editor: what they ask of a program, and the
// doors from them into the level.
#pragma once

#include "editor/panels/panels.h"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace blasto::editor {

class Editor;

class PanelWindows final : public PanelHost {
public:
    explicit PanelWindows(Editor& editor);

    Panels& panels() { return *panels_; }
    // Between two pictures: files that changed are read again, a level that shall be played begins.
    void between_pictures();
    void files_changed() { read_again_ = true; }
    void update(double seconds) { panels_->update(seconds); }
    void silence() { panels_->sounds.stop(); }
    void drop_changes() { panels_ = std::make_unique<Panels>(*this); }

    // --- PanelHost ---
    const sh::vfs::Vfs& files() const override;
    DataSource data() const override;
    sh::frame::Renderer& renderer() override;
    view::TextureStore& textures() override;
    sh::audio::Mixer& audio() override;
    std::optional<EditedMod> mod() const override;
    void files_written(std::span<const std::string> paths) override;
    void reload_level() override { play_ = true; }
    void notify(const std::string& text, ToastKind kind) override;
    std::string level() const override;
    void choose_mod() override;
    std::filesystem::path export_dir() const override;
    bool choose_file(std::string_view extension, std::function<void(std::filesystem::path)> answer) override;
    void show_panel(PanelKind panel) override;
    bool can(Door door) const override;
    void go(Door door, const std::string& argument) override;

private:
    void use_texture(const std::string& path);
    void place_model(const std::string& name);
    void go_to_placement(const std::string& level, int index);

    Editor& e_;
    bool read_again_ = false, scripts_changed_ = false, play_ = false;
    std::unique_ptr<Panels> panels_;  // last: it asks this object while it is made
};

}  // namespace blasto::editor
