// The readers over small files built here, and over every truncation of them.

#include "byte_writer.h"
#include "framework/sh_test.h"

#include "formats/blasto/blf.h"
#include "formats/blasto/bof.h"
#include "formats/blasto/level_files.h"
#include "formats/blasto/lfs.h"
#include "formats/blasto/music.h"
#include "formats/blasto/nmc.h"
#include "formats/blasto/sound_bank.h"
#include "formats/blasto/speech.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace {

namespace fmt = blasto::fmt;
using blasto::test::ByteWriter;

fmt::Bytes as_bytes(std::string_view text) { return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}; }

// Every shorter version of a file must be refused, or at least be read without touching memory outside it (the address
// sanitizer build checks that).
template <typename Parse>
void check_truncations(const std::vector<std::uint8_t>& file, const Parse& parse) {
    for (std::size_t size = 0; size < file.size(); ++size) {
        const std::vector<std::uint8_t> cut(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size));
        SH_CHECK(!parse(cut));
    }
}

// ---------------------------------------------------------------------------------------------------------------- LFS

void lfs_entry(ByteWriter& out, std::size_t index, std::string_view name, int offset, int size) {
    out.text(index * 24, name).i32(index * 24 + 16, offset).i32(index * 24 + 20, size);
}

std::vector<std::uint8_t> small_directory() {
    ByteWriter out(24 * 9);
    lfs_entry(out, 0, "OVERRUN", -2, 0);
    lfs_entry(out, 2, "TOP.TXT", 0, 10);
    lfs_entry(out, 3, "LEVEL1", -5, 0);
    lfs_entry(out, 4, "", 0x18, 1);
    lfs_entry(out, 5, "a.bof", 2048, 100);
    lfs_entry(out, 6, "OVERRUN", 4096, 512);
    lfs_entry(out, 7, "B.BLO", 6144, 5);
    return out.bytes;
}

SH_TEST(lfs_tree) {
    const auto directory = fmt::parse_lfs(small_directory(), 8192);
    SH_CHECK(directory);
    if (!directory) {
        return;
    }
    SH_CHECK(directory.value().files.size() == 3);
    const fmt::LfsFile* file = directory.value().find("\\level1\\A.bof");
    SH_CHECK(file != nullptr && file->path == "LEVEL1/A.BOF" && file->offset == 2048 && file->size == 100);
    SH_CHECK(directory.value().find("LEVEL1/OVERRUN") == nullptr);
}

SH_TEST(lfs_refuses_damage) {
    SH_CHECK(!fmt::parse_lfs(small_directory(), 6148));  // B.BLO ends outside
    ByteWriter loop(24 * 4);
    lfs_entry(loop, 2, "DIR", -2, 0);
    SH_CHECK(!fmt::parse_lfs(loop.bytes, 100));
    SH_CHECK(!fmt::parse_lfs({}, 100));
}

// ----------------------------------------------------------------------------------------------------------- textures

SH_TEST(texture_colour_classes) {
    SH_CHECK(fmt::to_rgba(0x0000).a == fmt::kAlphaHole);
    SH_CHECK(fmt::to_rgba(0x8000).a == fmt::kAlphaTranslucent);  // black that is drawn
    SH_CHECK(fmt::to_rgba(0x7FFF).a == fmt::kAlphaSolid);
    const fmt::Rgba8 red = fmt::to_rgba(0x801F);
    SH_CHECK(red.r == 255 && red.g == 0 && red.b == 0 && red.a == fmt::kAlphaTranslucent);
}

SH_TEST(texture_hole_takes_neighbour_colour) {
    fmt::Texture texture;
    texture.width = 2;
    texture.height = 1;
    texture.bits = 4;
    texture.indices = {0, 1};
    texture.palettes = {{0x0000, 0x03E0}};
    const auto rgba = fmt::to_rgba8(texture);
    SH_CHECK(rgba.size() == 8);
    SH_CHECK(rgba[0] == 0 && rgba[1] == 255 && rgba[2] == 0 && rgba[3] == 0);
    const fmt::TextureClasses classes = fmt::classify(texture);
    SH_CHECK(classes.holes && classes.solid && !classes.translucent);
}

