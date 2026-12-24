#include "formats/gltf/gltf_reader.h"

#include "formats/gltf/cgltf_prefixed.h"

#include <cstring>
#include <map>

namespace sh::gltf {
namespace {

std::string text(const char* s) { return s != nullptr ? std::string(s) : std::string(); }

std::uint32_t word(std::span<const std::uint8_t> bytes, std::size_t at) {
    std::uint32_t v = 0;
    std::memcpy(&v, bytes.data() + at, 4);
    return v;
}

// Triangles of a strip or a fan; a list stays as it is.
std::vector<std::uint32_t> as_list(std::vector<std::uint32_t> indices, cgltf_primitive_type type) {
    if (type == cgltf_primitive_type_triangles) return indices;
    std::vector<std::uint32_t> out;
    for (std::size_t i = 2; i < indices.size(); ++i) {
        if (type == cgltf_primitive_type_triangle_fan) {
            out.insert(out.end(), {indices[0], indices[i - 1], indices[i]});
        } else if (i % 2 == 0) {
            out.insert(out.end(), {indices[i - 2], indices[i - 1], indices[i]});
        } else {
            out.insert(out.end(), {indices[i - 1], indices[i - 2], indices[i]});
        }
    }
    return out;
}

}  // namespace

struct ReadFile::Data {
    cgltf_data* file = nullptr;
    std::map<int, std::vector<float>> unpacked;

    ~Data() { cgltf_free(file); }

