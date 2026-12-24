#include "render/draw2d/canvas.h"

#include "engine/log/sh_log.h"
#include "i18n/unicode.h"
#include "render/rhi/shaders/embedded.h"

#include <algorithm>
#include <cmath>

namespace sh::draw2d {

namespace {

rhi::Rect intersect(const rhi::Rect& a, const rhi::Rect& b) {
    const int x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y);
    const int x1 = std::min(a.x + a.w, b.x + b.w), y1 = std::min(a.y + a.h, b.y + b.h);
    return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

}  // namespace

Canvas::Canvas(rhi::Device& device, gfx::Textures& textures) : device_(device), textures_(textures) {}

Canvas::~Canvas() {
    for (const rhi::PipelineH p : pipelines_)
        if (p) device_.destroy(p);
    if (vs_) device_.destroy(vs_);
    if (fs_) device_.destroy(fs_);
    if (buffer_) device_.destroy(buffer_);
}

void Canvas::begin(int target_w, int target_h, const Rect& picture, float units_w, float units_h) {
    target_w_ = target_w;
    target_h_ = target_h;
    vertices_.clear();
    batches_.clear();
    set_picture(picture);
    scale_x_ = picture.w / std::max(units_w, 1.f);
    scale_y_ = picture.h / std::max(units_h, 1.f);
    origin_x_ = 0.f;
}

void Canvas::set_picture(const Rect& picture) {
    picture_ = picture;
    const int x0 = static_cast<int>(std::floor(picture.x)), y0 = static_cast<int>(std::floor(picture.y));
    clips_.assign(1, intersect({0, 0, target_w_, target_h_},
                               {x0, y0, static_cast<int>(std::ceil(picture.x + picture.w)) - x0,
                                static_cast<int>(std::ceil(picture.y + picture.h)) - y0}));
}

void Canvas::set_units_centered(float units_w, float units_h) {
    scale_x_ = scale_y_ = picture_.h / std::max(units_h, 1.f);
    origin_x_ = (picture_.w / scale_x_ - units_w) * 0.5f;
}

Canvas::Vertex Canvas::vertex(float x, float y, float u, float v, const Color& c) const {
    return {picture_.x + (x + origin_x_) * scale_x_, picture_.y + y * scale_y_, u, v, {c.r, c.g, c.b, c.a}};
}

void Canvas::push(gfx::TextureId texture, std::span<const Vertex> vertices, const SpriteOptions& o) {
    if (clips_.empty() || clips_.back().w <= 0 || clips_.back().h <= 0 || vertices.empty()) return;
    const Batch b{texture, o.filtering, o.blend, o.texel_blend, o.opaque,
                  clips_.back(), static_cast<std::uint32_t>(vertices_.size()), static_cast<std::uint32_t>(vertices.size())};
    vertices_.insert(vertices_.end(), vertices.begin(), vertices.end());
    if (!batches_.empty() && batches_.back().same_state(b)) batches_.back().count += b.count;
    else batches_.push_back(b);
}

void Canvas::quad(gfx::TextureId texture, const std::array<Point, 4>& p, const SpriteOptions& o) {
    const auto v = [&](int i) {
        const Point& q = p[static_cast<std::size_t>(i)];
        const Color c{q.color.r * o.color.r, q.color.g * o.color.g, q.color.b * o.color.b, q.color.a * o.color.a};
        return vertex(q.x, q.y, q.u, q.v, c);
    };
    const Vertex out[6] = {v(0), v(2), v(1), v(1), v(2), v(3)};
    push(texture, out, o);
}

void Canvas::triangles(gfx::TextureId texture, std::span<const Point> points, const SpriteOptions& o) {
    std::vector<Vertex> out;
    out.reserve(points.size());
    for (const Point& q : points.first(points.size() / 3 * 3))
        out.push_back(vertex(q.x, q.y, q.u, q.v,
                             {q.color.r * o.color.r, q.color.g * o.color.g, q.color.b * o.color.b, q.color.a * o.color.a}));
    push(texture, out, o);
}

void Canvas::rect(const Rect& r, const Color& c, gfx::Blend blend) { gradient(r, c, c, blend); }

void Canvas::gradient(const Rect& r, const Color& top, const Color& bottom, gfx::Blend blend) {
    SpriteOptions o;
    o.blend = blend;
    quad({}, {Point{r.x, r.y, 0, 0, top}, Point{r.x + r.w, r.y, 1, 0, top}, Point{r.x, r.y + r.h, 0, 1, bottom},
              Point{r.x + r.w, r.y + r.h, 1, 1, bottom}}, o);
}

void Canvas::frame(const Rect& r, float w, const Color& c) {
    rect({r.x, r.y, r.w, w}, c);
    rect({r.x, r.y + r.h - w, r.w, w}, c);
    rect({r.x, r.y + w, w, r.h - 2 * w}, c);
    rect({r.x + r.w - w, r.y + w, w, r.h - 2 * w}, c);
}

void Canvas::line(float x0, float y0, float x1, float y1, float width, const Color& c, gfx::Blend blend) {
    const float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.f) return;
    const float nx = -dy / len * width * 0.5f, ny = dx / len * width * 0.5f;
    SpriteOptions o;
    o.blend = blend;
    quad({}, {Point{x0 + nx, y0 + ny, 0, 0, c}, Point{x1 + nx, y1 + ny, 0, 0, c}, Point{x0 - nx, y0 - ny, 0, 0, c},
              Point{x1 - nx, y1 - ny, 0, 0, c}}, o);
}

