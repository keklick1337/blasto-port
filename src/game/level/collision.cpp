#include "game/level/collision.h"

#include "game/actors/actors.h"
#include "game/level/level_system.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace blasto {
namespace {

constexpr s32 kNothingTouched = 0x3FFFFFFF;
constexpr s32 kYMargin = 0xA8C;  // no triangle is higher: the lists are sorted by the first corner only
constexpr s32 kGridBias = 0x100000;

constexpr s16 low(s32 value) { return static_cast<s16>(value); }
constexpr s16 saturate(s64 value) {
    return static_cast<s16>(value < -0x8000 ? -0x8000 : value > 0x7FFF ? 0x7FFF : value);
}
constexpr s32 square(s32 value) { return wrap_mul(value, value); }

Vec3i plus(const Vec3i& a, const Vec3i& b) { return {wrap_add(a.x, b.x), wrap_add(a.y, b.y), wrap_add(a.z, b.z)}; }
Vec3i minus(const Vec3i& a, const Vec3i& b) { return {wrap_sub(a.x, b.x), wrap_sub(a.y, b.y), wrap_sub(a.z, b.z)}; }
Vec3s low(const Vec3i& v) { return {low(v.x), low(v.y), low(v.z)}; }

s32 component(const Vec3i& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }
s32 component(const Vec3s& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

// A segment in the space of one cell or model, with the 16-bit precision the original tests it with.
struct Segment {
    Vec3i start{};
    Vec3i direction{};
    Vec3s start16{};
    Vec3s end16{};
    // Corner of the cell inside the block its vertices are relative to.
    s32 block_x = 0;
    s32 block_z = 0;

    Segment(const Vec3i& from, const Vec3i& along) : start(from), direction(along) {
        start16 = low(start);
        end16 = low(plus(start, direction));
    }
    void cut(const Vec3i& hit) {
        end16 = low(hit);
        direction = minus({end16.x, end16.y, end16.z}, start);
    }
};

struct PlaneDistances {
    s16 start = 0;
    s16 end = 0;
};

s32 along_normal(const Vec3s& point, const Vec3s& normal) {
    return saturate((s64{point.x} * normal.x + s64{point.y} * normal.y + s64{point.z} * normal.z) >> 12);
}

Vec3i point_at(const Segment& segment, s32 t) {
    return {wrap_add(segment.start.x, fixed_mul(segment.direction.x, t)),
            wrap_add(segment.start.y, fixed_mul(segment.direction.y, t)),
            wrap_add(segment.start.z, fixed_mul(segment.direction.z, t))};
}

// Is the point where the segment crosses the plane inside the triangle? `hit` lies a little before it.  // [8005A940]
bool cross_triangle(const Segment& segment, const PlaneDistances& d, const CollisionTriangle& triangle, Vec3i& hit) {
    const s32 length = std::abs(s32{d.end}) + std::abs(s32{d.start});
    const s32 t = length != 0 ? -s32{d.start} * 4096 / length : 0;
    const Vec3i point = point_at(segment, t);

    // The test runs in the plane of the two axes across the largest component of the normal.
    const s32 nx = triangle.normal.x, ny = triangle.normal.y, nz = triangle.normal.z;
    int u, v;
    s32 origin_u, origin_v, facing;
    if (std::abs(nx) > std::abs(ny) && std::abs(nz) < std::abs(nx)) {
        u = 1, v = 2, origin_u = 0, origin_v = segment.block_z, facing = nx;
    } else if (std::abs(nx) <= std::abs(ny) && std::abs(nz) < std::abs(ny)) {
        u = 2, v = 0, origin_u = segment.block_z, origin_v = segment.block_x, facing = ny;
    } else {
        u = 0, v = 1, origin_u = segment.block_x, origin_v = 0, facing = nz;
    }
    if (facing > 0) {
        std::swap(u, v);
        std::swap(origin_u, origin_v);
    }
    constexpr s32 kLimit = 0x1000;
    const s32 pu = component(point, u), pv = component(point, v);
    const auto inside = [&](const Vec3s& from, const Vec3s& to) {
        const s32 au = component(from, u) - origin_u, av = component(from, v) - origin_v;
        const s32 bu = component(to, u) - origin_u, bv = component(to, v) - origin_v;
        return wrap_add(wrap_mul(bu - au, wrap_sub(pv, av)), wrap_mul(av - bv, wrap_sub(pu, au))) <= kLimit;
    };
    const auto& c = triangle.vertices;
    if (!inside(c[0], c[1]) || !inside(c[1], c[2]) || !inside(c[2], c[0])) return false;
    hit = point_at(segment, length != 0 ? -s32{d.start} * 3950 / length : 0);
    return true;
}

constexpr s32 kNoPolygon = 0xFFFE;  // no cell has so many

constexpr u16 class_mask(s32 kind) {
    switch (kind) {
        case query::kFloor:
        case query::kLedge:
            return 1;
        case query::kWall:
        case query::kWall16:
            return 2;
        default:
            return 3;
    }
}

s32 angle_or(s32 x, s32 z, s32 otherwise) { return (x | z) != 0 ? heading_of(x, z) & 0xFFF : otherwise & 0xFFF; }
s32 with_sign(s32 value, s32 sign) { return sign > 0 ? std::abs(value) : sign < 0 ? -std::abs(value) : value; }

}  // namespace

void PlayerMotion::sync(StateIo& io) {
    io.sync(carried);
    io.sync(floor_normal);
    for (Place& place : places) {
        io.sync(place.pos);
        io.sync(place.yaw);
    }
    io.sync(next_place);
    io.sync(stuck_frames);
    io.sync(level_id);
}

CollisionSystem::CollisionSystem(World& world) : world_(world) {
    for (std::size_t slot = 0; slot < links_.size(); ++slot) {
        auto& spare = spare_[slot];
        links_[slot] = {&spare[0], &spare[1], &spare[2], &spare[3], &spare[4]};
    }
}

void CollisionSystem::sync(StateIo& io) {
    for (PlayerMotion& motion : motion_) motion.sync(io);
    for (auto& spare : spare_) io.sync(spare);
    io.sync(last_level_);
    io.sync(updating_actor_);
    io.sync(player_moved_last_);
    io.sync(touchable_);
    io.sync(touchable_by_player_);
}

int CollisionSystem::player_slot(const Actor& actor) const { return world_.player_slot_of(actor.self); }

// ---- Queries --------------------------------------------------------------------------------------------------------

CastHit CollisionSystem::cast_level(const Vec3i& pos, Vec3i& direction, s32 kind, const CastOptions& options) {
    LevelSystem& levels = blasto::levels(world_);
    TouchedPart own_touched;
    const bool look_for_parts = options.touched != nullptr;
    TouchedPart& touched = look_for_parts ? *options.touched : own_touched;
    touched = {};
    Vec3i touched_center{};

    CastHit result;
    result.level = options.hint.level;
    result.cell_x = options.hint.cell_x;
    result.cell_z = options.hint.cell_z;
    s32 key = 0;
    // A hit in the cell the start has just left is noted under the new cell. The original finds no polygon under that
    // number the next time and searches again.
    const TriangleCell hint_cell = triangle_cell(options.hint.triangle);
    const LevelData* hint_level = options.hint.triangle != 0 ? levels.data(options.hint.level) : nullptr;
    // A triangle of an object is tried as well, as if it were one of the cell.
    const bool usable =
        hint_level != nullptr &&
        (options.hint.triangle > 0 ? hint_cell.x == options.hint.cell_x && hint_cell.z == options.hint.cell_z
                                   : hint_level->cell_index(options.hint.cell_x, options.hint.cell_z) >= 0);
    const CollisionTriangle* hint = usable ? triangle(options.hint.triangle, options.hint.level).triangle : nullptr;
    const s32 hint_polygon = (options.hint.triangle & 0xFFFF) - 1;
    bool off_level = true;
    s32 searched = 0, outside = 0;
    const u16 mask = class_mask(kind);

    LevelInstance* level = world_.level(world_.first_level());
    for (; level != nullptr; level = world_.level(level->next)) {
        LevelData* data = levels.data(level->self);
        if (level->state != 1 || level->visible == 0 || data == nullptr) continue;
        const Vec3i local = plus(pos, level->offset);
        const fmt::Level& grid = data->geometry->file;
        const Vec3i end = plus(local, direction);
        const s32 width = grid.cell_width, depth = grid.cell_depth;
        s32 cell_x = wrap_sub(local.x, grid.origin.x) / width;
        s32 cell_z = wrap_sub(local.z, grid.origin.z) / depth;
        const s32 end_cell_x = wrap_sub(end.x, grid.origin.x) / width;
        const s32 end_cell_z = wrap_sub(end.z, grid.origin.z) / depth;
        ++searched;
        if (grid.origin.x >= local.x || local.x >= grid.origin.x + grid.columns * width || grid.origin.z >= local.z ||
            local.z >= grid.origin.z + grid.rows * depth) {
            ++outside;
            continue;
        }
        // The original compares slots of its table of 10 x 10 cells.
        const auto slot = [&](s32 x, s32 z) { return data->cell_index(x, z) < 0 ? -1 : x % 10 + z % 10 * 10; };
        const int cells = slot(cell_x, cell_z) != slot(end_cell_x, end_cell_z) ? 2 : 1;
        const Vec3i in_cell{wrap_sub(local.x, grid.origin.x) % width, local.y,
                            wrap_sub(local.z, grid.origin.z) % depth};
        for (int n = 0; n < cells; ++n) {
            Vec3i start = in_cell;
            if (n == 1) {
                start.x += (cell_x - end_cell_x) * width;
                start.z += (cell_z - end_cell_z) * depth;
                cell_x = end_cell_x;
                cell_z = end_cell_z;
            }
            // Beyond the last column the original looks at the next row, before the first cell and after the last one
            // at memory of something else.
            const s32 wrapped = cell_z * grid.columns + cell_x;
            if (wrapped < 0 || data->cell_is_empty(wrapped % grid.columns, wrapped / grid.columns)) {
                off_level = false;
                continue;
            }
            const s32 index = data->cell_index(cell_x, cell_z);
            const LoadedCell* cell = data->cell(cell_x, cell_z);
            if (cell == nullptr || !cell->solid) continue;
            off_level = false;

            Segment segment(start, direction);
            const auto set_block = [&](s32 x, s32 z) {
                segment.block_x = (grid.origin.x + x * width + kGridBias) & 0x3FFF;
                segment.block_z = (grid.origin.z + z * depth + kGridBias) & 0x3FFF;
            };
            const s32 low_y = wrap_sub(direction.y < 0 ? start.y + direction.y : start.y, kYMargin);
            const s32 high_y = wrap_add(direction.y < 0 ? start.y : start.y + direction.y, kYMargin);

            const auto test = [&](const CollisionTriangle& triangle, s32 polygon, s32 polygon_x, s32 polygon_z) {
                if ((triangle.plane & mask) == 0) return;
                PlaneDistances d;
                d.end = low(along_normal(segment.end16, triangle.normal) - triangle.plane);
                d.start = low(along_normal(segment.start16, triangle.normal) - triangle.plane);
                if (d.end < 0 || d.start > 0) return;
                Vec3i hit;
                if (!cross_triangle(segment, d, triangle, hit)) return;
                const bool passable = (triangle.flags & fmt::polygon_flags::kNoCollision) != 0;
                const s32 surface = triangle.surface();
                if (!passable && surface != fmt::surface::kNoCollision &&
                    !(kind == query::kShot && (triangle.flags & fmt::polygon_flags::kPassesProjectiles) != 0)) {
                    if (surface == fmt::surface::kPassable) {
                        result.soft_floor = wrap_sub(low(hit.y), start.y);
                    } else {
                        segment.cut(hit);
                        direction = segment.direction;
                        result.cell_x = cell_x;
                        result.cell_z = cell_z;
                        result.level = level->self;
                        last_level_ = level->self;
                        key = level_triangle_key(polygon_x, polygon_z, polygon);
                    }
                }
                if (!look_for_parts || (passable && kind == query::kShot) || triangle.tag() == 0) return;
                const s32 distance = std::abs(s32{d.start});
                if (distance >= touched.distance) return;
                const TaggedObject* object = levels.parts().find(triangle.tag(), triangle.id, {}, {});
                if (object == nullptr) return;
                touched.object = object->self;
                touched.distance = distance;
                touched.part = triangle.part;
                const auto block = [](s32 corner) { return ((corner + kGridBias) & ~0x3FFF) - kGridBias; };
                const auto& v = triangle.vertices;
                touched_center = {block(grid.origin.x + cell_x * width) + (v[0].x + v[1].x + v[2].x) / 3,
                                  level->offset.y + (v[0].y + v[1].y + v[2].y) / 3,
                                  block(grid.origin.z + cell_z * depth) + (v[0].z + v[1].z + v[2].z) / 3};
            };

            // The first level under the start tries it, even when it belongs to another one that overlaps: then it is
            // tested in a wrong place, and a camera at a wall trembles there. What it hits has no usable number.
            if (const CollisionTriangle* first = std::exchange(hint, nullptr)) {
                const fmt::Level& its = hint_level->geometry->file;
                segment.block_x = (grid.origin.x + options.hint.cell_x * its.cell_width + kGridBias) & 0x3FFF;
                segment.block_z = (grid.origin.z + options.hint.cell_z * its.cell_depth + kGridBias) & 0x3FFF;
                if (high_y >= first->vertices[0].y) {
                    const bool own = options.hint.triangle > 0 && options.hint.level == level->self;
                    test(*first, own ? hint_polygon : kNoPolygon, options.hint.cell_x, options.hint.cell_z);
                }
                if (key != 0) break;
            }
            set_block(cell_x, cell_z);
            const TriangleLists& lists = data->geometry->cells[static_cast<std::size_t>(index)];
            for (std::size_t list = 0; list < 4; ++list) {
                s32 i = lists.starts[list];
                const s32 last = lists.starts[list + 1];
                const auto top = [&](s32 k) { return cell->triangles[static_cast<std::size_t>(k)].vertices[0].y; };
                while (i < last - 8 && top(i + 8) < low_y) i += 8;
                for (; i < last && high_y >= top(i); ++i) {
                    test(cell->triangles[static_cast<std::size_t>(i)], i, cell_x, cell_z);
                }
            }
        }
    }
    if (searched == outside) off_level = false;
    result.off_level = off_level;
    result.hint_left = hint != nullptr;
    result.triangle = key;
    if (touched.object) {
        touched.pos = key != 0 ? plus(pos, direction) : touched_center;
        if (options.raise && options.asker != nullptr) {
            send_touch(touched, kind, options.asker->self, options.asker->self);
        }
    }
    return result;
}

CastHit CollisionSystem::cast_actor(Actor& target, const Vec3i& pos, Vec3i& direction, s32 kind,
                                    const CastOptions& options) {
    CastHit result;
    const fmt::StaticModel* model = actors(world_).data(target).rigid;
    if (model == nullptr || model->polygons.empty()) return result;
    LevelSystem& levels = blasto::levels(world_);
    const TriangleLists& lists = levels.files().rigid(*model);

    const Matrix turn = rot_matrix_yxz(target.rot);
    const Matrix back = transpose(turn);
    const Vec3i start = apply_rotation(back, low(minus(pos, target.pos)));
    Segment segment(start, apply_rotation(back, low(direction)));
    const bool turned = (target.rot.x | target.rot.y | target.rot.z) != 0;
    const u16 mask = turned ? 3 : class_mask(kind);

    const bool asked_by_camera = options.asker != nullptr && [&] {
        for (const PlayerState& player : world_.players()) {
            if (player.connected != 0 && player.camera == options.asker->self) return true;
        }
        return false;
    }();
    TouchedPart own_touched;
    TouchedPart& touched = options.touched != nullptr ? *options.touched : own_touched;

    const TriangleRef hint = this->triangle(options.hint.triangle, options.hint.level);
    const bool own_hint = hint && hint.actor != nullptr && actors(world_).data(*hint.actor).rigid == model;
    for (s32 n = hint ? -1 : 0; n < lists.starts[4]; ++n) {
        const s32 i = n >= 0 ? n : own_hint ? (options.hint.triangle & 0xFFFF) - 1 : -1;
        const CollisionTriangle* triangle = i >= 0 ? &lists.triangles[static_cast<std::size_t>(i)] : hint.triangle;
        CollisionTriangle changed;
        const TaggedObject* object = nullptr;
        if (triangle->tag() != 0 && target.tagged_objects) {
            object = levels.parts().find(triangle->tag(), triangle->id, target.self, {});
            const PartPolygon* polygon =
                object != nullptr && i >= 0 ? levels.parts().find_polygon(object->self, -1, i) : nullptr;
            if (polygon != nullptr && polygon->changed != 0) {
                changed = *triangle;
                changed.flags =
                    static_cast<u16>(polygon->flags | (triangle->flags & fmt::polygon_flags::kNoCollision &
                                                       ~model->polygons[static_cast<std::size_t>(i)].flags));
                changed.vertices = polygon->vertices;
                triangle = &changed;
            }
        }
        if ((triangle->plane & mask) == 0) continue;
        PlaneDistances d;
        d.end = low(along_normal(segment.end16, triangle->normal) - triangle->plane);
        d.start = low(along_normal(segment.start16, triangle->normal) - triangle->plane);
        Vec3i hit;
        if (d.end <= 0 || d.start >= 0 || !cross_triangle(segment, d, *triangle, hit)) continue;
        const bool passable = (triangle->flags & fmt::polygon_flags::kNoCollision) != 0;
        if (!passable) {
            segment.cut(hit);
            result.triangle = i >= 0 ? object_triangle_key(target.self, i) : options.hint.triangle;
            result.actor = target.self;
            if (n < 0) n = lists.starts[4];  // hit again: the others are not looked at
        }
        if (object == nullptr || asked_by_camera || (passable && kind == query::kShot)) continue;
        const s32 distance = std::abs(s32{d.start});
        if (distance < touched.distance) {
            touched.object = object->self;
            touched.distance = distance;
            touched.part = triangle->part;
        }
    }
    if (touched.object && options.raise && options.asker != nullptr) {
        // The cut direction in the space of the model, as the original adds it.
        touched.pos = plus(pos, segment.direction);
        send_touch(touched, kind, options.asker->self, options.asker->self);
    }
    if (result) direction = apply_rotation(turn, low(segment.direction));
    return result;
}

CastHit CollisionSystem::cast(const Vec3i& pos, Vec3i& direction, s32 kind, Actor* asker) {
    CastHit hit = cast_level(pos, direction, kind);
    if (asker == nullptr) return hit;
    for (const EntityRef ref : objects_near(*asker)) {
        Actor* object = world_.actor(ref);
        if (const CastHit other = cast_actor(*object, pos, direction, kind)) {
            hit.triangle = other.triangle;
            hit.actor = other.actor;
        }
    }
    return hit;
}

CastHit CollisionSystem::sight(const Vec3i& pos, Vec3i& direction, const Actor* skip) {
    constexpr s32 kPiece = 1000;  // cast_level() looks into the cells of the two ends only
    const EntityRef last = last_level_;
    const Vec3i whole = direction;
    const s32 longest = std::max({std::abs(whole.x), std::abs(whole.y), std::abs(whole.z)});
    const s32 pieces = longest / kPiece + 1;
    CastHit hit;
    for (s32 n = 0; n < pieces && !hit; ++n) {
        const auto at = [&](s32 i) {
            const auto part = [&](s32 length) { return static_cast<s32>(static_cast<s64>(length) * i / pieces); };
            return Vec3i{part(whole.x), part(whole.y), part(whole.z)};
        };
        const Vec3i from = at(n), to = at(n + 1);
        Vec3i way = minus(to, from);
        hit = cast_level(plus(pos, from), way, query::kShot);
        if (hit) direction = plus(from, way);
    }
    // Models: only those the line passes within their radius.
    ActorSystem& models = actors(world_);
    const auto square64 = [](s64 value) { return value * value; };
    const s64 length2 = std::max<s64>(square64(whole.x) + square64(whole.y) + square64(whole.z), 1);
    for (Actor* other = world_.actor(world_.game().all_actors); other != nullptr;
         other = world_.actor(other->next_actor)) {
        if (other == skip || other->no_object_collision != 0 || other->parent || other->being_removed != 0 ||
            models.data(*other).rigid == nullptr) {
            continue;
        }
        const Vec3i to = minus(other->pos, pos);
        const s64 along =
            static_cast<s64>(to.x) * whole.x + static_cast<s64>(to.y) * whole.y + static_cast<s64>(to.z) * whole.z;
        const s64 t = std::clamp<s64>(along * 4096 / length2, 0, 4096);
        const Vec3i off{static_cast<s32>(to.x - whole.x * t / 4096), static_cast<s32>(to.y - whole.y * t / 4096),
                        static_cast<s32>(to.z - whole.z * t / 4096)};
        if (square64(off.x) + square64(off.y) + square64(off.z) > square64(static_cast<s64>(other->radius) + 200))
            continue;
        if (const CastHit there = cast_actor(*other, pos, direction, query::kShot)) {
            hit.triangle = there.triangle;
            hit.actor = there.actor;
        }
    }
    last_level_ = last;
    return hit;
}

void CollisionSystem::send_touch(const TouchedPart& touched, s32 kind, EntityRef sender, EntityRef actor) {
    const s32 args[5] = {touched.part, touched.pos.x, touched.pos.y, touched.pos.z, actor.id};
    world_.scripts().send_message(touched.object, sender, kind, args);
}

TriangleRef CollisionSystem::triangle(s32 key, EntityRef level_ref) {
    TriangleRef out;
    if (key == 0) return out;
    const auto polygon = static_cast<std::size_t>((key & 0xFFFF) - 1);
    if (key < 0) {
        out.actor = world_.actor_at(static_cast<u32>(key) >> 16 & 0x7FFF);
        const fmt::StaticModel* model = out.actor != nullptr ? actors(world_).data(*out.actor).rigid : nullptr;
        if (model == nullptr || polygon >= model->polygons.size()) return {};
        out.polygon = &model->polygons[polygon];
        out.triangle = &levels(world_).files().rigid(*model).triangles[polygon];
        return out;
    }
    LevelData* data = levels(world_).data(level_ref);
    const TriangleCell place = triangle_cell(key);
    const s32 index = data != nullptr ? data->cell_index(place.x, place.z) : -1;
    const LoadedCell* cell = index >= 0 ? data->cells[static_cast<std::size_t>(index)].get() : nullptr;
    if (cell == nullptr || polygon >= cell->triangles.size()) return {};
    out.level = world_.level(level_ref);
    out.polygon = &data->geometry->file.cells[static_cast<std::size_t>(index)].polygons[polygon];
    out.triangle = &cell->triangles[polygon];
    return out;
}

TriangleRef CollisionSystem::contact_triangle(const Actor& actor, Contact contact) {
    switch (contact) {
        case Contact::Ground:
            return triangle(actor.ground_triangle, actor.ground_level);
        case Contact::Wall:
            return triangle(actor.wall_triangle, actor.wall_level);
        case Contact::Ledge:
            return triangle(actor.ledge_triangle, actor.ledge_level);
        case Contact::FloorBelow:
            return triangle(actor.floor_triangle, actor.ground_level);
    }
    return {};
}

// ---- Actor against actor --------------------------------------------------------------------------------------------

CollisionSystem::Box CollisionSystem::bounds(const Actor& actor) {
    const s32 half = actor.width >> 1;
    Box box;
    box.low = {wrap_sub(actor.pos.x, half), actor.pos.y - actor.height + actor.bottom_offset,
               wrap_sub(actor.pos.z, half)};
    box.high = {wrap_add(actor.pos.x, half), wrap_add(actor.pos.y, actor.bottom_offset), wrap_add(actor.pos.z, half)};
    return box;
}

CollisionSystem::Box CollisionSystem::swept_bounds(const Actor& actor) {
    Box box = bounds(actor);
    const auto stretch = [](s32 velocity, s32& low_side, s32& high_side) {
        s32& side = velocity > 0 ? high_side : low_side;
        side = wrap_add(side, velocity);
    };
    stretch(actor.vel.x, box.low.x, box.high.x);
    stretch(actor.vel.y, box.low.y, box.high.y);
    stretch(actor.vel.z, box.low.z, box.high.z);
    return box;
}

void CollisionSystem::build_lists() {
    constexpr std::size_t kMost = 0x3F;
    touchable_.clear();
    touchable_by_player_.clear();
    const auto add = [](std::vector<EntityRef>& list, EntityRef actor) {
        // A full list goes on in its last entry.
        if (list.size() > kMost) list.pop_back();
        list.push_back(actor);
        if (list.size() > kMost) list.resize(kMost);
    };
    for (Actor* actor = world_.actor(world_.game().all_actors); actor != nullptr;
         actor = world_.actor(actor->next_actor)) {
        if (actor->being_removed != 0) {
            actor->contact_flags = 0;
            continue;
        }
        // Being crushed is remembered for one more frame.
        if ((actor->contact_flags & 0x01000000) != 0) {
            actor->contact_flags = static_cast<s32>((static_cast<u32>(actor->contact_flags) & 0xFE000000u) | 2);
        } else {
            actor->contact_flags &= 0x7800;
        }
        if (actor->new_flags == 0 || (actor->collision_kind & 0x120C) != 0) {
            if ((static_cast<u32>(actor->collision_kind) & 0xFFFF6FEAu) != 0) add(touchable_by_player_, actor->self);
            if ((actor->collision_kind & ~0x38) != 0) add(touchable_, actor->self);
        }
    }
}

void CollisionSystem::store_previous_positions() {
    for (Actor* actor = world_.actor(world_.game().all_actors); actor != nullptr;
         actor = world_.actor(actor->next_actor)) {
        actor->moved = minus(actor->pos, actor->prev_pos);
        actor->prev_pos = actor->pos;
    }
}

bool CollisionSystem::collide_boxes(Actor& actor, Actor& other, const Box& swept, Vec3i& push,
                                    ContactCallback callback) {
    constexpr s32 kPushesDown = 0xC00;  // of collision_kind: crushers and the like, also tested along y
    const Box box = bounds(other);
    const bool solid = callback != nullptr && callback(world_, actor, other, true);

    int overlaps = 0;
    int axis = 0;
    s32 best = 0x3FFFFFFF;  // the shortest way out, signed
    const auto overlap = [&](int number, s32 low_a, s32 high_a, s32 low_b, s32 high_b, bool counts) {
        const s32 up = wrap_sub(high_b, low_a);
        const s32 down = wrap_sub(low_b, high_a);
        if (up <= 0 || down >= 0) return;
        if (counts) {
            if (std::abs(best) > up) best = up, axis = number;
            if (std::abs(best) > -down) best = down, axis = number;
        }
        ++overlaps;
    };
    overlap(2, swept.low.y, swept.high.y, box.low.y, box.high.y, (other.collision_kind & kPushesDown) != 0);
    overlap(1, swept.low.x, swept.high.x, box.low.x, box.high.x, true);
    overlap(3, swept.low.z, swept.high.z, box.low.z, box.high.z, true);
    if (overlaps != 3) return false;

    const s32 length = std::abs(best);
    best /= 2;
    const int slot = player_slot(actor);
    const bool can_push = (slot < 0 || world_.player(slot).invulnerable != 2) && actor.wall_triangle == 0 &&
                          (actor.contact_flags & 0x7000) == 0;
    const auto push_sideways = [&](s32& component, s32 side) {
        if (solid && std::abs(component) < length && can_push) {
            component = best < 0 ? best - 1 : best + 1;
            actor.contact_flags |= 8;
        }
        if (best > 0) actor.contact_flags |= side;
    };
    switch (axis) {
        case 1:
            push_sideways(push.x, 0x40);
            break;
        case 2:
            if (actor.ground_triangle == 0 && solid && std::abs(push.y) < length) push.y = best;
            if (best > 0) actor.contact_flags |= 0x80;
            if ((other.collision_kind & kPushesDown) != 0 && other.moved.y >= 0x3D && other.prev_pos.y < actor.pos.y &&
                (actor.contact_flags & 0x80) != 0 && actors(world_).data(other).rigid != nullptr) {
                actor.contact_flags |= 0x01000020;  // crushed
            }
            break;
        case 3:
            push_sideways(push.z, 0x100);
            break;
        default:
            break;
    }
    if (push.y < 0) actor.contact_flags |= 0x400;
    if (callback != nullptr) callback(world_, actor, other, false);
    return true;
}

bool CollisionSystem::collide_actors(Actor& actor, const Box& swept, Vec3i& push, ContactCallback callback) {
    bool hit = false;  // the answer of the last one alone counts, as in the original
    const auto& list = (actor.collision_kind & 1) != 0 ? touchable_by_player_ : touchable_;
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] == actor.self || actor.being_removed != 0) continue;
        Actor* other = world_.actor(list[i]);
        if (other != nullptr) hit = collide_boxes(actor, *other, swept, push, callback);
    }
    return hit;
}

