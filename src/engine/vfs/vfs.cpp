#include "engine/vfs/vfs.h"

#include "formats/iso9660/iso9660.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <system_error>
#include <unordered_map>
#include <utility>

namespace sh::vfs {

namespace fs = std::filesystem;

namespace {

char lower_ascii(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c; }

std::optional<std::vector<std::uint8_t>> read_file(const fs::path& file) {
    std::error_code ec;
    const std::uintmax_t size = fs::file_size(file, ec);
    if (ec) {
        return std::nullopt;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    if (!data.empty() &&
        !in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()))) {
        return std::nullopt;
    }
    return data;
}

class MemorySource final : public ByteSource {
public:
    explicit MemorySource(std::vector<std::uint8_t> data) : data_(std::move(data)) {}

    std::uint64_t size() const override { return data_.size(); }
    bool read_at(std::uint64_t offset, void* dst, std::size_t count) const override {
        if (offset > data_.size() || count > data_.size() - offset) {
            return false;
        }
        if (count != 0) {
            std::memcpy(dst, data_.data() + offset, count);
        }
        return true;
    }

private:
    std::vector<std::uint8_t> data_;
};

// A file of a layer: its spelling and where it is.
template <typename Where>
struct Entry {
    std::string shown;  // the path as the layer spells it
    Where where;
};

// Children of `dir` among indexed file paths: "NAME" for files, "NAME/" for folders.
template <typename Where>
std::vector<std::string> list_children(const std::unordered_map<std::string, Entry<Where>>& files,
                                       std::string_view dir) {
    const std::string folder = normalize(dir);
    const std::string prefix = folder.empty() ? std::string() : folder + "/";
    std::map<std::string, std::string> out;
    for (const auto& [key, entry] : files) {
        if (key.size() <= prefix.size() || key.compare(0, prefix.size(), prefix) != 0) {
            continue;
        }
        const std::size_t slash = key.find('/', prefix.size());
        const std::size_t end = slash == std::string::npos ? key.size() : slash + 1;
        out.emplace(key.substr(prefix.size(), end - prefix.size()),
                    entry.shown.substr(prefix.size(), end - prefix.size()));
    }
    std::vector<std::string> names;
    for (auto& [key, shown] : out) {
        names.push_back(std::move(shown));
    }
    return names;
}

class DirectoryLayer final : public Layer {
public:
    using Files = std::unordered_map<std::string, Entry<fs::path>>;
    DirectoryLayer(std::string name, Files files) : name_(std::move(name)), files_(std::move(files)) {}

    std::string name() const override { return name_; }
    bool exists(std::string_view path) const override { return files_.contains(normalize(path)); }
    std::optional<std::vector<std::uint8_t>> read(std::string_view path) const override {
        const fs::path file = host_path(path);
        return file.empty() ? std::nullopt : read_file(file);
    }
    std::unique_ptr<ByteSource> open(std::string_view path) const override {
        const fs::path file = host_path(path);
        return file.empty() ? nullptr : open_file_source(file);
    }
    std::vector<std::string> list(std::string_view dir) const override { return list_children(files_, dir); }
    fs::path host_path(std::string_view path) const override {
        const auto it = files_.find(normalize(path));
        return it == files_.end() ? fs::path() : it->second.where;
    }

private:
    std::string name_;
    Files files_;
};

class LookupLayer final : public Layer {
public:
    using Find = std::function<std::optional<fs::path>(std::string_view)>;
    using List = std::function<std::vector<std::string>(std::string_view)>;
    LookupLayer(std::string name, Find find, List list)
        : name_(std::move(name)), find_(std::move(find)), list_(std::move(list)) {}