// --------------------------------------------------------------------------------------------------- static polygons

// A textured triangle on the floor, 56 bytes.
void put_polygon(ByteWriter& out, std::size_t at, int texture, unsigned flags = 0) {
    out.shorts(at, {0, -32768, 0, 100});
    out.shorts(at + 0x08, {0, -10, 0}).u16(at + 0x0E, flags);
    out.shorts(at + 0x10, {100, -10, 0}).u16(at + 0x16, 0x0305);
    out.shorts(at + 0x18, {0, -10, 100}).u16(at + 0x1E, 0x0021);
    out.raw(at + 0x20, {1, 2, 3, 0x80, 4, 5, 6, 0, 7, 8, 9, 0});
    out.raw(at + 0x2C, {10, 11}).raw(at + 0x30, {12, 13}).raw(at + 0x34, {14, 15}).i16(at + 0x36, texture);
}

SH_TEST(static_polygon_fields) {
    ByteWriter out(56);
    put_polygon(out, 0, 7, 2 << 10 | 0x40 | 5);
    const fmt::StaticPolygon p =
        fmt::read_static_polygon(fmt::DataView(out.bytes), 0, fmt::PolygonType::TexturedGouraud, true);
    SH_CHECK(p.effect() == 2 && p.surface_type() == fmt::surface::kPassable);
    SH_CHECK((p.flags & fmt::polygon_flags::kEffectMarker) != 0);
    SH_CHECK(p.instance == 5 && p.part == 3 && p.depth_layer == 1 && p.collision_skip == 2);
    SH_CHECK(p.collision_normal() == (fmt::Vec3s{0, -4096, 0}));
    SH_CHECK(p.loaded_plane_word() == (100 | 1));  // a floor, not a wall
    SH_CHECK(p.translucent && p.texture == 7 && p.uv[2] == (fmt::Uv8{14, 15}) && p.colours[1] == (fmt::Rgb8{4, 5, 6}));
    SH_CHECK(p.collides());
}

SH_TEST(static_polygon_without_collision) {
    ByteWriter out(56);
    const auto collides = [&](fmt::PolygonType type) {
        return fmt::read_static_polygon(fmt::DataView(out.bytes), 0, type, true).collides();
    };
    put_polygon(out, 0, 0, fmt::polygon_flags::kNoCollision);
    SH_CHECK(!collides(fmt::PolygonType::TexturedGouraud));
    put_polygon(out, 0, 0, fmt::surface::kNoCollision);
    SH_CHECK(!collides(fmt::PolygonType::TexturedGouraud));
    put_polygon(out, 0, 0);
    SH_CHECK(!collides(fmt::PolygonType::Water));
    out.shorts(0x18, {50, -10, 0});  // now a line along x
    SH_CHECK(!collides(fmt::PolygonType::TexturedGouraud));
}

// ---------------------------------------------------------------------------------------------------------- BLO, BLF

// A 4x2 picture of 4 bits: texels 0..7, the palette's word n is n + first.
void put_picture(ByteWriter& out, std::size_t texels_at, unsigned first) {
    out.raw(texels_at, {0x10, 0x32, 0x54, 0x76});
    for (unsigned i = 0; i < 16; ++i) {
        out.u16(texels_at + 4 + i * 2, i + first);
    }
}

std::vector<std::uint8_t> small_model() {
    constexpr std::size_t kNames = 0xB8, kPolygons = kNames + 128, kPicture = kPolygons + 56, kEnd = kPicture + 12 + 36;
    ByteWriter out(kEnd);
    out.i32(0x18, kEnd).i32(0x1C + 3 * 4, 1).i32(0x6C, 1).i32(0x70, kNames).i32(0x74, kPolygons).i32(0x78, kPicture);
    out.i32(0x80, 1000).i32(0x84, -2000).i32(0x88, 3000);
    out.text(kNames + 8, "spin");
    put_polygon(out, kPolygons, 0);
    out.shorts(kPicture, {4, 2, 4, 0}).i32(kPicture + 8, 12);
    put_picture(out, kPicture + 12, 0x100);
    return out.bytes;
}

