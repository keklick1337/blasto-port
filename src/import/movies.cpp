#include "import/converters.h"

#include <algorithm>
#include <array>
#include <fstream>

namespace blasto::import {
namespace {

// The ENDCAP files beside them are only distance on the disc: the game never opens them.
constexpr std::array<std::string_view, 6> kMovies = {"BLASTINT", "BOSCINT", "ENDING", "ENDINGN", "EXIT", "INT"};
constexpr std::size_t kRawSectorBytes = 2352;
constexpr std::uint32_t kSectorsAtOnce = 256;

sh::Result<void> copy_sectors(const GameDisc& disc, const sh::iso9660::FileInfo& file, const std::string& target,
                              Output& output) {
    using Out = sh::Result<void>;
    const auto path = output.prepare(target);
    if (!path) {
        return Out::fail(path.error());
    }
    std::ofstream out(path.value(), std::ios::binary | std::ios::trunc);
    const std::uint32_t count = file.size / 2048;
    ByteVector block(kRawSectorBytes * kSectorsAtOnce);
    for (std::uint32_t at = 0; at < count && out; at += kSectorsAtOnce) {
        const std::uint32_t sectors = std::min(kSectorsAtOnce, count - at);
        for (std::uint32_t i = 0; i < sectors; ++i) {
            if (!disc.image().read_raw(file.lba + at + i, block.data() + i * kRawSectorBytes)) {
                return Out::fail(file.name + ": cannot be read from the image");
            }
        }
        out.write(reinterpret_cast<const char*>(block.data()), static_cast<std::streamsize>(sectors * kRawSectorBytes));
    }
    out.close();
    if (!out) {
        return Out::fail(path.value().string() + ": cannot be written (is the disk full?)");
    }
    output.count(std::uint64_t{count} * kRawSectorBytes);
    return Out::ok();
}

}  // namespace

sh::Result<std::vector<Task>> movie_tasks(const GameDisc& disc, Output& output) {
    std::vector<Task> tasks;
    for (std::string_view name : kMovies) {
        const std::string file_name = std::string(name) + ".STR";
        auto info = disc.find("LEVEL1/MOVIES/" + file_name);
        if (!info) {
            return sh::Result<std::vector<Task>>::fail(info.error());
        }
        tasks.push_back({file_name, info.value().size, [&disc, &output, file_name, file = info.value()] {
                             return copy_sectors(disc, file, "movies/" + file_name, output);
                         }});
    }
    return sh::Result<std::vector<Task>>::ok(std::move(tasks));
}

}  // namespace blasto::import