    std::string name() const override { return name_; }
    bool exists(std::string_view path) const override { return find_(path).has_value(); }
    std::optional<std::vector<std::uint8_t>> read(std::string_view path) const override {
        const std::optional<fs::path> file = find_(path);
        return file ? read_file(*file) : std::nullopt;
    }
    std::unique_ptr<ByteSource> open(std::string_view path) const override {
        const std::optional<fs::path> file = find_(path);
        return file ? open_file_source(*file) : nullptr;
    }
    std::vector<std::string> list(std::string_view dir) const override {
        return list_ ? list_(dir) : std::vector<std::string>();
    }
    fs::path host_path(std::string_view path) const override { return find_(path).value_or(fs::path()); }

private:
    std::string name_;
    Find find_;
    List list_;
};

class DiscLayer final : public Layer {
public:
    using Files = std::unordered_map<std::string, Entry<iso9660::FileInfo>>;
    DiscLayer(std::string name, std::optional<iso9660::Volume> volume, Files files)
        : name_(std::move(name)), volume_(std::move(volume)), files_(std::move(files)) {}

    std::string name() const override { return name_; }
    bool exists(std::string_view path) const override { return files_.contains(normalize(path)); }
    std::optional<std::vector<std::uint8_t>> read(std::string_view path) const override {
        const std::unique_ptr<ByteSource> source = open(path);
        if (!source) {
            return std::nullopt;
        }
        std::vector<std::uint8_t> data(static_cast<std::size_t>(source->size()));
        if (!data.empty() && !source->read_at(0, data.data(), data.size())) {
            return std::nullopt;
        }
        return data;
    }
    std::unique_ptr<ByteSource> open(std::string_view path) const override {
        const auto it = files_.find(normalize(path));
        return it == files_.end() ? nullptr : volume_->open_file(it->second.where);
    }
    std::vector<std::string> list(std::string_view dir) const override { return list_children(files_, dir); }

private:
    std::string name_;
    std::optional<iso9660::Volume> volume_;
    Files files_;
};

}  // namespace

std::string normalize(std::string_view path) {
    std::string out;
    out.reserve(path.size());
    std::size_t start = 0;
    while (start <= path.size()) {
        std::size_t end = path.find_first_of("/\\", start);
        if (end == std::string_view::npos) {
            end = path.size();
        }
        const std::string_view part = path.substr(start, end - start);
        if (part == "..") {
            return {};
        }
        if (!part.empty() && part != ".") {
            if (!out.empty()) {
                out.push_back('/');
            }
            for (const char c : part) {
                out.push_back(lower_ascii(c));
            }
        }
        start = end + 1;
    }
    return out;
}

std::unique_ptr<ByteSource> Layer::open(std::string_view path) const {
    std::optional<std::vector<std::uint8_t>> data = read(path);
    return data ? std::make_unique<MemorySource>(std::move(*data)) : nullptr;
}

std::vector<std::string> Layer::list(std::string_view) const { return {}; }

fs::path Layer::host_path(std::string_view) const { return {}; }

void Vfs::add_layer(std::unique_ptr<Layer> layer, int priority) {
    if (!layer) {
        return;
    }
    const auto pos = std::upper_bound(slots_.begin(), slots_.end(), priority,
                                      [](int value, const Slot& slot) { return value > slot.priority; });
    slots_.insert(pos, Slot{priority, std::move(layer)});
}

const Layer* Vfs::find(std::string_view path) const {
    for (const Slot& slot : slots_) {
        if (slot.layer->exists(path)) {
            return slot.layer.get();
        }
    }
    return nullptr;
}

bool Vfs::exists(std::string_view path) const { return find(path) != nullptr; }

std::optional<std::vector<std::uint8_t>> Vfs::read(std::string_view path) const {
    const Layer* layer = find(path);
    return layer ? layer->read(path) : std::nullopt;
}

std::optional<std::string> Vfs::read_text(std::string_view path) const {
    const std::optional<std::vector<std::uint8_t>> bytes = read(path);
    return bytes ? std::optional<std::string>(std::in_place, bytes->begin(), bytes->end()) : std::nullopt;
}

std::unique_ptr<ByteSource> Vfs::open(std::string_view path) const {
    const Layer* layer = find(path);
    return layer ? layer->open(path) : nullptr;
}

fs::path Vfs::host_path(std::string_view path) const {
    const Layer* layer = find(path);
    return layer ? layer->host_path(path) : fs::path();
}

std::vector<std::vector<std::uint8_t>> Vfs::read_all(std::string_view path) const {
    std::vector<std::vector<std::uint8_t>> out;
    for (auto slot = slots_.rbegin(); slot != slots_.rend(); ++slot) {
        if (slot->layer->exists(path)) {
            if (std::optional<std::vector<std::uint8_t>> bytes = slot->layer->read(path)) {
                out.push_back(std::move(*bytes));
            }
        }
    }
    return out;
}