std::vector<EntityRef> CollisionSystem::objects_near(const Actor& actor) {
    std::vector<EntityRef> found;
    if (actor.parent) return found;
    ActorSystem& models = actors(world_);
    for (Actor* other = world_.actor(world_.game().all_actors); other != nullptr;
         other = world_.actor(other->next_actor)) {
        if (other == &actor || other->no_object_collision != 0 || other->parent || other->being_removed != 0 ||
            models.data(*other).rigid == nullptr) {
            continue;
        }
        // The original takes the actor's own movement along y twice and never the other's.
        const s32 reach = wrap_add(
            wrap_add(square(other->radius + actor.radius), wrap_add(square(actor.moved.x), square(actor.moved.y))),
            wrap_add(wrap_add(square(actor.moved.z), square(other->moved.x)),
                     wrap_add(square(actor.moved.y), square(other->moved.z))));
        if (distance_squared(other->pos, actor.pos) < reach && found.size() < 32) found.push_back(other->self);
    }
    return found;
}

// ---- Movement -------------------------------------------------------------------------------------------------------

void CollisionSystem::ride_platform(Actor& actor, Actor* platform, Vec3i& motion, int slot) {
    if (actor.ignore_platform != 0) platform = nullptr;
    if (platform != nullptr && actor.platform == platform->self) {
        motion = minus(platform->pos, actor.platform_pos);
        const Vec3s turned{low(platform->rot.x - actor.platform_rot.x), low(platform->rot.y - actor.platform_rot.y),
                           low(platform->rot.z - actor.platform_rot.z)};
        actor.rot.y = low((turned.y + actor.rot.y) & 0xFFF);
        if (slot >= 0) {
            const PlayerMotionLinks& own = links_[static_cast<std::size_t>(slot)];
            for (s32* yaw : {own.wanted_yaw, own.view_yaw}) *yaw = (*yaw + turned.y) & 0xFFF;
        }
        const Vec3i offset = apply_rotation(rot_matrix_yxz(turned), actor.platform_offset);
        const Vec3i swing{offset.x - actor.platform_offset.x, offset.y - actor.platform_offset.y,
                          offset.z - actor.platform_offset.z};
        motion = plus(motion, swing);
        actor.prev_pos = plus(actor.prev_pos, swing);
    }
    actor.platform = platform != nullptr ? platform->self : EntityRef{};
    if (platform == nullptr) return;
    actor.platform_pos = platform->pos;
    actor.platform_rot = platform->rot;
    actor.platform_offset = low(minus(plus(actor.pos, motion), platform->pos));
    if ((platform->flags & 0x40000) != 0) motion = {};
}

