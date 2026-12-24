#pragma once

#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "types.h"

namespace oracle {

// The player's disc image (one MODE2/2352 track), read by sector and by ISO 9660 path.
class Disc {
public:
    explicit Disc(const std::string& cue_or_bin);

    struct File {
        u32 lba = 0;
        u32 size = 0;
    };

    static constexpr u32 kRawSector = 2352;

    // Raw sector: sync, header (MSF, mode), subheader, data. False past the end.
    bool read_raw(u32 lba, u8* out) const;
    std::optional<File> find(std::string path) const;  // "\\LEVEL1\\X.STR;1", "BLASTO.LFS"
    std::vector<u8> read_file(const std::string& path) const;
    u32 sectors() const { return sectors_; }

private:
    struct Closer {
        void operator()(std::FILE* f) const { std::fclose(f); }
    };
    std::unique_ptr<std::FILE, Closer> file_;
    u32 sectors_ = 0;
};

}  // namespace oracle