void Canvas::fill(const Color& c, gfx::Blend blend) {
    rect({left(), 0.f, right() - left(), height()}, c, blend);
}

void Canvas::sprite(gfx::TextureId texture, const Rect& to, const Rect& source, const SpriteOptions& o) {
    float u0 = 0.f, v0 = 0.f, u1 = 1.f, v1 = 1.f;
    const float tw = static_cast<float>(textures_.width(texture)), th = static_cast<float>(textures_.height(texture));
    if (source.w > 0.f && source.h > 0.f && tw > 0.f && th > 0.f) {
        u0 = source.x / tw, v0 = source.y / th, u1 = (source.x + source.w) / tw, v1 = (source.y + source.h) / th;
    }
    if (o.flip_x) std::swap(u0, u1);
    if (o.flip_y) std::swap(v0, v1);
    std::array<Point, 4> p{Point{to.x, to.y, u0, v0, {}}, Point{to.x + to.w, to.y, u1, v0, {}},
                           Point{to.x, to.y + to.h, u0, v1, {}}, Point{to.x + to.w, to.y + to.h, u1, v1, {}}};
    if (o.rotation != 0.f) {
        const float cx = to.x + to.w * 0.5f, cy = to.y + to.h * 0.5f, s = std::sin(o.rotation), c = std::cos(o.rotation);
        for (Point& q : p) {
            const float dx = q.x - cx, dy = q.y - cy;
            q.x = cx + dx * c - dy * s;
            q.y = cy + dx * s + dy * c;
        }
    }
    quad(texture, p, o);
}

float Canvas::line_width(text::Font& font, std::string_view line, float size) const {
    float w = 0.f;
    for (std::size_t at = 0; at < line.size();) w += font.glyph(text::next_char(line, at), size, scale_y_).advance;
    return w;
}

std::vector<std::string> Canvas::wrap(text::Font& font, std::string_view utf8, const TextStyle& style) const {
    std::vector<std::string> lines;
    std::size_t from = 0;
    while (from <= utf8.size()) {
        const std::size_t end = std::min(utf8.find('\n', from), utf8.size());
        std::string_view rest = utf8.substr(from, end - from);
        from = end + 1;
        if (style.wrap <= 0.f) {
            lines.emplace_back(rest);
            continue;
        }
        do {
            float w = 0.f;
            std::size_t cut = rest.size(), space = std::string_view::npos, at = 0;
            char32_t before = 0;
            while (at < rest.size()) {
                const std::size_t here = at;
                const char32_t cp = text::next_char(rest, at);
                // Chinese and Japanese have no spaces: a line ends between any two characters but for punctuation.
                // Korean has them.
                const auto anywhere = [](char32_t c) { return i18n::breaks_anywhere(c) && !(c >= 0xAC00 && c <= 0xD7A3); };
                const bool between = (anywhere(cp) || anywhere(before)) &&
                                     !i18n::no_line_start(cp) && !i18n::no_line_end(before);
                if (cp == U' ' || (between && here > 0)) space = here;
                before = cp;
                w += font.glyph(cp, style.size, scale_y_).advance;
                if (w > style.wrap && here > 0) {
                    cut = space != std::string_view::npos && space > 0 ? space : here;
                    break;
                }
            }
            lines.emplace_back(rest.substr(0, cut));
            rest.remove_prefix(cut);
            while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
        } while (!rest.empty());
    }
    return lines;
}