void CollisionSystem::raise_contact(Actor& actor, EntityRef object, s32 for_object, s32 for_both) {
    ScriptSystem& scripts = world_.scripts();
    if (!object) {
        scripts.raise_event(actor.self, for_both, -1);
        return;
    }
    if (for_object != 0) scripts.raise_event(object, for_object, actor.self.id);
    scripts.raise_event(object, for_both, actor.self.id);
    scripts.raise_event(actor.self, for_both, object.id);
}

// One movement of one actor, in the order of the original: actors, walls, floor, ledge.
struct CollisionSystem::Mover {
    CollisionSystem& system;
    World& world;
    Actor& actor;
    const s32 mask;
    const ContactCallback callback;
    const int slot;  // of the player this is, -1 = none
    const bool is_camera;
    PlayerMotion* const motion;  // null for everybody but players
    PlayerMotionLinks* const links;
    const bool raise;  // tagged objects are told
    Vec3i vel{};
    Vec3i dir{};    // what is left of the movement
    CastHit hit{};  // of the last probe
    TouchedPart touched{};
    std::vector<EntityRef> objects;
    s32 result = 0;

    Mover(CollisionSystem& owner, Actor& moved, s32 bits, ContactCallback function)
        : system(owner),
          world(owner.world_),
          actor(moved),
          mask(bits),
          callback(function),
          slot(owner.player_slot(moved)),
          is_camera(std::ranges::any_of(
              world.players(), [&](const PlayerState& p) { return p.connected != 0 && p.camera == moved.self; })),
          motion(slot >= 0 ? &owner.motion(slot) : nullptr),
          links(slot >= 0 ? &owner.links(slot) : nullptr),
          raise(!is_camera && !(slot >= 0 && *links->death != 0)) {}