SH_TEST(blo_model) {
    const auto model = fmt::parse_blo(small_model());
    SH_CHECK(model);
    if (!model) {
        return;
    }
    SH_CHECK(model.value().position == (fmt::Vec3i{1000, -2000, 3000}));
    SH_CHECK(model.value().polygons.size() == 1 && model.value().effect_names[1] == "spin");
    SH_CHECK(model.value().textures[0].texel(3, 1) == 0x107);
    check_truncations(small_model(), [](const auto& file) { return fmt::parse_blo(file).operator bool(); });
}

// A grid of 2 x 1 cells; the second holds a visible polygon, a marker and a picture, and the level one object.
std::vector<std::uint8_t> small_level() {
    constexpr std::size_t kCells = 0x6C, kEffects = kCells + 2 * 0x60, kNames = kEffects + 512, kLinks = kNames + 16,
                          kChunk0 = kLinks + 16, kChunk1 = kChunk0 + 0x60, kPolygons = kChunk1 + 0x60,
                          kImages = kPolygons + 56 + 32, kTexels = kImages + 12, kObject = kTexels + 36,
                          kModel = kObject + 0xB8;
    ByteWriter out(kModel);
    out.i32(0x00, 2).i32(0x04, 1).i32(0x08, 1);
    out.i32(0x0C, -5000).i32(0x10, 0).i32(0x14, 0x4000).i32(0x18, 4096).i32(0x1C, 4096).i32(0x20, 4096);
    out.i32(0x2C, kEffects).i32(0x30, kObject).i32(0x34, 1).i32(0x40, 2).i32(0x44, kLinks).i32(0x48, 1);
    out.i32(0x50, kNames);
    out.text(kEffects + 8, "WATER").text(kNames, "wall").text(kNames + 8, "pix/tele");
    out.i32(kLinks, 1).i32(kLinks + 4, 2).i32(kLinks + 8, 3).i32(kLinks + 12, 77);
    out.i32(kCells, kChunk0);
    for (const std::size_t header : {kCells + 0x60, kChunk1}) {
        out.i32(header, kChunk1).i16(header + 4 + 3 * 2, 2).i16(header + 0x2C + 3 * 2, 1).u16(header + 0x54, 1);
    }
    // The table's picture offset is stale in the game's files: only the one at the cell's data counts.
    out.i32(kCells + 0x60 + 0x58, 12).i32(kChunk1 + 0x58, kTexels - 8);
    put_polygon(out, kPolygons, 1, 2 << 10);
    put_polygon(out, kPolygons + 56, 0, 2 << 10);
    out.bytes.resize(kImages);  // the marker is only 32 bytes long
    out.shorts(kImages, {4, 2, 4, 1}).i32(kImages + 8, 8);
    put_picture(out, kTexels, 0x200);

    const std::vector<std::uint8_t> model = small_model();
    out.bytes.resize(kModel);
    std::copy_n(model.begin(), 0xB8, out.bytes.begin() + kObject);
    out.text(kObject + 0x94, "DOOR1").text(kObject + 0xA0, "DOOR").i32(kObject + 0x9C, kModel).i32(kObject + 0xA8, 500);
    out.bytes.insert(out.bytes.end(), model.begin(), model.end());
    return out.bytes;
}

