// The geometry of a document as a picture: in pieces that are made again when one of their polygons changes.
#pragma once

#include "editor/document/document.h"
#include "editor/view/camera.h"
#include "editor/view/polygon_mesh.h"
#include "view/level_mesh.h"

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace blasto::editor {

enum class Shading : unsigned char { Picture, Light, Collision };

struct LevelLook {
    Shading shading = Shading::Picture;
    bool lines = false;
    bool hidden = false;  // walls and triggers nobody sees
    bool fog = false;
    std::optional<view::DrawDistance> distance;  // as far as the game draws
};

// The colour of a surface in the collision view.
view::Color surface_colour(int surface);
bool has_collision(const Polygon& polygon);

class LevelView {
public:
    LevelView(const Document& document, sh::mesh3d::Renderer& meshes, view::TextureStore& textures);

    void touch(Ref ref);               // it changed: a listener of Document::on_change
    void forget_pictures();            // the textures were read again
    void hide(std::set<Id> polygons);  // left out of the picture and of picking
    view::Texture texture(Id id);

    void draw(view::Scene& scene, const LevelLook& look);
    // Polygons in one colour over the picture: what is chosen.
    static void draw_marked(view::Scene& scene, const Document& document, const std::set<Id>& polygons,
                            view::Color fill, float opacity);

    // The nearest polygon under the ray that `wanted` accepts, seen from its front; with `both_sides` from any.
    std::optional<Hit> pick(const Ray& ray, const std::function<bool(const Polygon&)>& wanted, bool both_sides) const;
    Bounds bounds() const;
    Bounds bounds_of_object(Id object) const;
    int drawn() const { return drawn_; }

private:
    enum Part { kPicture, kLight, kSolid, kPassable, kHidden, kParts };
    using Key = std::array<std::int32_t, 3>;  // object + 1, column, row
    struct Piece {
        std::set<Id> polygons;
        std::array<std::optional<PolygonMesh>, kParts> meshes;
        Bounds bounds;  // of the level, or relative to the object
    };
    static Key key_of(const Polygon& polygon);
    PolygonMesh& mesh(Piece& piece, Part part);
    void take_changes() const { const_cast<LevelView*>(this)->take_changes_now(); }
    void take_changes_now();
    Vec3i origin(const Key& key) const;

    const Document& document_;
    sh::mesh3d::Renderer& meshes_;
    view::TextureStore& store_;
    std::map<Key, Piece> pieces_;
    std::vector<std::optional<Key>> where_;  // of each polygon
    std::set<Id> touched_, hidden_;
    std::map<Id, view::Texture> textures_;
    int drawn_ = 0;
};

}  // namespace blasto::editor