    bool is_player() const { return slot >= 0; }
    bool dying() const { return is_player() && *links->death != 0; }
    s32 frame() const { return world.game().frame; }

    // Level and objects. The place of the last level triangle stays in `hit` when nothing or an object was hit.
    bool probe(const Vec3i& from, s32 kind, bool tell) {
        CastOptions options;
        options.hint = hint;
        options.asker = &actor;
        options.touched = is_player() ? &touched : nullptr;
        options.raise = tell;
        touched = {};
        CastHit found = system.cast_level(from, dir, kind, options);
        if (!found.hint_left) hint = {};
        if (found.soft_floor) soft_floor = *found.soft_floor;
        if (!found) found.level = hit.level, found.cell_x = hit.cell_x, found.cell_z = hit.cell_z;
        off_level = found.off_level;
        found.actor = hit.actor;
        hit = found;
        if ((mask & collide::kObjects) == 0) return static_cast<bool>(hit);
        options.touched = &touched;
        options.hint = hint;
        for (const EntityRef ref : objects) {
            Actor* object = world.actor(ref);
            if (object == nullptr) continue;
            if (const CastHit other = system.cast_actor(*object, from, dir, kind, options)) {
                hit.triangle = other.triangle;
                hit.actor = other.actor;
            }
        }
        return static_cast<bool>(hit);
    }
    CastHint hint{};
    Vec3i reach{};  // from the middle of the actor to its side; both wall probes add to it, as in the original
    bool off_level = false;
    s32 soft_floor = 0xFFFFFF;

