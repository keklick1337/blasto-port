#include "app/game/editor_host.h"

#include "editor/level_files.h"
#include "engine/desktop/video_driver.h"
#include "engine/log/sh_log.h"

#include <SDL3/SDL.h>

#include <utility>

namespace blasto::app {

EditorHost::EditorHost(Services& services, view::TextureStore& textures, Doors doors)
    : services_(services), textures_(textures), doors_(std::move(doors)), editor_(*this) {}

EditorHost::~EditorHost() { give_screen_back(); }

void EditorHost::take_screen() {
    services_.panels.set_workspace({.before = [this] { editor_.before_windows(); },
                                    .build = [this] { editor_.windows(); },
                                    .mouse_look = [this] { return editor_.wants_mouse_look(); }});
}

void EditorHost::give_screen_back() { services_.panels.set_workspace({}); }

sh::Result<void> EditorHost::open(const std::string& level, const std::string& mod) {
    if (playing()) stop_playing();
    const auto started = editor_.start(level, mod);
    if (!started && editor_.level() == nullptr) return editor_.close_now(), started;
    take_screen();
    return started;
}

void EditorHost::look_from(const Vec3i& pos, double yaw, double pitch) {
    if (editor_.level() == nullptr) return;
    editor::Camera& camera = editor_.level()->camera;
    camera.stay();
    camera.pos = editor::to_double(pos);
    camera.yaw = yaw, camera.pitch = pitch;
}

void EditorHost::stop_playing(const std::string& why) {
    if (!playing()) return;
    doors_.end();
    editor_.resume();
    take_screen();
    if (!why.empty()) editor_.toast(why);
}

std::filesystem::path EditorHost::mods_dir() const {
    // The last folder of the registry is the player's own; the one beside the program may be read only.
    const auto& dirs = services_.mods.config().dirs;
    return dirs.empty() ? services_.user_dir / "mods" : dirs.back();
}

const LevelTable& EditorHost::levels() const {
    if (!levels_) levels_.emplace(data());
    return *levels_;
}

void EditorHost::files_written() {
    services_.mods.rescan();
    textures_.reload();
    levels_.reset();
}

bool EditorHost::choose_file(const std::string& extensions, std::function<void(std::filesystem::path)> answer) {
    if (sh::desktop::headless_video()) return false;
    answer_ = std::move(answer);
    struct Asked {
        std::shared_ptr<Mail> mail;
        std::string pattern;
        SDL_DialogFileFilter filter;
    };
    auto* asked = new Asked{mail_, extensions, {}};
    asked->filter = {asked->pattern.c_str(), asked->pattern.c_str()};
    const auto answered = [](void* data, const char* const* files, int) {
        const std::unique_ptr<Asked> own(static_cast<Asked*>(data));
        const std::lock_guard lock(own->mail->mutex);
        if (files == nullptr)
            own->mail->error = SDL_GetError();
        else if (files[0] != nullptr)
            own->mail->chosen = std::filesystem::path(reinterpret_cast<const char8_t*>(files[0]));
    };
    SDL_ShowOpenFileDialog(answered, asked, SDL_GetKeyboardFocus(), &asked->filter, 1, nullptr, false);
    return true;
}

void EditorHost::render(double seconds) {
    std::optional<std::filesystem::path> chosen;
    std::string error;
    {
        const std::lock_guard lock(mail_->mutex);
        chosen.swap(mail_->chosen);
        error.swap(mail_->error);
    }
    if (!error.empty()) editor_.toast(error, editor::ToastKind::Error);
    if (chosen && answer_) std::exchange(answer_, nullptr)(*chosen);
    editor_.render(seconds);
}

void EditorHost::play(editor::PlayRequest request) {
    give_screen_back();
    DataSource source = editor::with_files(data(), std::move(request.files));
    const s32 level = LevelTable(source).number(request.level);
    SH_LOG_INFO(GAME, "level %s, as it is in the editor", request.level.c_str());
    doors_.begin(std::make_unique<Session>(std::move(source), level));
}

void EditorHost::leave() {
    give_screen_back();
    doors_.left();
}

}  // namespace blasto::app
