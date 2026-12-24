#include "formats/open/exact_part.h"

#include "formats/gltf/gltf_reader.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace blasto::open {
namespace {

constexpr std::array<char, 8> kMark = {'B', 'L', 'A', 'S', 'T', 'O', 'X', '1'};
constexpr std::size_t kHeaderBytes = 24;  // the mark, the sum of the JSON, the sum of the rest

// Fast, not secret: it only has to notice that somebody else wrote the file.
std::uint64_t sum_of(fmt::Bytes data) {
    constexpr std::uint64_t kFactor = 0x9E3779B97F4A7C15ull;
    std::array<std::uint64_t, 4> lanes = {1, 2, 3, 4};
    const auto mix = [](std::uint64_t h, std::uint64_t v) {
        h = (h ^ v) * kFactor;
        return h ^ h >> 32;
    };
    std::size_t at = 0;
    for (; at + 32 <= data.size(); at += 32) {
        std::array<std::uint64_t, 4> words;
        std::memcpy(words.data(), data.data() + at, 32);
        for (std::size_t i = 0; i < 4; ++i) lanes[i] = mix(lanes[i], words[i]);
    }
    std::array<std::uint64_t, 4> last{};
    std::memcpy(last.data(), data.data() + at, data.size() - at);
    std::uint64_t h = data.size();
    for (std::size_t i = 0; i < 4; ++i) h = mix(mix(h, lanes[i]), last[i]);
    return h;
}

}  // namespace

std::vector<std::uint8_t> exact_blob(std::vector<std::uint8_t> numbers) {
    numbers.insert(numbers.begin(), kHeaderBytes, 0);
    std::memcpy(numbers.data(), kMark.data(), kMark.size());
    return numbers;
}

void seal(std::vector<std::uint8_t>& glb) {
    const sh::gltf::GlbChunks chunks = sh::gltf::glb_chunks(glb);
    if (chunks.bin.size() < kHeaderBytes) return;
    const std::uint64_t json = sum_of(chunks.json), bin = sum_of(chunks.bin.subspan(kHeaderBytes));
    std::uint8_t* header = glb.data() + (chunks.bin.data() - glb.data());
    std::memcpy(header + 8, &json, 8);
    std::memcpy(header + 16, &bin, 8);
}

fmt::Bytes exact_numbers(fmt::Bytes glb) {
    const sh::gltf::GlbChunks chunks = sh::gltf::glb_chunks(glb);
    if (chunks.bin.size() < kHeaderBytes || std::memcmp(chunks.bin.data(), kMark.data(), kMark.size()) != 0) return {};
    std::uint64_t json = 0, bin = 0;
    std::memcpy(&json, chunks.bin.data() + 8, 8);
    std::memcpy(&bin, chunks.bin.data() + 16, 8);
    const fmt::Bytes rest = chunks.bin.subspan(kHeaderBytes);
    return json == sum_of(chunks.json) && bin == sum_of(rest) ? rest : fmt::Bytes{};
}

}  // namespace blasto::open
