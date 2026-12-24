// The game's files as one tree of paths, looked up through layers: the imported data at the bottom, the files that
// come with the program above it, then every active mod. A path is relative and uses '/'; matching ignores case.
#pragma once

#include "formats/common/byte_source.h"
#include "formats/disc/disc_image.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sh::vfs {

// The form paths are compared in: lower case, '/' separators, no leading slash, "." parts dropped. A path with ".."
// normalizes to "" (nothing is found there).
std::string normalize(std::string_view path);

// One source of files: a folder, the mods or a disc image. Thread-safe once built.
class Layer {
public:
    virtual ~Layer() = default;

    virtual std::string name() const = 0;
    virtual bool exists(std::string_view path) const = 0;
    virtual std::optional<std::vector<std::uint8_t>> read(std::string_view path) const = 0;

    // The file as a stream, for files too big to read whole (speech, movies). Null when the file is missing or cannot
    // be opened. The default reads the whole file through read().
    virtual std::unique_ptr<ByteSource> open(std::string_view path) const;

    // Children of the folder `dir` ("" is the root) as the layer spells them, without the folder: files as "ROCK.png",
    // folders as "LEVELS/". The default lists nothing.
    virtual std::vector<std::string> list(std::string_view dir) const;

    // The file on the host's file system when the layer keeps it as a plain file. Empty otherwise.
    virtual std::filesystem::path host_path(std::string_view path) const;
};

// Layers are searched from the highest priority to the lowest. Equal priorities keep insertion order.
class Vfs {
public:
    void add_layer(std::unique_ptr<Layer> layer, int priority);
    void clear() { slots_.clear(); }

    bool exists(std::string_view path) const;
    // The first layer that has the file answers, even if its read fails: a broken mod file does not silently fall
    // back to the stock one.
    std::optional<std::vector<std::uint8_t>> read(std::string_view path) const;
    std::optional<std::string> read_text(std::string_view path) const;
    std::unique_ptr<ByteSource> open(std::string_view path) const;
    std::filesystem::path host_path(std::string_view path) const;

    // Every layer's copy of the file from the lowest priority to the highest, for data that mods patch.
    std::vector<std::vector<std::uint8_t>> read_all(std::string_view path) const;

    // Union of the layers' list(), sorted, without repeats (names that differ only by case count once).
    std::vector<std::string> list(std::string_view dir) const;

    // The layer that answers for the path, or null.
    const Layer* find(std::string_view path) const;

    // Layer names from highest to lowest priority, for logs.
    std::vector<std::string> layer_names() const;

private:
    struct Slot {
        int priority;
        std::unique_ptr<Layer> layer;
    };
    std::vector<Slot> slots_;
};

// Files under `root`, indexed when the layer is made. A missing folder makes an empty layer.
std::unique_ptr<Layer> make_directory_layer(std::filesystem::path root, std::string name);

// Files that some function finds on the host (the mods' registry: Registry::find). `list` may be empty.
std::unique_ptr<Layer> make_lookup_layer(
    std::string name, std::function<std::optional<std::filesystem::path>(std::string_view path)> find,
    std::function<std::vector<std::string>(std::string_view dir)> list = {});

// Files of a disc image's ISO 9660 volume.
std::unique_ptr<Layer> make_disc_layer(std::shared_ptr<const disc::Image> image);

}  // namespace sh::vfs
