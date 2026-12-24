// The 3D layer: meshes, materials and a queue of draws per view.
//
// A Scene is filled every frame (add, add_dynamic) and drawn into a gfx::Target with a Camera, as often as wanted.
// Order: Layer::Background in the order added, without depth; Layer::World opaque, then transparent from far to near;
// Layer::Front (a weapon in the hand, a marker that shows through walls) over everything, with depth of its own.
#pragma once

#include "render/gfx/blend.h"
#include "render/gfx/math.h"
#include "render/gfx/target.h"
#include "render/gfx/textures.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace sh::mesh3d {

struct Vertex {
    float x = 0.f, y = 0.f, z = 0.f;
    float u = 0.f, v = 0.f;                        // 0..1 over the texture, beyond it by the texture's wrap
    std::array<std::uint8_t, 4> rgba{128, 128, 128, 255};  // see ColorScale for what 128 means
    std::array<std::int8_t, 4> normal{0, 0, 0, 0};  // -127..127; read only by lit materials and glass
};
static_assert(sizeof(Vertex) == 28);

inline std::array<std::int8_t, 4> pack_normal(gfx::Vec3 n) {
    n = gfx::normalize(n);
    return {static_cast<std::int8_t>(n.x * 127.f), static_cast<std::int8_t>(n.y * 127.f),
            static_cast<std::int8_t>(n.z * 127.f), 0};
}

struct MeshId {
    std::uint32_t value = 0;
    explicit operator bool() const { return value != 0; }
    auto operator<=>(const MeshId&) const = default;
};

enum class Layer : std::uint8_t { Background, World, Front };

// What a vertex colour byte means. Auto: the PlayStation rule, 128 = 1.0 with a texture, 255 = 1.0 without one.
enum class ColorScale : std::uint8_t { Auto, Half128, Full255 };

struct Material {
    gfx::TextureId texture;
    gfx::Blend blend = gfx::Blend::Opaque;
    // The texture's alpha says which texels blend: 255 opaque, 128 semi-transparent, 0 a hole (the STP bit). Without
    // it every visible texel blends. Blend::Subtract takes every texel as blending.
    bool texel_blend = false;
    Layer layer = Layer::World;
    ColorScale color_scale = ColorScale::Auto;
    std::array<float, 4> tint{1.f, 1.f, 1.f, 1.f};  // times the colour; the fourth is the opacity (blended draws)
    std::optional<float> alpha_test;                 // texels below are holes; unset: 0.25 opaque, 1/255 blended
    bool depth_test = true;
    std::optional<bool> depth_write;                 // unset: opaque draws write, blended ones do not
    float depth_pull = 0.f;                          // share of the eye depth it is tested nearer by (0.01: at 99 %);
                                                     // negative: further. For decals and what lies behind them
    bool fog = true;
    bool far_fade = true;                            // follows Scene::far_fade
    // How much of the draw is there at all, 0..1: the rest shows what lies behind the world, not what stands behind the
    // draw (that is tint[3] of a blended one). With Scene::far_fade only.
    float presence = 1.f;
    bool covers_all = false;                         // Layer::Background: opaque all over the picture. Spares a FarFade
                                                     // a layer in the colour `behind`
    bool sway = true;                                // follows Scene::sway
    float glass = 0.f;                               // 0..1: fainter seen straight on, brighter from the side
    bool lit = false;                                // the scene's Lighting times the vertex colour
    rhi::CullMode cull = rhi::CullMode::None;        // front = counter-clockwise on the screen
    bool wireframe = false;
    std::array<float, 2> uv_scale{1.f, 1.f};
    std::array<float, 2> uv_offset{0.f, 0.f};        // scrolling textures
    std::optional<gfx::Filtering> filtering;         // unset: the texture's own, then the player's
    float sort_offset = 0.f;                         // blended draws: moves the draw nearer in the sorting only
    std::optional<float> sort_depth;                 // blended draws: the eye depth to sort by, unset: of the centre
};

