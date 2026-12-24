#include "gpu.h"

#include <algorithm>
#include <format>

namespace oracle {
namespace {

s32 sign11(u32 v) { return static_cast<s32>(v << 21) >> 21; }

constexpr int kDither[4][4] = {{-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2}};

u16 blend(u16 back, u16 front, u32 mode) {
    int out = 0;
    for (int i = 0; i < 3; i++) {
        int b = back >> (i * 5) & 31, f = front >> (i * 5) & 31, c = 0;
        switch (mode) {
            case 0:
                c = (b + f) >> 1;
                break;
            case 1:
                c = std::min(b + f, 31);
                break;
            case 2:
                c = std::max(b - f, 0);
                break;
            case 3:
                c = std::min(b + (f >> 2), 31);
                break;
        }
        out |= c << (i * 5);
    }
    return static_cast<u16>(out);
}

}  // namespace

u16 Gpu::texel(int u, int v, const Paint& p) const {
    u = (u & ~static_cast<int>(s.tw_mask_x * 8)) | static_cast<int>((s.tw_off_x & s.tw_mask_x) * 8);
    v = (v & ~static_cast<int>(s.tw_mask_y * 8)) | static_cast<int>((s.tw_off_y & s.tw_mask_y) * 8);
    u &= 255;
    v &= 255;
    int px = static_cast<int>(p.page & 15) * 64, py = (p.page & 16) ? 256 : 0;
    const u16* row = &vram[static_cast<size_t>((py + v) & 511) * kWidth];
    const u16* clut = &vram[static_cast<size_t>(p.clut_y) * kWidth];
    switch (p.page >> 7 & 3) {
        case 0:
            return clut[(p.clut_x + (row[(px + u / 4) & 1023] >> ((u & 3) * 4) & 15)) & 1023];
        case 1:
            return clut[(p.clut_x + (row[(px + u / 2) & 1023] >> ((u & 1) * 8) & 255)) & 1023];
        default:
            return row[(px + u) & 1023];
    }
}

void Gpu::plot(int x, int y, int r, int g, int b, int u, int v, const Paint& p) {
    u16& dst = vram[static_cast<size_t>(y) * kWidth + static_cast<size_t>(x)];
    if (s.check_mask && (dst & 0x8000)) return;
    int d = p.dither ? kDither[y & 3][x & 3] : 0;
    int c[3] = {r, g, b};
    u16 out = 0;
    bool semi = p.semi;
    if (p.textured) {
        u16 t = texel(u, v, p);
        if (t == 0) return;
        semi = semi && (t & 0x8000);
        if (p.raw) {
            out = t;
        } else {
            for (int i = 0; i < 3; i++) {
                int m = (((t >> (i * 5) & 31) * c[i]) >> 4) + d;
                out |= static_cast<u16>(std::clamp(m >> 3, 0, 31) << (i * 5));
            }
            out |= t & 0x8000;
        }
    } else {
        for (int i = 0; i < 3; i++) out |= static_cast<u16>(std::clamp((c[i] + d) >> 3, 0, 31) << (i * 5));
    }
    if (semi) out = static_cast<u16>(blend(dst, out, p.page >> 5 & 3) | (out & 0x8000));
    if (s.set_mask) out |= 0x8000;
    dst = out;
}

void Gpu::triangle(Vertex a, Vertex b, Vertex c, const Paint& p) {
    int min_x = std::min({a.x, b.x, c.x}), max_x = std::max({a.x, b.x, c.x});
    int min_y = std::min({a.y, b.y, c.y}), max_y = std::max({a.y, b.y, c.y});
    if (max_x - min_x >= 1024 || max_y - min_y >= 512) return;
    s64 area = static_cast<s64>(b.x - a.x) * (c.y - a.y) - static_cast<s64>(c.x - a.x) * (b.y - a.y);
    if (area == 0) return;
    if (area < 0) {
        std::swap(b, c);
        area = -area;
    }
    int x0 = std::max(min_x, s.clip_x0), x1 = std::min(max_x, s.clip_x1);
    int y0 = std::max(min_y, s.clip_y0), y1 = std::min(max_y, s.clip_y1);
    if (x0 > x1 || y0 > y1) return;

    // Edge functions with the top-left rule: right and lower edges are not drawn.
    struct Edge {
        s64 dx, dy, value;
    };
    auto edge = [&](const Vertex& p0, const Vertex& p1) {
        s64 dx = p1.x - p0.x, dy = p1.y - p0.y;
        s64 value = dx * (y0 - p0.y) - dy * (x0 - p0.x);
        bool top_left = dy < 0 || (dy == 0 && dx > 0);
        return Edge{dx, dy, top_left ? value : value - 1};
    };
    Edge e[3] = {edge(a, b), edge(b, c), edge(c, a)};

    // Attributes in 1/4096 with half a unit added, as gradients over the plane.
    struct Slope {
        s64 value, dx, dy;
    };
    auto slope = [&](int Vertex::* m) {
        s64 d1 = b.*m - a.*m, d2 = c.*m - a.*m;
        s64 dx = (d1 * (c.y - a.y) - d2 * (b.y - a.y)) * 4096 / area;
        s64 dy = (d2 * (b.x - a.x) - d1 * (c.x - a.x)) * 4096 / area;
        return Slope{static_cast<s64>(a.*m) * 4096 + 2048 + dx * (x0 - a.x) + dy * (y0 - a.y), dx, dy};
    };
    Slope at[5]{};
    if (p.gouraud) {
        at[0] = slope(&Vertex::r);
        at[1] = slope(&Vertex::g);
        at[2] = slope(&Vertex::b);
    }
    if (p.textured) {
        at[3] = slope(&Vertex::u);
        at[4] = slope(&Vertex::v);
    }
    for (int y = y0; y <= y1; y++) {
        s64 w0 = e[0].value, w1 = e[1].value, w2 = e[2].value;
        s64 r = at[0].value, g = at[1].value, bl = at[2].value, u = at[3].value, v = at[4].value;
        for (int x = x0; x <= x1; x++) {
            if ((w0 | w1 | w2) >= 0) {
                auto c8 = [](s64 k) { return static_cast<int>(std::clamp<s64>(k >> 12, 0, 255)); };
                if (p.gouraud) {
                    plot(x, y, c8(r), c8(g), c8(bl), static_cast<int>(u >> 12), static_cast<int>(v >> 12), p);
                } else {
                    plot(x, y, a.r, a.g, a.b, static_cast<int>(u >> 12), static_cast<int>(v >> 12), p);
                }
            }
            w0 -= e[0].dy;
            w1 -= e[1].dy;
            w2 -= e[2].dy;
            r += at[0].dx;
            g += at[1].dx;
            bl += at[2].dx;
            u += at[3].dx;
            v += at[4].dx;
        }
        for (Edge& k : e) k.value += k.dx;
        for (Slope& k : at) k.value += k.dy;
    }
}

void Gpu::rectangle(int x, int y, int w, int h, int u, int v, u32 rgb, const Paint& p) {
    int r = static_cast<int>(rgb & 255), g = static_cast<int>(rgb >> 8 & 255), b = static_cast<int>(rgb >> 16 & 255);
    for (int j = std::max(0, s.clip_y0 - y); j < h && y + j <= s.clip_y1; j++) {
        for (int i = std::max(0, s.clip_x0 - x); i < w && x + i <= s.clip_x1; i++)
            plot(x + i, y + j, r, g, b, u + i, v + j, p);
    }
}

void Gpu::line(Vertex a, Vertex b, const Paint& p) {
    int dx = b.x - a.x, dy = b.y - a.y;
    if (std::abs(dx) >= 1024 || std::abs(dy) >= 512) return;
    int n = std::max(std::abs(dx), std::abs(dy));
    for (int i = 0; i <= n; i++) {
        auto mix = [&](int from, int to) {
            return n == 0
                       ? from
                       : static_cast<int>(
                             (static_cast<s64>(from) * 4096 + 2048 + static_cast<s64>(to - from) * 4096 * i / n) >> 12);
        };
        int x = mix(a.x, b.x), y = mix(a.y, b.y);
        if (x < s.clip_x0 || x > s.clip_x1 || y < s.clip_y0 || y > s.clip_y1) continue;
        plot(x, y, mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), 0, 0, p);
    }
}

