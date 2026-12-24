// A PNG writer: deflate with fixed Huffman codes and a small hash for matches, enough for screenshots.

#include <array>
#include <cstdio>

#include "gpu.h"

namespace oracle {
namespace {

struct Crc {
    std::array<u32, 256> t{};
    constexpr Crc() {
        for (u32 i = 0; i < 256; i++) {
            u32 c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ c >> 1 : c >> 1;
            t[i] = c;
        }
    }
};
constexpr Crc kCrc;

struct Bits {
    std::vector<u8> out;
    u32 acc = 0;
    int n = 0;
    void put(u32 v, int bits) {
        acc |= v << n;
        n += bits;
        while (n >= 8) {
            out.push_back(static_cast<u8>(acc));
            acc >>= 8;
            n -= 8;
        }
    }
    void code(u32 v, int bits) {  // Huffman codes go in most significant bit first
        u32 r = 0;
        for (int i = 0; i < bits; i++) r |= (v >> i & 1) << (bits - 1 - i);
        put(r, bits);
    }
    void symbol(u32 s) {
        if (s < 144) {
            code(0x30 + s, 8);
        } else if (s < 256) {
            code(0x190 + s - 144, 9);
        } else if (s < 280) {
            code(s - 256, 7);
        } else {
            code(0xC0 + s - 280, 8);
        }
    }
};

constexpr u16 kLenBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                              31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr u8 kLenBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr u16 kDistBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                               193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr u8 kDistBits[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                              6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

std::vector<u8> deflate(const std::vector<u8>& in) {
    Bits b;
    b.out = {0x78, 0x01};
    b.put(3, 3);
    std::vector<int> head(1 << 15, -1);
    size_t i = 0, n = in.size();
    auto hash = [&](size_t p) { return ((in[p] * 0x9E5Fu) ^ (in[p + 1] * 0x3D1u) ^ (in[p + 2] * 0x11u)) & 0x7FFF; };
    while (i < n) {
        size_t len = 0, dist = 0;
        if (i + 3 < n) {
            int& h = head[hash(i)];
            if (h >= 0 && i - static_cast<size_t>(h) <= 32768) {
                size_t j = static_cast<size_t>(h);
                while (len < 258 && i + len < n && in[j + len] == in[i + len]) len++;
                dist = i - j;
            }
            h = static_cast<int>(i);
        }
        if (len < 3) {
            b.symbol(in[i++]);
            continue;
        }
        u32 l = 28;
        while (kLenBase[l] > len) l--;
        b.symbol(257 + l);
        b.put(static_cast<u32>(len - kLenBase[l]), kLenBits[l]);
        u32 d = 29;
        while (kDistBase[d] > dist) d--;
        b.code(d, 5);
        b.put(static_cast<u32>(dist - kDistBase[d]), kDistBits[d]);
        i += len;
    }
    b.symbol(256);
    if (b.n) b.put(0, 8 - b.n);
    u32 s1 = 1, s2 = 0;
    for (u8 c : in) {
        s1 = (s1 + c) % 65521;
        s2 = (s2 + s1) % 65521;
    }
    for (u32 v : {s2 >> 8, s2, s1 >> 8, s1}) b.out.push_back(static_cast<u8>(v));
    return b.out;
}

}  // namespace

std::vector<u8> encode_png(const std::vector<u8>& rgb, int width, int height) {
    std::vector<u8> raw;
    size_t stride = static_cast<size_t>(width) * 3;
    raw.reserve((stride + 1) * static_cast<size_t>(height));
    for (int y = 0; y < height; y++) {
        const u8* row = &rgb[stride * static_cast<size_t>(y)];
        raw.push_back(1);  // filter: difference to the pixel on the left
        for (size_t x = 0; x < stride; x++) raw.push_back(static_cast<u8>(row[x] - (x >= 3 ? row[x - 3] : 0)));
    }
    std::vector<u8> out = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    auto be = [](std::vector<u8>& v, u32 x) {
        for (int k = 24; k >= 0; k -= 8) v.push_back(static_cast<u8>(x >> k));
    };
    auto chunk = [&](const char* type, const std::vector<u8>& data) {
        be(out, static_cast<u32>(data.size()));
        size_t from = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), data.begin(), data.end());
        u32 c = 0xFFFFFFFF;
        for (size_t k = from; k < out.size(); k++) c = kCrc.t[(c ^ out[k]) & 255] ^ c >> 8;
        be(out, ~c);
    };
    std::vector<u8> head;
    be(head, static_cast<u32>(width));
    be(head, static_cast<u32>(height));
    head.insert(head.end(), {8, 2, 0, 0, 0});
    chunk("IHDR", head);
    chunk("IDAT", deflate(raw));
    chunk("IEND", {});
    return out;
}

void write_png(const std::string& path, const std::vector<u8>& rgb, int width, int height) {
    std::vector<u8> png = encode_png(rgb, width, height);
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) throw std::runtime_error("cannot write " + path);
    std::fwrite(png.data(), 1, png.size(), f);
    std::fclose(f);
}

}  // namespace oracle
