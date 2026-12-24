#include "app/run_report.h"

#include "engine/log/sh_log.h"

#include <SDL3/SDL.h>

namespace blasto::app {

std::string shown_path(const std::filesystem::path& path) {
    std::string text = path.string();
    const char* folder = SDL_GetUserFolder(SDL_FOLDER_HOME);
    std::string home = folder ? folder : "";
    while (home.size() > 1 && (home.back() == '/' || home.back() == '\\')) home.pop_back();
    if (home.size() > 1 && text.starts_with(home) &&
        (text.size() == home.size() || text[home.size()] == '/' || text[home.size()] == '\\'))
        text.replace(0, home.size(), "~");
    return text;
}

void report_machine() {
    const int sdl = SDL_GetVersion();
    SH_LOG_INFO(GAME, "%s, %d processor threads, %d MB of memory, SDL %d.%d.%d, video %s", SDL_GetPlatform(),
                SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM(), SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl),
                SDL_VERSIONNUM_MICRO(sdl), SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none");
}

void report_display(SDL_Window* window) {
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(display);
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    if (mode != nullptr) {
        SH_LOG_INFO(RENDER, "display %dx%d at %.0f Hz, scale %.2f; window %dx%d%s", mode->w, mode->h,
                    static_cast<double>(mode->refresh_rate), static_cast<double>(SDL_GetWindowDisplayScale(window)), w, h,
                    (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0 ? ", full screen" : "");
    }
}

void SettingsReport::begin(sh::config::Config& config) {
    std::string changed;
    for (const sh::config::Variable* v : config.variables()) {
        const std::string text = v->name() == "disc_image" ? shown_path(v->text()) : v->text();
        last_[v->name()] = v->text();
        if (v->text() != v->default_text()) changed += (changed.empty() ? "" : ", ") + v->name() + "=" + text;
    }
    SH_LOG_INFO(CONFIG, "settings that are not the defaults: %s", changed.empty() ? "none" : changed.c_str());
}

void SettingsReport::follow(sh::config::Config& config) {
    for (const sh::config::Variable* v : config.variables()) {
        const auto [it, fresh] = last_.try_emplace(v->name(), v->text());
        if (fresh || it->second == v->text()) continue;
        const bool path = v->name() == "disc_image";
        SH_LOG_INFO(CONFIG, "%s = %s (was %s)", v->name().c_str(), path ? shown_path(v->text()).c_str() : v->text().c_str(),
                    path ? shown_path(it->second).c_str() : it->second.c_str());
        it->second = v->text();
    }
}

}  // namespace blasto::app
