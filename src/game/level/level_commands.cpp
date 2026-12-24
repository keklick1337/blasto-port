// The script commands of the levels: places and waypoints, level flags, distances and angles, and the polygons of
// tagged objects.

#include "game/actors/actors.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <string>

namespace blasto {
namespace {

constexpr s32 kFlags = 512;
constexpr s32 kNoWaypoint = 8;  // steps of a path; also "none"
constexpr s32 kWaypointRadius = 0x118;

s16 low(s32 value) { return static_cast<s16>(value); }
u8 byte(s32 value) { return static_cast<u8>(value); }

// ---- Level flags ----------------------------------------------------------------------------------------------------

void set_flag(Call& call, EntityRef level, u8 value) {
    LevelInstance* instance = call.world.level(level);
    const s32 flag = call.arg(0);
    if (instance != nullptr && flag > 0 && flag < kFlags) instance->flags[flag] = value;
}

// [8005D780]
void remove_actors_without_flag(World& world) {
    const LevelInstance* first = world.level(world.first_level());
    if (first == nullptr) return;
    EntityRef next = world.game().all_actors;
    while (Actor* actor = world.actor(next)) {
        next = actor->next_actor;
        const LevelInstance* level = world.level(actor->level);
        if (level == nullptr) level = first;
        const s32 flag = actor->required_flag;
        if (flag > 0 && flag < kFlags && level->flags[flag] == 0) world.remove_actor(*actor);
    }
}

// ---- Waypoints ------------------------------------------------------------------------------------------------------

fmt::Waypoint waypoint_of(World& world, const Actor& actor, s32 step) {
    const s32 number = actor.waypoint_ids[step & 7];
    const fmt::Waypoint* point = levels(world).waypoint(actor.level, number);
    return point != nullptr ? *point : fmt::Waypoint{};
}

// The bytes of a path: the eight waypoints, then the eight actions.
u8& path_byte(Actor& actor, s32 index) {
    index &= 15;
    return index < 8 ? actor.waypoint_ids[index] : actor.waypoint_actions[index - 8];
}

// [8005EC9C]
s32 next_waypoint_with_action(Call& call, const Actor& self) {
    s32 step = call.arg(0);
    const s32 action = call.arg(1);
    if (step < 0 || step >= kNoWaypoint) return step;
    const Actor* player = call.world.actor(call.player().actor);
    if (player == nullptr) return kNoWaypoint;
    const s32 limit =
        step == 0 ? 0xFFFFFFF : distance_squared_flat(waypoint_of(call.world, self, step).position, self.pos);
    s32 best = -1;
    for (; step < kNoWaypoint; ++step) {
        if (self.waypoint_actions[step] != action) continue;
        if (best < 0) best = step;
        if (distance_squared_flat(waypoint_of(call.world, self, step).position, player->pos) < limit) return best;
    }
    return kNoWaypoint;
}

// ---- Vectors --------------------------------------------------------------------------------------------------------

// [8005E800]
void vector_to_angles(Call& call, const Actor& self) {
    const Vec3i v{call.arg(0), call.arg(1), call.arg(2)};
    const s32 flat = csqrt(wrap_add(wrap_mul(v.x, v.x), wrap_mul(v.z, v.z)) >> 12);
    const s32 pitch = (heading_of(v.y, flat) + 0x800) & 0xFFF;
    const s32 yaw = heading_of(v.x, v.z);
    call.out(3, pitch);
    call.out(4, yaw);
    if (call.count() < 6) return;
    const s32 divisor = call.arg(6);
    const s32 frames = divisor != 0 ? std::abs(angle_difference(yaw, self.rot.y) / divisor) : 0;
    call.result(frames);
    call.out(5, frames != 0 ? angle_difference(self.rot.x, pitch) / frames : 0);
}

// [8005F600]
void rotate_vector(Call& call, Actor& self) {
    const Vec3s angles{low(call.arg(0)), low(call.arg(1)), low(call.arg(2))};
    const bool own = call.count() < 4;
    const Vec3i in = own ? self.work_vector : Vec3i{call.arg(3), call.arg(4), call.arg(5)};
    Vec3i out = apply_rotation(rot_matrix_yxz(angles), {low(in.x), low(in.y), low(in.z)});
    if (call.count() == 7) {
        const s32 scale = call.arg(6);
        out = {wrap_mul(out.x, scale) / 4096, wrap_mul(out.y, scale) / 4096, wrap_mul(out.z, scale) / 4096};
    }
    if (own) {
        self.work_vector = out;
    } else {
        call.out(3, out.x);
        call.out(4, out.y);
        call.out(5, out.z);
    }
    call.result(1);
}

// [8005F440]
void interpolate_vector(Call& call) {
    const Vec3i from = call.vec(1);
    const Vec3i to = call.vec(2);
    const s32 step = call.arg(3);
    const s32 steps = call.arg(4);
    if (steps == 0) return;
    const auto mix = [&](s32 a, s32 b) { return wrap_add(a, wrap_mul(wrap_sub(b, a), step) / steps); };
    call.out(0, Vec3i{mix(from.x, to.x), mix(from.y, to.y), mix(from.z, to.z)});
}

// [80060230]
void push_toward_point(Call& call, Actor& self) {
    const Vec3i point{call.arg(0), call.arg(1), call.arg(2)};
    const s32 speed = call.arg(3);
    const s32 frames = speed != 0 ? csqrt(distance_squared(point, self.pos) >> 12) / speed : 0;
    call.result(frames);
    if (frames == 0) return;
    self.vel.x = wrap_add(self.vel.x, wrap_sub(point.x, self.pos.x) / frames);
    self.vel.y = wrap_add(self.vel.y, wrap_sub(point.y, self.pos.y) / frames);
    self.vel.z = wrap_add(self.vel.z, wrap_sub(point.z, self.pos.z) / frames);
}

// [8006043C]
s32 ring_difference(s32 from, s32 to, s32 range) {
    s32 way = wrap_sub(to, from);
    if (range / 2 < way) way = wrap_sub(way, range);
    if (way < -(range / 2)) way = wrap_add(way, range);
    return way;
}

// ---- Polygons of tagged objects -------------------------------------------------------------------------------------

using PartFunction = std::function<void(Call&, TaggedObject&, std::vector<PartPolygon>&)>;

void bind_part(CommandTable& commands, std::string_view name, PartFunction function) {
    commands.bind(name, [function = std::move(function)](Call& call) {
        TaggedObject* object = call.world.tagged_object(call.subject);
        if (object != nullptr) function(call, *object, levels(call.world).parts().polygons(object->self));
    });
}

bool is_drawn(const PartPolygon& polygon) { return polygon.type == 1 || polygon.type == 3; }

// The collision reads the polygons of a level from its loaded cells.
void copy_to_cell(World& world, const TaggedObject& object, const PartPolygon& polygon) {
    if (polygon.cell < 0) return;
    const LevelData* data = levels(world).data(object.level);
    LoadedCell* cell = data != nullptr ? data->cell(polygon.cell & 0xFFFF, polygon.cell >> 16) : nullptr;
    if (cell == nullptr || static_cast<std::size_t>(polygon.polygon) >= cell->triangles.size()) return;
    CollisionTriangle& triangle = cell->triangles[static_cast<std::size_t>(polygon.polygon)];
    triangle.flags = polygon.flags;
    triangle.vertices = polygon.vertices;
}

// The picture on a polygon; null when there is none.
const fmt::Texture* texture_of(World& world, const TaggedObject& object, const PartPolygon& polygon) {
    const auto pick = [&](const auto& polygons, const auto& textures) -> const fmt::Texture* {
        if (static_cast<std::size_t>(polygon.polygon) >= polygons.size()) return nullptr;
        const s32 number = polygons[static_cast<std::size_t>(polygon.polygon)].texture;
        if (number < 0 || number >= static_cast<s32>(textures.size())) return nullptr;
        const fmt::Texture& texture = textures[static_cast<std::size_t>(number)];
        return texture.width > 1 && texture.height > 1 ? &texture : nullptr;
    };
    if (polygon.cell < 0) {
        const Actor* actor = world.actor(object.actor);
        const fmt::StaticModel* model = actor != nullptr ? actors(world).data(*actor).rigid : nullptr;
        return model != nullptr ? pick(model->polygons, model->textures) : nullptr;
    }
    const LevelData* data = levels(world).data(object.level);
    if (data == nullptr) return nullptr;
    const s32 cell = data->cell_index(polygon.cell & 0xFFFF, polygon.cell >> 16);
    if (cell < 0) return nullptr;
    const fmt::Level& file = data->geometry->file;
    return pick(file.cells[static_cast<std::size_t>(cell)].polygons, file.textures);
}

void set_color(PartPolygon& polygon, s32 r, s32 g, s32 b) {
    if (!is_drawn(polygon)) return;
    polygon.colors.fill({byte(r), byte(g), byte(b)});
    polygon.changed = 1;
}

void set_part_color(std::vector<PartPolygon>& polygons, s32 part, s32 r, s32 g, s32 b) {  // [80081D58]
    for (PartPolygon& polygon : polygons) {
        if (polygon.part == part) set_color(polygon, r, g, b);
    }
}

// Moves and scales the texture coordinates of the file; 4096 = the whole texture.  // [800817E8]
void place_texture(World& world, const TaggedObject& object, PartPolygon& polygon, s32 u, s32 v, s32 scale_u,
                   s32 scale_v) {
    const fmt::Texture* texture = texture_of(world, object, polygon);
    if (texture == nullptr) return;
    // The console counts a texture of 4 bits in bytes: it moves by two texels.
    const s32 step = texture->bits == 4 ? 2 : 1;
    const s32 left = wrap_mul(u, texture->width / step) / 4096 * step;
    const s32 top = wrap_mul(v, texture->height) / 4096;
    const s32 width = wrap_mul(texture->width - 1, scale_u) / 4096;
    const s32 height = wrap_mul(texture->height - 1, scale_v) / 4096;
    for (std::size_t i = 0; i < 3; ++i) {
        polygon.uv[i][0] = byte(left + width * polygon.rest_uv[i][0] / (texture->width - 1));
        polygon.uv[i][1] = byte(top + height * polygon.rest_uv[i][1] / (texture->height - 1));
    }
    polygon.changed = 1;
}

s32 scroll_part(World& world, const TaggedObject& object, std::vector<PartPolygon>& polygons, s32 part, s32 u, s32 v,
                s32 scale_u, s32 scale_v) {  // [80081BF0]
    s32 count = 0;
    for (PartPolygon& polygon : polygons) {
        if (polygon.part != part || polygon.type != 3) continue;
        place_texture(world, object, polygon, u, v, scale_u, scale_v);
        ++count;
    }
    return count;
}

// The corners swing around their places.  // [80083030]
void wave_part(World& world, const TaggedObject& object, std::vector<PartPolygon>& polygons, s32 part) {
    const s32 frame = world.game().frame;
    for (PartPolygon& polygon : polygons) {
        if (polygon.part != part || !is_drawn(polygon)) continue;
        // All three corners take their way along z from the x of the first.
        const s32 along_z = rsin((((polygon.rest_vertices[0].x >> 1) + frame) << 6) & 0xFC0) >> 6;
        for (std::size_t i = 0; i < 3; ++i) {
            const Vec3s& rest = polygon.rest_vertices[i];
            polygon.vertices[i].x = low(rest.x + (rsin(((rest.z + frame) << 7) & 0xF80) >> 5));
            polygon.vertices[i].z = low(rest.z + along_z);
        }
        polygon.changed = 1;
        copy_to_cell(world, object, polygon);
    }
}

// [8008361C]
void animate_liquid(Call& call, TaggedObject& object, std::vector<PartPolygon>& polygons) {
    const s32 part = call.arg(0);
    const s32 light = call.arg(1) < 0x41 ? call.arg(1) : 0x80 - call.arg(1);
    set_part_color(polygons, part, light, light >> 1, light >> 2);
    const s32 frame = call.world.game().frame;
    scroll_part(call.world, object, polygons, part, (frame << 9) & 0x800, (frame << 8) & 0x800, 0x1000, 0x1000);
    wave_part(call.world, object, polygons, part);
}

Vec3i centre_of(const PartPolygon& polygon) {
    const auto& v = polygon.rest_vertices;
    return {polygon.origin.x + (v[0].x + v[1].x + v[2].x) / 3, polygon.origin.y + (v[0].y + v[1].y + v[2].y) / 3,
            polygon.origin.z + (v[0].z + v[1].z + v[2].z) / 3};
}

void out_position(Call& call, int first, const TaggedObject& object, const Vec3i& pos) {
    const Actor* actor = call.world.actor(object.actor);
    const Vec3i origin = actor != nullptr ? actor->pos : Vec3i{};
    call.out(first, wrap_add(origin.x, pos.x));
    call.out(first + 1, wrap_add(origin.y, pos.y));
    call.out(first + 2, wrap_add(origin.z, pos.z));
}

// The scripts count the polygons of a part from the last one of the file.
const PartPolygon* polygon_of_part(const std::vector<PartPolygon>& polygons, s32 part, s32 index) {
    for (auto it = polygons.rbegin(); it != polygons.rend(); ++it) {
        if (it->part == part && --index == -1) return &*it;
    }
    return nullptr;
}

// [800821B0]
void part_centre(Call& call, TaggedObject& object, std::vector<PartPolygon>& polygons) {
    Vec3i sum{};
    s32 count = 0;
    for (const PartPolygon& polygon : polygons) {
        if (polygon.part != call.arg(0)) continue;
        const Vec3i centre = centre_of(polygon);
        sum = {wrap_add(sum.x, centre.x), wrap_add(sum.y, centre.y), wrap_add(sum.z, centre.z)};
        ++count;
    }
    call.result(count != 0 ? -1 : 0);
    if (count != 0) out_position(call, 1, object, {sum.x / count, sum.y / count, sum.z / count});
}

// [80082728]
void part_polygon_normal(Call& call, TaggedObject&, std::vector<PartPolygon>& polygons) {
    const PartPolygon* polygon = polygon_of_part(polygons, call.arg(0), call.arg(1));
    call.result(polygon != nullptr ? -1 : 0);
    if (polygon == nullptr) return;
    const auto& rest = polygon->rest_vertices;
    const auto from_first = [&](std::size_t i) {
        return Vec3i{rest[i].x - rest[0].x, rest[i].y - rest[0].y, rest[i].z - rest[0].z};
    };
    const std::array<Vec3i, 3> v = {Vec3i{}, from_first(1), from_first(2)};
    Vec3i n{};
    for (std::size_t i = 0; i < 3; ++i) {
        const Vec3i& a = v[i];
        const Vec3i& b = v[(i + 1) % 3];
        n.x = wrap_add(n.x, wrap_mul(a.y - b.y, a.z + b.z));
        n.y = wrap_add(n.y, wrap_mul(a.z - b.z, a.x + b.x));
        n.z = wrap_add(n.z, wrap_mul(a.x - b.x, a.y + b.y));
    }
    const auto is_long = [](s32 value) { return static_cast<u32>(value) + 0x8000u > 0x10000u; };
    if (is_long(n.x) || is_long(n.y) || is_long(n.z)) n = {n.x >> 12, n.y >> 12, n.z >> 12};
    n = vector_normal(n);
    call.out(2, -n.x);
    call.out(3, -n.y);
    call.out(4, -n.z);
}

// [8008200C]
void part_color(Call& call, TaggedObject&, std::vector<PartPolygon>& polygons) {
    std::array<u8, 3> color{};
    s32 found = 0;
    for (auto it = polygons.rbegin(); it != polygons.rend() && found == 0; ++it) {
        if (it->part != call.arg(0)) continue;
        if (is_drawn(*it)) color = it->colors[0];
        if (it->type != 20) found = -1;
    }
    call.result(found);
    for (int i = 0; i < 3; ++i) call.out(1 + i, color[static_cast<std::size_t>(i)]);
}

void register_part_commands(CommandTable& commands) {
    bind_part(commands, "animate_liquid_surface", animate_liquid);
    commands.bind("claim_texture", [](Call& call) { call.result(1); });  // all textures are always there
    bind_part(commands, "get_part_polygon_normal", part_polygon_normal);
    bind_part(commands, "get_part_polygon_center",
              [](Call& call, TaggedObject& object, std::vector<PartPolygon>& polygons) {
                  const PartPolygon* polygon = polygon_of_part(polygons, call.arg(0), call.arg(1));
                  call.result(polygon != nullptr ? -1 : 0);
                  if (polygon != nullptr) out_position(call, 2, object, centre_of(*polygon));
              });
    bind_part(commands, "get_part_center", part_centre);
    bind_part(commands, "set_part_solid", [](Call& call, TaggedObject& object, std::vector<PartPolygon>& polygons) {
        for (PartPolygon& polygon : polygons) {
            if (polygon.part != call.arg(0)) continue;
            polygon.flags = static_cast<u16>(call.arg(1) != 0 ? polygon.flags & ~fmt::polygon_flags::kNoCollision
                                                              : polygon.flags | fmt::polygon_flags::kNoCollision);
            polygon.changed = 1;
            copy_to_cell(call.world, object, polygon);
        }
    });
    bind_part(commands, "scroll_part_texture",
              [](Call& call, TaggedObject& object, std::vector<PartPolygon>& polygons) {
                  const bool moves = call.text(1).empty();
                  s32 count = 0;
                  if (moves) {
                      count = scroll_part(call.world, object, polygons, call.arg(0), call.arg(2), call.arg(3),
                                          call.arg(4), call.arg(5));
                  } else {
                      count = static_cast<s32>(std::count_if(polygons.begin(), polygons.end(), [&](const auto& p) {
                          return p.part == call.arg(0) && p.type == 3;
                      }));
                  }
                  call.result(count);
              });
    bind_part(commands, "get_part_color", part_color);
    bind_part(commands, "set_part_color", [](Call& call, TaggedObject&, std::vector<PartPolygon>& polygons) {
        set_part_color(polygons, call.arg(0), call.arg(1), call.arg(2), call.arg(3));
    });
    // [80081EDC]
    bind_part(commands, "set_part_color_trail", [](Call& call, TaggedObject&, std::vector<PartPolygon>& polygons) {
        for (PartPolygon& polygon : polygons) {
            const s32 behind = call.arg(0) - polygon.part;
            if (behind < 0 || behind > 8) continue;
            set_color(polygon, call.arg(1) >> behind, call.arg(2) >> behind, call.arg(3) >> behind);
        }
    });
}

void register_waypoint_commands(CommandTable& commands) {
    commands.bind("wait_near_waypoint", [](Call& call, Actor& self) {
        const s32 radius = call.count() == 3 ? call.arg(2) : kWaypointRadius;
        const Vec3i point = waypoint_of(call.world, self, call.arg(0)).position;
        if (distance_squared_flat(point, self.pos) >= wrap_mul(radius, radius)) call.wait();
    });
    commands.bind("get_waypoint_x",
                  [](Call& call, Actor& self) { call.result(waypoint_of(call.world, self, call.arg(0)).position.x); });
    commands.bind("get_waypoint_y",
                  [](Call& call, Actor& self) { call.result(waypoint_of(call.world, self, call.arg(0)).position.y); });
    commands.bind("get_waypoint_z",
                  [](Call& call, Actor& self) { call.result(waypoint_of(call.world, self, call.arg(0)).position.z); });
    commands.bind("get_waypoint_value",
                  [](Call& call, Actor& self) { call.result(waypoint_of(call.world, self, call.arg(0)).yaw); });
    commands.bind("find_next_waypoint_with_action",
                  [](Call& call, Actor& self) { call.result(next_waypoint_with_action(call, self)); });
    commands.bind("find_waypoint_with_action", [](Call& call, Actor& self) {  // [8005EDF0]
        s32 step = std::max(call.arg(0), 0);
        while (step < kNoWaypoint && self.waypoint_actions[step] != call.arg(1)) ++step;
        call.result(step);
    });
    commands.bind("get_waypoint_id", [](Call& call, Actor& self) { call.result(path_byte(self, call.arg(0))); });
    // Both work on another actor when one is given in front.
    commands.bind("get_waypoint_id_of", [](Call& call, Actor& self) {
        Actor* actor = call.count() == 1 ? &self : call.world.actor(call.ref(0));
        call.result(actor != nullptr ? path_byte(*actor, call.arg(call.count() == 1 ? 0 : 1)) : 0);
    });
    commands.bind("set_waypoint_id", [](Call& call, Actor& self) {
        const int first = call.count() == 2 ? 0 : 1;
        Actor* actor = first == 0 ? &self : call.world.actor(call.ref(0));
        const u8 id = byte(call.arg(first + 1));
        if (actor != nullptr) path_byte(*actor, call.arg(first)) = id;
        call.result(id);
    });
}

void register_distance_commands(CommandTable& commands) {
    const auto point = [](const Call& call) { return Vec3i{call.arg(0), call.arg(1), call.arg(2)}; };
    commands.bind("get_far_distance", [](Call& call) { call.result(40000); });
    commands.bind("distance_squared_to_actor", [](Call& call, Actor& self) {
        const Actor* other = call.world.actor(call.ref(0));
        call.result(other != nullptr ? distance_squared(other->pos, self.pos) : kFarAway);
    });
    commands.bind("distance_squared_to_point",
                  [point](Call& call, Actor& self) { call.result(distance_squared(point(call), self.pos)); });
    commands.bind("distance_squared_to_waypoint", [](Call& call, Actor& self) {
        call.result(distance_squared(waypoint_of(call.world, self, call.arg(0)).position, self.pos));
    });
    commands.bind("home_distance_squared_to_point",
                  [point](Call& call, Actor& self) { call.result(distance_squared(self.home_pos, point(call))); });
    commands.bind("get_player_distance_squared",
                  [](Call& call, Actor& self) { call.result(self.player_distance_squared); });
}

void register_vector_commands(CommandTable& commands) {
    commands.bind("ring_difference",
                  [](Call& call) { call.result(ring_difference(call.arg(0), call.arg(1), call.arg(2))); });
    commands.bind("push_toward_point", push_toward_point);
    commands.bind("angle_from_point", [](Call& call, Actor& self) {  // [800601E8]
        call.result(heading_of(wrap_sub(self.pos.x, call.arg(0)), wrap_sub(self.pos.z, call.arg(1))));
    });
    commands.bind("angle_to", [](Call& call, Actor& self) {  // [8005E778]
        if (call.count() == 2) {
            call.result(heading_of(call.arg(0), call.arg(1)));
            return;
        }
        const Actor* other = call.world.actor(call.ref(0));
        call.result(
            other != nullptr ? heading_of(wrap_sub(self.pos.x, other->pos.x), wrap_sub(self.pos.z, other->pos.z)) : 0);
    });
    commands.bind("vector_to_angles", [](Call& call, Actor& self) { vector_to_angles(call, self); });
    commands.bind("rotate_vector", rotate_vector);
    commands.bind("interpolate_vector", interpolate_vector);
    commands.bind("swap", [](Call& call) {
        call.out(0, call.arg(1));
        call.out(1, call.arg(0));
        call.result(call.arg(0));
    });
}

void register_player_place_commands(CommandTable& commands) {
    const auto player = [](Call& call) { return call.world.actor(call.player().actor); };
    commands.bind("get_player_x", [player](Call& call) { call.result(player(call) ? player(call)->pos.x : 0); });
    commands.bind("get_player_y", [player](Call& call) { call.result(player(call) ? player(call)->pos.y : 0); });
    commands.bind("get_player_z", [player](Call& call) { call.result(player(call) ? player(call)->pos.z : 0); });
    commands.bind("get_player_yaw", [player](Call& call) { call.result(player(call) ? player(call)->rot.y : 0); });
    commands.bind("set_player_yaw", [player](Call& call) {
        if (Actor* actor = player(call)) actor->rot.y = low(call.arg(0));
        const auto& links = collision(call.world).links(call.player_slot());
        *links.wanted_yaw = *links.view_yaw = call.arg(0);
    });
    commands.bind("copy_camera_transform", [](Call& call, Actor& self) {  // [8005D6A0]
        const Actor* camera = call.world.actor(call.player().camera);
        if (camera == nullptr) return;
        self.rot = call.player().camera_rot;  // of the picture: the camera's actor may have moved on since
        self.pos = call.player().camera_pos;
        call.result(camera->script_short_a);
    });
    commands.bind("reset_player_trail", [player](Call& call) {
        if (const Actor* actor = player(call)) reset_safe_positions(call.player(), *actor);
    });
    commands.bind("kill_player", [](Call& call) {
        call.result(kill_player(call.world, call.player_slot(), call.arg(0), call.arg(1)));
    });
    commands.bind("is_player_firing",
                  [](Call& call) { call.result(call.world.system<PlayerSystem>().body(call.player_slot()).can_act); });
}

void register_world_commands(CommandTable& commands) {
    commands.bind("set_level_flag", [](Call& call, Actor& self) { set_flag(call, self.level, 1); });
    commands.bind("clear_level_flag", [](Call& call, Actor& self) { set_flag(call, self.level, 0); });
    const auto level_of_object = [](Call& call) {
        const TaggedObject* object = call.world.tagged_object(call.subject);
        return object != nullptr ? object->level : EntityRef{};
    };
    commands.bind("set_surface_level_flag",
                  [level_of_object](Call& call) { set_flag(call, level_of_object(call), 1); });
    commands.bind("clear_surface_level_flag",
                  [level_of_object](Call& call) { set_flag(call, level_of_object(call), 0); });
    commands.bind("remove_actors_without_flag", [](Call& call) { remove_actors_without_flag(call.world); });
    commands.bind("set_respawn_delay", [](Call& call, Actor& self) {  // [80055BD4]
        const s32 ticks = call.arg(0);
        levels(call.world).set_respawn_time(self, ticks < 0 ? kNeverRespawns : call.world.game().game_time + ticks);
    });
    commands.bind("move_and_collide", [](Call& call, Actor& self) { collision(call.world).move(self, call.arg(0)); });
    commands.bind("get_surface_type", [](Call& call, Actor& self) {  // [8005D5C8]
        const s32 contact = call.arg(0);
        const TriangleRef found =
            contact >= 1 && contact <= 4
                ? collision(call.world).contact_triangle(self, static_cast<CollisionSystem::Contact>(contact))
                : TriangleRef{};
        call.result(found ? found.triangle->surface() : -1);
    });
    commands.bind("get_ground_height",
                  [](Call& call) { call.result(levels(call.world).water_height(call.arg(0), call.arg(1))); });
    commands.bind("set_level_visible", [](Call& call) {  // [8006CB70]
        call.result(-1);
        LevelInstance* level = levels(call.world).find_level(call.text(0));
        if (level == nullptr) return;
        call.result(level->visible);
        if (call.count() >= 2) level->visible = call.arg(1);
    });
    commands.bind("reveal_map_section", [](Call& call) {  // [80092D44]
        LevelInstance* level = call.world.level(call.player().level);
        const s32 section = call.arg(0) & 15;
        if (level == nullptr || section >= 9) return;
        levels(call.world).reveal_map_section(*level, section);
        call.world.game().map_level = low(level->level_id + 1);
    });
    // The number belongs to the name.
    commands.bind("set_next_load_priority", [](Call&) {});
    commands.bind("request_model", [](Call& call) {  // [800576DC]
        std::string name(call.text(0));
        if (call.count() == 3) name += std::to_string(call.arg(2));
        levels(call.world).request_model(call.subject, name);
    });
    commands.bind("is_disc_busy", [](Call& call) { call.result(0); });
    commands.bind("get_babe_count", [](Call& call) {  // [800A54D0]
        levels(call.world).count_objectives();
        call.out(0, call.world.game().babes_saved);
        call.out(1, call.world.game().babes_remaining);
    });
    commands.bind("set_story_flag_once", [](Call& call) {  // [80066CA0]
        const s32 flag = call.arg(0);
        if (flag < 0 || flag > 31) {
            call.result(1);
            return;
        }
        s32& given = levels(call.world).story().hints_given;
        const s32 bit = static_cast<s32>(1u << flag);
        call.result(given & bit);
        given |= bit;
    });
    commands.bind("set_epod_seen", [](Call& call) { levels(call.world).story().epod_seen = 1; });
    commands.bind("save_game", [](Call& call) { levels(call.world).story().save_requested = 1; });
    commands.bind("set_flag_800100ac", [](Call&) {});  // nothing reads it
}

}  // namespace

void register_level_commands(World& world) {
    CommandTable& commands = world.scripts().commands();
    register_world_commands(commands);
    register_waypoint_commands(commands);
    register_distance_commands(commands);
    register_vector_commands(commands);
    register_player_place_commands(commands);
    register_part_commands(commands);
}

}  // namespace blasto