    int number(const cgltf_accessor* accessor) const {
        return accessor != nullptr ? static_cast<int>(cgltf_accessor_index(file, accessor)) : -1;
    }
    int number(const cgltf_node* node) const {
        return node != nullptr ? static_cast<int>(cgltf_node_index(file, node)) : -1;
    }
};

ReadFile::~ReadFile() = default;

GlbChunks glb_chunks(std::span<const std::uint8_t> glb) {
    constexpr std::uint32_t kMagic = 0x46546C67;
    GlbChunks out;
    if (glb.size() < 20 || word(glb, 0) != kMagic) return out;
    const std::size_t json = word(glb, 12);
    if (json > glb.size() - 20) return out;
    out.json = glb.subspan(20, json);
    const std::size_t next = 20 + json;
    if (glb.size() - next < 8) return out;
    const std::size_t bin = word(glb, next);
    if (bin <= glb.size() - next - 8) out.bin = glb.subspan(next + 8, bin);
    return out;
}

Result<std::unique_ptr<ReadFile>> ReadFile::open(std::span<const std::uint8_t> glb, bool trusted) {
    using Out = Result<std::unique_ptr<ReadFile>>;
    std::unique_ptr<ReadFile> out(new ReadFile);
    out->data_ = std::make_unique<Data>();
    cgltf_options options;
    std::memset(&options, 0, sizeof options);
    cgltf_data*& file = out->data_->file;
    if (cgltf_parse(&options, glb.data(), glb.size(), &file) != cgltf_result_success) {
        return Out::fail("this is not a glTF file");
    }
    for (cgltf_size i = 0; i < file->buffers_count; ++i) {
        const char* uri = file->buffers[i].uri;
        if (uri != nullptr && std::strncmp(uri, "data:", 5) != 0) {
            return Out::fail("its data is in a file of its own (" + text(uri) + "); export as glTF Binary (.glb)");
        }
    }
    if (cgltf_load_buffers(&options, file, nullptr) != cgltf_result_success) {
        return Out::fail("its data cannot be read");
    }
    for (cgltf_size i = 0; i < file->extensions_required_count; ++i) {
        const std::string name = text(file->extensions_required[i]);
        if (name == "KHR_draco_mesh_compression" || name == "EXT_meshopt_compression") {
            return Out::fail("its meshes are compressed (" + name + "); export without compression");
        }
    }
    if (!trusted && cgltf_validate(file) != cgltf_result_success) return Out::fail("it is damaged");

    for (cgltf_size i = 0; i < file->images_count; ++i) {
        const cgltf_image& image = file->images[i];
        ReadImage& to = out->images.emplace_back();
        to.name = text(image.name);
        if (image.buffer_view != nullptr) {
            if (const std::uint8_t* bytes = cgltf_buffer_view_data(image.buffer_view)) {
                to.bytes = {bytes, image.buffer_view->size};
            }
        } else if (image.uri != nullptr && std::strncmp(image.uri, "data:", 5) != 0) {
            to.uri = image.uri;
            to.uri.resize(cgltf_decode_uri(to.uri.data()));
        }
    }
    for (cgltf_size i = 0; i < file->materials_count; ++i) {
        const cgltf_material& material = file->materials[i];
        ReadMaterial& to = out->materials.emplace_back();
        to.name = text(material.name);
        to.extras = text(material.extras.data);
        to.double_sided = material.double_sided != 0;
        to.alpha_mode = material.alpha_mode == cgltf_alpha_mode_mask    ? AlphaMode::Mask
                        : material.alpha_mode == cgltf_alpha_mode_blend ? AlphaMode::Blend
                                                                        : AlphaMode::Opaque;
        if (material.has_pbr_metallic_roughness) {
            const cgltf_pbr_metallic_roughness& pbr = material.pbr_metallic_roughness;
            std::copy(std::begin(pbr.base_color_factor), std::end(pbr.base_color_factor), to.base_color.begin());
            const cgltf_texture* texture = pbr.base_color_texture.texture;
            if (texture != nullptr && texture->image != nullptr) {
                to.image = static_cast<int>(cgltf_image_index(file, texture->image));
            }
        }
    }
    for (cgltf_size m = 0; m < file->meshes_count; ++m) {
        const cgltf_mesh& mesh = file->meshes[m];
        ReadMesh& to = out->meshes.emplace_back();
        to.name = text(mesh.name);
        for (cgltf_size p = 0; p < mesh.primitives_count; ++p) {
            const cgltf_primitive& primitive = mesh.primitives[p];
            if (primitive.type != cgltf_primitive_type_triangles &&
                primitive.type != cgltf_primitive_type_triangle_strip &&
                primitive.type != cgltf_primitive_type_triangle_fan) {
                continue;  // points and loose edges are helpers of the modeller
            }
            ReadPrimitive& part = to.primitives.emplace_back();
            if (primitive.material != nullptr) {
                part.material = static_cast<int>(cgltf_material_index(file, primitive.material));
            }
            for (cgltf_size a = 0; a < primitive.attributes_count; ++a) {
                const cgltf_attribute& attribute = primitive.attributes[a];
                const int number = out->data_->number(attribute.data);
                const auto is = [&](cgltf_attribute_type type, int index = 0) {
                    return attribute.type == type && attribute.index == index;
                };
                if (is(cgltf_attribute_type_position)) {
                    part.positions = number;
                    part.vertices = attribute.data->count;
                }
                if (is(cgltf_attribute_type_normal)) part.normals = number;
                if (is(cgltf_attribute_type_texcoord)) part.texcoords = number;
                if (is(cgltf_attribute_type_color)) part.colors = number;
                if (is(cgltf_attribute_type_color, 1)) part.colors1 = number;
                if (is(cgltf_attribute_type_joints)) part.joints = number;
                if (is(cgltf_attribute_type_weights)) part.weights = number;
            }
            if (part.positions < 0) return Out::fail("mesh \"" + to.name + "\" has no positions");
            std::vector<std::uint32_t> indices;
            if (primitive.indices != nullptr) {
                indices.resize(primitive.indices->count);
                cgltf_accessor_unpack_indices(primitive.indices, indices.data(), 4, indices.size());
            } else {
                indices.resize(part.vertices);
                for (std::size_t i = 0; i < indices.size(); ++i) indices[i] = static_cast<std::uint32_t>(i);
            }
            for (const std::uint32_t index : indices) {
                if (index >= part.vertices) return Out::fail("mesh \"" + to.name + "\" names vertices it has not");
            }
            part.indices = as_list(std::move(indices), primitive.type);
            part.indices.resize(part.indices.size() / 3 * 3);
        }
    }
    for (cgltf_size i = 0; i < file->skins_count; ++i) {
        const cgltf_skin& skin = file->skins[i];
        ReadSkin& to = out->skins.emplace_back();
        for (cgltf_size j = 0; j < skin.joints_count; ++j) {
            to.joints.push_back(out->data_->number(skin.joints[j]));
            std::array<float, 16>& bind = to.inverse_bind.emplace_back();
            bind[0] = bind[5] = bind[10] = bind[15] = 1.0f;
            if (skin.inverse_bind_matrices != nullptr) {
                cgltf_accessor_read_float(skin.inverse_bind_matrices, j, bind.data(), 16);
            }
        }
    }
    for (cgltf_size i = 0; i < file->nodes_count; ++i) {
        const cgltf_node& node = file->nodes[i];
        ReadNode& to = out->nodes.emplace_back();
        to.name = text(node.name);
        to.extras = text(node.extras.data);
        to.parent = out->data_->number(node.parent);
        if (node.mesh != nullptr) to.mesh = static_cast<int>(cgltf_mesh_index(file, node.mesh));
        if (node.skin != nullptr) to.skin = static_cast<int>(cgltf_skin_index(file, node.skin));
        cgltf_node_transform_local(&node, to.local.data());
        cgltf_node_transform_world(&node, to.world.data());
        std::copy(std::begin(node.translation), std::end(node.translation), to.translation.begin());
        std::copy(std::begin(node.rotation), std::end(node.rotation), to.rotation.begin());
        std::copy(std::begin(node.scale), std::end(node.scale), to.scale.begin());
    }
    for (cgltf_size i = 0; i < file->animations_count; ++i) {
        const cgltf_animation& animation = file->animations[i];
        ReadAnimation& to = out->animations.emplace_back();
        to.name = text(animation.name);
        for (cgltf_size c = 0; c < animation.channels_count; ++c) {
            const cgltf_animation_channel& channel = animation.channels[c];
            if (channel.target_node == nullptr || channel.sampler == nullptr ||
                channel.target_path == cgltf_animation_path_type_weights ||
                channel.target_path == cgltf_animation_path_type_invalid) {
                continue;
            }
            ReadChannel& part = to.channels.emplace_back();
            part.node = out->data_->number(channel.target_node);
            part.path = channel.target_path == cgltf_animation_path_type_translation ? AnimationPath::Translation
                        : channel.target_path == cgltf_animation_path_type_rotation  ? AnimationPath::Rotation
                                                                                     : AnimationPath::Scale;
            part.step = channel.sampler->interpolation == cgltf_interpolation_type_step;
            part.cubic = channel.sampler->interpolation == cgltf_interpolation_type_cubic_spline;
            part.times = out->data_->number(channel.sampler->input);
            part.values = out->data_->number(channel.sampler->output);
        }
    }
    return Out::ok(std::move(out));
}

std::span<const float> ReadFile::floats(int number) {
    if (number < 0 || static_cast<std::size_t>(number) >= data_->file->accessors_count) return {};
    const cgltf_accessor& accessor = data_->file->accessors[number];
    const std::size_t components = cgltf_num_components(accessor.type);
    const std::size_t count = accessor.count * components;
    if (accessor.component_type == cgltf_component_type_r_32f && accessor.stride == components * 4 &&
        accessor.is_sparse == 0 && accessor.buffer_view != nullptr) {
        const std::uint8_t* at = cgltf_buffer_view_data(accessor.buffer_view);
        if (at != nullptr && reinterpret_cast<std::uintptr_t>(at + accessor.offset) % alignof(float) == 0) {
            return {reinterpret_cast<const float*>(at + accessor.offset), count};
        }
    }
    const auto [it, fresh] = data_->unpacked.try_emplace(number);
    if (fresh) {
        it->second.resize(count);
        cgltf_accessor_unpack_floats(&accessor, it->second.data(), count);
    }
    return it->second;
}

std::span<const std::uint8_t> ReadFile::bytes(int number) const {
    if (number < 0 || static_cast<std::size_t>(number) >= data_->file->accessors_count) return {};
    const cgltf_accessor& accessor = data_->file->accessors[number];
    const std::size_t components = cgltf_num_components(accessor.type);
    if (accessor.component_type != cgltf_component_type_r_8u || accessor.stride != components ||
        accessor.is_sparse != 0 || accessor.buffer_view == nullptr) {
        return {};
    }
    const std::uint8_t* at = cgltf_buffer_view_data(accessor.buffer_view);
    if (at == nullptr) return {};
    return {at + accessor.offset, accessor.count * components};
}

}  // namespace sh::gltf