SH_TEST(blf_level) {
    const auto parsed = fmt::parse_blf(small_level());
    SH_CHECK(parsed);
    if (!parsed) {
        return;
    }
    const fmt::Level& level = parsed.value();
    SH_CHECK(level.cell(0, 0) != nullptr && level.cell(0, 0)->polygons.empty());
    SH_CHECK(level.cell(2, 0) == nullptr && level.cell(0, -1) == nullptr);
    const fmt::LevelCell& cell = *level.cell(1, 0);
    // -5000 + 4096 rounds down to a block of 0x4000.
    SH_CHECK(cell.origin_x == -0x4000 && cell.origin_z == 0x4000);
    SH_CHECK(cell.polygons.size() == 2 && cell.polygons[0].visible && !cell.polygons[1].visible);
    SH_CHECK(cell.polygons[1].index == 1 && cell.polygons[1].texture == -1);
    SH_CHECK(level.effect_names[static_cast<std::size_t>(cell.polygons[0].effect() - 1)] == "WATER");
    SH_CHECK(level.textures[1].name == "pix/tele" && level.textures[1].texel(1, 0) == 0x201);
    SH_CHECK(level.links.size() == 1 && level.links[0].id == 77 && level.links[0].position.z == 3);
    SH_CHECK(level.objects.size() == 1 && level.objects[0].name == "DOOR1" && level.objects[0].script == "DOOR");
    SH_CHECK(level.objects[0].activation_distance == 500 && level.objects[0].position.x == 1000);
    // The object brings the picture that the cells lack.
    SH_CHECK(level.textures[0].name == "wall" && level.textures[0].texel(1, 0) == 0x101);
    check_truncations(small_level(), [](const auto& file) { return fmt::parse_blf(file).operator bool(); });
    // The game divides by the size of a cell.
    for (const std::size_t field : {0x18, 0x20}) {
        std::vector<std::uint8_t> file = small_level();
        std::fill_n(file.begin() + static_cast<std::ptrdiff_t>(field), 4, std::uint8_t{0});
        SH_CHECK(!fmt::parse_blf(file));
    }
}

// --------------------------------------------------------------------------------------------------------------- BOF

// Two bones, one triangle across both, two frames.
std::vector<std::uint8_t> small_skin(int version = 0x103) {
    constexpr std::size_t kBones = 0xA0, kVertices = kBones + 56, kSecond = 4 + 2 * 12,
                          kPolygons = kVertices + kSecond + 16, kFrames = kPolygons + 36;
    ByteWriter out(kFrames + 24);
    out.i32(0x00, 0x0BADCAFE).i32(0x04, 2).i32(0x08, 2).i32(0x0C, version).i32(0x10, 12).i32(0x1C, 1);
    out.i32(0x90, kPolygons).i32(0x94, kVertices).i32(0x98, kFrames).i32(0x9C, kBones);
    out.shorts(kBones, {0, 0, 1}).raw(kBones + 6, {0xFF, 0}).text(kBones + 8, "body");
    out.shorts(kBones + 28, {8, static_cast<int>(kSecond), 0}).raw(kBones + 34, {0xFF, 1});
    out.shorts(kBones + 28 + 0x0C, {0, 50, 0});
    out.i32(kVertices, 2).shorts(kVertices + 4, {1, 2, 3, 0, 10}).shorts(kVertices + 16, {4, 5, 6, 0, 11});
    out.i32(kVertices + kSecond, 1).shorts(kVertices + kSecond + 4, {0, 100, 0, 0, 12});
    out.shorts(kPolygons, {10, 11, 12}).raw(kPolygons + 0x20, {128, 64, 32, 0});
    // Frame 0: at rest. Frame 1: the body turns 90 degrees about z (stored negated) and moves by 16 * 8 in x.
    out.raw(kFrames + 12, {0, 0, 0xC0, 0, 16, 0, 0, 0});
    return out.bytes;
}