std::array<float, 2> Canvas::measure(text::Font& font, std::string_view utf8, const TextStyle& style) const {
    const std::vector<std::string> lines = wrap(font, utf8, style);
    float w = 0.f;
    for (const std::string& l : lines) w = std::max(w, line_width(font, l, style.size));
    return {w, static_cast<float>(lines.size()) * font.line_height(style.size) * style.line_spacing};
}

float Canvas::text(text::Font& font, float x, float y, std::string_view utf8, const TextStyle& style) {
    const float step = font.line_height(style.size) * style.line_spacing;
    const float top = y;
    // Whole pixels keep the letters sharp.
    const auto snap_x = [this](float v) { return std::round((v + origin_x_) * scale_x_) / scale_x_ - origin_x_; };
    const auto snap_y = [this](float v) { return std::round(v * scale_y_) / scale_y_; };
    for (const std::string& logical : wrap(font, utf8, style)) {
        const std::string line = text::visual_order(logical);
        float left = x;
        if (style.align != Align::Left) left -= line_width(font, line, style.size) * (style.align == Align::Center ? 0.5f : 1.f);
        for (int layer = style.shadow.a > 0.f ? 0 : 1; layer < 2; ++layer) {
            const float shift = layer == 0 ? style.shadow_offset : 0.f;
            const Color& c = layer == 0 ? style.shadow : style.color;
            SpriteOptions o;
            o.color = c;
            o.blend = style.blend;
            float pen = left;
            for (std::size_t at = 0; at < line.size();) {
                const text::Glyph g = font.glyph(text::next_char(line, at), style.size, scale_y_);
                if (g.texture) {
                    const float gx = snap_x(pen + g.x) + shift, gy = snap_y(y + g.y) + shift;
                    quad(g.texture, {Point{gx, gy, g.u0, g.v0, {}}, Point{gx + g.w, gy, g.u1, g.v0, {}},
                                     Point{gx, gy + g.h, g.u0, g.v1, {}}, Point{gx + g.w, gy + g.h, g.u1, g.v1, {}}}, o);
                }
                pen += g.advance;
            }
        }
        y += step;
    }
    return y - top;
}

void Canvas::push_clip(const Rect& r) {
    const Vertex a = vertex(r.x, r.y, 0, 0, {}), b = vertex(r.x + r.w, r.y + r.h, 0, 0, {});
    const int x0 = static_cast<int>(std::floor(a.x)), y0 = static_cast<int>(std::floor(a.y));
    const rhi::Rect clip{x0, y0, static_cast<int>(std::ceil(b.x)) - x0, static_cast<int>(std::ceil(b.y)) - y0};
    clips_.push_back(clips_.empty() ? clip : intersect(clips_.back(), clip));
}

void Canvas::pop_clip() {
    if (clips_.size() > 1) clips_.pop_back();
}

