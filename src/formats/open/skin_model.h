#pragma once

#include "formats/blasto/bof.h"
#include "formats/common/status.h"
#include "formats/open/options.h"

#include <cstdint>
#include <vector>

// convert/models/<NAME>.glb of a model with bones and its animation frames (docs/FORMATS.md, "Models").
namespace blasto::open {

// Everything of the model but the pixels of its pictures and SkinModel::frames_at. The file has one animation with all
// frames, frame N at N / 30 seconds, and stands in the pose of frame 0.
sh::Result<std::vector<std::uint8_t>> write_skin_model(const fmt::SkinModel& model, const WriteOptions& options);

// As read_level. Of a file of another program the bones, the frames in the game's steps (0.18 degrees, moving bones 8
// units) and the vertices are computed; each vertex belongs to one bone. Several animations follow one another.
sh::Result<fmt::SkinModel> read_skin_model(fmt::Bytes glb, const ReadOptions& options = {});

// Which of the two readers a model wants. It only looks for a skin.
bool has_skin(fmt::Bytes glb);

}  // namespace blasto::open