SH_TEST(bof_model) {
    const auto parsed = fmt::parse_bof(small_skin());
    SH_CHECK(parsed);
    if (!parsed) {
        return;
    }
    const fmt::SkinModel& model = parsed.value();
    SH_CHECK(model.bones.size() == 2 && model.bones[0].name == "body" && model.bones[1].parent == 0);
    SH_CHECK(model.bones[0].number == 1 && model.bones[1].number == 2);
    SH_CHECK(model.vertices.size() == 3 && model.vertices[2].bone == 1);
    SH_CHECK(model.polygons.size() == 1 && model.polygons[0].vertices[2] == 2 && model.polygons[0].colour.g == 64);
    SH_CHECK(model.key(1, 0).rz == 1024 && model.key(1, 0).tx == 128 && model.key(1, 1).ty == 50);

    const auto pose = fmt::pose(model, 1, 1, 0);
    // The bone's offset (0, 50, 0) turned by 90 degrees points to -x.
    SH_CHECK(std::abs(pose[1].translation[0] - (128 - 50)) < 0.01f && std::abs(pose[1].translation[1]) < 0.01f);
    SH_CHECK(std::abs(fmt::pose(model, 1, 1, 0, 0)[0].translation[0]) < 0.01f);  // left to the actor
    SH_CHECK(!fmt::parse_bof(small_skin(0x102)));
    check_truncations(small_skin(), [](const auto& file) { return fmt::parse_bof(file).operator bool(); });
}

SH_TEST(bof_interpolation_rounds_down) {
    const fmt::BoneKey a{.rx = 0, .ry = 10, .rz = 0, .tx = 0, .ty = 0, .tz = 0};
    const fmt::BoneKey b{.rx = 3, .ry = 7, .rz = 0, .tx = 256, .ty = 0, .tz = 0};
    const fmt::BoneKey half = fmt::interpolate(a, b, 128);
    SH_CHECK(half.rx == 1 && half.ry == 8 && half.tx == 128);
}

SH_TEST(bof_refuses_a_bone_loop) {
    std::vector<std::uint8_t> file = small_skin();
    file[0xA0 + 28 + 4] = 1;  // the second bone becomes its own child
    SH_CHECK(!fmt::parse_bof(file));
}

// --------------------------------------------------------------------------------------------------------------- NMC

std::vector<std::uint8_t> small_placement() {
    ByteWriter out;
    std::size_t at = 0;
    const auto record = [&](int tag, std::size_t data_bytes) {
        out.i32(at, tag).i32(at + 4, static_cast<std::int64_t>(2 + data_bytes / 4));
        const std::size_t data = at + 8;
        at = data + data_bytes;
        return data;
    };
    out.i32(record(1, 4), 0x12);
    out.text(record(2, 8), "SPORT1");
    out.i32(record(22, 4), 0);
    out.i32(record(17, 4), 1);
    out.i32(record(12, 4), -7000);
    out.i32(record(18, 4), 0xBE5A00);
    out.i32(record(19, 4), 3);
    const std::size_t placements = record(5, 0x11B0 + 0x18 + 5 * 4);
    out.i32(placements, 1);
    out.i32(placements + 0x0C + 16, 7).i32(placements + 0x0C + 28, 1024);
    out.i32(placements + 0x1174, -100).i32(placements + 0x11A4, 404);
    const std::size_t thing = placements + 0x11B0;
    // Parameters 0, 1, 2, the flag 23 and parameters 31 and 35.
    out.text(thing, "COP").text(thing + 8, "GUARD").raw(thing + 0x10, {0x07, 0, 0x80, 0x80, 0x08});
    out.i32(thing + 0x18, 10).i32(thing + 0x1C, -20).i32(thing + 0x20, 30).i32(thing + 0x24, 900).i32(thing + 0x28, 4);
    out.i32(at, 255).i32(at + 4, 2);
    return out.bytes;
}