    void begin_probes(s32 key, EntityRef level, s32 cell_x, s32 cell_z) {
        hint = {key, level, cell_x, cell_z};
        hit = {};
        hit.level = level;
        hit.cell_x = cell_x;
        hit.cell_z = cell_z;
    }

    void take_platform_motion();
    void meet_actors();
    void probe_walls();
    void probe_around(s32& height, s32& side);
    void slide_and_unstick(s32 side);
    void probe_flying();
    void finish_walls();
    void probe_floor();
    void probe_below();
    void enter_level();
    void settle_on_floor();
    void probe_ledge();
    void slow_down();
    void note_contacts();
    s32 run();

    void reach_ahead(s32 pitch, s32 heading) {
        add_rotated_forward(reach, {low(pitch), low(heading), 0}, actor.depth >> 1);
    }

    s32 floor_y = 0;
    s32 floor_key = 0;
    s32 old_wall = 0;
    EntityRef old_wall_actor{};
    s32 old_contacts = 0;
};

void CollisionSystem::Mover::take_platform_motion() {
    Actor* platform = world.actor(actor.ledge_actor);
    if (platform == nullptr) platform = world.actor(actor.ground_actor);
    if (!is_player()) {
        Vec3i carried{};
        system.ride_platform(actor, platform, carried, slot);
        actor.pos.x = wrap_add(actor.pos.x, carried.x);
        actor.pos.z = wrap_add(actor.pos.z, carried.z);
        return;
    }
    // A player who leaves a platform keeps some of its speed in the air.
    Vec3i& carried = motion->carried;
    carried = {wrap_mul(carried.x, 3950) / 4096, 0, wrap_mul(carried.z, 3950) / 4096};
    system.ride_platform(actor, platform, carried, slot);
    if (platform == nullptr && (actor.ground_triangle != 0 || actor.ledge_triangle != 0)) carried.x = carried.z = 0;
    actor.pos = plus(actor.pos, carried);
}

