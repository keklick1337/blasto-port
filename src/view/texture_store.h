// The pictures of the game by the names the original uses, as textures of the renderer.
//
// The files are what the import wrote to gamedata/convert/textures (PNG), so a mod replaces a picture by its path. A
// replacement may have any resolution: texture coordinates are always in texels of the original's picture.
#pragma once

#include "render/gfx/textures.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace blasto::view {

// A picture ready to draw. Cheap to copy; good until TextureStore::clear().
struct Texture {
    sh::gfx::TextureId id;
    std::uint16_t width = 0, height = 0;  // texels of the original's picture: the units of all texture coordinates
    bool holes = false;        // has texels that are not drawn
    bool translucent = false;  // has texels that blend on a translucent polygon (STP bit)
    bool solid = false;        // has texels that never blend

    explicit operator bool() const { return static_cast<bool>(id); }
};

class TextureStore {
public:
    using ReadFile = std::function<std::optional<std::string>(const std::string& path)>;

    // `read` gives files by their path below gamedata: "convert/textures/LEVEL1/TIM/SPARK.png".
    TextureStore(sh::gfx::Textures& textures, ReadFile read);
    ~TextureStore();
    TextureStore(const TextureStore&) = delete;
    TextureStore& operator=(const TextureStore&) = delete;

    // The picture the original finds under a name of up to 8 characters: <name>.TIM in LEVEL1/PRELOAD, TIM, TIM/ENV,
    // TIM/FRONTEND or TIM/BGROUNDS, the first that has it; upper and lower case are the same. No picture: an empty Texture, reported once.
    Texture find(std::string_view name);
    // The picture of a level's texture list, by its name there (case matters). Falls back to other levels and to find(),
    // as the original looks among everything it has loaded.
    Texture level_texture(std::string_view level, std::string_view name);
    // New pictures of mods are not in the import's index: all of these look for the file itself as well.
    // By the path below convert/textures, without ".png": "LEVEL1/BOF/BLASTO/00". Further palettes of a picture are
    // files of their own: "LEVEL1/TIM/BFONT.1".
    Texture by_path(const std::string& path);
    bool has(const std::string& path);

    // The picture itself, for the parts that make a texture of their own from it.
    struct Pixels {
        int width = 0, height = 0;
        std::vector<std::uint8_t> rgba;
    };
    std::optional<Pixels> pixels(const std::string& path) const;
    // Where such textures are made.
    sh::gfx::Textures& textures() { return textures_; }

    void clear();  // forgets everything; pictures are read again when they are asked for
    // Reads the pictures in use again (a mod was switched, a file changed). What is held stays good and shows the new
    // picture. Returns how many there are.
    int reload();

private:
    struct Entry {
        std::string path;
        Texture texture;
        bool loaded = false;
        bool repeat = false;
    };
    void read_index();
    bool known(const std::string& path);  // in the index, or a file beside it that a mod has brought
    Texture load(std::size_t entry);

    sh::gfx::Textures& textures_;
    ReadFile read_;
    std::vector<Entry> entries_;
    std::unordered_map<std::string, std::size_t> by_path_;
    std::unordered_map<std::string, std::size_t> by_name_;                     // upper case, of the TIM files
    std::unordered_multimap<std::string, std::size_t> by_level_name_;          // names of the levels' lists
    std::unordered_map<std::string, bool> reported_;
    std::unordered_set<std::string> missing_;  // upper case: paths without a file
    bool indexed_ = false;
};

}  // namespace blasto::view
