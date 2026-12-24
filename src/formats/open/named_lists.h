#pragma once

#include "formats/blasto/texture.h"
#include "formats/gltf/gltf_reader.h"
#include "formats/open/mesh_io.h"

#include <string>
#include <string_view>
#include <vector>

namespace blasto::open {

// The lists that polygons name by number, while a file is read: a name that is not there yet gets the next place.
class NamedLists {
public:
    NamedLists(std::vector<std::string>& textures, std::vector<PictureSize>& sizes, const FindPicture& find,
               Report* report)
        : textures_(textures), sizes_(sizes), find_(find), report_(report) {}

    // What a material of the file means. `effects`: the list of the level or of the object that uses it.
    MaterialUse use_of(const sh::gltf::ReadFile& file, const sh::gltf::ReadMaterial& material,
                       std::vector<std::string>& effects);

    // The same for all materials of these meshes, by their number in the file. The others are left empty: they may name
    // the effects of another object.
    std::vector<MaterialUse> uses_of(const sh::gltf::ReadFile& file, const std::vector<int>& meshes,
                                     std::vector<std::string>& effects);

    // The picture of a material, by its image or by the first word of its name; -1: none.
    int texture_of(const sh::gltf::ReadFile& file, const sh::gltf::ReadMaterial& material, std::string_view word);

private:
    int texture(std::string_view name, bool add, fmt::Bytes picture);

    std::vector<std::string>& textures_;
    std::vector<PictureSize>& sizes_;  // parallel
    const FindPicture& find_;
    Report* report_;
};

// The pictures of a model: "00", "01", ... or the names of those that came with a file of another program.
std::string picture_number(std::size_t index);
std::vector<std::string> picture_names(const std::vector<fmt::Texture>& textures);
// Those that a file has added to the lists.
void add_new_pictures(const std::vector<std::string>& names, const std::vector<PictureSize>& sizes,
                      std::vector<fmt::Texture>& textures);

// The polygon's words in a material: the whole name when a program has cut it.
std::string kind_words(const sh::gltf::ReadMaterial& material);

// "../x/pix_tele.png", "pix_tele.001" -> "pix_tele"
std::string picture_name(const sh::gltf::ReadImage& image);

// A text of the "extras" of a node or a material, "" when there is none.
std::string extras_text(const std::string& extras, std::string_view key);

// "object 07 DOOR.001" -> {"object", "07", "DOOR"}
std::vector<std::string> name_words(std::string_view name);

}  // namespace blasto::open
