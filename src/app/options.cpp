#include "app/options.h"

#include <cstdlib>
#include <type_traits>

namespace blasto::app {

sh::Result<Options> parse_options(int argc, char** argv) {
    using R = sh::Result<Options>;
    Options o;
    for (int i = 1; i < argc; ++i) {
        std::string name = argv[i], value;
        bool given = false;
        if (const std::size_t eq = name.find('='); name.starts_with("--") && eq != std::string::npos) {
            value = name.substr(eq + 1);
            name.resize(eq);
            given = true;
        }
        std::string problem;
        const auto take = [&]() -> const std::string& {
            if (!given) {
                if (i + 1 < argc) value = argv[++i];
                else problem = name + " needs a value";
            }
            given = false;
            return value;
        };
        const auto count = [&](const std::string& text, auto& out) {
            char* end = nullptr;
            const long value = std::strtol(text.c_str(), &end, 10);
            if (!problem.empty()) return;
            if (text.empty() || *end || value < 1) problem = name + ": not a count: " + text;
            else out = static_cast<std::remove_reference_t<decltype(out)>>(value);
        };
        if (name == "--help" || name == "-h") o.help = true;
        else if (name == "--version") o.version = true;
        else if (name == "--install-desktop") o.install_desktop = true;
        else if (name == "--uninstall-desktop") o.uninstall_desktop = true;
        else if (name == "--test-scene") o.test_scene = true;
        else if (name == "--fixed-step") o.fixed_step = true;
        else if (name == "--import") o.import_only = true;
        else if (name == "--image") o.launch.image = take();
        else if (name == "--level") o.launch.level = take();
        else if (name == "--editor") o.launch.editor = true;
        else if (name == "--mod") o.launch.mod = take();
        else if (name == "--players") {
            count(take(), o.launch.players);
            if (problem.empty() && o.launch.players > sh::input::kPlayers) problem = "--players: four at most";
        }
        else if (name == "--input" && !o.launch.input.empty()) o.launch.other_inputs.push_back(take());
        else if (name == "--input") o.launch.input = take();
        else if (name == "--trace") o.launch.trace = take();
        else if (name == "--trace-full") o.launch.trace_full = true;
        else if (name == "--ticks") count(take(), o.launch.ticks);
        else if (name == "--shot") {
            const std::string when = take();
            if (problem.empty() && when.starts_with("every:")) count(when.substr(6), o.launch.shot_every);
            else if (problem.empty() && when.starts_with("at:")) count(when.substr(3), o.launch.shot_at);
            else if (problem.empty()) problem = "--shot wants every:K DIR or at:N DIR";
            if (problem.empty()) o.launch.shot_dir = take();
        }
        else if (name == "--user-dir") o.user_dir = take();
        else if (name == "--log-file") o.log_file = take();
        else if (name == "--exec") o.commands.push_back(take());
        else if (name == "--record-audio") o.audio_capture = take();
        else if (name == "--screenshot") o.screenshot = take();
        else if (name == "--frames") count(take(), o.frames);
        else if (name == "--set") {
            const std::string text = take();
            const std::size_t eq = text.find('=');
            if (problem.empty() && (eq == std::string::npos || eq == 0)) problem = "--set wants name=value, not " + text;
            else if (problem.empty()) o.settings.emplace_back(text.substr(0, eq), text.substr(eq + 1));
        } else if (!name.starts_with("-") && o.launch.image.empty()) {
            o.launch.image = name;  // an image dropped on the program
        } else {
            problem = "unknown option " + std::string(argv[i]);
        }
        if (problem.empty() && given) problem = name + " takes no value";
        if (!problem.empty()) return R::fail(problem);
    }
    // A tick is two frames of 1/60 second.
    if (o.launch.ticks > 0 && o.frames == 0) o.frames = 2L * o.launch.ticks;
    if (!o.screenshot.empty() && o.frames == 0) o.frames = 60;
    if (!o.launch.input.empty() || !o.launch.trace.empty() || !o.launch.shot_dir.empty()) o.fixed_step = true;
    if (o.frames > 0) o.fixed_step = true;
    return R::ok(std::move(o));
}

std::string help_text() {
    return "Usage: BlastoPC [options] [disc image]\n"
           "\n"
           "  --image FILE          the disc image to take the game's data from (.cue, .bin or .zip)\n"
           "  --import              read the disc image and end\n"
           "  --level NAME          start in this level (name or number)\n"
           "  --editor              the level editor, with --level (docs/EDITOR.md)\n"
           "  --mod ID              the mod it saves into, made when there is none of that name\n"
           "  --players N           2 to 4 players on a split screen, the first with keyboard and mouse (experimental)\n"
           "  --user-dir DIR        keep settings, saves and logs there instead of beside the program\n"
           "  --set NAME=VALUE      a setting of config.cfg for this run only; may be repeated\n"
           "  --exec LINE           run a console line after the start; may be repeated\n"
           "  --log-file FILE       write the log to this file instead of a new one in logs/\n"
           "  --install-desktop     add the game to the applications menu (Linux)\n"
           "  --uninstall-desktop   remove it from there\n"
           "  --help, --version\n"
           "\n"
           "For tests (SDL_VIDEODRIVER=offscreen and SDL_AUDIODRIVER=dummy run without a window and sound):\n"
           "  --frames N            end after N frames of 1/60 second each\n"
           "  --screenshot FILE     save the last of them as a PNG (60 frames unless --frames says otherwise)\n"
           "  --ticks N             end after N ticks of the game (1/30 second); like the oracle's --frames\n"
           "  --input FILE          what the player does, tick by tick (docs/ORACLE.md); once more for each further player\n"
           "  --trace FILE          the state after every tick as JSON, like the oracle's; - for the standard output\n"
           "  --trace-full          with every field of every actor\n"
           "  --shot every:K DIR    save a PNG of every Kth tick; or at:N DIR\n"
           "  --fixed-step          every frame is 1/60 second, however long it takes\n"
           "  --record-audio FILE   everything heard, as a WAV\n"
           "  --test-scene          the engine's test picture instead of the game\n";
}

}  // namespace blasto::app