void Gpu::command(const u32* w, size_t n) {
    size_t i = 0;
    while (i < n) {
        u32 cmd = w[i] >> 24;
        auto need = [&](size_t k) {
            if (i + k <= n) return true;
            if (on_warning) on_warning(std::format("short GPU command {:02X} ({} of {} words)", cmd, n - i, k));
            i = n;
            return false;
        };
        if (cmd == 0 || cmd == 1) {
            i++;
        } else if (cmd == 2) {
            if (!need(3)) return;
            fill({static_cast<int>(w[i + 1] & 0x3F0), static_cast<int>(w[i + 1] >> 16 & 0x1FF),
                  static_cast<int>(((w[i + 2] & 0x3FF) + 15) & ~15u), static_cast<int>(w[i + 2] >> 16 & 0x1FF)},
                 w[i]);
            i += 3;
        } else if (cmd >= 0x20 && cmd < 0x40) {
            bool gouraud = cmd & 0x10, quad = cmd & 8, tex = cmd & 4;
            size_t corners = quad ? 4 : 3;
            size_t words = corners * (1 + gouraud + tex) + !gouraud;
            if (!need(words)) return;
            count.polys++;
            Paint p;
            p.gouraud = gouraud;
            p.textured = tex;
            p.semi = cmd & 2;
            p.raw = tex && (cmd & 1);
            p.page = s.mode;
            Vertex v[4]{};
            size_t k = i;
            u32 rgb = w[k];
            for (size_t c = 0; c < corners; c++) {
                if (c == 0 || gouraud) rgb = w[k++];
                v[c].r = static_cast<int>(rgb & 255);
                v[c].g = static_cast<int>(rgb >> 8 & 255);
                v[c].b = static_cast<int>(rgb >> 16 & 255);
                v[c].x = sign11(w[k]) + s.off_x;
                v[c].y = sign11(w[k] >> 16) + s.off_y;
                k++;
                if (tex) {
                    v[c].u = static_cast<int>(w[k] & 255);
                    v[c].v = static_cast<int>(w[k] >> 8 & 255);
                    if (c == 0) {
                        p.clut_x = static_cast<int>(w[k] >> 16 & 0x3F) * 16;
                        p.clut_y = static_cast<int>(w[k] >> 22 & 0x1FF);
                    }
                    if (c == 1) s.mode = (s.mode & ~0x9FFu) | (w[k] >> 16 & 0x9FF);
                    k++;
                }
            }
            p.page = s.mode;
            p.dither = dithering && (s.mode & 0x200) && (gouraud || (tex && !p.raw));
            if (enabled) {
                triangle(v[0], v[1], v[2], p);
                if (quad) triangle(v[1], v[2], v[3], p);
            }
            i += words;
        } else if (cmd >= 0x40 && cmd < 0x60) {
            bool gouraud = cmd & 0x10, poly = cmd & 8;
            if (!need(gouraud ? 4 : 3)) return;
            count.lines++;
            Paint p;
            p.gouraud = gouraud;
            p.semi = cmd & 2;
            p.page = s.mode;
            p.dither = dithering && (s.mode & 0x200);
            size_t k = i;
            u32 rgb = w[k++];
            auto vertex = [&](u32 xy) {
                return Vertex{sign11(xy) + s.off_x,
                              sign11(xy >> 16) + s.off_y,
                              0,
                              0,
                              static_cast<int>(rgb & 255),
                              static_cast<int>(rgb >> 8 & 255),
                              static_cast<int>(rgb >> 16 & 255)};
            };
            Vertex prev = vertex(w[k++]);
            for (int c = 1; k < n; c++) {
                if (poly && c > 1 && (w[k] & 0xF000F000) == 0x50005000) {
                    k++;
                    break;
                }
                if (gouraud) rgb = w[k++];
                if (k >= n) break;
                Vertex next = vertex(w[k++]);
                if (enabled) line(prev, next, p);
                prev = next;
                if (!poly) break;
            }
            i = k;
        } else if (cmd >= 0x60 && cmd < 0x80) {
            bool tex = cmd & 4;
            u32 size = cmd >> 3 & 3;
            size_t words = 2 + tex + (size == 0);
            if (!need(words)) return;
            count.rects++;
            Paint p;
            p.textured = tex;
            p.semi = cmd & 2;
            p.raw = tex && (cmd & 1);
            p.page = s.mode;
            int x = sign11(w[i + 1]) + s.off_x, y = sign11(w[i + 1] >> 16) + s.off_y, u = 0, v = 0;
            if (tex) {
                u = static_cast<int>(w[i + 2] & 255);
                v = static_cast<int>(w[i + 2] >> 8 & 255);
                p.clut_x = static_cast<int>(w[i + 2] >> 16 & 0x3F) * 16;
                p.clut_y = static_cast<int>(w[i + 2] >> 22 & 0x1FF);
            }
            int ww = 0, hh = 0;
            if (size == 0) {
                ww = static_cast<int>(w[i + 2 + tex] & 0x3FF);
                hh = static_cast<int>(w[i + 2 + tex] >> 16 & 0x1FF);
            } else {
                ww = hh = size == 1 ? 1 : size == 2 ? 8 : 16;
            }
            if (enabled) rectangle(x, y, ww, hh, u, v, w[i], p);
            i += words;
        } else if (cmd >= 0x80 && cmd < 0xA0) {
            if (!need(4)) return;
            count.other++;
            move({static_cast<int>(w[i + 1] & 0x3FF), static_cast<int>(w[i + 1] >> 16 & 0x1FF),
                  static_cast<int>(((w[i + 3] - 1) & 0x3FF) + 1),
                  static_cast<int>((((w[i + 3] >> 16) - 1) & 0x1FF) + 1)},
                 static_cast<int>(w[i + 2] & 0x3FF), static_cast<int>(w[i + 2] >> 16 & 0x1FF));
            i += 4;
        } else if (cmd >= 0xA0 && cmd < 0xC0) {
            if (!need(3)) return;
            count.other++;
            Rect r{static_cast<int>(w[i + 1] & 0x3FF), static_cast<int>(w[i + 1] >> 16 & 0x1FF),
                   static_cast<int>(((w[i + 2] - 1) & 0x3FF) + 1),
                   static_cast<int>((((w[i + 2] >> 16) - 1) & 0x1FF) + 1)};
            size_t words = static_cast<size_t>(r.w * r.h + 1) / 2;
            if (!need(3 + words)) return;
            upload(r, reinterpret_cast<const u16*>(w + i + 3));
            i += 3 + words;
        } else {
            u32 v = w[i];
            switch (cmd) {
                case 0xE1:
                    s.mode = v & 0x3FFF;
                    break;
                case 0xE2:
                    s.tw_mask_x = v & 31;
                    s.tw_mask_y = v >> 5 & 31;
                    s.tw_off_x = v >> 10 & 31;
                    s.tw_off_y = v >> 15 & 31;
                    break;
                case 0xE3:
                    s.clip_x0 = static_cast<int>(v & 0x3FF);
                    s.clip_y0 = static_cast<int>(v >> 10 & 0x1FF);
                    break;
                case 0xE4:
                    s.clip_x1 = static_cast<int>(v & 0x3FF);
                    s.clip_y1 = static_cast<int>(v >> 10 & 0x1FF);
                    break;
                case 0xE5:
                    s.off_x = sign11(v);
                    s.off_y = sign11(v >> 11);
                    break;
                case 0xE6:
                    s.set_mask = v & 1;
                    s.check_mask = v & 2;
                    break;
                default:
                    if (on_warning && cmd != 0x1F) on_warning(std::format("unknown GPU command {:08X}", v));
                    break;
            }
            i++;
        }
    }
}