SH_TEST(nmc_placements) {
    const auto parsed = fmt::parse_nmc(small_placement());
    SH_CHECK(parsed);
    if (!parsed) {
        return;
    }
    const fmt::LevelPlacement& level = parsed.value();
    SH_CHECK(level.background == "SPORT1" && level.draw_distance == 3500);
    SH_CHECK(level.horizon.enabled && level.horizon.y == -7000);
    SH_CHECK(level.underwater.colour == (fmt::Rgb8{0, 90, 190}));
    SH_CHECK(level.underwater.blend == fmt::BlendMode::AddQuarter);
    SH_CHECK(level.waypoints[1].position.x == 7 && level.waypoints[1].yaw == 1024);
    SH_CHECK(level.starts[0].position.x == -100 && level.starts[0].yaw == 404);
    SH_CHECK(level.placements.size() == 1);
    const fmt::Placement& thing = level.placements[0];
    SH_CHECK(thing.object == "COP" && thing.script == "GUARD" && thing.position() == (fmt::Vec3i{10, -20, 30}));
    SH_CHECK(thing.has(23) && !thing.has(24) && !thing.has(3));
    SH_CHECK(thing.parameters[fmt::placement_parameter::kActivationRadius] == 900 && thing.parameters[35] == 4);
    // The length of the end record is not needed.
    std::vector<std::uint8_t> file = small_placement();
    file.resize(file.size() - 4);
    check_truncations(file, [](const auto& cut) { return fmt::parse_nmc(cut).operator bool(); });
}

// ------------------------------------------------------------------------------------------------------------- sounds

SH_TEST(music_events) {
    ByteWriter out;
    out.text(0, "abc").i32(4, 0x00010001).text(8, "amfx").text(16, "pQES");
    out.raw(22, {0, 0, 1, 0xE0, 0x07, 0xA1, 0x20, 4, 2});
    const std::initializer_list<unsigned> events = {
        0x00, 0xB0, 99,   20,   0x00, 6,    127,   // loop start for ever, by running status
        0x00, 0xC1, 5,                             // program
        0x81, 0x00, 0x90, 60,   100,               // 128 ticks later a note
        0x10, 60,   0,                             // its end by running status
        0x00, 0xB2, 99,   40,   0x00, 98,   0x41,  // marker
        0x00, 0xFF, 0x51, 0x03, 0xD0, 0x90,        // tempo without a length
        0x00, 0xB0, 99,   30,   0x00, 0xFF, 0x2F, 0x00};
    out.raw(35, events);
    out.raw(31, {0, 0, 0, static_cast<unsigned>(events.size())});
    const auto parsed = fmt::parse_music(out.bytes);
    SH_CHECK(parsed);
    if (!parsed) {
        std::puts(parsed.error().c_str());
        return;
    }
    using Kind = fmt::MusicEvent::Kind;
    SH_CHECK(parsed.value().id == "abc" && parsed.value().bank == "amfx");
    const fmt::MusicSequence& sequence = parsed.value().sequences[0];
    SH_CHECK(sequence.ticks_per_quarter == 480 && sequence.tempo == 500000 && sequence.length == 144);
    const auto& e = sequence.events;
    SH_CHECK(e.size() == 7);
    SH_CHECK(e[0].kind == Kind::LoopStart && e[0].value == 127);
    SH_CHECK(e[1].kind == Kind::Program && e[1].channel == 1 && e[1].a == 5);
    SH_CHECK(e[2].kind == Kind::NoteOn && e[2].tick == 128 && e[2].b == 100);
    SH_CHECK(e[3].kind == Kind::NoteOff && e[3].tick == 144);
    SH_CHECK(e[4].kind == Kind::Marker && e[4].channel == 2 && e[4].a == 0x41);
    SH_CHECK(e[5].kind == Kind::Tempo && e[5].value == 250000);
    SH_CHECK(e[6].kind == Kind::LoopEnd);
    check_truncations(std::vector<std::uint8_t>(out.bytes.begin(), out.bytes.end() - 1),
                      [](const auto& file) { return fmt::parse_music(file).operator bool(); });
}

SH_TEST(music_speed) {
    // 480 ticks and 120 beats a minute: 960 ticks a second, exactly 8 for each call.
    SH_CHECK(fmt::sequencer_ticks_per_second(480, 500000, true) == 960.0);
    // 118.6 beats: the header rounds up, an event cuts.
    SH_CHECK(fmt::sequencer_ticks_per_second(600, 505902, true) > fmt::sequencer_ticks_per_second(600, 505902, false));
}

