#include "render/mesh3d/mesh3d.h"

#include "engine/log/sh_log.h"
#include "render/rhi/shaders/embedded.h"

#include <algorithm>
#include <cstring>

namespace sh::mesh3d {

namespace {

struct VsBlock {
    float mvp[16];
    float depth_row[4];
    float tint[4];
    float uv[4];
    float params[4];
    float ambient[4];
    float light_dir[3][4];
    float light_color[3][4];
    float fog[4];
    float sway[4];
    float far_rows[3][4];
    float glass[4];
};
struct FsBlock {
    float blend[4];
    float fog[4];
    float fog_color[4];
    float mode[4];
    float far[4];
};

template <class T>
std::span<const std::byte> bytes_of(const T& value) {
    return std::as_bytes(std::span(&value, 1));
}

gfx::Vec3 center_of(std::span<const Vertex> vertices) {
    if (vertices.empty()) return {};
    gfx::Vec3 lo{vertices[0].x, vertices[0].y, vertices[0].z}, hi = lo;
    for (const Vertex& v : vertices) {
        lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
    return (lo + hi) * 0.5f;
}

bool transparent(const Material& m) { return m.blend != gfx::Blend::Opaque; }

// The depth range each layer draws in: Front lies before World without another clear of the depth buffer.
constexpr float kFrontDepth = 0.05f;

}  // namespace

void Scene::clear() {
    draws_.clear();
    vertices_.clear();
    indices_.clear();
}

void Scene::add(MeshId mesh, const gfx::Mat4& model, const Material& material, std::uint32_t first, std::uint32_t count) {
    if (!mesh || count == 0) return;
    draws_.push_back({mesh, first, count, 0, model, {}, material});
}

void Scene::add_dynamic(std::span<const Vertex> triangles, const Material& material, const gfx::Mat4& model) {
    const std::size_t count = triangles.size() / 3 * 3;
    if (count == 0) return;
    Draw d{{}, static_cast<std::uint32_t>(indices_.size()), static_cast<std::uint32_t>(count),
           static_cast<std::int32_t>(vertices_.size()), model, center_of(triangles), material};
    vertices_.insert(vertices_.end(), triangles.begin(), triangles.begin() + static_cast<std::ptrdiff_t>(count));
    for (std::uint32_t i = 0; i < count; ++i) indices_.push_back(i);
    draws_.push_back(d);
}

void Scene::add_dynamic(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices,
                        const Material& material, const gfx::Mat4& model) {
    const std::size_t count = indices.size() / 3 * 3;
    if (count == 0 || vertices.empty()) return;
    for (const std::uint32_t i : indices.first(count))
        if (i >= vertices.size()) return;
    draws_.push_back({{}, static_cast<std::uint32_t>(indices_.size()), static_cast<std::uint32_t>(count),
                      static_cast<std::int32_t>(vertices_.size()), model, center_of(vertices), material});
    vertices_.insert(vertices_.end(), vertices.begin(), vertices.end());
    indices_.insert(indices_.end(), indices.begin(), indices.begin() + static_cast<std::ptrdiff_t>(count));
}

void Scene::add_billboard(gfx::Vec3 center, gfx::Vec3 right, gfx::Vec3 up, std::array<float, 4> uv,
                          std::array<std::uint8_t, 4> rgba, const Material& material) {
    const auto corner = [&](gfx::Vec3 p, float u, float v) {
        Vertex out;
        out.x = p.x, out.y = p.y, out.z = p.z;
        out.u = u, out.v = v;
        out.rgba = rgba;
        return out;
    };
    const Vertex quad[4] = {
        corner(center - right - up, uv[0], uv[3]),
        corner(center + right - up, uv[2], uv[3]),
        corner(center - right + up, uv[0], uv[1]),
        corner(center + right + up, uv[2], uv[1]),
    };
    constexpr std::uint32_t kIndices[6] = {0, 1, 2, 2, 1, 3};
    add_dynamic(quad, kIndices, material);
}

Renderer::Renderer(rhi::Device& device, gfx::Textures& textures) : device_(device), textures_(textures) {}

Renderer::~Renderer() {
    for (auto& [id, m] : meshes_) {
        device_.destroy(m.vertices);
        device_.destroy(m.indices);
    }
    for (const rhi::BufferH b : doomed_) device_.destroy(b);
    for (auto& [key, p] : pipelines_) device_.destroy(p);
    if (dynamic_vertices_.buffer) device_.destroy(dynamic_vertices_.buffer);
    if (dynamic_indices_.buffer) device_.destroy(dynamic_indices_.buffer);
    if (vs_) device_.destroy(vs_);
    if (fs_) device_.destroy(fs_);
}

MeshId Renderer::create_mesh(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices, bool dynamic) {
    const std::size_t count = indices.size() / 3 * 3;
    if (vertices.empty() || count == 0) return {};
    for (const std::uint32_t i : indices.first(count)) {
        if (i >= vertices.size()) {
            SH_WARN("[MESH] index %u of %zu vertices", i, vertices.size());
            return {};
        }
    }
    Mesh m;
    auto vb = device_.createBuffer({rhi::BufferUsage::Vertex, static_cast<std::uint32_t>(vertices.size_bytes()), "mesh vertices"});
    if (!vb) {
        SH_WARN("[MESH] %s", vb.error().c_str());
        return {};
    }
    auto ib = device_.createBuffer({rhi::BufferUsage::Index, static_cast<std::uint32_t>(count * 4), "mesh indices"});
    if (!ib) {
        device_.destroy(vb.value());
        SH_WARN("[MESH] %s", ib.error().c_str());
        return {};
    }
    m.vertices = vb.value();
    m.indices = ib.value();
    m.vertex_count = static_cast<std::uint32_t>(vertices.size());
    m.index_count = static_cast<std::uint32_t>(count);
    m.center = center_of(vertices);
    m.pending_vertices.assign(vertices.begin(), vertices.end());
    m.pending_indices.assign(indices.begin(), indices.begin() + static_cast<std::ptrdiff_t>(count));
    m.dynamic = dynamic;
    const MeshId id{next_++};
    meshes_.emplace(id.value, std::move(m));
    dirty_.push_back(id.value);
    return id;
}

MeshId Renderer::create_mesh(std::span<const Vertex> triangles) {
    std::vector<std::uint32_t> indices(triangles.size());
    for (std::uint32_t i = 0; i < indices.size(); ++i) indices[i] = i;
    return create_mesh(triangles, indices);
}

void Renderer::update_mesh(MeshId id, std::span<const Vertex> vertices) {
    const auto it = meshes_.find(id.value);
    if (it == meshes_.end() || vertices.empty() || vertices.size() > it->second.vertex_count) return;
    it->second.center = center_of(vertices);
    it->second.pending_vertices.assign(vertices.begin(), vertices.end());
    dirty_.push_back(id.value);
}

void Renderer::destroy_mesh(MeshId id) {
    const auto it = meshes_.find(id.value);
    if (it == meshes_.end()) return;
    doomed_.push_back(it->second.vertices);
    doomed_.push_back(it->second.indices);
    meshes_.erase(it);
}

void Renderer::flush(rhi::CommandList& cmd) {
    for (const std::uint32_t id : dirty_) {
        const auto it = meshes_.find(id);
        if (it == meshes_.end()) continue;
        Mesh& m = it->second;
        if (!m.pending_vertices.empty()) cmd.uploadBuffer(m.vertices, 0, std::as_bytes(std::span(m.pending_vertices)));
        if (!m.pending_indices.empty()) cmd.uploadBuffer(m.indices, 0, std::as_bytes(std::span(m.pending_indices)));
        m.pending_vertices = {};
        m.pending_indices = {};
    }
    dirty_.clear();
    for (const rhi::BufferH b : doomed_) device_.destroy(b);
    doomed_.clear();
}

bool Renderer::ensure_shaders() {
    if (vs_ && fs_) return true;
    if (failed_) return false;
    static constexpr std::string_view kVsBlocks[] = {"MeshVs"}, kFsBlocks[] = {"MeshFs"}, kSamplers[] = {"s_texture"};
    const rhi::embedded::Shader v = rhi::embedded::meshVert(), f = rhi::embedded::meshFrag();
    auto vs = device_.createShader({.stage = rhi::ShaderStage::Vertex, .glsl = v.glsl, .spirv = v.spirv,
                                    .uniformBlockNames = kVsBlocks, .name = "mesh.vert"});
    auto fs = device_.createShader({.stage = rhi::ShaderStage::Fragment, .glsl = f.glsl, .spirv = f.spirv,
                                    .samplerNames = kSamplers, .uniformBlockNames = kFsBlocks, .name = "mesh.frag"});
    if (!vs || !fs) {
        failed_ = true;
        SH_ERR("[MESH] shaders: %s", (!vs ? vs.error() : fs.error()).c_str());
        return false;
    }
    vs_ = vs.value();
    fs_ = fs.value();
    return true;
}

rhi::PipelineH Renderer::pipeline(const Material& m, const gfx::Target& target, bool depth, Share share) {
    const bool test = depth && m.depth_test && target.has_depth();
    const bool write = depth && target.has_depth() && m.depth_write.value_or(!transparent(m));
    const bool wire = m.wireframe || wireframe_;
    int blend = m.blend == gfx::Blend::Opaque ? 0 : m.blend == gfx::Blend::Subtract ? 2 : 1;
    if (share != Share::None && blend == 0) blend = 1;  // only into the share
    const std::uint32_t key = static_cast<std::uint32_t>(blend) | (test ? 4u : 0u) | (write ? 8u : 0u) |
                              static_cast<std::uint32_t>(m.cull) << 4 | (wire ? 64u : 0u) |
                              (target.has_depth() ? 128u : 0u) | static_cast<std::uint32_t>(target.format()) << 8 |
                              static_cast<std::uint32_t>(share) << 16;
    if (const auto it = pipelines_.find(key); it != pipelines_.end()) return it->second;
    static constexpr rhi::VertexAttribute kAttributes[] = {
        {0, rhi::VertexFormat::Float3, 0},
        {1, rhi::VertexFormat::Float2, 12},
        {2, rhi::VertexFormat::UByte4Norm, 20},
        {3, rhi::VertexFormat::Byte4, 24},
    };
    rhi::PipelineDesc d;
    d.vertexShader = vs_;
    d.fragmentShader = fs_;
    d.vertexLayout = {sizeof(Vertex), kAttributes};
    d.blend = gfx::blend_state(blend == 1 ? gfx::Blend::Alpha : m.blend);
    if (share != Share::None) {
        // The nearest layer first: each takes its part of what is left of the background.
        d.blend.srcColor = rhi::BlendFactor::DstAlpha;
        d.blend.dstColor = rhi::BlendFactor::One;
        d.blend.srcAlpha = share == Share::Close ? rhi::BlendFactor::One : rhi::BlendFactor::Zero;
        d.blend.dstAlpha = rhi::BlendFactor::OneMinusSrcAlpha;
    }
    d.depthStencil.depthTest = test || write;
    d.depthStencil.depthWrite = write;
    d.depthStencil.depthCompare = test ? rhi::CompareOp::LessEqual : rhi::CompareOp::Always;
    d.cull = m.cull;
    d.wireframe = wire;
    d.colorFormat = target.format();
    d.hasDepthStencil = target.has_depth();
    d.name = "mesh";
    auto made = device_.createPipeline(d);
    if (!made) {
        SH_ERR("[MESH] pipeline: %s", made.error().c_str());
        return pipelines_[key] = {};
    }
    return pipelines_[key] = made.value();
}

bool Renderer::upload(rhi::CommandList& cmd, GrowBuffer& to, rhi::BufferUsage usage, std::span<const std::byte> data) {
    if (data.empty()) return true;
    if (to.size < data.size()) {
        if (to.buffer) doomed_.push_back(to.buffer);
        to = {};
        const auto size = static_cast<std::uint32_t>(std::max<std::size_t>(data.size() * 3 / 2, 64 * 1024));
        auto made = device_.createBuffer({usage, size, "dynamic geometry"});
        if (!made) {
            SH_WARN("[MESH] %s", made.error().c_str());
            return false;
        }
        to = {made.value(), size};
    }
    cmd.uploadBuffer(to.buffer, 0, data);
    return true;
}

void Renderer::draw(rhi::CommandList& cmd, gfx::Target& target, const Camera& camera, const Scene& scene,
                    std::optional<std::array<float, 4>> clear, rhi::Rect viewport) {
    if (!target.valid()) return;
    const bool ready = ensure_shaders();
    const bool fades = ready && static_cast<bool>(scene.far_fade);
    if (fades && !whole_) {
        std::array<Vertex, 3> corners;
        corners[0].x = corners[0].y = corners[1].y = corners[2].x = -1.f;
        corners[1].x = corners[2].y = 3.f;
        for (Vertex& v : corners) v.rgba = {255, 255, 255, 255};
        whole_ = create_mesh(corners);
    }
    flush(cmd);
    const bool dynamic = ready && upload(cmd, dynamic_vertices_, rhi::BufferUsage::Vertex, std::as_bytes(std::span(scene.vertices_))) &&
                         upload(cmd, dynamic_indices_, rhi::BufferUsage::Index, std::as_bytes(std::span(scene.indices_)));

    enum Group : int { kBackground, kWorld, kWorldBlended, kFront, kFrontBlended };
    struct Item {
        const Scene::Draw* draw;
        int group;
        float distance;  // eye depth of the centre
        std::uint32_t texture;
    };
    std::vector<Item> items, background;
    items.reserve(scene.draws_.size() + 2);
    for (const Scene::Draw& d : scene.draws_) {
        gfx::Vec3 center = d.center;
        if (d.mesh) {
            const auto it = meshes_.find(d.mesh.value);
            if (it == meshes_.end()) continue;
            center = it->second.center;
        } else if (!dynamic) {
            continue;
        }
        if (d.material.layer == Layer::Background) {
            background.push_back({&d, kBackground, 0.f, 0});
            continue;
        }
        const int group = (d.material.layer == Layer::Front ? kFront : kWorld) + (transparent(d.material) ? 1 : 0);
        const float distance = d.material.sort_depth.value_or(-camera.view.point(d.model.point(center)).z) -
                               d.material.sort_offset;
        items.push_back({&d, group, distance, d.material.texture.value});
    }
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        if (a.group != b.group) return a.group < b.group;
        if (a.group == kWorldBlended || a.group == kFrontBlended) return a.distance > b.distance;
        return a.texture < b.texture;
    });
    // A layer that takes light away can only be drawn over what it takes it from.
    const bool behind_first = fades && std::ranges::any_of(background, [](const Item& i) {
        return i.draw->material.blend == gfx::Blend::Subtract;
    });
    Scene::Draw empty, behind;
    const Scene::Draw* last = nullptr;  // of the background
    if (fades && !behind_first) {
        // The background comes after what fades into it, its nearest layer first and the clear colour last.
        std::reverse(background.begin(), background.end());
        empty.mesh = whole_, empty.count = 3;
        empty.material.layer = Layer::Background;
        empty.material.fog = false;
        empty.material.color_scale = ColorScale::Full255;
        empty.material.tint = {0.f, 0.f, 0.f, 1.f};
        behind = empty;
        std::copy(scene.far_fade.behind.begin(), scene.far_fade.behind.end(), behind.material.tint.begin());
        const auto covers = [](const Item& i) {
            return i.draw->material.covers_all && i.draw->material.blend == gfx::Blend::Opaque;
        };
        if (background.empty() || !covers(background.back())) background.push_back({&behind, kBackground, 0.f, 0});
        last = background.back().draw;
        const auto after = std::find_if(items.begin(), items.end(), [](const Item& i) { return i.group > kWorld; });
        items.insert(after, background.begin(), background.end());
        // What the target holds of this part has no share of a background yet.
        if (!clear) items.insert(items.begin(), {&empty, kBackground, 0.f, 0});
        else clear = {0.f, 0.f, 0.f, 1.f};
    } else {
        items.insert(items.begin(), background.begin(), background.end());
    }

