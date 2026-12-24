// What the level editor needs from the program around it.
#pragma once

#include "game/level/level_table.h"
#include "game/world.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sh::audio {
class Mixer;
}
namespace sh::frame {
class Renderer;
}
namespace sh::i18n {
class Strings;
}
namespace sh::mods {
class Registry;
}
namespace sh::vfs {
class Vfs;
}
namespace blasto::view {
class TextureStore;
}

namespace blasto::editor {

struct PlayRequest {
    std::string level;
    std::map<std::string, std::string> files;  // by path below gamedata/: the edited level, also what is not saved
};

class Host {
public:
    virtual ~Host() = default;

    virtual sh::frame::Renderer& renderer() = 0;
    virtual view::TextureStore& textures() = 0;
    virtual sh::audio::Mixer& audio() = 0;
    virtual const sh::vfs::Vfs& files() const = 0;
    virtual DataSource data() const = 0;  // the same files, as a world reads them
    virtual sh::mods::Registry& mods() = 0;
    virtual const sh::i18n::Strings& strings() const = 0;
    virtual std::filesystem::path user_dir() const = 0;  // for the editor's settings
    virtual std::filesystem::path mods_dir() const = 0;  // where new mods go

    virtual const LevelTable& levels() const = 0;
    // Files of an active mod were written or removed: the program looks at them again.
    virtual void files_written() = 0;

    // The system's dialog for a file of these kinds ("glb;obj"); the answer comes later, between two pictures. False:
    // there is none here.
    virtual bool choose_file(const std::string& extensions, std::function<void(std::filesystem::path)> answer) = 0;

    // The level runs at once; the editor stands still until resume() of the Editor is called.
    virtual void play(PlayRequest request) = 0;
    // The editor is closed: back to where the program was before.
    virtual void leave() = 0;
    virtual void quit() = 0;
};

}  // namespace blasto::editor
