#include "pilot.h"

#include "app/game/saves.h"
#include "app/game/trace.h"
#include "game/actors/actors.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/script/script_commands.h"
#include "game/script/script_system.h"
#include "game/state/fields.h"
#include "game/weapons/weapons.h"

#include <cstdio>
#include <fstream>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

namespace playthrough {
using namespace blasto;

namespace {

void set_field(lua_State* L, const char* name, lua_Integer value) {
    lua_pushinteger(L, value);
    lua_setfield(L, -2, name);
}

void set_field(lua_State* L, const char* name, std::string_view value) {
    lua_pushlstring(L, value.data(), value.size());
    lua_setfield(L, -2, name);
}

void set_place(lua_State* L, const Vec3i& pos) {
    set_field(L, "x", pos.x);
    set_field(L, "y", pos.y);
    set_field(L, "z", pos.z);
}

s32 integer(lua_State* L, int index, lua_Integer fallback = 0) {
    return static_cast<s32>(luaL_optinteger(L, index, fallback));
}

}  // namespace

struct Pilot::Bindings {
    static Pilot& self(lua_State* L) { return *static_cast<Pilot*>(lua_touserdata(L, lua_upvalueindex(1))); }

    // begin(level name, start): a new game in this level.
    static int begin(lua_State* L) {
        Pilot& p = self(L);
        const char* name = luaL_checkstring(L, 1);
        const s32 level = level_id_from_name(name);
        if (level < 0) return luaL_error(L, "no level %s", name);
        p.new_world();
        levels(*p.world_).begin_level(level, integer(L, 2));
        p.ticks_ = 0;
        p.pokes_.clear();
        p.inputs_.clear();
        p.last_input_.clear();
        return 0;
    }
    // tick(buttons, left_x, left_y, menu request, its value)
    static int tick(lua_State* L) {
        Pilot& p = self(L);
        TickInput input;
        PlayerInput& player = input.players[0];
        player.buttons = static_cast<u32>(integer(L, 1));
        player.left_x = static_cast<s8>(integer(L, 2));
        player.left_y = static_cast<s8>(integer(L, 3));
        player.request = static_cast<MenuRequest>(integer(L, 4));
        player.request_value = static_cast<s16>(integer(L, 5));
        char line[64];
        std::snprintf(line, sizeof line, "%04x", player.buttons);
        if (line != p.last_input_) {
            p.last_input_ = line;
            p.inputs_ += std::to_string(p.ticks_) + " " + line + "\n";
        }
        if (player.request != MenuRequest::None)
            p.note(std::to_string(p.ticks_) + " request " + std::to_string(static_cast<int>(player.request)) + " " +
                   std::to_string(player.request_value));
        p.world_->tick(input);
        ++p.ticks_;
        if (p.tracing_) p.trace_ += app::trace_line(*p.world_, p.ticks_, false) + "\n";
        return 0;
    }
    // get(object, field), set(object, field, value): 0 = the game with the fields of the player's state.
    static EntityRef object(lua_State* L, Pilot& p, int index) {
        const s32 id = integer(L, index);
        return id == 0 ? p.world_->game().self : EntityRef(id);
    }
    static int get(lua_State* L) {
        Pilot& p = self(L);
        const EntityRef ref = object(L, p, 1);
        const char* name = luaL_checkstring(L, 2);
        s32 value = 0;
        if (const World::Record record = p.world_->record(ref)) {
            const FieldInfo* field = find_field(record.type, name);
            if (field != nullptr) {
                lua_pushinteger(L, read_field(record.data, *field));
                return 1;
            }
            if (record.type == StructId::GameState) {
                field = find_field(StructId::PlayerState, name);
                if (field != nullptr) {
                    lua_pushinteger(L, read_field(&p.world_->player(0), *field));
                    return 1;
                }
            }
            return luaL_error(L, "no field %s", name);
        }
        (void)value;
        return 0;
    }
    static int set(lua_State* L) {
        Pilot& p = self(L);
        const EntityRef ref = object(L, p, 1);
        const char* name = luaL_checkstring(L, 2);
        const s32 value = integer(L, 3);
        World::Record record = p.world_->record(ref);
        if (!record) return luaL_error(L, "no such object");
        const FieldInfo* field = find_field(record.type, name);
        const char* who = record.type == StructId::GameState         ? "game"
                          : ref == p.world_->player(0).actor ? "player"
                          : ref == p.world_->player(0).camera ? "camera"
                                                              : "?";
        if (field == nullptr && record.type == StructId::GameState) {
            field = find_field(StructId::PlayerState, name);
            record = {StructId::PlayerState, &p.world_->player(0)};
        }
        if (field == nullptr) return luaL_error(L, "no field %s", name);
        write_field(record.data, *field, value);
        p.note(std::to_string(p.ticks_) + " set " + who + "." + name + " " + std::to_string(value));
        return 0;
    }
    // Fields of PlayerBody.
    static int body_get(lua_State* L) {
        Pilot& p = self(L);
        const s32* field = p.world_->system<PlayerSystem>().body(0).find(luaL_checkstring(L, 1));
        if (field == nullptr) return luaL_error(L, "no field %s", lua_tostring(L, 1));
        lua_pushinteger(L, *field);
        return 1;
    }
    static int body_set(lua_State* L) {
        Pilot& p = self(L);
        const char* name = luaL_checkstring(L, 1);
        s32* field = p.world_->system<PlayerSystem>().body(0).find(name);
        if (field == nullptr) return luaL_error(L, "no field %s", name);
        *field = integer(L, 2);
        p.note(std::to_string(p.ticks_) + " set body." + name + " " + std::to_string(*field));
        return 0;
    }
    static int exists(lua_State* L) {
        lua_pushboolean(L, self(L).world_->exists(EntityRef(integer(L, 1))));
        return 1;
    }
    static int name(lua_State* L) {
        Pilot& p = self(L);
        const Actor* actor = p.world_->actor(EntityRef(integer(L, 1)));
        const Model* model = actor != nullptr ? p.world_->model(actor->model) : nullptr;
        lua_pushstring(L, model != nullptr ? model->name.str().c_str() : "");
        return 1;
    }
    // The actors in the order of the game's list.
    static int actors(lua_State* L) {
        Pilot& p = self(L);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const Actor* a = p.world_->actor(p.world_->game().all_actors); a; a = p.world_->actor(a->next_actor)) {
            if (a->being_removed != 0) continue;
            lua_pushinteger(L, a->self.id);
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    // The scripts of an object: "NAME.pc", those that wait for an event as "NAME.pc@event".
    static int scripts(lua_State* L) {
        Pilot& p = self(L);
        ScriptSystem& system = p.world_->scripts();
        const EntityRef ref = object(L, p, 1);
        lua_newtable(L);
        const auto lists = p.world_->script_lists(ref);
        if (!lists) return 1;
        lua_Integer n = 0;
        const auto add = [&](s32 item, s32 entry, const std::string& rest) {
            const ScriptItem& code = system.library().item(item);
            const std::string text = code.entries[static_cast<std::size_t>(entry)].name.str() + "." + rest;
            lua_pushlstring(L, text.data(), text.size());
            lua_rawseti(L, -2, ++n);
        };
        for (s32 number = lists->first_script; ScriptInstance* s = system.scripts().find(number); number = s->next_sibling)
            add(s->module, s->entry, std::to_string(s->pc));
        for (s32 number = lists->first_trigger; Trigger* t = system.triggers().find(number); number = t->next)
            add(t->module, t->entry, std::to_string(t->pc) + "@" + std::to_string(t->event));
        return 1;
    }
    static int levels_loaded(lua_State* L) {
        Pilot& p = self(L);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const LevelInstance* l = p.world_->level(p.world_->first_level()); l; l = p.world_->level(l->next)) {
            lua_newtable(L);
            set_field(L, "name", level_name(l->level_id));
            set_field(L, "ref", l->self.id);
            set_field(L, "state", l->state);
            set_place(L, l->offset);  // a level he walked into lies elsewhere: its file minus this
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    static LevelInstance& level_argument(lua_State* L, Pilot& p, int index) {
        LevelInstance* level = lua_isnoneornil(L, index) ? p.world_->level(p.world_->first_level())
                                                         : levels(*p.world_).find_level(luaL_checkstring(L, index));
        if (level == nullptr) luaL_error(L, "level %s is not loaded", luaL_optstring(L, index, "?"));
        return *level;
    }
    static void push_placement(lua_State* L, Pilot& p, const LevelData& data, std::size_t index) {
        const PlacementState& at = data.placements[index];
        lua_newtable(L);
        set_field(L, "index", static_cast<lua_Integer>(index));
        set_field(L, "model", at.model.view());
        set_field(L, "script", at.script.view());
        set_place(L, at.pos());
        set_field(L, "kind", static_cast<lua_Integer>(at.kind));
        set_field(L, "object", at.is_level_object);
        set_field(L, "live", at.live_count);
        set_field(L, "actor", p.world_->exists(at.actor) ? at.actor.id : 0);
        set_field(L, "gone", at.respawn_time == kNeverRespawns ? 1 : 0);
        set_field(L, "babe", at.babe_number());
        lua_newtable(L);
        for (std::size_t n = 0; n < at.parameters.size(); ++n) {
            lua_pushinteger(L, at.parameters[n]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(n));
        }
        lua_setfield(L, -2, "p");
    }
    // What stands in a loaded level.
    static int placements(lua_State* L) {
        Pilot& p = self(L);
        LevelInstance& level = level_argument(L, p, 1);
        const LevelData* data = levels(*p.world_).data(level.self);
        lua_newtable(L);
        for (std::size_t i = 0; i < data->placements.size(); ++i) {
            push_placement(L, p, *data, i);
            lua_rawseti(L, -2, static_cast<lua_Integer>(i) + 1);
        }
        return 1;
    }
    static int placement(lua_State* L) {
        Pilot& p = self(L);
        const LevelData* data = levels(*p.world_).data(level_argument(L, p, 2).self);
        const std::size_t index = static_cast<std::size_t>(luaL_checkinteger(L, 1));
        if (index >= data->placements.size()) return luaL_error(L, "no placement %d", static_cast<int>(index));
        push_placement(L, p, *data, index);
        return 1;
    }
    static void add_polygon_group(lua_State* L, lua_Integer& n, const std::string& tag, const fmt::StaticPolygon& polygon,
                                  const Vec3i& origin, const std::string& model) {
        lua_newtable(L);
        set_field(L, "tag", tag);
        set_field(L, "id", polygon.instance);
        set_field(L, "part", polygon.part);
        set_field(L, "model", model);
        set_field(L, "visible", polygon.visible ? 1 : 0);
        set_field(L, "flags", polygon.flags);
        Vec3i sum{};
        for (const Vec3s& v : polygon.vertices) sum = {sum.x + v.x, sum.y + v.y, sum.z + v.z};
        set_place(L, {origin.x + sum.x / 3, origin.y + sum.y / 3, origin.z + sum.z / 3});
        const Vec3s normal = polygon.collision_normal();  // it points into the wall
        set_field(L, "nx", -normal.x);
        set_field(L, "ny", -normal.y);
        set_field(L, "nz", -normal.z);
        lua_rawseti(L, -2, ++n);
    }
    // All polygons of a loaded level that belong to scripts, also where nothing is loaded.
    static int tagged(lua_State* L) {
        Pilot& p = self(L);
        LevelInstance& level = level_argument(L, p, 1);
        const LevelData* data = levels(*p.world_).data(level.self);
        const fmt::Level& file = data->geometry->file;
        lua_newtable(L);
        lua_Integer n = 0;
        for (const fmt::LevelCell& cell : file.cells) {
            for (const fmt::StaticPolygon& polygon : cell.polygons) {
                if (polygon.effect() <= 0) continue;
                add_polygon_group(L, n, file.effect_names[static_cast<std::size_t>(polygon.effect() - 1)], polygon,
                                  {cell.origin_x - level.offset.x, -level.offset.y, cell.origin_z - level.offset.z}, "");
            }
        }
        for (const fmt::LevelObject& object : file.objects) {
            for (const fmt::StaticPolygon& polygon : object.model.polygons) {
                if (polygon.effect() <= 0) continue;
                const auto& names = object.model.effect_names;
                const std::size_t index = static_cast<std::size_t>(polygon.effect() - 1);
                add_polygon_group(L, n, index < names.size() ? names[index] : "?", polygon,
                                  {object.position.x - level.offset.x, object.position.y - level.offset.y,
                                   object.position.z - level.offset.z},
                                  object.name);
            }
        }
        return 1;
    }
    // The middles of the level polygons somebody can stand on, also where nothing is loaded.
    static int floors(lua_State* L) {
        Pilot& p = self(L);
        LevelInstance& level = level_argument(L, p, 1);
        const LevelData* data = levels(*p.world_).data(level.self);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const fmt::LevelCell& cell : data->geometry->file.cells) {
            for (const fmt::StaticPolygon& polygon : cell.polygons) {
                const int surface = polygon.surface_type();
                const bool deadly = surface == 4 || surface == 6 || surface == 7 || surface == 15;
                if (!polygon.collides() || polygon.collision_normal().y < 3600 || deadly || polygon.effect() > 0) continue;
                Vec3i sum{};
                for (const Vec3s& v : polygon.vertices) sum = {sum.x + v.x, sum.y + v.y, sum.z + v.z};
                lua_newtable(L);
                set_place(L, {cell.origin_x - level.offset.x + sum.x / 3, sum.y / 3 - level.offset.y,
                              cell.origin_z - level.offset.z + sum.z / 3});
                lua_rawseti(L, -2, ++n);
            }
        }
        return 1;
    }
    // The tagged objects that exist now.
    static int parts(lua_State* L) {
        Pilot& p = self(L);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const TaggedObject* o = p.world_->tagged_object(p.world_->first_tagged_object()); o;
             o = p.world_->tagged_object(o->next)) {
            lua_newtable(L);
            set_field(L, "ref", o->self.id);
            set_field(L, "id", o->id);
            set_field(L, "actor", o->actor.id);
            set_place(L, o->pos);
            const LevelData* data = levels(*p.world_).data(o->level);
            if (!o->actor && data != nullptr)
                set_field(L, "tag", data->geometry->file.effect_names[static_cast<std::size_t>(o->tag - 1)]);
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    static int waypoint(lua_State* L) {
        Pilot& p = self(L);
        LevelInstance& level = level_argument(L, p, 2);
        const fmt::Waypoint* point = levels(*p.world_).waypoint(level.self, integer(L, 1));
        if (point == nullptr) return 0;
        lua_pushinteger(L, point->position.x);
        lua_pushinteger(L, point->position.y);
        lua_pushinteger(L, point->position.z);
        lua_pushinteger(L, point->yaw);
        return 4;
    }
    // Where a level meets another one: number of the line, place of the approach.
    static int ways(lua_State* L) {
        Pilot& p = self(L);
        LevelInstance& level = level_argument(L, p, 1);
        LevelSystem& system = levels(*p.world_);
        const std::string_view name = p.world_->level_table().name(level.level_id);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const fmt::LevelLink& line : p.world_->level_table().links()) {
            if (line.from != name && line.to != name) continue;
            lua_newtable(L);
            set_field(L, "number", line.number);
            set_field(L, "to", line.from == name ? line.to : line.from);
            set_field(L, "distance", line.distance);
            const LevelData* data = system.data(level.self);
            set_place(L, data->link_points[static_cast<std::size_t>(line.number)]);
            const Vec3i& near = data->link_points[static_cast<std::size_t>(line.number + 100)];
            set_field(L, "ax", near.x);
            set_field(L, "ay", near.y);
            set_field(L, "az", near.z);
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    // shared(name, number, level): a value of the scripts; without a level that of where he is.
    static int shared(lua_State* L) {
        Pilot& p = self(L);
        const Name8 name(luaL_checkstring(L, 1));
        const s32 number = integer(L, 2);
        const s32 level =
            lua_isnoneornil(L, 3) ? p.world_->game().level_id : level_id_from_name(luaL_checkstring(L, 3));
        for (const SharedValue& value : p.world_->scripts().shared_values()) {
            if (value.name != name || value.number != number || value.level_id != shared_level_id(level)) continue;
            lua_pushinteger(L, value.value);
            return 1;
        }
        return 0;
    }
    static int shared_all(lua_State* L) {
        Pilot& p = self(L);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const SharedValue& value : p.world_->scripts().shared_values()) {
            lua_newtable(L);
            set_field(L, "name", value.name.view());
            set_field(L, "number", value.number);
            set_field(L, "level", level_name(value.level_id));
            set_field(L, "value", value.value);
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    static int level_flag(lua_State* L) {
        lua_pushinteger(L, level_argument(L, self(L), 2).flags[integer(L, 1) & 0x1FF]);
        return 1;
    }
    static int babe_state(lua_State* L) {
        lua_pushinteger(L, self(L).world_->game().babe_states[integer(L, 1) & 0x3F]);
        return 1;
    }
    // cast(x, y, z, dx, dy, dz, kind): is the way blocked, where, by which actor (0 = the level), surface and tag.
    static int cast(lua_State* L) {
        Pilot& p = self(L);
        const Vec3i from{integer(L, 1), integer(L, 2), integer(L, 3)};
        Vec3i way{integer(L, 4), integer(L, 5), integer(L, 6)};
        const CastHit hit = collision(*p.world_).cast(from, way, integer(L, 7), p.world_->actor(p.world_->player(0).actor));
        lua_pushboolean(L, static_cast<bool>(hit));
        lua_pushinteger(L, from.x + way.x);
        lua_pushinteger(L, from.y + way.y);
        lua_pushinteger(L, from.z + way.z);
        lua_pushinteger(L, hit.actor.id);
        const TriangleRef triangle = collision(*p.world_).triangle(hit);
        lua_pushinteger(L, triangle ? triangle.triangle->surface() : 0);
        lua_pushinteger(L, triangle ? triangle.triangle->tag() : 0);
        return 7;
    }
    static int water(lua_State* L) {
        lua_pushinteger(L, levels(*self(L).world_).water_height(integer(L, 1), integer(L, 2)));
        return 1;
    }
    static int events(lua_State* L) {
        Pilot& p = self(L);
        lua_newtable(L);
        lua_Integer n = 0;
        for (const Event& event : p.world_->events()) {
            lua_newtable(L);
            set_field(L, "type", static_cast<lua_Integer>(event.type));
            set_field(L, "name", event.name.view());
            set_field(L, "text", event.text);
            for (std::size_t i = 0; i < event.args.size(); ++i) {
                lua_pushinteger(L, event.args[i]);
                lua_rawseti(L, -2, static_cast<lua_Integer>(i));
            }
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    static int finished(lua_State* L) {
        lua_pushinteger(L, levels(*self(L).world_).finished());
        return 1;
    }
    // weapon(): the special weapon in his hand (0 = none) and its shots.
    static int weapon(lua_State* L) {
        const PlayerWeapons& weapons = self(L).world_->system<Weapons>().player(0);
        lua_pushinteger(L, weapons.special_weapon);
        lua_pushinteger(L, weapons.ammo);
        return 2;
    }
    static int epod_seen(lua_State* L) {
        lua_pushinteger(L, levels(*self(L).world_).story().epod_seen);
        return 1;
    }
    static int hash(lua_State* L) {
        lua_pushinteger(L, static_cast<lua_Integer>(self(L).world_->hash()));
        return 1;
    }
    static int save(lua_State* L) {
        const std::vector<u8> state = self(L).world_->save_state();
        lua_pushlstring(L, reinterpret_cast<const char*>(state.data()), state.size());
        return 1;
    }
    // load(state): the game goes on in a new world, as the program does it.
    static int load(lua_State* L) {
        Pilot& p = self(L);
        std::size_t size = 0;
        const char* data = luaL_checklstring(L, 1, &size);
        p.new_world();
        lua_pushboolean(L, p.world_->load_state({reinterpret_cast<const u8*>(data), size}));
        return 1;
    }
    // write_save(file): for a look at this moment with the whole program: saves/NAME of its user folder, BlastoPC --exec "load NAME".
    static int write_save(lua_State* L) {
        const auto written = app::Saves(".").write(*self(L).world_, false, luaL_checkstring(L, 1));
        if (!written) return luaL_error(L, "%s", written.error().c_str());
        return 0;
    }
    static int missing(lua_State* L) {
        lua_newtable(L);
        lua_Integer n = 0;
        for (const std::string& name : self(L).world_->scripts().missing_scripts()) {
            lua_pushstring(L, name.c_str());
            lua_rawseti(L, -2, ++n);
        }
        return 1;
    }
    static int ticks(lua_State* L) {
        lua_pushinteger(L, self(L).ticks_);
        return 1;
    }
    static int trace(lua_State* L) {
        self(L).tracing_ = lua_toboolean(L, 1);
        return 0;
    }
    // record(prefix): writes prefix.input, prefix.pokes and prefix.jsonl of the game since begin().
    static int record(lua_State* L) {
        Pilot& p = self(L);
        const std::string prefix = luaL_checkstring(L, 1);
        std::ofstream(prefix + ".input", std::ios::binary) << p.inputs_;
        std::ofstream(prefix + ".pokes", std::ios::binary) << p.pokes_;
        if (!p.trace_.empty()) std::ofstream(prefix + ".jsonl", std::ios::binary) << p.trace_;
        return 0;
    }
};

Pilot::Pilot(DataSource source) : source_(std::move(source)) {
    new_world();
    lua_ = luaL_newstate();
    luaL_openlibs(lua_);
    static constexpr std::pair<const char*, lua_CFunction> kFunctions[] = {
        {"begin", Bindings::begin},
        {"tick", Bindings::tick},
        {"get", Bindings::get},
        {"set", Bindings::set},
        {"body", Bindings::body_get},
        {"set_body", Bindings::body_set},
        {"exists", Bindings::exists},
        {"name", Bindings::name},
        {"actors", Bindings::actors},
        {"scripts", Bindings::scripts},
        {"levels", Bindings::levels_loaded},
        {"placements", Bindings::placements},
        {"placement", Bindings::placement},
        {"tagged", Bindings::tagged},
        {"floors", Bindings::floors},
        {"parts", Bindings::parts},
        {"waypoint", Bindings::waypoint},
        {"ways", Bindings::ways},
        {"shared", Bindings::shared},
        {"shared_all", Bindings::shared_all},
        {"level_flag", Bindings::level_flag},
        {"babe_state", Bindings::babe_state},
        {"cast", Bindings::cast},
        {"water", Bindings::water},
        {"events", Bindings::events},
        {"finished", Bindings::finished},
        {"weapon", Bindings::weapon},
        {"epod_seen", Bindings::epod_seen},
        {"hash", Bindings::hash},
        {"save", Bindings::save},
        {"load", Bindings::load},
        {"write_save", Bindings::write_save},
        {"missing", Bindings::missing},
        {"ticks", Bindings::ticks},
        {"trace", Bindings::trace},
        {"record", Bindings::record},
    };
    lua_newtable(lua_);
    for (const auto& [name, function] : kFunctions) {
        lua_pushlightuserdata(lua_, this);
        lua_pushcclosure(lua_, function, 1);
        lua_setfield(lua_, -2, name);
    }
    lua_setglobal(lua_, "host");
}

Pilot::~Pilot() { lua_close(lua_); }

void Pilot::new_world() {
    world_ = std::make_unique<World>(source_);
}

void Pilot::set_directory(const std::filesystem::path& directory) {
    lua_getglobal(lua_, "package");
    const std::string path = directory.string() + "/?.lua";
    lua_pushstring(lua_, path.c_str());
    lua_setfield(lua_, -2, "path");
    lua_pop(lua_, 1);
}

std::string Pilot::run(const std::filesystem::path& script, const std::vector<std::string>& arguments) {
    lua_newtable(lua_);
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        lua_pushstring(lua_, arguments[i].c_str());
        lua_rawseti(lua_, -2, static_cast<lua_Integer>(i) + 1);
    }
    lua_setglobal(lua_, "arg");
    lua_getglobal(lua_, "debug");
    lua_getfield(lua_, -1, "traceback");
    lua_remove(lua_, -2);
    const int handler = lua_gettop(lua_);
    std::string error;
    if (luaL_loadfile(lua_, script.string().c_str()) != LUA_OK || lua_pcall(lua_, 0, 0, handler) != LUA_OK) {
        const char* text = lua_tostring(lua_, -1);
        error = text != nullptr ? text : "error";
    }
    lua_settop(lua_, 0);
    return error;
}

}  // namespace playthrough
