#pragma once

#include "formats/gltf/gltf_reader.h"
#include "formats/gltf/gltf_writer.h"
#include "formats/open/level_build.h"
#include "formats/open/picture.h"
#include "formats/open/polygon_kind.h"

#include <array>
#include <map>
#include <span>
#include <string>
#include <vector>

// Polygons of levels and static models as meshes of a glTF file, and back.
namespace blasto::open {

// 1 metre = 256 units: a cell is 16 metres wide, Blasto about 2.9 high. The axes are those of the game turned by half
// a circle about x, so that up is +y.
inline constexpr float kUnitsPerMetre = 256.0f;
std::array<float, 3> to_metres(const fmt::Vec3i& v);
fmt::Vec3i to_units(const std::array<double, 3>& metres);

// The colours of the game multiply the picture as it is seen, those of glTF as light. COLOR_0 is what other programs
// show; it ends at "picture unchanged" (128 in the game, which goes up to 255). COLOR_1 is the number of the game.
std::uint16_t shown_colour(std::uint8_t value, bool textured);
std::uint8_t game_colour(float shown, bool textured);

// Texture coordinates of a triangle in texels. False: they span more than the 256 texels there are.
bool to_texels(const std::array<std::array<float, 2>, 3>& coordinates, PictureSize picture,
               std::array<fmt::Uv8, 3>& out);

// The pictures of a level or a model, by their number.
struct PictureTable {
    std::vector<std::string> names;
    std::vector<Picture> pictures;  // parallel; no address: not shown. A size of 0 counts as 64 x 64
};
inline constexpr PictureSize kUnknownSize = {64, 64};

class MeshWriter {
public:
    MeshWriter(sh::gltf::Document& document, const PictureTable& pictures) : document_(document), pictures_(pictures) {}

    // Returns the number of the mesh, -1 when there are no polygons. `order` receives the number of the polygon for
    // each triangle of the file.
    int add(std::string name, std::span<const LoosePolygon> polygons, std::span<const std::string> effects,
            std::vector<std::uint32_t>& order);

private:
    int material_of(const PolygonKind& kind, std::span<const std::string> effects);

    sh::gltf::Document& document_;
    const PictureTable& pictures_;
    std::map<std::string, int> materials_;  // by name and picture
    std::map<std::int16_t, int> textures_;
};

// What a material of the file means.
struct MaterialUse {
    PolygonKind kind;
    PictureSize size = kUnknownSize;
    std::array<float, 3> factor{1, 1, 1};  // of the colours
};

// Says so when a file that began as one of ours (a node has the extra data `info_key`) has lost the second colours:
// programs that write only one set do that.
void note_lost_colours(const sh::gltf::ReadFile& file, std::string_view info_key, Report* report);

// Appends the triangles of a mesh. `world`: column-major, from the mesh to the file; null: the file was written by
// MeshWriter and its numbers are whole. A wrong mesh is an error.
sh::Result<void> read_mesh(sh::gltf::ReadFile& file, const sh::gltf::ReadMesh& mesh, const std::array<float, 16>* world,
                           std::span<const MaterialUse> materials, std::vector<LoosePolygon>& out, Report* report);

}  // namespace blasto::open
