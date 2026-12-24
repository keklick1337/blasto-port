#include "import/output.h"

#include <algorithm>
#include <fstream>
#include <system_error>

namespace blasto::import {

sh::Result<std::filesystem::path> Output::prepare(std::string_view path) {
    std::filesystem::path full = root_ / std::filesystem::path(path);
    std::error_code error;
    std::filesystem::create_directories(full.parent_path(), error);
    if (error) {
        return sh::Result<std::filesystem::path>::fail(full.parent_path().string() + ": " + error.message());
    }
    return sh::Result<std::filesystem::path>::ok(std::move(full));
}

void Output::count(std::uint64_t bytes) {
    ++files_;
    bytes_ += bytes;
}

sh::Result<void> Output::write(std::string_view path, std::span<const std::uint8_t> bytes) {
    const auto full = prepare(path);
    if (!full) {
        return sh::Result<void>::fail(full.error());
    }
    std::ofstream file(full.value(), std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    file.close();
    if (!file) {
        return sh::Result<void>::fail(full.value().string() + ": cannot be written (is the disk full?)");
    }
    count(bytes.size());
    return sh::Result<void>::ok();
}

sh::Result<void> Output::write(std::string_view path, std::string_view text) {
    return write(path, std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

void Output::skip(std::string path, std::string reason) {
    const std::lock_guard lock(mutex_);
    skipped_.push_back({std::move(path), std::move(reason)});
}

Report Output::report() const {
    const std::lock_guard lock(mutex_);
    Report report{files_, bytes_, skipped_};
    std::sort(report.skipped.begin(), report.skipped.end(),
              [](const Skipped& a, const Skipped& b) { return a.path < b.path; });
    return report;
}

}  // namespace blasto::import
