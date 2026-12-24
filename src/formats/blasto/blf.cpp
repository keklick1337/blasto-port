#include "formats/blasto/blf.h"

namespace blasto::fmt {
namespace {

constexpr std::int64_t kHeaderBytes = 0x6C;
constexpr std::int64_t kCellRecordBytes = 0x60;
constexpr std::int64_t kObjectRecordBytes = 0xB8;
constexpr std::int64_t kEffectNames = 64;
constexpr std::int32_t kMaxCells = 4096;
constexpr std::int32_t kMaxCellSize = 0x10000;  // the game divides places by it
constexpr std::int32_t kMaxEntries = 4096;
constexpr std::size_t kColours4Bit = 16;
constexpr std::size_t kColours8Bit = 64;  // the build tool reduced every 8-bit picture to 64 colours

// Vertices are 16-bit, so they count from blocks of 0x4000 units. The bias keeps the rounding downwards.
constexpr std::int32_t kBlockMask = 0x3FFF;
constexpr std::int32_t kBlockBias = 0x100000;

std::int32_t block_origin(std::int64_t position) {
    return static_cast<std::int32_t>((position + kBlockBias) & ~static_cast<std::int64_t>(kBlockMask)) - kBlockBias;
}

Vec3i read_vector(const DataView& view, std::int64_t at) { return {view.i32(at), view.i32(at + 4), view.i32(at + 8)}; }

struct Counts {
    std::int32_t total = 0;  // visible and invisible
    std::int32_t visible = 0;
};

Counts read_counts(const DataView& view, std::int64_t record, PolygonType type) {
    const auto t = static_cast<std::int64_t>(type);
    return {view.i16(record + 0x04 + t * 2), view.i16(record + 0x2C + t * 2)};
}

class Parser {
public:
    explicit Parser(Bytes file) : view_(file) {}

    sh::Result<Level> run() {
        if (!view_.has(0, kHeaderBytes)) {
            return fail("shorter than its header");
        }
        level_.columns = view_.i32(0x00);
        level_.rows = view_.i32(0x08);
        level_.origin = read_vector(view_, 0x0C);
        level_.cell_width = view_.i32(0x18);
        level_.cell_height = view_.i32(0x1C);
        level_.cell_depth = view_.i32(0x20);
        if (level_.columns <= 0 || level_.rows <= 0 || level_.columns > kMaxCells || level_.rows > kMaxCells ||
            level_.columns * level_.rows > kMaxCells || view_.i32(0x04) != 1) {
            return fail("a grid of " + std::to_string(level_.columns) + "x" + std::to_string(level_.rows));
        }
        if (level_.cell_width <= 0 || level_.cell_depth <= 0 || level_.cell_width > kMaxCellSize ||
            level_.cell_depth > kMaxCellSize) {
            return fail("cells of " + std::to_string(level_.cell_width) + "x" + std::to_string(level_.cell_depth));
        }
        if (!read_names() || !read_points()) {
            return fail(error_);
        }
        level_.cells.resize(static_cast<std::size_t>(level_.columns) * static_cast<std::size_t>(level_.rows));
        for (std::int32_t row = 0; row < level_.rows; ++row) {
            for (std::int32_t column = 0; column < level_.columns; ++column) {
                if (!read_cell(column, row)) {
                    return fail("cell (" + std::to_string(column) + ", " + std::to_string(row) + "): " + error_);
                }
            }
        }
        if (!read_objects()) {
            return fail(error_);
        }
        if (view_.overrun()) {
            return fail("truncated");
        }
        return sh::Result<Level>::ok(std::move(level_));
    }

private:
    static sh::Result<Level> fail(const std::string& message) { return sh::Result<Level>::fail("BLF: " + message); }

    bool count_ok(std::int32_t count, const char* what) {
        if (count >= 0 && count <= kMaxEntries) {
            return true;
        }
        error_ = std::to_string(count) + " " + what;
        return false;
    }

    bool read_names() {
        const std::int64_t effects_at = view_.i32(0x2C);
        for (std::int64_t i = 0; i < kEffectNames; ++i) {
            level_.effect_names.push_back(view_.text(effects_at + i * 8, 8));
        }
        const std::int32_t count = view_.i32(0x40);
        const std::int64_t names_at = view_.i32(0x50);
        if (!count_ok(count, "texture names")) {
            return false;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            level_.texture_names.push_back(view_.text(names_at + std::int64_t{i} * 8, 8));
        }
        level_.textures.resize(level_.texture_names.size());
        return true;
    }

    bool read_points() {
        const std::int64_t marks_at = view_.i32(0x38);
        const std::int32_t marks = view_.i32(0x3C);
        const std::int64_t links_at = view_.i32(0x44);
        const std::int32_t links = view_.i32(0x48);
        if (!count_ok(marks, "marks") || !count_ok(links, "link points")) {
            return false;
        }
        for (std::int32_t i = 0; i < marks; ++i) {
            level_.marks.push_back(read_vector(view_, marks_at + std::int64_t{i} * 16));
        }
        for (std::int32_t i = 0; i < links; ++i) {
            const std::int64_t at = links_at + std::int64_t{i} * 16;
            level_.links.push_back({read_vector(view_, at), view_.i32(at + 12)});
        }
        return true;
    }

