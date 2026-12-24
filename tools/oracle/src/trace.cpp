#include <format>

#include "fields.h"
#include "oracle.h"

namespace oracle {

std::string quote_json(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126) {
            out += std::format("\\u{:04x}", static_cast<unsigned char>(c));
        } else {
            out += c;
        }
    }
    return out + '"';
}

std::string Machine::trace_line() {
    u32 g = game();
    std::string out = std::format("{{\"tick\":{}", kernel_.ticks);
    if (kernel_.nested) out += ",\"nested\":1";
    auto it = program().by_name.find("rand");
    if (it != program().by_name.end()) {
        // The seed is the word rand() loads: a lui and a lw with the same base register.
        u32 hi[32]{};
        for (u32 a = it->second; a < it->second + 0x20; a += 4) {
            u32 w = r32(a);
            if (w >> 26 == 0x0F) hi[w >> 16 & 31] = w << 16;
            if (u32 base = hi[w >> 21 & 31]; w >> 26 == 0x23 && base) {
                out += std::format(",\"rng\":{}", r32(base + static_cast<u32>(static_cast<s16>(w))));
                break;
            }
        }
    }
    if (!g) {
        sound_events.clear();
        return out + "}";
    }
    auto valid = [&](u32 a) { return a >= 0x80000000 && a < 0x80000000 + kRamSize && !(a & 3); };
    out +=
        "," + fields_json(*this, "GameState", g,
                          {"frame", "game_time", "level_id", "next_level", "paused", "babes_saved", "enemies_killed"});
    out += "," + fields_json(*this, "PlayerState", g,
                             {"camera_pos", "camera_rot", "camera", "buttons", "movement_mode", "max_speed",
                              "controls_locked", "lives", "air"});
    auto actor = [&](u32 a, bool full) {
        u32 model = r32(a + 0x64);
        std::string s = std::format("{{\"addr\":{},\"name\":{},", a,
                                    valid(model) ? quote_json(string_at(model + 0x1C, 8)) : "null");
        if (full) return s + fields_json(*this, "Actor", a) + "}";
        return s +
               fields_json(*this, "Actor", a,
                           {"parent",
                            "pos",
                            "vel",
                            "rot",
                            "health",
                            "forward_speed",
                            "collision_kind",
                            "contact_flags",
                            "sense_results",
                            "anim_id",
                            "anim_status",
                            "anim_frame",
                            "anim_next_frame",
                            "upper_anim_id",
                            "upper_anim_frame",
                            "move_speed",
                            "active_anim_set",
                            "script_short_a",
                            "script_int_a",
                            "hidden",
                            "on_screen",
                            "being_removed"}) +
               "}";
    };
    if (u32 p = r32(g + 0x54); valid(p)) out += ",\"player\":" + actor(p, false);
    out += ",\"actors\":[";
    int n = 0;
    for (u32 a = r32(g + 0x48); valid(a) && n < 1000; a = r32(a + 0x1C))
        out += (n++ ? "," : "") + actor(a, config.full_trace);
    out += "],\"levels\":[";
    u32 l = r32(relocate(0x800CDC6C));
    for (n = 0; valid(l) && n < 8; l = r32(l + 0x14), n++)
        out += std::format(
            "{}{{{}}}", n ? "," : "",
            fields_json(*this, "LevelInstance", l, {"level_id", "state", "visible", "offset", "enemy_count"}));
    out += "]";
    if (!sound_events.empty()) {
        out += ",\"sound\":[";
        for (size_t i = 0; i < sound_events.size(); i++) {
            const SoundEvent& e = sound_events[i];
            if (i) out += ",";
            if (e.kind == 0) {
                out += std::format("{{\"key_on\":{},\"addr\":{},\"pitch\":{},\"vol\":[{},{}]}}", e.voice, e.address,
                                   e.pitch, e.left, e.right);
            } else {
                out += std::format("{{\"{}\":{},\"file\":{},\"channel\":{}}}", e.kind == 1 ? "xa_start" : "xa_stop",
                                   e.address, e.file, e.channel);
            }
        }
        out += "]";
        sound_events.clear();
    }
    return out + "}";
}

}  // namespace oracle