void Gpu::fill(Rect r, u32 rgb) {
    u16 c = static_cast<u16>((rgb >> 3 & 31) | (rgb >> 11 & 31) << 5 | (rgb >> 19 & 31) << 10);
    if (!enabled) return;
    for (int y = 0; y < r.h; y++) {
        for (int x = 0; x < r.w; x++)
            vram[static_cast<size_t>((r.y + y) & 511) * kWidth + static_cast<size_t>((r.x + x) & 1023)] = c;
    }
}

void Gpu::upload(Rect r, const u16* pixels) {
    for (int y = 0; y < r.h; y++) {
        for (int x = 0; x < r.w; x++) {
            u16 c = *pixels++;
            u16& dst = vram[static_cast<size_t>((r.y + y) & 511) * kWidth + static_cast<size_t>((r.x + x) & 1023)];
            if (s.check_mask && (dst & 0x8000)) continue;
            dst = static_cast<u16>(c | (s.set_mask ? 0x8000 : 0));
        }
    }
}

void Gpu::download(Rect r, u16* pixels) const {
    for (int y = 0; y < r.h; y++) {
        for (int x = 0; x < r.w; x++)
            *pixels++ = vram[static_cast<size_t>((r.y + y) & 511) * kWidth + static_cast<size_t>((r.x + x) & 1023)];
    }
}

void Gpu::move(Rect r, int dx, int dy) {
    std::vector<u16> tmp(static_cast<size_t>(r.w * r.h));
    download(r, tmp.data());
    upload({dx, dy, r.w, r.h}, tmp.data());
}

std::vector<u8> Gpu::to_rgb(Rect r, bool rgb24) const {
    std::vector<u8> out;
    out.reserve(static_cast<size_t>(r.w * r.h * 3));
    for (int y = 0; y < r.h; y++) {
        const u16* row = &vram[static_cast<size_t>((r.y + y) & 511) * kWidth];
        for (int x = 0; x < r.w; x++) {
            if (rgb24) {
                for (int c = 0; c < 3; c++) {
                    int byte = r.x * 2 + x * 3 + c;
                    out.push_back(static_cast<u8>(row[(byte / 2) & 1023] >> ((byte & 1) * 8)));
                }
            } else {
                u16 p = row[(r.x + x) & 1023];
                for (int c = 0; c < 3; c++) {
                    int v = p >> (c * 5) & 31;
                    out.push_back(static_cast<u8>(v << 3 | v >> 2));
                }
            }
        }
    }
    return out;
}

}  // namespace oracle
