#include "app/application.h"
#include "app/game/blasto_game.h"
#include "app/game/disc_import.h"
#include "app/options.h"
#include "app/test_scene.h"

#include "engine/desktop/desktop_entry.h"
#include "engine/log/sh_log.h"
#include "engine/platform/phone.h"
#include "engine/version/engine_version.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

int desktop_entry(bool install) {
    const char* base = SDL_GetBasePath();
    const std::filesystem::path dir = base ? base : "";
    const auto home = sh::desktop::user_data_home();
    const auto files = install ? sh::desktop::install(dir / "BlastoPC", dir / "assets" / "icon", home)
                               : sh::desktop::uninstall(home);
    if (!files) {
        std::fprintf(stderr, "%s\n", files.error().c_str());
        return 1;
    }
    for (const auto& f : files.value()) std::printf("%s %s\n", install ? "wrote" : "removed", f.string().c_str());
    return 0;
}

// A program with a window has no console on Windows. Started from one, it writes there; a pipe or file stays as it is.
void use_console_of_parent() {
#ifdef _WIN32
    if (GetStdHandle(STD_OUTPUT_HANDLE) != nullptr || !AttachConsole(ATTACH_PARENT_PROCESS)) return;
    std::freopen("CONOUT$", "w", stdout);
    std::freopen("CONOUT$", "w", stderr);
#endif
}

}  // namespace

int main(int argc, char** argv) {
    use_console_of_parent();
    sh::phone::prepare();
    auto options = blasto::app::parse_options(argc, argv);
    if (!options) {
        std::fprintf(stderr, "BlastoPC: %s (--help lists the options)\n", options.error().c_str());
        return 2;
    }
    if (options.value().help) return std::fputs(blasto::app::help_text().c_str(), stdout), 0;
    if (options.value().version) return std::printf("Blasto PC %s\n", sh::version::full()), 0;
    if (options.value().install_desktop || options.value().uninstall_desktop)
        return desktop_entry(options.value().install_desktop);
    ShLog_Init();
    if (options.value().import_only) {
        const char* base = SDL_GetBasePath();
        const std::filesystem::path program_dir = base ? base : ".";
        return blasto::app::import_from_command_line(options.value().launch.image, program_dir,
                                                     blasto::app::user_directory(options.value().user_dir, program_dir));
    }
    const bool test_scene = options.value().test_scene;
    blasto::app::Application application(std::move(options.value()));
    if (test_scene) {
        blasto::app::TestScene game;
        return application.run(game);
    }
    blasto::app::BlastoGame game;
    return application.run(game);
}
