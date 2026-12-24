// The level editor in the program: it takes the place of the game while it is shown, and lends it the screen for a try.
#pragma once

#include "app/game.h"
#include "app/game/session.h"
#include "editor/editor.h"
#include "game/level/level_table.h"
#include "view/texture_store.h"

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace blasto::app {

class EditorHost final : public editor::Host {
public:
    struct Doors {
        std::function<void(std::unique_ptr<Session>)> begin;  // the edited level is played
        std::function<void()> end;                            // and no more: the editor shows again
        std::function<void()> left;                           // back to the game
    };
    EditorHost(Services& services, view::TextureStore& textures, Doors doors);
    ~EditorHost() override;

    // Opens it with a level ("": the last one) and the mod that takes what is saved ("": the last one).
    sh::Result<void> open(const std::string& level, const std::string& mod);
    // Where the player's camera is, for an editor that is opened in the middle of a game.
    void look_from(const Vec3i& pos, double yaw, double pitch);
    // Its picture and its windows' answers, once in each frame.
    void render(double seconds);
    editor::Editor& editor() { return editor_; }
    bool active() const { return editor_.active(); }
    bool playing() const { return editor_.playing(); }
    void stop_playing(const std::string& why = {});

    sh::frame::Renderer& renderer() override { return services_.renderer; }
    view::TextureStore& textures() override { return textures_; }
    sh::audio::Mixer& audio() override { return services_.audio; }
    const sh::vfs::Vfs& files() const override { return services_.files; }
    DataSource data() const override { return data_source(services_.files); }
    sh::mods::Registry& mods() override { return services_.mods; }
    const sh::i18n::Strings& strings() const override { return services_.strings; }
    std::filesystem::path user_dir() const override { return services_.user_dir; }
    std::filesystem::path mods_dir() const override;
    const LevelTable& levels() const override;
    void files_written() override;
    bool choose_file(const std::string& extensions, std::function<void(std::filesystem::path)> answer) override;
    void play(editor::PlayRequest request) override;
    void leave() override;
    void quit() override { services_.quit(); }

private:
    // What the system's dialog chose; it answers on a thread of its own, perhaps after this is gone.
    struct Mail {
        std::mutex mutex;
        std::optional<std::filesystem::path> chosen;
        std::string error;
    };
    void take_screen();
    void give_screen_back();

    Services& services_;
    view::TextureStore& textures_;
    Doors doors_;
    mutable std::optional<LevelTable> levels_;  // until files change
    std::shared_ptr<Mail> mail_ = std::make_shared<Mail>();
    std::function<void(std::filesystem::path)> answer_;
    editor::Editor editor_;
};

}  // namespace blasto::app
