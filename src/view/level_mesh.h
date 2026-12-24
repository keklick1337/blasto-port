// The geometry of a level (BLF): a mesh for each cell of its grid, drawn cell by cell with the distance rules of the
// original. Polygons that effect scripts change are kept out of the meshes and drawn from their current state.
#pragma once

#include "formats/blasto/blf.h"
#include "view/static_mesh.h"

#include <functional>
#include <string>
#include <vector>

namespace blasto::view {

// The distance rules. Depths are those of eye space, as the original has them; the limit is a distance on the ground.
struct DrawDistance {
    float fog_start = 3500.f;    // GameState::draw_distance
    float fog_length = 1024.f;   // behind it everything has the colour of the background
    float limit = 10500.f;       // GameState::far_distance: cells whose centre is farther away are not drawn
    float height = 9500.f;       // polygons higher or lower than this from the eye are not drawn
    bool fade = false;           // to the limit and the height everything fades away pixel by pixel; else it is cut off
    Color background{0, 0, 0};   // colour of the fog

    // As far as `factor` times the original.
    DrawDistance scaled(float factor) const {
        DrawDistance d = *this;
        d.fog_start *= factor, d.fog_length *= factor, d.limit *= factor, d.height *= factor;
        return d;
    }
    sh::mesh3d::Fog fog() const;
    sh::mesh3d::FarFade far_fade(const Vec3& eye) const;  // off without `fade`
};

class LevelMesh {
public:
    // `level` must outlive the mesh.
    LevelMesh(sh::mesh3d::Renderer& meshes, TextureStore& textures, const fmt::Level& level, std::string name);
    LevelMesh(const LevelMesh&) = delete;
    LevelMesh& operator=(const LevelMesh&) = delete;

    const fmt::Level& level() const { return level_; }
    Texture texture(int index) const {
        return index >= 0 && static_cast<std::size_t>(index) < textures_.size() ? textures_[static_cast<std::size_t>(index)]
                                                                                 : Texture{};
    }

    // The current state of a polygon that belongs to an effect; false: as in the file.
    using PolygonState = std::function<bool(int column, int row, const fmt::StaticPolygon& polygon, DynamicPolygon& state)>;
    // `offset`: world = level - offset (LevelInstance::offset).
    // `presence`: below 1 what lies behind the world shows through (a level that comes or goes); with a fade only.
    void draw(Scene& scene, const Vec3& offset, const DrawDistance& distance, const PolygonState& state = {},
              float presence = 1.f);

    // The visible polygons a thing can stand on within a box, in level space.
    void floors(const Vec3& low, const Vec3& high, const std::function<void(const std::array<Vec3, 3>&)>& found) const;

    int cells_drawn() const { return cells_drawn_; }

private:
    struct Cell {
        const fmt::LevelCell* source = nullptr;
        StaticMesh mesh;
        Vec3 origin;
        std::vector<std::array<Vec3, 3>> floors;
    };
    const fmt::Level& level_;
    std::vector<Texture> textures_;
    std::vector<Cell> cells_;
    DynamicBatch batch_;
    int cells_drawn_ = 0;
};

}  // namespace blasto::view
