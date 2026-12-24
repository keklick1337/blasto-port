#pragma once

#include "formats/blasto/lfs.h"
#include "formats/common/byte_source.h"
#include "formats/common/status.h"
#include "formats/disc/disc_image.h"
#include "formats/iso9660/iso9660.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::import {

using ByteVector = std::vector<std::uint8_t>;

// The opened disc of the supported release.
class GameDisc {
public:
    static sh::Result<GameDisc> open(const std::filesystem::path& image);

    // The files of BLASTO.DAT.
    const fmt::LfsDirectory& archive() const { return archive_; }
    sh::Result<ByteVector> read(const fmt::LfsFile& file) const;

    // A file of the disc itself.
    sh::Result<sh::iso9660::FileInfo> find(std::string_view path) const;
    sh::Result<ByteVector> read(const sh::iso9660::FileInfo& file) const;

    const sh::disc::Image& image() const { return *image_; }

private:
    GameDisc(std::shared_ptr<const sh::disc::Image> image, sh::iso9660::Volume volume)
        : image_(std::move(image)), volume_(std::move(volume)) {}

    std::shared_ptr<const sh::disc::Image> image_;
    sh::iso9660::Volume volume_;
    fmt::LfsDirectory archive_;
    std::shared_ptr<const sh::ByteSource> data_;
};

}  // namespace blasto::import