void CollisionSystem::Mover::meet_actors() {
    Vec3i push{};
    if ((mask & collide::kActors) != 0 && system.collide_actors(actor, swept_bounds(actor), push, callback)) {
        vel = actor.vel;
        result |= 4;
        actor.contact_flags |= 1;
    }
    const bool hangs = is_player() && world.player(slot).movement_mode == static_cast<s32>(MovementMode::Hanging);
    if (!hangs) vel = plus(vel, push);
    if ((mask & collide::kObjects) != 0) objects = system.objects_near(actor);
}

// The wall probe goes round the actor: right, left and back on odd frames, along the movement on even ones.
void CollisionSystem::Mover::probe_around(s32& height, s32& side) {
    hint = {};
    const s32 sway = (frame() / 6 & 1) * 22 - 11;
    s32 length = is_player() ? 0x118 : actor.depth >> 1;
    const s32 yaw = actor.rot.y;
    const auto to = [&](s32 heading, s32 bit) {
        add_rotated_forward(reach, {0, low(heading & 0xFFF), 0}, length);
        side = bit;
        height = -actor.height >> 1;
    };
    switch (frame() % 6) {
        case 1:
            to(sway + 0x400 + yaw, 0x2000);
            return;
        case 3:
            to(sway - 0x400 + yaw, 0x1000);
            return;
        case 5:
            to(sway + 0x800 + yaw, 0x4000);
            return;
        default:
            break;
    }
    s32 heading;
    if ((frame() & 0xF) == 0) {
        heading = (yaw + 0x800) & 0xFFF;
        vel.x /= 2;
        vel.z /= 2;
    } else {
        heading = angle_or(vel.x, vel.z, yaw + 0x800);
    }
    const s32 quarter = (heading - yaw - 0x200) & 0xFFF;
    if (quarter < 0x400) {
        side = 0x1000;
    } else if (quarter < 0x800) {
        side = 0x800;
        length = actor.depth >> 1;
    } else {
        side = quarter < 0xC00 ? 0x2000 : 0x4000;
    }
    add_rotated_forward(reach, {0, low((sway + 0x800 + heading) & 0xFFF), 0}, length);
}

void CollisionSystem::Mover::probe_walls() {
    const bool hangs = is_player() && world.player(slot).movement_mode == static_cast<s32>(MovementMode::Hanging);
    s32 height = hangs ? -actor.height + 150 : -actor.height >> 1;
    s32 side = 0;  // contact bit of the side that is probed, 0 = the way ahead
    if ((mask & collide::kAround) != 0) {
        probe_around(height, side);
    } else {
        reach_ahead(0, angle_or(actor.vel.x, actor.vel.z, actor.rot.y));
        actor.contact_flags &= ~0x7800;
        reach.x = with_sign(reach.x, vel.x);
        reach.z = with_sign(reach.z, vel.z);
    }
    dir = {wrap_add(vel.x, reach.x), 0, wrap_add(vel.z, reach.z)};
    const Vec3i from{wrap_add(actor.pos.x, dir.x < 0 ? 10 : -10), wrap_add(actor.pos.y, height),
                     wrap_add(actor.pos.z, dir.z < 0 ? 10 : -10)};
    actor.wall_triangle = probe(from, query::kWall, raise) ? hit.triangle : 0;
    actor.contact_flags &= ~side;
    if (actor.wall_triangle != 0) actor.contact_flags |= side;
    dir = {wrap_sub(dir.x, reach.x), 0, wrap_sub(dir.z, reach.z)};
    if (is_player()) {
        slide_and_unstick(side);
        if (const TriangleRef wall = actor.wall_triangle != 0 ? system.triangle(hit) : TriangleRef{}) {
            if (wall.triangle->surface() == fmt::surface::kLava) *links->hazard = 2;
            if (wall.triangle->surface() == fmt::surface::kHurts) *links->hazard = 3;
        }
    }
    if ((side & 0x7000) != 0) {
        // Only the probe ahead decides which wall is touched.
        if (actor.wall_triangle != 0 && !is_camera) system.raise_contact(actor, hit.actor, 5, 7);
        actor.wall_triangle = old_wall;
        actor.wall_actor = old_wall_actor;
        actor.contact_flags = (actor.contact_flags & ~0x800) | (old_contacts & 0x800);
    }
}

