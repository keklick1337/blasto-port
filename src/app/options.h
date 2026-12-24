// The command line.
#pragma once

#include "app/game.h"
#include "formats/common/status.h"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace blasto::app {

struct Options {
    bool help = false, version = false;
    bool install_desktop = false, uninstall_desktop = false;
    LaunchOptions launch;
    bool import_only = false;              // --import: read the disc image, start nothing
    std::filesystem::path user_dir;        // instead of the exe's folder
    std::filesystem::path log_file;        // --log-file
    std::vector<std::pair<std::string, std::string>> settings;  // --set name=value: for this run only
    std::vector<std::string> commands;     // --exec: console lines, one after the other
    // A run without a player: the clock advances 1/60 s a frame whatever the machine does, so that the same frame is
    // the same picture every time.
    std::filesystem::path screenshot;
    long frames = 0;                       // the program ends after so many
    bool fixed_step = false;
    std::filesystem::path audio_capture;   // --record-audio
    bool test_scene = false;
};

sh::Result<Options> parse_options(int argc, char** argv);
std::string help_text();

}  // namespace blasto::app
