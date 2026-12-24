// Geometry made in another program (.glb, .obj) as polygons of a level.
#pragma once

#include "editor/document/document.h"
#include "editor/document/geometry.h"
#include "formats/common/status.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace blasto::editor {

struct MeshTriangle {
    std::array<Vec3d, 3> at;                    // x right, y down, z forward, units of the level
    std::array<std::array<double, 2>, 3> uv{};  // 0..1 over the picture
    std::array<Rgb8, 3> colours{Rgb8{128, 128, 128}, Rgb8{128, 128, 128}, Rgb8{128, 128, 128}};
    std::string material;  // the name of a picture of the game, when it has one
};

// 1 metre = 256 units, as in the .glb files of levels (docs/FORMATS.md). `scale` on top of it.
sh::Result<std::vector<MeshTriangle>> read_glb(std::span<const std::uint8_t> file, double scale);
sh::Result<std::vector<MeshTriangle>> read_obj(std::string_view text, double scale);
sh::Result<std::vector<MeshTriangle>> read_mesh(const std::filesystem::path& file, double scale);

// The triangles with the middle of their foot at `at`; needs a living Edit. `texture` gives the number of a picture by
// its name, kNone when the game has none: those faces only have their colour.
Polygons put_mesh(Document& document, const std::vector<MeshTriangle>& mesh, const Vec3i& at,
                  const std::function<Id(const std::string& name)>& texture);

}  // namespace blasto::editor
