#pragma once

#include "formats/common/status.h"
#include "formats/gltf/gltf_writer.h"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

// A .glb as other programs write it, for readers that turn it into data of the game. Values are as the file stores
// them (glTF axes, metres).
namespace sh::gltf {

struct ReadImage {
    std::string name;
    std::string uri;                      // percent-decoded; empty when the picture is in the file
    std::span<const std::uint8_t> bytes;  // the picture in the file (PNG or JPEG)
};

struct ReadMaterial {
    std::string name;
    std::string extras;  // JSON, or empty
    int image = -1;      // of the base colour
    std::array<float, 4> base_color{1, 1, 1, 1};
    AlphaMode alpha_mode = AlphaMode::Opaque;
    bool double_sided = false;
};

// Attributes are numbers of accessors for ReadFile::floats, -1 when absent.
struct ReadPrimitive {
    int material = -1;
    int positions = -1, normals = -1, texcoords = -1, colors = -1, colors1 = -1, joints = -1, weights = -1;
    std::size_t vertices = 0;
    std::vector<std::uint32_t> indices;  // triangles; strips and fans are taken apart
};

struct ReadMesh {
    std::string name;
    std::vector<ReadPrimitive> primitives;
};

struct ReadNode {
    std::string name;
    std::string extras;
    int parent = -1, mesh = -1, skin = -1;
    std::array<float, 16> local{}, world{};  // column-major
    std::array<float, 3> translation{};
    std::array<float, 4> rotation{0, 0, 0, 1};  // xyzw; of a node without a matrix
    std::array<float, 3> scale{1, 1, 1};
};

struct ReadSkin {
    std::vector<int> joints;                          // nodes
    std::vector<std::array<float, 16>> inverse_bind;  // column-major, one for each joint
};

struct ReadChannel {
    int node = -1;
    AnimationPath path = AnimationPath::Rotation;
    bool step = false, cubic = false;  // cubic: each key has three values, the middle one is the key
    int times = -1, values = -1;       // accessors
};

struct ReadAnimation {
    std::string name;
    std::vector<ReadChannel> channels;
};

class ReadFile {
public:
    // Keeps pointers into `glb`. `trusted`: written by this program and checked by a sum, so not validated.
    static Result<std::unique_ptr<ReadFile>> open(std::span<const std::uint8_t> glb, bool trusted = false);
    ~ReadFile();
    ReadFile(const ReadFile&) = delete;
    ReadFile& operator=(const ReadFile&) = delete;

    // The values of an accessor, normalised numbers as fractions. Good as long as the file.
    std::span<const float> floats(int accessor);
    // The same when they are stored as plain bytes one after another; empty otherwise.
    std::span<const std::uint8_t> bytes(int accessor) const;

    std::vector<ReadImage> images;
    std::vector<ReadMaterial> materials;
    std::vector<ReadMesh> meshes;
    std::vector<ReadNode> nodes;
    std::vector<ReadSkin> skins;
    std::vector<ReadAnimation> animations;

private:
    ReadFile() = default;
    struct Data;
    std::unique_ptr<Data> data_;
};

// The two chunks of a .glb; empty when it is none.
struct GlbChunks {
    std::span<const std::uint8_t> json, bin;
};
GlbChunks glb_chunks(std::span<const std::uint8_t> glb);

}  // namespace sh::gltf