// The share of the fog colour at an eye depth: clamp(constant + linear * depth + reciprocal / depth, 0, maximum).
struct Fog {
    float constant = 0.f, linear = 0.f, reciprocal = 0.f, maximum = 0.f;  // maximum 0: no fog
    std::array<float, 3> color{0.f, 0.f, 0.f};
    bool per_vertex = false;  // worked out at the corners and blended between them, as the console does
    // It takes the place of the light and the texture still shows in it, as with the console's DPCS; else it covers all.
    bool under_texture = false;

    static Fog none() { return {}; }
    // 0 at `near_z`, 1 at `far_z`, straight between.
    static Fog between(float near_z, float far_z, std::array<float, 3> color, float maximum = 1.f) {
        const float d = far_z - near_z;
        return {-near_z / d, 1.f / d, 0.f, maximum, color};
    }
    // The PlayStation's depth cueing (SetFogNearFar), whose factor follows 1 / depth.
    static Fog depth_cue(float near_z, float far_z, std::array<float, 3> color, float maximum = 1.f) {
        const float d = far_z - near_z;
        return {far_z / d, 0.f, -far_z * near_z / d, maximum, color};
    }
};

struct Lighting {
    std::array<float, 3> ambient{1.f, 1.f, 1.f};
    struct Light {
        gfx::Vec3 direction;  // from the surface towards the light, world space
        std::array<float, 3> color{0.f, 0.f, 0.f};
    };
    std::array<Light, 3> lights{};
    int count = 0;
};

struct Camera {
    gfx::Mat4 view;        // world to eye (+X right, +Y up, -Z forward)
    gfx::Mat4 projection;  // GL clip space
};

// The picture sways: every corner moves sideways by amplitude * cos(frequency * y + phase), with y from the top edge (0)
// to the bottom edge (1) of the picture and the amplitude as a share of its width. Layer::World only.
struct Sway {
    float amplitude = 0.f, frequency = 0.f, phase = 0.f;
};

// What is far from the eye goes over into what lies behind the world: Layer::Background over the colour `behind`. The
// distance is that on the ground (x and z of the world), so that nothing comes and goes when the eye turns, and the
// height above or below the eye. Layer::World only.
//
// Opaque draws leave the share of the background in the alpha of the target. It is drawn after them, into that share, so
// each pixel costs what it costs without the fade, it does not matter in which order the world is drawn, and the samples
// of an edge stay apart. When a layer of the background takes light away (Blend::Subtract) it is drawn first instead and
// opaque draws are laid over it; then of two surfaces that fade in the same place the farther may show through.
struct FarFade {
    float begin = 0.f, end = 0.f;                // all there up to `begin`, gone from `end` on; end 0: off
    float height_begin = 1e9f, height_end = 2e9f;
    gfx::Vec3 eye;                               // world space
    std::array<float, 3> behind{0.f, 0.f, 0.f};  // takes the place of the clear colour
    explicit operator bool() const { return end > 0.f; }
};

class Renderer;

// One view's draws. Reusable: clear() keeps the memory.
class Scene {
public:
    Fog fog;
    FarFade far_fade;
    Lighting lighting;
    Sway sway;
    float brightest = 4.f;  // where the drawn colours are cut off; the console cuts at 1 before it blends

    void clear();
    // The whole mesh, or `count` indices of it from `first`.
    void add(MeshId mesh, const gfx::Mat4& model, const Material& material, std::uint32_t first = 0,
             std::uint32_t count = ~0u);
    // Triangles made this frame (particles, trails, animated vertices), copied. Vertices in `model` space; transparent
    // batches are sorted by the centre of their vertices.
    void add_dynamic(std::span<const Vertex> triangles, const Material& material, const gfx::Mat4& model = {});
    // The same with an index list over the vertices.
    void add_dynamic(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices, const Material& material,
                     const gfx::Mat4& model = {});
    // A quad facing the camera, `up` and `right` in world space (Scene does not know the camera): corners
    // centre -right -up, +right -up, -right +up, +right +up with the uv rectangle u0 v0 (upper left) - u1 v1.
    void add_billboard(gfx::Vec3 center, gfx::Vec3 right, gfx::Vec3 up, std::array<float, 4> uv,
                       std::array<std::uint8_t, 4> rgba, const Material& material);

