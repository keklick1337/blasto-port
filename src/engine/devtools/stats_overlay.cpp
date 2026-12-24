#include "engine/devtools/stats_overlay.h"

#include "engine/log/sh_log.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace sh::devtools {

namespace {

[[gnu::format(printf, 1, 2)]] std::string format(const char* pattern, ...) {
    char buffer[256];
    va_list args;
    va_start(args, pattern);
    std::vsnprintf(buffer, sizeof buffer, pattern, args);
    va_end(args);
    return buffer;
}

}  // namespace

void draw_stats(frame::Renderer& r, const loop::Profiler& p, const frame::FrameStats& s, int level,
                const std::vector<std::string>& extra) {
    if (level <= 0) return;
    draw2d::Canvas& canvas = r.overlay();
    const float size = std::clamp(static_cast<float>(r.window_height()) / 45.f, 12.f, 32.f);
    std::string text = format("%.0f fps", p.fps());
    if (level >= 2) {
        text += format("  %.2f ms  worst %.2f", p.frame_ms(), p.worst_ms());
        if (r.gpu_ms() > 0.0) text += format("  gpu %.2f", r.gpu_ms());
        text += format("\n%dx%d in %dx%d", s.scene_w, s.scene_h, s.window_w, s.window_h);
        text += format("\n%u draws  %llu triangles", s.scene.draws, static_cast<unsigned long long>(s.scene.triangles));
        text += format("\n%llu textures  %.1f MB", static_cast<unsigned long long>(r.textures().count()),
                       static_cast<double>(r.textures().bytes()) / 1048576.0);
        for (const std::string& line : extra) text += "\n" + line;
    }
    if (level >= 3)
        for (const auto& section : p.sections())
            text += format("\n%*s%-*s %6.2f  peak %6.2f", section.depth * 2, "", 18 - section.depth * 2,
                           section.name.c_str(), section.ms, section.peak);

    draw2d::TextStyle style;
    style.size = size;
    style.color = draw2d::Color::rgb(0xE8F0E8);
    const auto [w, h] = canvas.measure(r.mono_font(), text, style);
    const float x = size * 0.5f, y = size * 0.5f, graph = level >= 3 ? size * 4.f : 0.f;
    canvas.rect({x - size * 0.3f, y - size * 0.2f, std::max(w, level >= 3 ? size * 20.f : 0.f) + size * 0.6f,
                 h + size * 0.4f + graph},
                {0.f, 0.f, 0.f, 0.6f});
    canvas.text(r.mono_font(), x, y, text, style);
    if (graph > 0.f && !p.history().empty()) {
        const float width = size * 20.f / static_cast<float>(p.history().size());
        const float bottom = y + h + graph;
        for (std::size_t i = 0; i < p.history().size(); ++i) {
            // A full column is 33 ms, one tick.
            const float share = std::min(p.history()[i] / 33.3f, 1.f);
            const auto color = draw2d::Color::rgb(p.history()[i] > 17.5f ? 0xE0A040 : 0x60C060);
            canvas.rect({x + static_cast<float>(i) * width, bottom - graph * 0.9f * share, width, graph * 0.9f * share},
                        color);
        }
    }
}

}  // namespace sh::devtools
