// The models of things that stand in a level, as they stand at rest: ready to be drawn many times.
#pragma once

#include "editor/document/selection.h"
#include "editor/view/camera.h"
#include "editor/view/knowledge.h"
#include "editor/view/polygon_mesh.h"
#include "view/model_mesh.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace blasto::editor {

class Gallery {
public:
    struct Model {
        PolygonMesh mesh;
        Bounds bounds;  // in its own space
        std::vector<std::array<Vec3d, 3>> triangles;
    };

    Gallery(sh::mesh3d::Renderer& meshes, view::TextureStore& textures, const Knowledge& knowledge)
        : meshes_(meshes), knowledge_(knowledge), drawer_(meshes, textures), textures_(textures) {}

    // Null when there is no such model. The first call makes it.
    const Model* find(const std::string& name);
    static sh::gfx::Mat4 place(const Vec3i& at, std::int32_t yaw);
    // How far along the ray the model at a place is hit.
    static std::optional<double> hit(const Model& model, const Vec3i& at, std::int32_t yaw, const Ray& ray);
    void clear() { models_.clear(), drawer_.clear(); }

private:
    std::optional<Model> make(const std::string& name);

    sh::mesh3d::Renderer& meshes_;
    const Knowledge& knowledge_;
    view::ModelDrawer drawer_;
    view::TextureStore& textures_;
    std::map<std::string, std::optional<Model>> models_;
};

}  // namespace blasto::editor
