// Models: with bones (BOF, lit like on the console) and rigid ones (BLO and the moving objects of the levels).
#pragma once

#include "formats/blasto/blo.h"
#include "formats/blasto/bof.h"
#include "view/static_mesh.h"

#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace blasto::view {

struct SkinLight {
    // Towards the light, in the space of the model at rest, as long as the original has them; colours 0..255.
    std::array<std::array<float, 3>, 3> direction{};
    std::array<std::array<float, 3>, 3> color{};
};

struct SkinDraw {
    const fmt::SkinModel* model = nullptr;
    std::string_view pictures;       // name of the model whose pictures it wears: LEVEL1/BOF/<name>/NN
    std::span<const Vec3> positions;  // of fmt::SkinModel::vertices, in the world
    SkinLight light;
    // Turns a normal of the model into the space of the eye, for what mirrors its surroundings.
    std::array<std::array<float, 3>, 3> mirror{};

    // Everything has one colour mix and mirrors, instead of light and pictures.
    bool tinted = false, tint_translucent = false;
    Color tint;
    float tint_amount = 0.f;  // 0..1

    // Corners on the other side of this height than the camera (a water surface) have one flat colour.
    bool clipped = false;
    Vec3 clip_at;  // the point of the surface over or under the body
    Color clip_color;

    std::array<std::uint8_t, 4> face_offset{};  // texels, u v for the polygon groups 1 and 2
    bool in_front = false;                      // over everything of the world
    float opacity = 1.f;
    float bias = 0.f;                           // units towards the camera, for the depth test only
};

struct RigidDraw {
    sh::gfx::Mat4 place;       // model to world
    float bias = 0.f;          // as above
    bool screen_space = false;  // `place` leads to the space of the eye; drawn over everything of the world
    bool sway = true;          // false for what a model with bones holds: those do not sway under water
    float opacity = 1.f;
    bool far_fade = false;     // Material::far_fade
    bool clear_glass = false;  // MeshStyle::clear_glass
    // Only what lies between the two heights (of the model) is drawn, when they differ.
    float wipe_from = 0.f, wipe_to = 0.f;
    // The current state of polygons of effect scripts, as in LevelMesh.
    std::function<bool(const fmt::StaticPolygon& polygon, DynamicPolygon& state)> state;
};

// A polygon cut off at two heights: the triangles of what remains between them.
std::vector<DynamicPolygon> part_between(const DynamicPolygon& polygon, float from, float to);

class ModelDrawer {
public:
    ModelDrawer(sh::mesh3d::Renderer& meshes, TextureStore& textures);
    ~ModelDrawer();
    ModelDrawer(const ModelDrawer&) = delete;
    ModelDrawer& operator=(const ModelDrawer&) = delete;

    // The corners of all triangles of a body, for its shadow.
    static std::vector<Vec3> corners_of(const SkinDraw& skin);
    void draw_skin(Scene& scene, const SkinDraw& skin);
    // `texture` gives the pictures of the polygons' texture numbers. The mesh is kept by the address of the model.
    void draw_rigid(Scene& scene, const fmt::StaticModel& model, const TextureOf& texture, const RigidDraw& how);
    // Triangles that belong to a single actor.
    void draw_polygons(Scene& scene, std::span<const DynamicPolygon> polygons, std::span<const Texture> textures,
                       const RigidDraw& how);

    // The pictures of a model file: LEVEL1/BOF/<name>/NN or LEVEL1/BLO/<name>/NN, wherever they are.
    // `name`: of the picture's file, for models that were not made from the disc's; theirs are numbered.
    Texture model_texture(std::string_view model, int index, std::string_view name = {});
    void clear();  // models and pictures are gone

private:
    struct Part {
        int texture = -1;  // of the model; -1: none
        std::string texture_name;
        bool translucent = false, mirrors = false;
        std::vector<std::uint32_t> polygons;
    };
    void draw_in_eye_space(Scene& scene, std::span<const DynamicPolygon> polygons, std::span<const Texture> textures,
                           const RigidDraw& how);
    const std::vector<Part>& parts_of(const fmt::SkinModel& model);

    sh::mesh3d::Renderer& meshes_;
    TextureStore& textures_;
    std::unordered_map<const fmt::SkinModel*, std::vector<Part>> parts_;
    std::unordered_map<const fmt::StaticModel*, std::unique_ptr<StaticMesh>> rigid_;
    std::unordered_map<std::string, std::vector<std::optional<Texture>>> pictures_;
    std::vector<sh::mesh3d::Vertex> vertices_, beyond_;
    DynamicBatch batch_;
};

}  // namespace blasto::view
