#include "app/game/journal.h"

#include "app/game/saves.h"
#include "engine/log/sh_log.h"
#include "game/level/level_system.h"
#include "game/weapons/weapons.h"

#include <array>

namespace blasto::app {

namespace {

constexpr const char* weapon_name(s32 weapon) {
    constexpr std::array<const char*, 9> kNames{"none",      "pistol",  "rapid fire", "flame thrower", "heat seeker",
                                                "xenomatic", "freezer", "nuke",       "mega blast"};
    return weapon >= 0 && weapon < static_cast<s32>(kNames.size()) ? kNames[static_cast<std::size_t>(weapon)] : "?";
}

constexpr const char* mode_name(s32 mode) {
    constexpr std::array<const char*, 6> kNames{"on the ground", "mode 1", "wades", "flies", "dives", "hangs on a ledge"};
    return mode >= 0 && mode < static_cast<s32>(kNames.size()) ? kNames[static_cast<std::size_t>(mode)] : "?";
}

std::string level_text(const World& world, s32 level) {
    const std::string name(world.level_table().name(level));
    const std::string_view place = place_name(name);
    return place == name ? name : name + " (" + std::string(place) + ")";
}

std::string time_text(s32 ticks) {
    char text[24];
    std::snprintf(text, sizeof text, "%d:%02d", ticks / 1800, ticks / 30 % 60);
    return text;
}

std::string bank_text(u32 bank) {
    std::string text;
    for (int i = 0; i < 4; ++i)
        if (const char c = static_cast<char>(bank >> (8 * i) & 0xFF); c > ' ') text += c;
    return text;
}

std::string at_text(const Vec3i& pos) {
    return std::to_string(pos.x) + " " + std::to_string(pos.y) + " " + std::to_string(pos.z);
}

}  // namespace

Journal::Moment Journal::look(const World& world) {
    const GameState& game = world.game();
    const PlayerState& player = world.player(0);
    const PlayerWeapons& weapons = world.system<Weapons>().player(0);
    const Actor* body = world.actor(player.actor);
    return {.level = game.level_id, .frame = game.frame, .health = body ? body->health : 0, .mode = player.movement_mode,
            .special = weapons.special_weapon, .ammo = weapons.ammo, .pistol = weapons.pistol_level, .lives = player.lives,
            .babes = game.babes_saved, .enemies = game.enemies_killed, .paused = game.paused, .continues = game.continues,
            .start = game.start_pos};
}

void Journal::level_begins(const World& world, std::string_view how) {
    const GameState& game = world.game();
    const LevelData* level = world.system<LevelSystem>().data_of(game.level_id);
    std::size_t polygons = 0, things = 0;
    std::string mod;
    if (level != nullptr && level->geometry) {
        for (const auto& cell : level->geometry->file.cells) polygons += cell.polygons.size();
        things = level->placements.size();
        if (level->of_mod) mod = ", from a mod";
    }
    const Moment now = look(world);
    SH_LOG_INFO(MAP, "level %s %.*s: %zu polygons, %zu placements%s; %d lives, %d continues, health %d",
                level_text(world, game.level_id).c_str(), static_cast<int>(how.size()), how.data(), polygons, things,
                mod.c_str(), now.lives, now.continues, now.health);
}

void Journal::level_ends(std::string_view why) const {
    if (!last_) return;
    SH_LOG_INFO(MAP, "%.*s after %s: %d babes saved, %d enemies killed, %d deaths", static_cast<int>(why.size()), why.data(),
                time_text(ticks_).c_str(), last_->babes, last_->enemies, deaths_);
}

void Journal::begin(const World& world, std::string_view how) {
    if (begins_.empty()) level_ends("level left");
    begins_ = how;
    deaths_ = ticks_ = 0;
    actors_.clear();
    last_ = look(world);
}

void Journal::end(const World&, std::string_view why) {
    level_ends(why);
    last_.reset();
    actors_.clear();
}

void Journal::after_tick(const World& world) {
    if (!last_) return begin(world, "begins");
    const Moment now = look(world);
    if (!begins_.empty()) {
        if (now.health == 0 || world.system<LevelSystem>().data_of(now.level) == nullptr) return;
        level_begins(world, begins_);
        begins_.clear();
        last_ = now;
    }
    const Moment& was = *last_;
    if (now.level != was.level || now.frame < was.frame) {
        if (now.level != was.level) {
            level_ends("level done");
            last_.reset();
        }
        begin(world, now.level != was.level ? "begins" : "begins again");
        return;
    }
    ++ticks_;
    const Actor* body = world.actor(world.player(0).actor);
    const std::string at = body ? at_text(body->pos) : "?";
    if (now.lives < was.lives) {
        ++deaths_;
        const std::string left = now.lives < 0 ? "that was the last life" : "lives left: " + std::to_string(now.lives);
        SH_LOG_INFO(EVENT, "Blasto died at %s, %s", at.c_str(), left.c_str());
    } else if (now.lives > was.lives) {
        SH_LOG_INFO(EVENT, "a life more: %d", now.lives);
    }
    if (now.continues != was.continues) SH_LOG_INFO(EVENT, "%d continues left", now.continues);
    if (now.health < was.health)
        SH_LOG_DEBUG(EVENT, "hurt: health %d, was %d, at %s", now.health, was.health, at.c_str());
    else if (now.health > was.health)
        SH_LOG_DEBUG(EVENT, "health %d, was %d", now.health, was.health);
    if (now.babes > was.babes)
        SH_LOG_INFO(EVENT, "a babe is saved: %d here, %d to go", now.babes, world.game().babes_remaining);
    if (now.enemies > was.enemies)
        SH_LOG_DEBUG(EVENT, "an enemy is dead: %d here, %d to go", now.enemies, world.game().enemies_remaining);
    if (now.special != was.special) {
        if (now.special != 0) SH_LOG_INFO(EVENT, "weapon: %s with %d shots", weapon_name(now.special), now.ammo);
        else SH_LOG_INFO(EVENT, "the %s is empty or lost", weapon_name(was.special));
    } else if (now.ammo > was.ammo) {
        SH_LOG_DEBUG(EVENT, "%s: %d shots, had %d", weapon_name(now.special), now.ammo, was.ammo);
    }
    if (now.pistol != was.pistol) SH_LOG_INFO(EVENT, "the pistol is at level %d", now.pistol + 1);
    if (now.start != was.start) SH_LOG_INFO(EVENT, "checkpoint at %s", at_text(now.start).c_str());
    if (now.mode != was.mode) SH_LOG_DEBUG(EVENT, "Blasto %s at %s", mode_name(now.mode), at.c_str());
    if (now.paused != was.paused) SH_LOG_DEBUG(EVENT, "%s", now.paused != 0 ? "pause" : "the game goes on");
    tell_events(world);
    if (SH_LOG_ON(SPAWN, SH_LOGLV_DEBUG)) tell_actors(world);
    last_ = now;
}

void Journal::tell_events(const World& world) const {
    for (const Event& e : world.events()) {
        const std::string name(e.name.view());
        switch (e.type) {
            case EventType::PlayMusic: SH_LOG_INFO(AUDIO, "music of %s", name.c_str()); break;
            case EventType::PlayCutscene: SH_LOG_INFO(EVENT, "cut scene %d", e.args[0]); break;
            case EventType::PlayMovie: SH_LOG_INFO(EVENT, "movie %s", name.c_str()); break;
            case EventType::OpenSaveScreen: SH_LOG_INFO(EVENT, "a place to save"); break;
            case EventType::PlaySpeech: SH_LOG_DEBUG(AUDIO, "speech %s %d", bank_text(e.bank).c_str(), e.args[0]); break;
            case EventType::PlaySound:
                SH_LOG_TRACE(AUDIO, "sound %s %d, volume %d", bank_text(e.bank).c_str(), e.args[0], e.args[1]);
                break;
            default: break;
        }
    }
}

void Journal::tell_actors(const World& world) {
    std::map<std::uint32_t, std::string> now;
    for (const Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) {
        // A model may still be on its way; the actor is told of when it has one.
        const Model* model = world.model(a->model);
        const auto known = actors_.find(static_cast<std::uint32_t>(a->self.id));
        if (known != actors_.end()) {
            now.insert(*known);
        } else if (model != nullptr) {
            const std::string name(model->name.view());
            now.emplace(static_cast<std::uint32_t>(a->self.id), name);
            SH_LOG_DEBUG(SPAWN, "%s comes at %s", name.c_str(), at_text(a->pos).c_str());
        }
    }
    for (const auto& [id, name] : actors_)
        if (!now.contains(id)) SH_LOG_DEBUG(SPAWN, "%s goes", name.c_str());
    actors_ = std::move(now);
}

}  // namespace blasto::app
