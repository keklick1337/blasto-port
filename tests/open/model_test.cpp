// Models made here, without any file of the disc.

#include "formats/gltf/gltf_writer.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"
#include "framework/sh_test.h"
#include "open/support.h"

#include <cmath>
#include <cstdio>

namespace {

namespace fmt = blasto::fmt;
namespace gltf = sh::gltf;
using namespace blasto;

void show(const open::Report& report) {
    for (const std::string& note : report.notes) std::printf("    %s\n", note.c_str());
}

// An arm of two bones with one triangle each; the lower one turns in five frames.
gltf::Document arm() {
    gltf::Document document;
    document.nodes.resize(4);
    document.nodes[0].name = "Armature";
    document.nodes[0].children = {1, 3};
    document.nodes[0].scale = {2, 2, 2};
    document.nodes[1].name = "shoulder";
    document.nodes[1].translation = {0, 1, 0};
    document.nodes[1].children = {2};
    document.nodes[2].name = "bone02 HAND.001";
    document.nodes[2].translation = {0.5f, 0, 0};
    document.nodes[3].name = "Body";
    document.nodes[3].mesh = 0;
    document.nodes[3].skin = 0;
    document.scene_roots = {0};
    gltf::Skin skin;
    skin.joints = {1, 2};
    // From the space of the mesh, where the arm is as big as in the scene.
    skin.inverse_bind = {{0.5f, 0, 0, 0, 0, 0.5f, 0, 0, 0, 0, 0.5f, 0, 0, -1, 0, 1},
                         {0.5f, 0, 0, 0, 0, 0.5f, 0, 0, 0, 0, 0.5f, 0, -0.5f, -1, 0, 1}};
    document.skins.push_back(skin);
    gltf::Primitive part;
    part.positions = {0, 2, 0, 1, 2, 0, 0, 3, 0, 1, 2, 0, 2, 2, 0, 1, 3, 0};
    part.normals = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    part.joints = {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    part.weights = {1, 0, 0, 0, 0.6f, 0.4f, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    part.indices = {0, 1, 2, 3, 4, 5};
    gltf::Mesh mesh;
    mesh.name = "Body";
    mesh.primitives.push_back(part);
    document.meshes.push_back(mesh);
    for (const char* name : {"rest", "wave"}) {
        gltf::Animation animation;
        animation.name = name;
        gltf::AnimationSampler turn;
        const float angle = name[0] == 'w' ? 1.0f : 0.0f;
        turn.input = {1.0f, 1.0f + 4 / 30.0f};
        turn.output = {0, 0, 0, 1, 0, 0, std::sin(angle / 2), std::cos(angle / 2)};
        animation.samplers.push_back(turn);
        animation.channels.push_back({0, 2, gltf::AnimationPath::Rotation});
        document.animations.push_back(animation);
    }
    return document;
}

SH_TEST(skin_from_another_program) {
    const auto glb = gltf::write_glb(arm());
    SH_REQUIRE(glb);
    SH_CHECK(open::has_skin(glb.value()));
    open::Report report;
    const auto read = open::read_skin_model(glb.value(), {{}, &report});
    if (!read) std::printf("    %s\n", read.error().c_str());
    SH_REQUIRE(read);
    show(report);
    SH_CHECK(report.notes.size() == 3);  // the shared vertex, and where the two animations are
    const fmt::SkinModel& a = read.value();
    SH_REQUIRE(a.bones.size() == 2 && a.vertices.size() == 6 && a.polygons.size() == 2);
    SH_CHECK(a.bones[1].name == "HAND" && a.bones[1].parent == 0 && a.bones[1].number == 2);
    // The armature is twice as big: 1 metre there is 512 units.
    SH_CHECK(a.bones[0].fixed_translation && a.bones[0].translation == (fmt::Vec3s{0, -512, 0}));
    SH_CHECK(a.bones[1].fixed_translation && a.bones[1].translation == (fmt::Vec3s{256, 0, 0}));
    SH_CHECK(a.vertices[3].bone == 1 && a.vertices[3].position == (fmt::Vec3s{0, 0, 0}));
    SH_CHECK(a.polygons[0].normals[0] == (fmt::Vec3s{0, 0, -32767}));
    SH_CHECK((a.polygons[0].colour == fmt::Rgb8{255, 255, 255}));
    SH_REQUIRE(a.frame_count == 10);
    SH_CHECK(a.key(4, 1).rz == 0 && a.key(5, 1).rz == 0);
    // One radian in four frames, the other way round about the game's z.
    SH_CHECK(std::abs(a.key(9, 1).rz + 652) <= 4 && std::abs(a.key(7, 1).rz + 326) <= 4);

    // Written by us it is read back whole, and stays about the same without the exact numbers.
    const auto ours = open::write_skin_model(a, {"", "ARM", {}});
    SH_REQUIRE(ours);
    const auto again = open::read_skin_model(ours.value());
    SH_REQUIRE(again);
    SH_CHECK(again.value().frames == a.frames && again.value().bones == a.bones &&
             again.value().vertices == a.vertices && again.value().polygons == a.polygons);
    const auto derived = open::read_skin_model(test::without_exact(ours.value()));
    SH_REQUIRE(derived);
    SH_CHECK(derived.value().frames == a.frames && derived.value().bones == a.bones &&
             derived.value().vertices == a.vertices && derived.value().polygons == a.polygons);
}

SH_TEST(models_name_the_mistake) {
    const auto message = [](gltf::Document document) {
        const auto glb = gltf::write_glb(document);
        SH_REQUIRE(glb);
        const auto model = open::read_skin_model(glb.value());
        return model ? std::string() : model.error();
    };
    gltf::Document bare = arm();
    bare.meshes[0].primitives[0].joints.clear();
    bare.meshes[0].primitives[0].weights.clear();
    SH_CHECK(message(bare).find("needs a bone") != std::string::npos);
    gltf::Document stiff = arm();
    stiff.nodes[3].skin = -1;
    stiff.skins.clear();
    SH_CHECK(message(stiff).find("no bones") != std::string::npos);
    const auto rigid = gltf::write_glb(stiff);
    SH_REQUIRE(rigid);
    SH_CHECK(!open::has_skin(rigid.value()));
    open::Report report;
    const auto model = open::read_static_model(rigid.value(), {{}, &report});
    SH_REQUIRE(model);
    show(report);
    SH_CHECK(model.value().polygons.size() == 2 && report.notes.size() == 1);
    SH_CHECK(model.value().box_size == (fmt::Vec3i{1024, 512, 0}));
    const auto glb = open::write_static_model(model.value(), {"", "TEST", {}});
    SH_REQUIRE(glb);
    const auto again = open::read_static_model(glb.value());
    SH_REQUIRE(again);
    SH_CHECK(again.value().polygons == model.value().polygons);
    for (std::size_t size = 0; size < glb.value().size(); size += 13) {
        SH_CHECK(!open::read_static_model(fmt::Bytes(glb.value()).first(size)));
    }
}

}  // namespace