SH_TEST(sound_bank_tables) {
    constexpr std::size_t kTones = 0x820, kSizes = kTones + 16 * 32;
    ByteWriter out(kSizes + 512);
    out.text(0, "amfx").i32(4, 0x220).i32(8, -1).raw(12, {1}).u16(0x12, 1).u16(0x14, 1).u16(0x16, 1).raw(0x18,
                                                                                                         {127, 64});
    out.raw(0x20 + 16 * 2, {1, 90});  // program 2 is the first with tones
    out.raw(kTones, {0, 4, 100, 64, 60, 5}).u16(kTones + 16, 0x80FF).u16(kTones + 22, 1);
    out.u16(kSizes + 2, 2);
    out.u16(0x220, 1).raw(0x225, {2, 0, 72}).u8(0x22C, 80).i16(0x22E, 270).u8(0x232, 2);
    std::vector<std::uint8_t> body(16, 9);
    const auto parsed = fmt::parse_sound_bank(out.bytes, body);
    SH_CHECK(parsed);
    if (!parsed) {
        return;
    }
    const fmt::SoundBank& bank = parsed.value();
    SH_CHECK(bank.id == "amfx" && bank.slot == -1 && bank.programs.size() == 3);
    SH_CHECK(bank.programs[2].tones[0].volume == 100 && bank.programs[2].tones[0].adsr1 == 0x80FF);
    SH_CHECK(bank.samples.size() == 2 && bank.samples[1] == body);
    SH_CHECK(bank.sounds[0].kind == fmt::SoundKind::Tracked && bank.sounds[0].note == 72 && bank.sounds[0].pan == 270);
    body.push_back(0);
    SH_CHECK(!fmt::parse_sound_bank(out.bytes, body));
}

SH_TEST(speech_index) {
    ByteWriter out;
    out.text(0, "gldm").text(4, "\\XA\\MAINDIAG.XA;1").i32(0x88, 17).i32(0x8C, 5000);
    const auto parsed = fmt::parse_speech_index(out.bytes);
    SH_CHECK(parsed);
    if (!parsed) {
        return;
    }
    SH_CHECK(parsed.value().id == "mdlg" && parsed.value().file == "XA/MAINDIAG.XA");
    const fmt::SpeechLine line = fmt::locate_line(parsed.value(), 16);
    SH_CHECK(line.group_sector == 5000 && line.channel == 1);
    out.i32(0x88, 31);
    SH_CHECK(!fmt::parse_speech_index(out.bytes));
}

// -------------------------------------------------------------------------------------------------------- small files

SH_TEST(level_links) {
    const auto links =
        fmt::parse_level_links(as_bytes("1 SPORT1 SPORT2 7 99999\r\n\r\n2\tCITY1 CITY3 8 500\r\nEnd\r\njunk"));
    SH_CHECK(links && links.value().size() == 2);
    SH_CHECK(links && links.value()[0].distance == 32000 && links.value()[1].to == "CITY3");
    SH_CHECK(!fmt::parse_level_links(as_bytes("1 SPORT1 SPORT2 x 5\n")));
}

SH_TEST(small_tables) {
    SH_CHECK(fmt::parse_file_list(as_bytes("filelist\r\na.tim b.tim\r\nEnd\r\n")).size() == 2);
    ByteWriter map(40);
    map.i32(0, 0x29A).i32(4, 12).i32(24, 3);
    const auto maps = fmt::parse_map_info(map.bytes);
    SH_CHECK(maps && maps.value().size() == 1 && maps.value()[0].level == 12 && maps.value()[0].quarter_turns == 3);
    map.i32(0, 1);
    SH_CHECK(!fmt::parse_map_info(map.bytes));
    const auto keys = fmt::parse_key_demo(ByteWriter().u16(0, 0x4000).u16(2, 0).bytes);
    SH_CHECK(keys && keys.value().size() == 2 && keys.value()[0] == 0x4000);
}

}  // namespace
