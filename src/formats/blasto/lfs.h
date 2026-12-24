#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// BLASTO.LFS, the directory of the archive BLASTO.DAT (docs/FORMATS.md, "LFS").
namespace blasto::fmt {

struct LfsFile {
    std::string path;          // upper case, '/' between the parts: "LEVEL1/OBJ/BLASTO.BOF"
    std::uint32_t offset = 0;  // in BLASTO.DAT
    std::uint32_t size = 0;
};

struct LfsDirectory {
    std::vector<LfsFile> files;  // in the order of the directory tree

    // Either separator, any case, with or without a leading separator. Null when there is no such file.
    const LfsFile* find(std::string_view path) const;
};

// `data_size` is the size of BLASTO.DAT: every file must lie inside it.
sh::Result<LfsDirectory> parse_lfs(Bytes lfs, std::uint64_t data_size);

}  // namespace blasto::fmt