bool Canvas::ensure_pipelines() {
    if (pipelines_[1]) return true;
    if (failed_) return false;
    failed_ = true;
    static constexpr std::string_view kVsBlocks[] = {"CanvasVs"}, kFsBlocks[] = {"CanvasFs"}, kSamplers[] = {"s_texture"};
    const rhi::embedded::Shader v = rhi::embedded::canvasVert(), f = rhi::embedded::canvasFrag();
    auto vs = device_.createShader({.stage = rhi::ShaderStage::Vertex, .glsl = v.glsl, .spirv = v.spirv,
                                    .uniformBlockNames = kVsBlocks, .name = "canvas.vert"});
    auto fs = device_.createShader({.stage = rhi::ShaderStage::Fragment, .glsl = f.glsl, .spirv = f.spirv,
                                    .samplerNames = kSamplers, .uniformBlockNames = kFsBlocks, .name = "canvas.frag"});
    if (!vs || !fs) {
        SH_ERR("[CANVAS] shaders: %s", (!vs ? vs.error() : fs.error()).c_str());
        return false;
    }
    vs_ = vs.value();
    fs_ = fs.value();
    static constexpr rhi::VertexAttribute kAttributes[] = {
        {0, rhi::VertexFormat::Float2, 0}, {1, rhi::VertexFormat::Float2, 8}, {2, rhi::VertexFormat::Float4, 16}};
    constexpr gfx::Blend kModes[3] = {gfx::Blend::Opaque, gfx::Blend::Alpha, gfx::Blend::Subtract};
    for (std::size_t i = 0; i < 3; ++i) {
        rhi::PipelineDesc d;
        d.vertexShader = vs_;
        d.fragmentShader = fs_;
        d.vertexLayout = {sizeof(Vertex), kAttributes};
        d.blend = gfx::blend_state(kModes[i]);
        d.name = "canvas";
        auto made = device_.createPipeline(d);
        if (!made) {
            SH_ERR("[CANVAS] pipeline: %s", made.error().c_str());
            return false;
        }
        pipelines_[i] = made.value();
    }
    failed_ = false;
    return true;
}

void Canvas::record(rhi::CommandList& cmd, rhi::TextureH target, const char* pass_name) {
    if (batches_.empty() || !target || target_w_ <= 0 || target_h_ <= 0 || !ensure_pipelines()) return;
    const std::uint32_t bytes = static_cast<std::uint32_t>(vertices_.size() * sizeof(Vertex));
    if (buffer_size_ < bytes) {
        if (buffer_) device_.destroy(buffer_);
        buffer_size_ = 0;
        auto made = device_.createBuffer({rhi::BufferUsage::Vertex, std::max(bytes * 3 / 2, 64u * 1024u), "canvas"});
        if (!made) {
            buffer_ = {};
            SH_WARN("[CANVAS] %s", made.error().c_str());
            return;
        }
        buffer_ = made.value();
        buffer_size_ = std::max(bytes * 3 / 2, 64u * 1024u);
    }
    cmd.uploadBuffer(buffer_, 0, std::as_bytes(std::span(vertices_)));

    rhi::RenderPassDesc d;
    d.name = pass_name;
    d.color.texture = target;
    d.color.load = rhi::LoadOp::Load;
    rhi::RenderPass* pass = cmd.beginRenderPass(d);
    if (!pass) return;
    pass->setViewport({0.f, 0.f, static_cast<float>(target_w_), static_cast<float>(target_h_), 0.f, 1.f});
    rhi::PipelineH bound;
    for (const Batch& b : batches_) {
        const std::size_t kind = b.blend == gfx::Blend::Opaque ? 0 : b.blend == gfx::Blend::Subtract ? 2 : 1;
        if (pipelines_[kind] != bound) {
            bound = pipelines_[kind];
            pass->bindPipeline(bound);
            pass->bindVertexBuffer(buffer_, 0);
        }
        pass->setScissor(b.scissor);
        const gfx::Textures::Binding tex = textures_.bind(b.texture, b.filtering);
        const float vs[4] = {static_cast<float>(target_w_), static_cast<float>(target_h_), tex.flipped ? 1.f : 0.f, 0.f};
        const gfx::BlendWeights w = gfx::blend_weights(b.blend);
        const float fs[4] = {w.source, w.keep, b.texel_blend ? 1.f : 0.f, b.opaque ? 1.f : 0.f};
        pass->pushUniforms(rhi::ShaderStage::Vertex, 0, std::as_bytes(std::span(vs)));
        pass->pushUniforms(rhi::ShaderStage::Fragment, 0, std::as_bytes(std::span(fs)));
        pass->bindSampler(rhi::ShaderStage::Fragment, 0, tex.texture, tex.sampler);
        pass->draw(b.count, b.first);
    }
    cmd.endRenderPass();
}

}  // namespace sh::draw2d
