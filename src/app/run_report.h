// What a log should say about the machine and the settings, so that a report of an error can be understood.
#pragma once

#include "engine/config/config.h"

#include <filesystem>
#include <map>
#include <string>

struct SDL_Window;

namespace blasto::app {

// The home folder as ~: a log is made to be passed on, and need not name its owner.
std::string shown_path(const std::filesystem::path& path);

void report_machine();
void report_display(SDL_Window* window);

// Tells the settings that are not the defaults, then each change.
class SettingsReport {
public:
    void begin(sh::config::Config& config);
    void follow(sh::config::Config& config);

private:
    std::map<std::string, std::string> last_;
};

}  // namespace blasto::app
