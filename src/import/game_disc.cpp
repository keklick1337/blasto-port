#include "import/game_disc.h"

#include "import/import.h"

#include "miniz/include/miniz.h"

#include <algorithm>
#include <array>

namespace blasto::import {
namespace {

// The tables of the program are read by address, so it must be this very build.
constexpr std::string_view kProgram = "BLASTO.EXE";
constexpr mz_ulong kProgramCrc = 0xEB727F3D;
constexpr std::string_view kBootFile = "SCUS_944.12";

}  // namespace

sh::Result<GameDisc> GameDisc::open(const std::filesystem::path& path) {
    using Out = sh::Result<GameDisc>;
    std::string why;
    std::shared_ptr<const sh::disc::Image> image = sh::disc::Image::open(path, &why);
    if (image == nullptr) {
        return Out::fail(path.string() + ": " + why);
    }
    auto volume = sh::iso9660::Volume::open(image);
    if (!volume) {
        return Out::fail(path.string() + ": no PlayStation file system");
    }
    // The size the disc gives itself, in its first volume descriptor.
    std::array<std::uint8_t, 2048> descriptor{};
    if (image->read_user_data(16, descriptor.data())) {
        const std::uint32_t sectors = descriptor[80] | descriptor[81] << 8 | descriptor[82] << 16 |
                                      static_cast<std::uint32_t>(descriptor[83]) << 24;
        if (image->sector_count() < sectors) {
            return Out::fail(path.string() + ": cut short, only " + std::to_string(image->sector_count()) + " of " +
                             std::to_string(sectors) + " sectors are there");
        }
    }
    GameDisc disc(std::move(image), std::move(*volume));
    if (!disc.find(kBootFile)) {
        return Out::fail(path.string() + ": not Blasto for the USA (" + std::string(kGameId) + ")");
    }
    const auto program_info = disc.find(kProgram);
    const auto directory_info = disc.find("BLASTO.LFS");
    const auto data_info = disc.find("BLASTO.DAT");
    if (!program_info || !directory_info || !data_info) {
        return Out::fail(path.string() + ": files of the game are missing");
    }
    const auto program = disc.read(program_info.value());
    const auto directory = disc.read(directory_info.value());
    if (!program || !directory) {
        return Out::fail(path.string() + ": " + (program ? directory.error() : program.error()));
    }
    if (mz_crc32(MZ_CRC32_INIT, program.value().data(), program.value().size()) != kProgramCrc) {
        return Out::fail(path.string() + ": a damaged or changed copy (" + std::string(kProgram) + " differs)");
    }
    auto archive = fmt::parse_lfs(directory.value(), data_info.value().size);
    if (!archive) {
        return Out::fail(path.string() + ": " + archive.error());
    }
    disc.archive_ = std::move(archive.value());
    disc.data_ = disc.volume_.open_file(data_info.value());
    if (disc.data_ == nullptr) {
        return Out::fail(path.string() + ": BLASTO.DAT cannot be read");
    }
    return Out::ok(std::move(disc));
}

sh::Result<ByteVector> GameDisc::read(const fmt::LfsFile& file) const {
    ByteVector bytes(file.size);
    if (!data_->read_at(file.offset, bytes.data(), bytes.size())) {
        return sh::Result<ByteVector>::fail(file.path + ": cannot be read from the image");
    }
    return sh::Result<ByteVector>::ok(std::move(bytes));
}

sh::Result<sh::iso9660::FileInfo> GameDisc::find(std::string_view path) const {
    auto info = volume_.find(path);
    if (!info || info->directory) {
        return sh::Result<sh::iso9660::FileInfo>::fail(std::string(path) + ": not on the disc");
    }
    return sh::Result<sh::iso9660::FileInfo>::ok(std::move(*info));
}

sh::Result<ByteVector> GameDisc::read(const sh::iso9660::FileInfo& file) const {
    ByteVector bytes(file.size);
    const auto source = volume_.open_file(file);
    if (source == nullptr || !source->read_at(0, bytes.data(), bytes.size())) {
        return sh::Result<ByteVector>::fail(file.name + ": cannot be read from the image");
    }
    return sh::Result<ByteVector>::ok(std::move(bytes));
}

}  // namespace blasto::import