    rhi::RenderPass* pass = target.begin(cmd, clear);
    if (!pass) return;
    if (viewport.w <= 0 || viewport.h <= 0) viewport = {0, 0, target.width(), target.height()};
    rhi::Viewport vp{static_cast<float>(viewport.x), static_cast<float>(viewport.y), static_cast<float>(viewport.w),
                     static_cast<float>(viewport.h), kFrontDepth, 1.f};
    pass->setViewport(vp);
    pass->setScissor(viewport);

    rhi::PipelineH bound;
    std::uint32_t bound_mesh = ~0u;
    bool front = false;
    if (ready) {
        for (const Item& item : items) {
            const Scene::Draw& d = *item.draw;
            const Material& m = d.material;
            const Share share = !fades || behind_first || item.group != kBackground || &d == &empty ? Share::None
                                : &d == last                                        ? Share::Close
                                                                                    : Share::Fill;
            Material over = m;
            if (behind_first && item.group == kWorld) {
                over.blend = gfx::Blend::Alpha;
                over.depth_write = m.depth_write.value_or(true);
            }
            const rhi::PipelineH p = pipeline(over, target, item.group != kBackground, share);
            if (!p) continue;
            if (p != bound) {
                pass->bindPipeline(p);
                bound = p;
            }
            if (item.group >= kFront && !front) {
                front = true;
                vp.minDepth = 0.f;
                vp.maxDepth = kFrontDepth;
                pass->setViewport(vp);
            }
            gfx::Mat4 view = camera.view;
            if (item.group == kBackground) view.at(0, 3) = view.at(1, 3) = view.at(2, 3) = 0.f;  // the sky is never reached
            const gfx::Mat4 eye = view * d.model;
            const gfx::Mat4 mvp = &d == &empty || &d == &behind ? gfx::Mat4{} : camera.projection * eye;

            VsBlock vs{};
            std::copy(mvp.m.begin(), mvp.m.end(), vs.mvp);
            for (int c = 0; c < 4; ++c) vs.depth_row[c] = -eye.at(2, c);
            std::copy(m.tint.begin(), m.tint.end(), vs.tint);
            const gfx::Textures::Binding tex = textures_.bind(m.texture, m.filtering);
            vs.uv[0] = m.uv_scale[0];
            vs.uv[1] = tex.flipped ? -m.uv_scale[1] : m.uv_scale[1];
            vs.uv[2] = m.uv_offset[0];
            vs.uv[3] = tex.flipped ? 1.f - m.uv_offset[1] : m.uv_offset[1];
            const bool half = m.color_scale == ColorScale::Half128 || (m.color_scale == ColorScale::Auto && m.texture);
            vs.params[0] = half ? 255.f / 128.f : 1.f;
            // The depth buffer holds a + b / depth: a constant added to the clip z scales the depth by the same factor
            // everywhere, so the planes of decals and walls stay apart at any distance and angle.
            const float pull = std::clamp(m.depth_pull, -10.f, 0.99f);
            vs.params[2] = camera.projection.at(2, 3) * (1.f / (1.f - pull) - 1.f);
            if (m.lit) {
                const int lights = std::clamp(scene.lighting.count, 0, 3);
                vs.params[1] = static_cast<float>(lights + 1);
                std::copy(scene.lighting.ambient.begin(), scene.lighting.ambient.end(), vs.ambient);
                for (int i = 0; i < lights; ++i) {
                    const Lighting::Light& l = scene.lighting.lights[static_cast<std::size_t>(i)];
                    const gfx::Vec3 dir = gfx::normalize(d.model.transposed_direction(gfx::normalize(l.direction)));
                    vs.light_dir[i][0] = dir.x, vs.light_dir[i][1] = dir.y, vs.light_dir[i][2] = dir.z;
                    std::copy(l.color.begin(), l.color.end(), vs.light_color[i]);
                }
            }
            if (m.glass > 0.f) {
                const gfx::Vec3 at = gfx::inverse(eye).point({});
                vs.glass[0] = at.x, vs.glass[1] = at.y, vs.glass[2] = at.z, vs.glass[3] = m.glass;
            }
            FsBlock fs{};
            const gfx::BlendWeights w = gfx::blend_weights(m.blend);
            fs.blend[0] = w.source;
            fs.blend[1] = w.keep;
            fs.blend[2] = m.texel_blend && (transparent(m) || share != Share::None) ? 1.f : 0.f;
            fs.blend[3] = m.alpha_test.value_or(transparent(m) ? 1.f / 255.f : 0.25f);
            if (m.fog) {
                fs.fog[0] = scene.fog.constant, fs.fog[1] = scene.fog.linear, fs.fog[2] = scene.fog.reciprocal;
                fs.fog[3] = scene.fog.maximum;
                std::copy(scene.fog.color.begin(), scene.fog.color.end(), fs.fog_color);
                if (scene.fog.under_texture)
                    for (int c = 0; c < 3; ++c) fs.fog_color[c] *= vs.params[0];
            }
            fs.mode[0] = transparent(m) || share != Share::None ? 0.f : fades && !behind_first && item.group == kWorld ? 2.f : 1.f;
            fs.mode[1] = scene.brightest;
            fs.mode[2] = scene.fog.per_vertex ? 1.f : 0.f;
            fs.mode[3] = scene.fog.under_texture ? 1.f : 0.f;
            fs.far[2] = 1.f;
            if (fades && (item.group == kWorld || item.group == kWorldBlended)) {
                const FarFade& f = scene.far_fade;
                fs.far[2] = std::clamp(m.presence, 0.f, 1.f);
                if (m.far_fade) {
                    fs.far[0] = 1.f / (1.f - f.begin * f.begin / (f.end * f.end));
                    fs.far[1] = 1.f / (1.f - f.height_begin / f.height_end);
                    const std::array<std::pair<int, float>, 3> rows{{{0, f.end}, {2, f.end}, {1, f.height_end}}};
                    const std::array<float, 3> at{f.eye.x, f.eye.y, f.eye.z};
                    for (std::size_t r = 0; r < 3; ++r) {
                        const auto [axis, size] = rows[r];
                        for (int c = 0; c < 4; ++c) vs.far_rows[r][c] = d.model.at(axis, c) / size;
                        vs.far_rows[r][3] -= at[static_cast<std::size_t>(axis)] / size;
                    }
                }
            }
            std::copy(std::begin(fs.fog), std::end(fs.fog), vs.fog);
            if (d.material.sway && (item.group == kWorld || item.group == kWorldBlended)) {
                vs.sway[0] = scene.sway.amplitude * 2.f;  // clip space is 2 wide
                vs.sway[1] = scene.sway.frequency;
                vs.sway[2] = scene.sway.phase;
            }
            pass->pushUniforms(rhi::ShaderStage::Vertex, 0, bytes_of(vs));
            pass->pushUniforms(rhi::ShaderStage::Fragment, 0, bytes_of(fs));
            pass->bindSampler(rhi::ShaderStage::Fragment, 0, tex.texture, tex.sampler);

            std::uint32_t first = d.first, count = d.count;
            if (d.mesh) {
                const Mesh& mesh = meshes_.at(d.mesh.value);
                if (first >= mesh.index_count) continue;
                count = std::min(count, mesh.index_count - first);
                if (bound_mesh != d.mesh.value) {
                    pass->bindVertexBuffer(mesh.vertices, 0);
                    pass->bindIndexBuffer(mesh.indices, rhi::IndexType::U32, 0);
                }
            } else if (bound_mesh != 0) {
                pass->bindVertexBuffer(dynamic_vertices_.buffer, 0);
                pass->bindIndexBuffer(dynamic_indices_.buffer, rhi::IndexType::U32, 0);
            }
            bound_mesh = d.mesh.value;
            pass->drawIndexed(count, first, d.base);
            ++stats_.draws;
            stats_.triangles += count / 3;
        }
    }
    target.end(cmd);
}

Stats Renderer::take_stats() {
    const Stats s = stats_;
    stats_ = {};
    return s;
}

}  // namespace sh::mesh3d