std::vector<std::string> Vfs::list(std::string_view dir) const {
    std::map<std::string, std::string> names;
    for (const Slot& slot : slots_) {
        for (std::string& name : slot.layer->list(dir)) {
            std::string key = name;
            std::transform(key.begin(), key.end(), key.begin(), lower_ascii);
            names.emplace(std::move(key), std::move(name));
        }
    }
    std::vector<std::string> out;
    for (auto& [key, name] : names) {
        out.push_back(std::move(name));
    }
    return out;
}

std::vector<std::string> Vfs::layer_names() const {
    std::vector<std::string> names;
    for (const Slot& slot : slots_) {
        names.push_back(slot.layer->name());
    }
    return names;
}

std::unique_ptr<Layer> make_directory_layer(fs::path root, std::string name) {
    std::vector<std::pair<std::string, fs::path>> found;  // path under the root, file
    std::error_code ec;
    const fs::path base = fs::canonical(root, ec);
    if (!ec) {
        // Each real folder is walked once. Symlinks to folders are followed, so a link back to an ancestor must not
        // loop: its target is already in `visited`.
        std::set<fs::path> visited{base};
        const auto options =
            fs::directory_options::follow_directory_symlink | fs::directory_options::skip_permission_denied;
        fs::recursive_directory_iterator it(base, options, ec);
        for (const fs::recursive_directory_iterator end{}; !ec && it != end; it.increment(ec)) {
            std::error_code type_ec;
            const fs::directory_entry& entry = *it;
            if (entry.is_directory(type_ec)) {
                std::error_code canonical_ec;
                const fs::path real = fs::canonical(entry.path(), canonical_ec);
                if (canonical_ec || !visited.insert(real).second) {
                    it.disable_recursion_pending();
                }
            } else if (entry.is_regular_file(type_ec)) {
                const std::u8string shown = entry.path().lexically_relative(base).generic_u8string();
                found.emplace_back(std::string(shown.begin(), shown.end()), entry.path());
            }
        }
    }
    // Names that differ only by case collide. Sorting makes the winner independent of the order the directory was
    // listed in.
    std::sort(found.begin(), found.end());
    DirectoryLayer::Files files;
    files.reserve(found.size());
    for (auto& [shown, real] : found) {
        std::string key = normalize(shown);
        files.emplace(std::move(key), Entry<fs::path>{std::move(shown), std::move(real)});
    }
    return std::make_unique<DirectoryLayer>(std::move(name), std::move(files));
}

std::unique_ptr<Layer> make_lookup_layer(std::string name,
                                         std::function<std::optional<fs::path>(std::string_view)> find,
                                         std::function<std::vector<std::string>(std::string_view)> list) {
    return std::make_unique<LookupLayer>(std::move(name), std::move(find), std::move(list));
}

std::unique_ptr<Layer> make_disc_layer(std::shared_ptr<const disc::Image> image) {
    std::optional<iso9660::Volume> volume;
    if (image) {
        volume = iso9660::Volume::open(image);
    }
    if (!volume) {
        return std::make_unique<DiscLayer>("disc: no ISO 9660 volume", std::nullopt, DiscLayer::Files{});
    }
    DiscLayer::Files files;
    // A damaged image can point a folder back at an ancestor, so each folder is listed once.
    std::set<std::uint32_t> listed;
    std::vector<std::string> pending{""};
    while (!pending.empty()) {
        const std::string dir = std::move(pending.back());
        pending.pop_back();
        for (const iso9660::FileInfo& file : volume->list(dir)) {
            std::string path = dir.empty() ? file.name : dir + "/" + file.name;
            if (!file.directory) {
                std::string key = normalize(path);
                files.emplace(std::move(key), Entry<iso9660::FileInfo>{std::move(path), file});
            } else if (listed.insert(file.lba).second) {
                pending.push_back(std::move(path));
            }
        }
    }
    return std::make_unique<DiscLayer>("disc", std::move(volume), std::move(files));
}

}  // namespace sh::vfs