void CollisionSystem::Mover::slide_and_unstick(s32 side) {
    int touching = 0;
    s32 last = 0;
    for (const s32 bit : {0x2000, 0x1000, 0x4000, 0x800}) {
        if ((actor.contact_flags & bit) == 0) continue;
        ++touching;
        last = bit;
    }
    if (touching == 1 && side != last && (actor.forward_speed <= 0 || last == 0x800)) dir.x = dir.z = 0;
    PlayerMotion::Place& place = motion->places[static_cast<std::size_t>(motion->next_place)];
    if (touching < 2) {
        place = {actor.pos, actor.rot.y};
        motion->stuck_frames = 0;
        motion->next_place = (motion->next_place + 1) % static_cast<s32>(motion->places.size());
        return;
    }
    // Walls on several sides: back towards where he was seven frames ago.
    actor.pos.x = lerp_fixed(actor.pos.x, place.pos.x, 2000);
    actor.pos.z = lerp_fixed(actor.pos.z, place.pos.z, 2000);
    if (world.player(slot).movement_mode != static_cast<s32>(MovementMode::Ground)) {
        actor.pos.y = lerp_fixed(actor.pos.y, place.pos.y, 2000);
    }
    actor.rot.y = low(lerp_angle(actor.rot.y, place.yaw, 2000));
    *links->wanted_yaw = actor.rot.y;
    if (side != 0x800) dir.x = dir.z = 0;
    if (motion->stuck_frames++ >= 11 && (side & 0x7000) != 0 && actor.wall_triangle != 0) {
        if (const TriangleRef wall = system.triangle(hit)) {
            actor.pos.x = wrap_sub(actor.pos.x, wall.triangle->normal.x / 30);
            actor.pos.z = wrap_sub(actor.pos.z, wall.triangle->normal.z / 30);
            actor.contact_flags &= ~side;
        }
    }
    actor.move_speed = 0;
    actor.forward_speed = 0;
}

void CollisionSystem::Mover::probe_flying() {
    reach_ahead(actor.rot.x, angle_or(vel.x, vel.z, actor.rot.y));
    actor.contact_flags &= ~0x7800;
    reach = {with_sign(reach.x, vel.x), with_sign(reach.y, vel.y), with_sign(reach.z, vel.z)};
    dir = plus(vel, reach);
    const s32 kind = (actor.collision_kind & 0x120C) != 0 ? query::kShot : query::kAny;
    actor.wall_triangle = probe(actor.pos, kind, raise) ? hit.triangle : 0;
    dir = {wrap_sub(dir.x, reach.x), 0, wrap_sub(dir.z, reach.z)};
}

void CollisionSystem::Mover::finish_walls() {
    if ((mask & (collide::kFlying | 0x10 | collide::kWalls)) == 0) {
        actor.wall_level = {};
        actor.wall_cell_x = actor.wall_cell_z = 0;
        actor.wall_actor = {};
        actor.wall_triangle = 0;
    }
    if (actor.wall_triangle != 0) {
        if (!is_camera) system.raise_contact(actor, hit.actor, 5, 7);
        result |= 1;
        actor.wall_actor = hit.actor;
        actor.wall_cell_x = low(hit.cell_x);
        actor.wall_cell_z = low(hit.cell_z);
        actor.wall_level = hit.level;
    }
    if (vel.x != dir.x || vel.z != dir.z) {
        dir.x = wrap_mul(dir.x, 2500) / 4096;
        dir.z = wrap_mul(dir.z, 2500) / 4096;
    }
    actor.pos.x = wrap_add(actor.pos.x, dir.x);
    actor.pos.z = wrap_add(actor.pos.z, dir.z);
}

// The floor under the actor, from its head to 0x800 below its feet. Leaves its height in floor_y.
void CollisionSystem::Mover::probe_below() {
    const Vec3i from{actor.pos.x, actor.pos.y - actor.height + actor.bottom_offset, actor.pos.z};
    dir = {0, actor.height + 0x800, 0};
    floor_key = probe(from, query::kFloor, false) ? hit.triangle : 0;
    floor_y = wrap_add(from.y, dir.y);
}

// The player stands on another level part than before.
void CollisionSystem::Mover::enter_level() {
    const LevelInstance* level = world.level(system.last_level_);
    if (level == nullptr || frame() - level->load_frame < 3 || frame() < 21) return;
    PlayerState& player = world.player(slot);
    if (motion->level_id != level->level_id) {
        if (player.level) world.scripts().raise_event(player.level, 3);
        world.scripts().raise_event(level->self, 2);
    }
    player.level = level->self;
    motion->level_id = level->level_id;
}

void CollisionSystem::Mover::probe_floor() {
    soft_floor = 0xFFFFFF;
    const auto tell = [&](s32 kind) { system.send_touch(touched, kind, {}, actor.self); };
    if (vel.y >= 0) {
        probe_below();
        if (is_player() && floor_key != 0) enter_level();
        actor.ground_cell_x = low(hit.cell_x);
        actor.ground_cell_z = low(hit.cell_z);
        actor.ground_level = hit.level;
        const bool part = touched.distance < kNothingTouched;
        if (actor.height < dir.y - 1) {
            if (!dying() && part) {
                if (touched.distance < actor.height) tell(query::kFloor);
                if (is_player()) tell(query::kStandingOn);
            }
            dir.y = vel.y;
            actor.ground_actor = {};
        } else {
            if (!dying()) {
                if (part) {
                    tell(query::kFloor);
                    if (is_player()) tell(query::kStandingOn);
                }
                system.raise_contact(actor, hit.actor, 5, 6);
            }
            result |= 2;
            dir.y -= actor.height;
            actor.ground_triangle = floor_key;
            actor.ground_actor = hit.actor;
        }
    } else {
        floor_y = actor.floor_y;
        if (actor.shadow != 0) {
            probe_below();
            if (is_player() && floor_key != 0) {
                world.player(slot).level = system.last_level_;
                if (touched.distance < kNothingTouched) tell(query::kStandingOn);
            }
        }
        // The ceiling.
        const Vec3i from{actor.pos.x, actor.pos.y + actor.bottom_offset - 25, actor.pos.z};
        dir = {0, wrap_sub(vel.y, actor.height), 0};
        hit.actor = {};
        actor.ground_triangle = probe(from, query::kFloor, raise) ? hit.triangle : 0;
        actor.ground_actor = hit.actor;
        actor.ground_cell_x = low(hit.cell_x);
        actor.ground_cell_z = low(hit.cell_z);
        actor.ground_level = hit.level;
        if (actor.ground_triangle != 0) {
            system.raise_contact(actor, hit.actor, 5, 6);
            result |= 2;
        }
        dir.y += actor.height;
        if (floor_y < actor.pos.y + dir.y) dir.y = floor_y - actor.pos.y;
    }
    if (is_player() && soft_floor < actor.height) *links->quicksand_depth = soft_floor;
}

