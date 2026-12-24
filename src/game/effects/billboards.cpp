#include "game/effects/effects.h"

#include <algorithm>

namespace blasto {

namespace {

constexpr s32 kFramesWithoutTexture = 0x3D;

s16 to_short(s32 value) { return static_cast<s16>(value); }
u8 to_byte(s32 value) { return static_cast<u8>(value); }

bool texture_exists(const BillboardDef& def) { return def.texture != "PUFF"; }

// [80087B64]
void show(Billboard& billboard, const Rgb& color, u8 how = 1) {
    billboard.shown = how;
    billboard.shown_column = billboard.column;
    billboard.shown_row = billboard.row;
    billboard.shown_angle = billboard.angle;
    billboard.shown_color = color;
}

Rgb darkened(Rgb color, s32 rate, s32 frames) {
    const auto channel = [&](s32 value) { return to_byte(std::max(value - (wrap_mul(rate * value, frames) >> 7), 0)); };
    return {channel(color.r), channel(color.g), channel(color.b)};
}

}  // namespace

Billboard* Effects::billboard(s32 handle) {
    const s32 slot = (handle & 0x3F) - 1;
    if (slot < 0 || slot >= kMaxBillboards) return nullptr;
    Billboard& found = billboards_[static_cast<std::size_t>(slot)];
    return found.used != 0 ? &found : nullptr;
}

s32 Effects::create_billboard(s32 type, const Vec3i& pos, EntityRef owner) {
    const BillboardDef* def = billboard_def(type);
    if (def == nullptr) return 0;
    const auto slot = std::ranges::find(billboards_, u8{0}, &Billboard::used);
    if (slot == billboards_.end()) return 0;
    // The angle stays that of the slot's last billboard.
    const s16 angle = slot->angle;
    const u8 generation = to_byte((slot->generation + 1) & 3);
    *slot = {};
    slot->used = 1;
    slot->serial = ++serial_;
    slot->generation = generation;
    slot->angle = angle;
    slot->type = to_byte(type);
    slot->pos = pos;
    slot->owner = owner;
    slot->size = 1;
    slot->width = def->width_factor;
    slot->height = def->height_factor;
    slot->depth_bias = 32;
    slot->color = {0x80, 0x80, 0x80};
    if ((def->flags & (kBillboardStartsFading | kBillboardPulses)) != 0 ||
        (def->rows * def->columns < 2 && (def->flags & kBillboardFadesAtEnd) != 0)) {
        slot->flags |= kBillboardFadingOut;
    }
    if (!texture_exists(*def)) {
        slot->flags |= kBillboardWaitsForTexture;
        slot->age = 1;
    }
    return static_cast<s32>(slot - billboards_.begin() + 1) | (generation << 6);
}

bool Effects::set_billboard_pos(s32 handle, const Vec3i& pos) {
    Billboard* found = billboard(handle);
    if (found == nullptr) return false;
    found->pos = pos;
    found->flags &= ~kBillboardUsesCorners;
    return true;
}

bool Effects::set_billboard_corner(s32 handle, u32 corner, const Vec3i& pos) {
    Billboard* found = corner < 4 ? billboard(handle) : nullptr;
    if (found == nullptr) return false;
    // The original stores the corners relative to the camera of this moment.
    found->corners[corner] = pos;
    found->flags |= kBillboardUsesCorners;
    return true;
}

bool Effects::set_billboard_size(s32 handle, s32 size) {
    Billboard* found = billboard(handle);
    if (found == nullptr) return false;
    const BillboardDef& def = *billboard_def(found->type);
    found->size = to_short(size);
    found->width = to_short(wrap_mul(def.width_factor, size));
    found->height = to_short(wrap_mul(def.height_factor, size));
    return true;
}

s32 Effects::billboard_size(s32 handle) {
    const Billboard* found = billboard(handle);
    return found != nullptr ? found->size : 0;
}

bool Effects::set_billboard_color(s32 handle, s32 r, s32 g, s32 b) {
    Billboard* found = billboard(handle);
    if (found == nullptr) return false;
    found->color = {to_byte(r), to_byte(g), to_byte(b)};
    return true;
}

bool Effects::billboard_color(s32 handle, s32& r, s32& g, s32& b) {
    const Billboard* found = billboard(handle);
    if (found == nullptr) return false;
    r = found->color.r;
    g = found->color.g;
    b = found->color.b;
    return true;
}

bool Effects::set_billboard_depth_bias(s32 handle, s32 bias) {
    Billboard* found = billboard(handle);
    if (found == nullptr) return false;
    // Ten bits with a sign.
    found->depth_bias = to_short(((bias & 0x3FF) ^ 0x200) - 0x200);
    return true;
}

bool Effects::change_billboard_flag(s32 handle, s32 flag, bool set) {
    Billboard* found = billboard(handle);
    if (found == nullptr) return false;
    found->flags = set ? found->flags | flag : found->flags & ~flag;
    return true;
}

bool Effects::change_billboard_flags(s32 handles, s32 flag, bool set) {
    bool any = false;
    for (int i = 0; i < 4; ++i) any |= change_billboard_flag((handles >> (i * 8)) & 0xFF, flag, set);
    return any;
}

bool Effects::set_billboard_hidden(s32 handle, bool hidden) {
    return change_billboard_flag(handle, kBillboardHidden, hidden);
}
bool Effects::set_billboards_hidden(s32 handles, bool hidden) {
    return change_billboard_flags(handles, kBillboardHidden, hidden);
}
bool Effects::set_billboard_stopped(s32 handle, bool stopped) {
    return change_billboard_flag(handle, kBillboardStopped, stopped);
}
void Effects::destroy_billboard(s32 handle) { change_billboard_flag(handle, kBillboardEnding, true); }
void Effects::destroy_billboards(s32 handles) { change_billboard_flags(handles, kBillboardEnding, true); }

s32 Effects::billboard_ending(s32 handle) {
    const Billboard* found = billboard(handle);
    return found != nullptr ? found->flags & (kBillboardEnding | kBillboardEnded) : 1;
}

void Effects::free_billboard(Billboard& billboard) {
    const u8 generation = billboard.generation;
    const s16 angle = billboard.angle;
    billboard = {};
    billboard.generation = generation;
    billboard.angle = angle;
}

void Effects::clear_billboards() {
    for (Billboard& billboard : billboards_) free_billboard(billboard);
    clear_screen_sprites();
    for (PlayerMeters& meters : meters_) meters.lives_sprite = 0;
}

// [80088B58]
void Effects::update_billboards() {
    for (Billboard& billboard : billboards_) {
        if (billboard.used != 0) update_billboard(billboard);
    }
}

void Effects::update_billboard(Billboard& billboard) {
    const BillboardDef& def = *billboard_def(billboard.type);
    s32& flags = billboard.flags;
    billboard.shown = 0;
    if ((flags & kBillboardEnded) != 0) {
        free_billboard(billboard);
        return;
    }
    if ((flags & kBillboardEnding) != 0) {
        flags |= kBillboardEnded;
        return;
    }
    if ((flags & kBillboardHidden) != 0) return;
    if ((flags & kBillboardWaitsForTexture) != 0) {
        if (billboard.age++ >= kFramesWithoutTexture) {
            flags |= (def.flags & kBillboardEndsWhenDone) != 0 ? kBillboardEnding : kBillboardHidden;
        }
        return;
    }

    ++billboard.age;
    const bool runs = (flags & (kBillboardStopped | kBillboardAtLastFrame)) == 0;
    Rgb color = billboard.color;
    if (runs && (flags & kBillboardFadingOut) != 0) {
        color = darkened(color, def.fade_rate, billboard.age);
        if (billboard.age >= def.fade_frames) {
            billboard.age = 0;
            flags &= ~kBillboardFadingOut;
            if ((def.flags & kBillboardPulses) != 0) flags |= kBillboardFadingIn;
            if ((def.flags & (kBillboardStartsFading | kBillboardFadesAtEnd)) != 0 &&
                (def.flags & kBillboardEndsWhenDone) != 0) {
                flags |= kBillboardEnding;
            }
        }
    } else if (runs && (flags & kBillboardFadingIn) != 0) {
        color = darkened(color, def.fade_rate, def.fade_frames - billboard.age);
        if (billboard.age >= def.fade_frames) {
            billboard.age = 0;
            flags = (flags | kBillboardFadingOut) & ~kBillboardFadingIn;
        }
    }

    if (billboard.owner) {
        const Actor* owner = world_.actor(billboard.owner);
        if (owner == nullptr) {  // the original reads the freed memory
            flags |= kBillboardEnding;
            return;
        }
        if (owner->on_screen == 0) {
            // It stands still, but a picture wider than the original's can still show it beside its owner.
            if (owner->not_drawn == 0) show(billboard, color, kShownBeside);
            return;
        }
    } else if ((flags & kBillboardUsesCorners) == 0 && !near_a_camera(billboard.pos, kMaxViewDistance)) {
        if ((def.flags & kBillboardEndsWhenDone) != 0) flags |= kBillboardEnding;
        return;
    }

    bool shown = true;
    if (def.rows * def.columns < 2) {
        if ((def.flags & kBillboardPlaysOnce) != 0 && (def.flags & kBillboardEndsWhenDone) != 0 &&
            def.fade_frames == 0) {
            flags |= kBillboardEnding;
        }
    } else if (runs && (def.frame_delay == 0 || world_.game().frame % def.frame_delay == 0) &&
               ++billboard.column >= def.columns) {
        billboard.column = 0;
        if (++billboard.row >= def.rows) {
            if ((def.flags & kBillboardPlaysOnce) == 0) {
                billboard.row = 0;
            } else {
                billboard.column = to_byte(def.columns - 1);
                billboard.row = to_byte(def.rows - 1);
                flags |= kBillboardAtLastFrame;
                if ((def.flags & kBillboardFadesAtEnd) != 0) {
                    if ((flags & kBillboardFadingOut) == 0) {
                        flags |= kBillboardFadingOut;
                        billboard.age = 0;
                    }
                } else if ((def.flags & kBillboardEndsWhenDone) != 0) {
                    flags |= kBillboardEnding;
                    shown = false;
                }
            }
        }
    }
    if ((def.flags & kBillboardSpins) != 0) billboard.angle = to_short(billboard.angle + def.spin);

    show(billboard, color);
    if (!shown) billboard.shown = 0;
}

}  // namespace blasto