    bool read_cell(std::int32_t column, std::int32_t row) {
        const std::int32_t index = row * level_.columns + column;
        const std::int64_t record = kHeaderBytes + std::int64_t{index} * kCellRecordBytes;
        LevelCell& cell = level_.cells[static_cast<std::size_t>(index)];
        cell.column = column;
        cell.row = row;
        cell.origin_x = block_origin(std::int64_t{level_.origin.x} + std::int64_t{column} * level_.cell_width);
        cell.origin_z = block_origin(std::int64_t{level_.origin.z} + std::int64_t{row} * level_.cell_depth);

        std::int64_t polygons = 0;
        for (std::int64_t t = 0; t < kPolygonTypes; ++t) {
            const Counts counts = read_counts(view_, record, static_cast<PolygonType>(t));
            const bool known = t == 1 || t == 3 || t == 17;
            if (counts.visible < 0 || counts.total < counts.visible || (!known && counts.total != 0)) {
                error_ = "bad polygon counts of type " + std::to_string(t);
                return false;
            }
            polygons += counts.total;
        }
        if (polygons == 0) {
            return true;
        }

        // The cell's data starts with a copy of its record. Only the copy knows where the pictures are: the picture
        // offset of the table is stale in every file.
        const std::int64_t header = view_.i32(record);
        std::int64_t at = header + kCellRecordBytes;
        cell.polygons.reserve(static_cast<std::size_t>(polygons));
        for (PolygonType type : kStaticPolygonTypes) {
            const Counts counts = read_counts(view_, record, type);
            for (std::int32_t i = 0; i < counts.total; ++i) {
                const bool visible = i < counts.visible;
                StaticPolygon polygon = read_static_polygon(view_, at, type, visible);
                polygon.index = static_cast<std::uint32_t>(cell.polygons.size());
                if (visible && is_textured(type) &&
                    (polygon.texture < 0 || static_cast<std::size_t>(polygon.texture) >= level_.textures.size())) {
                    error_ = "polygon " + std::to_string(i) + " names no texture";
                    return false;
                }
                cell.polygons.push_back(polygon);
                at += visible ? static_polygon_bytes(type) : kMarkerBytes;
            }
        }

        const std::int32_t images = view_.u16(header + 0x54);
        const std::int64_t image_base = view_.i32(header + 0x58);
        for (std::int32_t i = 0; i < images; ++i) {
            const EmbeddedTextureHeader picture = read_embedded_header(view_, at);
            at += kEmbeddedTextureHeaderBytes;
            if (!add_texture(picture, image_base + picture.offset)) {
                return false;
            }
            cell.textures.push_back(picture.name_index);
        }
        return !view_.overrun();
    }

    // Several cells may store the same picture; they are equal.
    bool add_texture(const EmbeddedTextureHeader& header, std::int64_t texels_at) {
        if (header.name_index < 0 || static_cast<std::size_t>(header.name_index) >= level_.textures.size()) {
            error_ = "a picture with name number " + std::to_string(header.name_index);
            return false;
        }
        const auto slot = static_cast<std::size_t>(header.name_index);
        if (level_.textures[slot].width != 0) {
            return true;
        }
        auto texture =
            read_embedded_texture(view_, header, texels_at, header.bits == 4 ? kColours4Bit : kColours8Bit, nullptr);
        if (!texture) {
            error_ = level_.texture_names[slot] + ": " + texture.error();
            return false;
        }
        level_.textures[slot] = std::move(texture.value());
        level_.textures[slot].name = level_.texture_names[slot];
        return true;
    }

    bool read_objects() {
        const std::int64_t records_at = view_.i32(0x30);
        const std::int32_t count = view_.i32(0x34);
        if (!count_ok(count, "objects")) {
            return false;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            // The record is a copy of the model's header with the names filled in.
            const std::int64_t record = records_at + std::int64_t{i} * kObjectRecordBytes;
            LevelObject object;
            object.name = view_.text(record + 0x94, 8);
            object.script = view_.text(record + 0xA0, 8);
            object.activation_distance = view_.i32(record + 0xA8);
            object.first_mark = view_.u8(record + 0x91);
            object.mark_count = view_.u8(record + 0x92);
            object.position = read_vector(view_, record + 0x80);
            auto model = parse_blo(view_.slice(view_.i32(record + 0x9C), view_.i32(record + 0x18)));
            if (!model) {
                error_ = "object " + object.name + ": " + model.error();
                return false;
            }
            object.model = std::move(model.value());
            // Its pictures belong to the level's list.
            for (std::size_t t = 0; t < object.model.textures.size(); ++t) {
                const auto slot = static_cast<std::size_t>(object.model.texture_name_indices[t]);
                if (slot < level_.textures.size()) {
                    object.model.textures[t].name = level_.texture_names[slot];
                    if (level_.textures[slot].width == 0) {
                        level_.textures[slot] = object.model.textures[t];
                    }
                }
            }
            level_.objects.push_back(std::move(object));
        }
        return true;
    }

    DataView view_;
    Level level_;
    std::string error_;
};

}  // namespace

const LevelCell* Level::cell(std::int32_t column, std::int32_t row) const {
    if (column < 0 || row < 0 || column >= columns || row >= rows) {
        return nullptr;
    }
    return &cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column)];
}

sh::Result<Level> parse_blf(Bytes file) { return Parser(file).run(); }

sh::Result<std::vector<std::int32_t>> parse_blh(Bytes file) {
    const DataView view(file);
    if (view.size() == 0 || view.size() % 4 != 0) {
        return sh::Result<std::vector<std::int32_t>>::fail("BLH: a size of " + std::to_string(view.size()));
    }
    std::vector<std::int32_t> out;
    for (std::int64_t at = 0; at < view.size(); at += 4) {
        out.push_back(view.i32(at));
    }
    return sh::Result<std::vector<std::int32_t>>::ok(std::move(out));
}

}  // namespace blasto::fmt