    std::size_t size() const { return draws_.size(); }

private:
    friend class Renderer;
    struct Draw {
        MeshId mesh;  // none: dynamic
        std::uint32_t first = 0, count = 0;
        std::int32_t base = 0;  // dynamic: first vertex
        gfx::Mat4 model;
        gfx::Vec3 center;  // model space
        Material material;
    };
    std::vector<Draw> draws_;
    std::vector<Vertex> vertices_;
    std::vector<std::uint32_t> indices_;
};

struct Stats {
    std::uint32_t draws = 0;
    std::uint64_t triangles = 0;
};

class Renderer {
public:
    Renderer(rhi::Device& device, gfx::Textures& textures);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Indices form triangles. A dynamic mesh may be updated every frame.
    MeshId create_mesh(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices, bool dynamic = false);
    MeshId create_mesh(std::span<const Vertex> triangles);  // unindexed
    // New vertices (at most as many as it was made with); the indices stay.
    void update_mesh(MeshId id, std::span<const Vertex> vertices);
    void destroy_mesh(MeshId id);
    std::size_t mesh_count() const { return meshes_.size(); }

    // Uploads new and changed meshes, outside a pass. draw() does it too.
    void flush(rhi::CommandList& cmd);

    // Draws the scene into `target` (viewport in its pixels, empty = all of it). `clear` starts the picture afresh;
    // without it the draw goes over what the target holds, its depth included.
    void draw(rhi::CommandList& cmd, gfx::Target& target, const Camera& camera, const Scene& scene,
              std::optional<std::array<float, 4>> clear, rhi::Rect viewport = {});

    void set_wireframe(bool on) { wireframe_ = on; }  // every draw, for debugging
    bool wireframe() const { return wireframe_; }
    Stats take_stats();

private:
    struct Mesh {
        rhi::BufferH vertices, indices;
        std::uint32_t vertex_count = 0, index_count = 0;
        gfx::Vec3 center;
        std::vector<Vertex> pending_vertices;
        std::vector<std::uint32_t> pending_indices;
        bool dynamic = false;
    };
    struct GrowBuffer {
        rhi::BufferH buffer;
        std::uint32_t size = 0;
    };
    // How a pipeline uses the alpha of the target, where FarFade keeps the share of the background.
    enum class Share : std::uint8_t {
        None,   // it is left alone
        Fill,   // the draw goes into the share and leaves what its blend mode keeps of it
        Close,  // the same, and the target's alpha ends as 1
    };
    bool ensure_shaders();
    rhi::PipelineH pipeline(const Material& material, const gfx::Target& target, bool depth, Share share);
    bool upload(rhi::CommandList& cmd, GrowBuffer& to, rhi::BufferUsage usage, std::span<const std::byte> data);

    rhi::Device& device_;
    gfx::Textures& textures_;
    std::unordered_map<std::uint32_t, Mesh> meshes_;
    std::vector<std::uint32_t> dirty_;
    std::vector<rhi::BufferH> doomed_;
    std::uint32_t next_ = 1;
    rhi::ShaderH vs_, fs_;
    std::map<std::uint32_t, rhi::PipelineH> pipelines_;
    GrowBuffer dynamic_vertices_, dynamic_indices_;
    MeshId whole_;  // a triangle over the whole picture, in clip space
    bool wireframe_ = false;
    bool failed_ = false;
    Stats stats_;
};

}  // namespace sh::mesh3d
