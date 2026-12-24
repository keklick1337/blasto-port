// The console commands of the settings: set <name> [value], reset <name>, settings [filter], saveconfig.
#pragma once

namespace sh::console {
class Registry;
}
namespace sh::config {
class Config;
void register_config_commands(Config& config, console::Registry& registry);
}  // namespace sh::config
