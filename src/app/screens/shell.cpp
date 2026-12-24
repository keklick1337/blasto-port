#include "app/screens/shell.h"

#include <algorithm>

namespace blasto::app {

using sh::gfx::Blend;

std::string Shell::tr(std::string_view english) const {
    const std::string key = "ui." + std::string(english);
    return services.strings.has(key) ? std::string(services.strings(key)) : std::string(english);
}

int Shell::number(std::string_view setting) const {
    const sh::config::Variable* v = services.config.find(setting);
    if (!v) return 0;
    const std::string value = v->text();
    if (value == "true" || value == "on" || value == "yes") return 1;
    return std::atoi(value.c_str());
}

std::string Shell::text(std::string_view setting) const {
    const sh::config::Variable* v = services.config.find(setting);
    return v ? v->text() : std::string{};
}

void Shell::set(std::string_view setting, int value) const { set(setting, std::to_string(value)); }
void Shell::set(std::string_view setting, std::string_view value) const { (void)services.config.set(setting, value); }

void Shell::picture(view::Scene& scene, std::string_view name, int order, bool fill_sides) const {
    picture(scene, textures.find(name), order, fill_sides);
}

void Shell::picture(view::Scene& scene, const view::Texture& texture, int order, bool fill_sides) {
    if (!texture) return;
    view::ScreenStyle style;
    style.texture = texture;
    style.order = order;
    scene.screen_sprite({.x = 0.f, .y = 0.f, .width = view::kCanvasW, .height = view::kCanvasH}, style);
    if (fill_sides && scene.canvas_left() < -1.f) {
        // The outermost column drawn out to the edge of the window, getting darker, over the picture's own dark rim.
        const view::Color near{128, 128, 128}, far{40, 40, 40};
        const auto side = [&](float inner, float outer, float u) {
            const auto height = static_cast<float>(texture.height);
            scene.screen_quad({view::CanvasVertex{outer, 0.f, u, 0.f, far}, view::CanvasVertex{inner, 0.f, u, 0.f, near},
                               view::CanvasVertex{outer, view::kCanvasH, u, height, far},
                               view::CanvasVertex{inner, view::kCanvasH, u, height, near}},
                              style);
        };
        side(1.5f, scene.canvas_left(), 1.5f);
        side(view::kCanvasW - 1.5f, scene.canvas_right(), static_cast<float>(texture.width) - 2.5f);
    }
}

void Shell::sprite(view::Scene& scene, std::string_view name, const SpriteLayout& l, Blend blend) const {
    const view::Texture texture = textures.find(name);
    if (!texture) return;
    view::ScreenStyle style;
    style.texture = texture;
    style.order = l.order;
    style.blend = blend;
    view::ScreenSprite s;
    s.x = l.x;
    s.y = l.y;
    s.width = static_cast<float>(l.w - 1);
    s.height = static_cast<float>(l.h - 1);
    const int u1 = l.u1 != l.u0 ? l.u1 : l.u0 + texture.width;
    const int v1 = l.v1 != l.v0 ? l.v1 : l.v0 + texture.height;
    s.color = {l.light, l.light, l.light};
    s.texels = {static_cast<float>(l.u0), static_cast<float>(l.v0), static_cast<float>(u1 - 1), static_cast<float>(v1 - 1)};
    scene.screen_sprite(s, style);
}

void Shell::sprite_frame(view::Scene& scene, std::string_view name, const SpriteLayout& l, int frame) const {
    const view::Texture texture = textures.find(name);
    if (!texture) return;
    const int rows = std::max<int>(l.u0, 1), columns = std::max<int>(l.v0, 1);
    const int w = texture.width / columns, h = texture.height / rows;
    SpriteLayout part = l;
    part.u0 = static_cast<short>((frame % columns) * w);
    part.v0 = static_cast<short>((frame / columns) * h);
    part.u1 = static_cast<short>(part.u0 + w);
    part.v1 = static_cast<short>(part.v0 + h);
    sprite(scene, name, part);
}

void Shell::highlight(view::Scene& scene, int x, int y, int width, int height, int order) {
    const auto box = [&](int grow_x, int grow_y, std::uint8_t light) {
        view::ScreenStyle style;
        style.blend = Blend::AddQuarter;
        style.order = order;
        scene.screen_rect(static_cast<float>(x - grow_x), static_cast<float>(y - grow_y),
                          static_cast<float>(width + 2 * grow_x), static_cast<float>(height + 2 * grow_y),
                          {light, light, light}, style);
    };
    box(4, 2, 128);
    box(2, 1, 255);
}

bool Fade::in() {
    level_ -= kStep;
    if (level_ >= 0) return false;
    level_ = 0;
    return true;
}

bool Fade::out() {
    level_ += kStep;
    if (level_ < 256) return false;
    level_ = 255;
    return true;
}

void Fade::draw(view::Scene& scene) const {
    if (level_ <= 0) return;
    const auto v = static_cast<std::uint8_t>(std::min(level_, 255));
    scene.screen_fill({v, v, v}, Blend::Subtract, 0);
}

}  // namespace blasto::app
