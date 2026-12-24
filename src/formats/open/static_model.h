#pragma once

#include "formats/blasto/blo.h"
#include "formats/common/status.h"
#include "formats/open/options.h"

#include <cstdint>
#include <vector>

// convert/models/<NAME>.glb of a model without bones (docs/FORMATS.md, "Models").
namespace blasto::open {

// Everything of the model but the pixels of its pictures, whose files are 00.png, 01.png, ... in the texture folder.
sh::Result<std::vector<std::uint8_t>> write_static_model(const fmt::StaticModel& model, const WriteOptions& options);

// As read_level: a file of write_static_model as it is, any other glTF with the missing numbers computed. A picture
// that is not numbered gives its name to the model's texture.
sh::Result<fmt::StaticModel> read_static_model(fmt::Bytes glb, const ReadOptions& options = {});

}  // namespace blasto::open