void CollisionSystem::Mover::settle_on_floor() {
    if (actor.ground_triangle != 0) {
        // On a slope everybody slides, but with the slope under the player: the original keeps only that one.
        const Vec3i& slope = system.motion(is_player() ? slot : world.nearest_player(actor.pos)).floor_normal;
        const TriangleRef ground = is_player() ? TriangleRef{} : system.contact_triangle(actor, Contact::Ground);
        const s32 upright = is_player() ? slope.y : ground ? ground.triangle->normal.y : 0;
        if (std::abs(upright) < 0xB54) {
            const auto slide = [](s32 component) {
                const s32 eighth = component >> 3;
                return (eighth < 0 ? -square(eighth) : square(eighth)) / 3000;
            };
            actor.pos.x -= slide(slope.x);
            actor.pos.z -= slide(slope.z);
        }
    }
    actor.floor_y = floor_y;
    actor.floor_triangle = floor_key;
    actor.shadow_size = wrap_mul(0x800 - wrap_sub(actor.floor_y, actor.pos.y), actor.width) >> 13;
    if (actor.floor_y < actor.pos.y - (actor.height >> 1) || actor.shadow_size < 0) actor.shadow_size = 0;
    if (dir.y < vel.y) {
        if (is_player()) dir.y = wrap_mul(dir.y, 1500) / 4096;
        actor.contact_flags |= 0x400;
    }
    actor.pos.y = wrap_add(actor.pos.y, dir.y);
}

void CollisionSystem::Mover::probe_ledge() {
    Vec3i ahead{};
    add_rotated_forward(ahead, actor.rot, actor.depth - 0x50);
    const Vec3i from{wrap_add(actor.pos.x, ahead.x), actor.pos.y - actor.height, wrap_add(actor.pos.z, ahead.z)};
    dir = {0, 200, 0};
    // The objects are asked only when the level has no ledge there.
    const std::vector<EntityRef> all = std::exchange(objects, {});
    probe(from, query::kLedge, false);
    if (!hit) {
        objects = all;
        for (const EntityRef ref : objects) {
            Actor* object = world.actor(ref);
            CastOptions options;
            options.asker = &actor;
            options.touched = &touched;
            options.hint = hint;
            if (object == nullptr) continue;
            if (const CastHit other = system.cast_actor(*object, from, dir, query::kLedge, options)) {
                hit.triangle = other.triangle;
                hit.actor = other.actor;
            }
        }
    }
    actor.ledge_triangle = hit.triangle;
    actor.ledge_cell_x = low(hit.cell_x);
    actor.ledge_cell_z = low(hit.cell_z);
    actor.ledge_level = hit.level;
    const TriangleRef ledge = system.contact_triangle(actor, Contact::Ledge);
    if (hit.actor || (ledge && ledge.triangle->normal.y >= 0xDAD)) {
        actor.ledge_actor = hit.actor;
        system.raise_contact(actor, hit.actor, 5, 6);
        actor.pos.y = wrap_add(actor.pos.y, dir.y - 100);
    } else {
        actor.ledge_triangle = 0;
    }
}

void CollisionSystem::Mover::slow_down() {
    if (actor.drag.x == 0 && actor.drag.z == 0) return;
    const auto keep = [](s32 value, s32 part) { return wrap_mul(value, part) / 4096; };
    actor.vel.x = keep(actor.vel.x, actor.drag.x);
    actor.vel.y = keep(wrap_sub(actor.vel.y, actor.root_motion.y), actor.drag.y);
    actor.vel.z = keep(actor.vel.z, actor.drag.z);
    if ((actor.contact_flags & 0x400) != 0) {
        actor.vel.y = keep(wrap_sub(actor.vel.y, actor.root_motion.y), actor.ceiling_bounce);
    }
    if (actor.vel.y < 200) actor.vel.y += actor.gravity;
    actor.vel.y = std::min(actor.vel.y, 200);
}

// Tells the lower or the farther of two touching actors which side was touched.
void CollisionSystem::Mover::note_contacts() {
    if (Actor* wall = world.actor(actor.wall_actor)) {
        (wall->prev_pos.x < actor.prev_pos.x ? actor : *wall).contact_flags |= 0x40;
        (wall->prev_pos.z < actor.prev_pos.z ? actor : *wall).contact_flags |= 0x100;
    }
    if (Actor* ground = world.actor(actor.ground_actor)) {
        const bool above = ground->prev_pos.y < actor.prev_pos.y;
        Actor& under = above ? actor : *ground;
        const Actor& over = above ? *ground : actor;
        under.contact_flags |= 0x80;
        if (over.damage != 0 && (over.collision_kind & 0xC00) != 0) under.contact_flags |= 0x010000A0;
    }
}

s32 CollisionSystem::Mover::run() {
    old_wall = actor.wall_triangle;
    old_wall_actor = actor.wall_actor;
    old_contacts = actor.contact_flags;
    take_platform_motion();
    vel = actor.vel;
    if ((actor.local_vel.x | actor.local_vel.y | actor.local_vel.z) != 0) add_rotated(vel, actor.local_vel, actor.rot);
    meet_actors();

    if (actor.collision_wait <= 0) {
        actor.previous_checked_pos = actor.last_checked_pos;
        actor.collision_wait = actor.collision_interval;
        dir = vel;
        actor.script_value_194 = 50000000;

        begin_probes(actor.wall_actor ? 0 : actor.wall_triangle, actor.wall_level, actor.wall_cell_x,
                     actor.wall_cell_z);
        actor.wall_triangle = 0;
        actor.wall_actor = {};
        if ((mask & collide::kWalls) != 0) probe_walls();
        if ((mask & collide::kFlying) != 0) probe_flying();
        finish_walls();

        const bool keep_floor = vel.y <= 0 || actor.moved.y >= 0;
        begin_probes(!keep_floor || actor.ground_actor ? 0
                     : actor.shadow != 0               ? actor.floor_triangle
                                                       : actor.ground_triangle,
                     actor.ground_level, actor.ground_cell_x, actor.ground_cell_z);
        actor.ground_triangle = 0;
        actor.ground_actor = {};
        if ((mask & collide::kFloor) != 0) {
            probe_floor();
        } else {
            dir.y = vel.y;
            floor_y = actor.floor_y;
        }
        settle_on_floor();

        begin_probes(actor.ledge_triangle, actor.ledge_level, actor.ledge_cell_x, actor.ledge_cell_z);
        actor.ledge_triangle = 0;
        actor.ledge_actor = {};
        if ((mask & collide::kLedge) != 0) probe_ledge();

        actor.last_checked_pos = actor.pos;
        actor.flags = (actor.flags & ~0x40) | (off_level ? 0x40 : 0);
    } else {
        --actor.collision_wait;
        if (actor.ground_triangle == 0) actor.pos.y = wrap_add(actor.pos.y, vel.y);
        if (actor.wall_triangle == 0) {
            actor.pos.x = wrap_add(actor.pos.x, vel.x);
            actor.pos.z = wrap_add(actor.pos.z, vel.z);
        }
    }
    slow_down();
    note_contacts();
    // Nobody leaves the part of the level that is there.
    if ((actor.flags & 0x1040) == 0x40 && !is_camera && world.game().actors_ignore_push == 0 && frame() >= 21) {
        actor.pos = actor.prev_pos;
    }
    return result;
}

s32 CollisionSystem::move(Actor& actor, s32 mask, ContactCallback callback) {
    updating_actor_ = actor.self;
    player_moved_last_ = player_slot(actor) >= 0 ? 1 : 0;
    return Mover(*this, actor, mask, callback).run();
}

}  // namespace blasto
