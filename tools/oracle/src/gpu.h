#pragma once

#include <array>
#include <functional>
#include <vector>

#include "types.h"

namespace oracle {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

// Software rasterizer for the GPU's command words on a 1024x512 VRAM of 16-bit pixels.
class Gpu {
public:
    static constexpr int kWidth = 1024, kHeight = 512;

    Gpu() : vram(kWidth * kHeight) {}

    std::vector<u16> vram;
    bool dithering = false;  // honour the game's dither bit
    bool enabled = true;     // false: commands only change the state, nothing is drawn

    struct State {
        int clip_x0 = 0, clip_y0 = 0, clip_x1 = 1023, clip_y1 = 511;
        int off_x = 0, off_y = 0;
        u32 mode = 0;  // E1 bits: texture page, semi-transparency, depth, dither
        u32 tw_mask_x = 0, tw_mask_y = 0, tw_off_x = 0, tw_off_y = 0;
        u32 set_mask = 0, check_mask = 0;  // no padding in what snapshots hold
    } s;

    struct Counters {
        u64 polys = 0, rects = 0, lines = 0, other = 0;
    } count;

    void command(const u32* words, size_t n);  // one packet: any number of GP0 commands
    void fill(Rect r, u32 rgb);
    void upload(Rect r, const u16* pixels);
    void download(Rect r, u16* pixels) const;
    void move(Rect r, int dx, int dy);

    std::vector<u8> to_rgb(Rect r, bool rgb24 = false) const;

    std::function<void(const std::string&)> on_warning;

private:
    struct Vertex {
        int x, y, u, v, r, g, b;
    };
    struct Paint {
        bool textured = false, raw = false, semi = false, gouraud = false;
        u32 page = 0;  // E1 layout
        int clut_x = 0, clut_y = 0;
        bool dither = false;
    };
    void triangle(Vertex a, Vertex b, Vertex c, const Paint& p);
    void rectangle(int x, int y, int w, int h, int u, int v, u32 rgb, const Paint& p);
    void line(Vertex a, Vertex b, const Paint& p);
    void plot(int x, int y, int r, int g, int b, int u, int v, const Paint& p);
    u16 texel(int u, int v, const Paint& p) const;
};

std::vector<u8> encode_png(const std::vector<u8>& rgb, int width, int height);
void write_png(const std::string& path, const std::vector<u8>& rgb, int width, int height);

}  // namespace oracle
