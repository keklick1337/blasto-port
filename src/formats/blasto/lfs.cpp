#include "formats/blasto/lfs.h"

#include <algorithm>
#include <set>

namespace blasto::fmt {
namespace {

constexpr std::int64_t kEntryBytes = 24;
constexpr std::int64_t kNameBytes = 16;
// Entry 0 points here; entry 1 is leftover memory of the packer.
constexpr std::int64_t kFirstRootEntry = 2;
// Directories are closed by an entry of this size and offset (the entry's own size).
constexpr std::int32_t kEndOffset = 0x18;
constexpr std::int32_t kEndSize = 1;

struct Entry {
    std::string name;
    std::int32_t offset;
    std::int32_t size;
};

Entry read_entry(const DataView& view, std::int64_t index) {
    const std::int64_t at = index * kEntryBytes;
    return {view.text(at, kNameBytes), view.i32(at + kNameBytes), view.i32(at + kNameBytes + 4)};
}

bool is_file_name(const std::string& name) {
    return !name.empty() && std::all_of(name.begin(), name.end(), [](char c) { return c > ' ' && c < 0x7F; });
}

std::string upper_path(std::string_view path) {
    std::string out;
    for (char c : path) {
        if (c == '\\' || c == '/') {
            if (!out.empty() && out.back() != '/') {
                out.push_back('/');
            }
        } else {
            out.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
        }
    }
    return out;
}

class Walker {
public:
    Walker(const DataView& view, std::uint64_t data_size) : view_(view), data_size_(data_size) {}

    // False on a damaged directory; error() says why.
    bool walk(std::int64_t index, const std::string& prefix) {
        const std::int64_t count = view_.size() / kEntryBytes;
        if (index < 0 || index >= count || !visited_.insert(index).second) {
            error_ = "directory \"" + prefix + "\" starts at a bad entry";
            return false;
        }
        for (; index < count; ++index) {
            const Entry entry = read_entry(view_, index);
            if ((entry.offset == 0 && entry.size == 0) || (entry.offset == kEndOffset && entry.size == kEndSize) ||
                !is_file_name(entry.name)) {
                break;
            }
            if (entry.offset < 0) {
                if (!walk(-static_cast<std::int64_t>(entry.offset), prefix + upper_path(entry.name) + "/")) {
                    return false;
                }
                continue;
            }
            // "OVERRUN" marks the slack between two groups of files.
            if (entry.name == "OVERRUN" || entry.size <= 0) {
                continue;
            }
            const auto end = static_cast<std::uint64_t>(entry.offset) + static_cast<std::uint64_t>(entry.size);
            if (end > data_size_) {
                error_ = prefix + entry.name + " lies outside the archive";
                return false;
            }
            files.push_back({prefix + upper_path(entry.name), static_cast<std::uint32_t>(entry.offset),
                             static_cast<std::uint32_t>(entry.size)});
        }
        return true;
    }

    const std::string& error() const { return error_; }
    std::vector<LfsFile> files;

private:
    const DataView& view_;
    std::uint64_t data_size_;
    std::set<std::int64_t> visited_;
    std::string error_;
};

}  // namespace

const LfsFile* LfsDirectory::find(std::string_view path) const {
    const std::string wanted = upper_path(path);
    const auto it = std::find_if(files.begin(), files.end(), [&](const LfsFile& file) { return file.path == wanted; });
    return it == files.end() ? nullptr : &*it;
}

sh::Result<LfsDirectory> parse_lfs(Bytes lfs, std::uint64_t data_size) {
    const DataView view(lfs);
    Walker walker(view, data_size);
    if (!walker.walk(kFirstRootEntry, "")) {
        return sh::Result<LfsDirectory>::fail("LFS: " + walker.error());
    }
    if (walker.files.empty()) {
        return sh::Result<LfsDirectory>::fail("LFS: no files");
    }
    return sh::Result<LfsDirectory>::ok({std::move(walker.files)});
}

}  // namespace blasto::fmt
