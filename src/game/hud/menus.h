// What stops the game or lies over it: pause, continue, game over, title of a level, map; the texts of the scripts.
// Here is only what the simulation needs to know. The menus themselves are drawn and operated by the program
// (src/app/screens), whose answers come back as PlayerInput::request.
#pragma once

#include "game/world.h"

#include <array>

namespace blasto {

// Bits of GameState::title_state above the level id + 1.
enum TitleBit : s16 {
    kTitleGameOver = 0x40,
    kTitleReady = 0x80,
    kTitleStarted = 0x200,  // the script that shows the picture of the episode runs
    kTitleTexts = 0x400,    // set by that script: the texts may come
};
constexpr s32 kTitleTicks = 151;  // of the texts; the game stands still meanwhile
constexpr s32 kNewContinueLives = 5;

class Menus final : public System {
public:
    explicit Menus(World& world) : world_(world) {}
    void sync(StateIo& io) override;

    enum class Page : u8 { None, Pause, Continue, Title, Map };
    Page page() const;
    s32 title_level() const { return (world_.game().title_state & 0x3F) - 1; }
    s32 title_ticks() const { return title_ticks_; }  // since the texts of the title are shown
    // Whether the pause menu offers the way back to Bosc's fortress.
    bool can_return_to_hub() const;
    s32 map_section() const { return map_section_; }  // the section that was just found, -1 = none
    // For runs beside the original: a map that is to open waits, one that is to close stays.
    void hold_map(bool closed, bool open) { map_held_ = closed, map_stays_ = open; }
    bool gallery_unlocked() const { return gallery_unlocked_ != 0; }

private:
    friend void register_menus(World& world);

    void update();  // [800A4F2C]
    void update_water(int slot);
    void update_pause();  // [800A3CA8]
    void update_title();  // [800A2A04]
    bool has_episode_picture(s32 level_id);
    void answer(int slot, MenuRequest request, s32 value);
    void answer_requests();
    void save_and_map();
    void open_pause();
    void close_menu();
    bool pressed(u32 button) const;  // by anybody, in this tick

    World& world_;
    s32 title_ticks_ = 0;           // [D_800CDBD8]
    s32 map_section_ = -1;          // [D_800CD544] - 1
    s32 gallery_unlocked_ = 0;      // [D_800100AC]
    s32 waiting_for_continue_ = 0;  // the last life is gone, somebody has to decide
    bool map_held_ = false;
    bool map_stays_ = false;
    bool map_closing_ = false;
};

void register_menus(World& world);

}  // namespace blasto
