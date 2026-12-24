#include "app/game/trace.h"

#include "game/script/script_system.h"
#include "game/state/fields.h"
#include "game/world.h"

#include <initializer_list>

namespace blasto::app {

namespace {

void add_key(std::string& out, std::string_view name) {
    if (!out.empty() && out.back() != '{') out += ',';
    out += '"';
    out += name;
    out += "\":";
}

// A field, or the vector whose elements are called <name>_x, _y, _z.
void add_field(std::string& out, StructId type, const void* record, std::string_view name) {
    const auto value = [&](std::string_view field) {
        const FieldInfo* info = find_field(type, field);
        return info ? std::to_string(read_field(record, *info)) : std::string("null");
    };
    add_key(out, name);
    const std::string base(name);
    if (find_field(type, base)) {
        out += value(base);
        return;
    }
    out += '[';
    bool first = true;
    for (const char* axis : {"_x", "_y", "_z"}) {
        if (!find_field(type, base + axis)) continue;
        if (!first) out += ',';
        first = false;
        out += value(base + axis);
    }
    out += ']';
}

void add_fields(std::string& out, StructId type, const void* record, std::initializer_list<std::string_view> names) {
    for (const std::string_view name : names) add_field(out, type, record, name);
}

std::string quoted(std::string_view text) {
    std::string out = "\"";
    for (const char c : text)
        if (c >= 32 && c != '"' && c != '\\') out += c;
    return out + '"';
}

std::string actor_line(const World& world, const Actor& actor, bool full) {
    std::string out = "{";
    add_key(out, "addr");
    out += std::to_string(actor.self.id);
    add_key(out, "name");
    const Model* model = world.model(actor.model);
    out += model ? quoted(model->name.view()) : "null";
    if (full) {
        for (const FieldInfo& field : fields_of(StructId::Actor)) {
            add_key(out, field.name);
            s32 value = read_field(&actor, field);
            // The original clears these when the level goes.
            const EntityRef ref(field.type == FieldType::Ref ? value : 0);
            if (ref.kind() == EntityKind::Level && world.level(ref) == nullptr) value = 0;
            out += std::to_string(value);
        }
    } else {
        add_fields(out, StructId::Actor, &actor,
                   {"parent", "pos", "vel", "rot", "health", "forward_speed", "collision_kind", "contact_flags",
                    "sense_results", "anim_id", "anim_status", "anim_frame", "anim_next_frame", "upper_anim_id",
                    "upper_anim_frame", "move_speed", "active_anim_set", "script_short_a", "script_int_a", "hidden",
                    "on_screen", "being_removed"});
    }
    return out + "}";
}

// The sounds that started: {"sound":"amfx","number":12,"volume":100,"pan":0,"note":60,"fine":0}, {"speech":"mdlg",...}.
std::string sound_list(const World& world) {
    std::string out;
    for (const Event& event : world.events()) {
        const bool speech = event.type == EventType::PlaySpeech;
        if (!speech && event.type != EventType::PlaySound) continue;
        std::string bank;
        for (int i = 0; i < 4; ++i) bank += static_cast<char>(event.bank >> (8 * i) & 0xFF);
        out += out.empty() ? "{" : ",{";
        add_key(out, speech ? "speech" : "sound");
        out += '"' + bank + '"';
        const auto number = [&](const char* name, s32 value) {
            add_key(out, name);
            out += std::to_string(value);
        };
        number("number", event.args[0]);
        number("volume", event.args[1]);
        number("pan", event.args[2]);
        if (!speech) {
            number("note", event.args[4] >> 8);
            number("fine", event.args[4] & 0xFF);
        }
        out += '}';
    }
    return out;
}

}  // namespace

std::string trace_line(World& world, int tick, bool full) {
    const GameState& game = world.game();
    const PlayerState& player = world.player(0);
    std::string out = "{";
    add_key(out, "tick");
    out += std::to_string(tick);
    add_key(out, "rng");
    out += std::to_string(world.random().state());
    add_fields(out, StructId::GameState, &game,
               {"frame", "game_time", "level_id", "next_level", "paused", "babes_saved", "enemies_killed"});
    add_fields(out, StructId::PlayerState, &player,
               {"camera_pos", "camera_rot", "camera", "buttons", "movement_mode", "max_speed", "controls_locked", "lives",
                "air"});
    if (const Actor* actor = world.actor(player.actor)) {
        add_key(out, "player");
        out += actor_line(world, *actor, false);
    }
    add_key(out, "actors");
    out += '[';
    int count = 0;
    for (const Actor* a = world.actor(game.all_actors); a && count < 1000; a = world.actor(a->next_actor))
        out += (count++ != 0 ? "," : "") + actor_line(world, *a, full);
    out += ']';
    add_key(out, "levels");
    out += '[';
    count = 0;
    for (const LevelInstance* l = world.level(world.first_level()); l && count < 8; l = world.level(l->next)) {
        std::string level = "{";
        add_fields(level, StructId::LevelInstance, l, {"level_id", "state", "visible", "offset", "enemy_count"});
        out += (count++ != 0 ? "," : "") + level + "}";
    }
    out += ']';
    if (const std::string sounds = sound_list(world); !sounds.empty()) {
        add_key(out, "sound");
        out += '[' + sounds + ']';
    }
    return out + "}";
}

}  // namespace blasto::app
