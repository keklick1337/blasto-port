#pragma once

#include "formats/common/status.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "import/import.h"

namespace blasto::import {

// Where the import writes. All functions may be called from several threads.
class Output {
public:
    explicit Output(std::filesystem::path root) : root_(std::move(root)) {}

    // `path` uses '/'. Creates the directories on the way.
    sh::Result<void> write(std::string_view path, std::span<const std::uint8_t> bytes);
    sh::Result<void> write(std::string_view path, std::string_view text);

    // For files written piece by piece: creates the directories, returns the full path. Report the size afterwards.
    sh::Result<std::filesystem::path> prepare(std::string_view path);
    void count(std::uint64_t bytes);

    void skip(std::string path, std::string reason);

    Report report() const;

private:
    std::filesystem::path root_;
    std::atomic<std::uint64_t> files_ = 0;
    std::atomic<std::uint64_t> bytes_ = 0;
    mutable std::mutex mutex_;
    std::vector<Skipped> skipped_;
};

}  // namespace blasto::import
