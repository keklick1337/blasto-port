#include "formats/common/byte_source.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <system_error>
#include <utility>

#ifdef __ANDROID__
#include <sys/stat.h>
#include <unistd.h>

#include <charconv>
#include <string>
#include <string_view>
#endif

namespace sh {

namespace {

// All reads share one stream, so the mutex is what makes read_at safe from several threads.
class FileSource final : public ByteSource {
public:
    FileSource(std::ifstream in, std::uint64_t size) : in_(std::move(in)), size_(size) {}

    std::uint64_t size() const override { return size_; }

    bool read_at(std::uint64_t offset, void* dst, std::size_t count) const override {
        if (offset > size_ || count > size_ - offset) {
            return false;
        }
        if (count == 0) {
            return true;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        in_.clear();
        in_.seekg(static_cast<std::streamoff>(offset));
        in_.read(static_cast<char*>(dst), static_cast<std::streamsize>(count));
        return static_cast<std::size_t>(in_.gcount()) == count;
    }

private:
    mutable std::mutex mutex_;
    mutable std::ifstream in_;
    std::uint64_t size_;
};

#ifdef __ANDROID__
// A document the player picked: no path leads to it, but the activity holds it open and names the descriptor by a link
// to /proc/self/fd/<n> (android/, BlastoActivity.openDocument).
class DescriptorSource final : public ByteSource {
public:
    DescriptorSource(int descriptor, std::uint64_t size) : descriptor_(descriptor), size_(size) {}
    ~DescriptorSource() override { close(descriptor_); }

    std::uint64_t size() const override { return size_; }

    bool read_at(std::uint64_t offset, void* dst, std::size_t count) const override {
        if (offset > size_ || count > size_ - offset) return false;
        for (char* to = static_cast<char*>(dst); count > 0;) {
            const ssize_t got = pread64(descriptor_, to, count, static_cast<off64_t>(offset));
            if (got <= 0) return false;
            to += got;
            offset += static_cast<std::uint64_t>(got);
            count -= static_cast<std::size_t>(got);
        }
        return true;
    }

private:
    int descriptor_;
    std::uint64_t size_;
};

std::unique_ptr<ByteSource> open_descriptor_source(const std::filesystem::path& link) {
    constexpr std::string_view kDescriptors = "/proc/self/fd/";
    std::error_code ec;
    const std::string target = std::filesystem::read_symlink(link, ec).string();
    if (ec || !target.starts_with(kDescriptors)) return nullptr;
    int number = -1;
    std::from_chars(target.data() + kDescriptors.size(), target.data() + target.size(), number);
    struct stat64 info {};
    if (number < 0 || fstat64(number, &info) != 0 || !S_ISREG(info.st_mode)) return nullptr;
    const int own = dup(number);
    return own < 0 ? nullptr : std::make_unique<DescriptorSource>(own, static_cast<std::uint64_t>(info.st_size));
}
#endif

}  // namespace

std::unique_ptr<ByteSource> open_file_source(const std::filesystem::path& path) {
#ifdef __ANDROID__
    if (auto picked = open_descriptor_source(path)) return picked;
#endif
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(path, ec);
    if (ec) {
        return nullptr;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return nullptr;
    }
    return std::make_unique<FileSource>(std::move(in), static_cast<std::uint64_t>(size));
}

}  // namespace sh
