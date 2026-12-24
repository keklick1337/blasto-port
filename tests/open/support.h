#pragma once

#include "formats/gltf/gltf_reader.h"
#include "framework/sh_test.h"

#include <cstdint>
#include <stdexcept>
#include <vector>

// As SH_CHECK, but the case ends here: what follows needs it.
#define SH_REQUIRE(expr)                              \
    do {                                              \
        if (!(expr)) throw std::runtime_error(#expr); \
    } while (0)

namespace blasto::test {

// As another program would leave the file: the numbers that only the game knows no longer count.
inline std::vector<std::uint8_t> without_exact(std::vector<std::uint8_t> glb) {
    const auto chunks = sh::gltf::glb_chunks(glb);
    glb[static_cast<std::size_t>(chunks.bin.data() - glb.data())] ^= 0xFF;
    return glb;
}

}  // namespace blasto::test
