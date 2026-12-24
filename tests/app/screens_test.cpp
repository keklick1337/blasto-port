#include "app/game/cheats.h"
#include "app/game/saves.h"
#include "app/screens/controls.h"
#include "app/screens/menu_input.h"
#include "i18n/strings.h"
#include "sh_test.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

using namespace blasto;
using namespace blasto::app;
namespace fs = std::filesystem;

namespace {

DataSource no_files() {
    return {[](const std::string&) { return std::optional<std::string>{}; },
            [](const std::string&) { return std::vector<std::string>{}; }};
}

// Removed at the end, with what is in it.
struct TemporaryDirectory {
    TemporaryDirectory() : path(fs::temp_directory_path() / ("blasto-test-" + std::to_string(std::random_device{}()))) {}
    ~TemporaryDirectory() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    fs::path path;
};

void add_player(World& world) {
    Actor& body = world.create_actor();
    PlayerState& player = world.player(0);
    player.actor = body.self;
    player.connected = 1;
    player.lives = 3;
}

sh::i18n::Strings::Table table(const char* language) {
    std::ifstream in(fs::path(BL_SOURCE_DIR) / "gamedata/text" / (std::string(language) + ".json"), std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    sh::i18n::Strings::Table out;
    SH_CHECK(static_cast<bool>(sh::i18n::Strings::merge(out, text.str())));
    return out;
}

}  // namespace

SH_TEST(saved_games_come_back) {
    const TemporaryDirectory directory;
    const Saves saves(directory.path / "saves");
    SH_CHECK(saves.list().empty());
    World world(no_files());
    add_player(world);
    world.game().continues = 2;
    world.game().level_id = 1;
    const auto first = saves.write(world, false);
    world.player(0).lives = 1;
    const auto automatic = saves.write(world, true);
    SH_CHECK(first && automatic);
    if (!first || !automatic) return;
    const auto list = saves.list();
    SH_CHECK(list.size() == 2 && list[0].automatic && list[0].lives == 1 && !list[1].automatic && list[1].lives == 3);

    const auto info = Saves::read_info(first.value());
    SH_CHECK(info && info.value().level_name == "SPORT2" && info.value().continues == 2);
    const auto state = Saves::read_state(first.value());
    World other(no_files());
    SH_CHECK(state && other.load_state(state.value()));
    SH_CHECK(other.player(0).lives == 3 && other.game().level_id == 1);

    SH_CHECK(static_cast<bool>(saves.write(world, false, first.value())));  // in the place of the old one
    SH_CHECK(saves.list().size() == 2);
    SH_CHECK(static_cast<bool>(Saves::remove(first.value())) && !Saves::remove(first.value()));
    SH_CHECK(saves.list().size() == 1);
}

SH_TEST(saved_games_have_slots) {
    const TemporaryDirectory directory;
    const Saves saves(directory.path / "saves");
    World world(no_files());
    add_player(world);
    SH_CHECK(saves.slots(true).size() == Saves::kSlots && saves.slots(false).size() == Saves::kSlots);
    const auto first = saves.write(world, false);
    SH_CHECK(first && first.value() == saves.slot_file(1));
    SH_CHECK(static_cast<bool>(saves.write(world, false, saves.slot_file(3))));
    const auto second = saves.write(world, false);  // the first that is free
    SH_CHECK(second && second.value() == saves.slot_file(2));
    SH_CHECK(static_cast<bool>(saves.write(world, false, saves.slot_file(12))));  // of the time without slots
    SH_CHECK(saves.write(world, true) && saves.write(world, true, saves.left_file()));
    fs::copy_file(saves.slot_file(1), directory.path / "saves/mine.save");
    std::ofstream(saves.slot_file(5)) << "no saved game";

    const auto to_save = saves.slots(true), to_load = saves.slots(false);
    SH_CHECK(to_save.size() == Saves::kSlots + 1 && to_load.size() == Saves::kSlots + 4);
    if (to_save.size() != Saves::kSlots + 1 || to_load.size() != Saves::kSlots + 4) return;
    for (int i = 0; i < Saves::kSlots; ++i) {
        const SaveSlot& slot = to_save[static_cast<std::size_t>(i)];
        SH_CHECK(slot.number == i + 1 && slot.info.has_value() == (i < 3) && slot.damaged == (i == 4));
    }
    SH_CHECK(to_save.back().number == 12 && to_load[0].number == 0 && to_load[2].number == 1 && to_load.back().number == 0);

    // A picture belongs to one game: it goes with it, and when another takes the place.
    Saves::write_picture(first.value(), {1, 2, 3});
    SH_CHECK(fs::exists(Saves::picture_file(first.value())));
    SH_CHECK(static_cast<bool>(saves.write(world, false, first.value())) && !fs::exists(Saves::picture_file(first.value())));
    Saves::write_picture(first.value(), {1, 2, 3});
    SH_CHECK(static_cast<bool>(Saves::remove(first.value())) && !fs::exists(Saves::picture_file(first.value())));
}

SH_TEST(damaged_saved_games_are_refused) {
    const TemporaryDirectory directory;
    const Saves saves(directory.path);
    World world(no_files());
    add_player(world);
    const auto file = saves.write(world, false);
    SH_CHECK(static_cast<bool>(file));
    if (!file) return;
    const auto size = fs::file_size(file.value());
    {
        std::fstream one_byte(file.value(), std::ios::in | std::ios::out | std::ios::binary);
        one_byte.seekp(static_cast<std::streamoff>(size * 3 / 4));
        one_byte.put('\x5A');
    }
    SH_CHECK(static_cast<bool>(Saves::read_info(file.value())) && !Saves::read_state(file.value()));
    for (const auto cut : {size / 2, size - 1, std::uintmax_t{10}, std::uintmax_t{0}}) {
        fs::resize_file(file.value(), cut);
        const auto state = Saves::read_state(file.value());
        World other(no_files());
        SH_CHECK(!state || !other.load_state(state.value()));
    }
}

SH_TEST(the_pad_among_the_babes) {
    sh::input::InputSystem input;
    GameActions actions;
    actions.add(input);
    sh::input::Snapshot snapshot;
    snapshot.actions.resize(input.actions().size());
    const auto set = [&](sh::input::ActionId id, float value) {
        snapshot.actions[static_cast<std::size_t>(id)] = {.value = value, .down = value != 0.f};
    };
    const auto of = [&](PadAction a) { return actions.buttons[static_cast<std::size_t>(a)]; };
    set(of(PadAction::DodgeRight), 1.f);
    set(actions.move_x, -1.f);
    PlayerInput in = actions.read_gallery(snapshot);
    SH_CHECK((in.buttons & kButtonR1) != 0 && (in.buttons & kButtonLeft) != 0 && (in.buttons & (kButtonL1 | kButtonRight)) == 0);
    in = actions.read(snapshot);
    SH_CHECK(in.buttons == kButtonR2 && in.left_x == -127);
}

SH_TEST(small_motions_of_the_mouse_add_up) {
    sh::input::InputSystem input;
    GameActions actions;
    actions.add(input);
    sh::input::Snapshot snapshot;
    snapshot.actions.resize(input.actions().size());
    snapshot.mouse_dx = 0.25f;
    GameActions::View view;
    s32 turned = 0;
    for (int tick = 0; tick < 100; ++tick) {
        for (int picture = 0; picture < 4; ++picture) actions.turn(snapshot, 1.0 / 120.0, view);
        turned += actions.read_modern(snapshot, view, false).view_yaw;
    }
    SH_CHECK(turned >= 142 && turned <= 144);  // 100 pixels of 0.0022 radians
    view = {.invert = true};
    snapshot.mouse_dx = 0.f;
    snapshot.mouse_dy = 10.f;
    actions.turn(snapshot, 1.0 / 120.0, view);
    SH_CHECK(actions.read_modern(snapshot, view, false).view_pitch > 0);
}

// One button walks and dives, another jumps and rises: which of it is meant depends on where he is.
SH_TEST(buttons_shared_between_ground_and_water) {
    sh::input::InputSystem input;
    GameActions actions;
    actions.add(input);
    GameActions::View view;
    const auto of = [&](PadAction a) { return actions.buttons[static_cast<std::size_t>(a)]; };
    const auto buttons = [&](std::initializer_list<sh::input::ActionId> held, bool afloat) {
        sh::input::Snapshot snapshot;
        snapshot.actions.resize(input.actions().size());
        for (const auto id : held) snapshot.actions[static_cast<std::size_t>(id)].down = true;
        return actions.read_modern(snapshot, view, afloat).buttons;
    };
    SH_CHECK(buttons({of(PadAction::Jump), actions.rise}, false) == kButtonCross);
    SH_CHECK(buttons({of(PadAction::Jump), actions.rise}, true) == kButtonUp);
    SH_CHECK(buttons({of(PadAction::Walk), actions.dive}, false) == kButtonR1);
    SH_CHECK(buttons({of(PadAction::Walk), actions.dive}, true) == kButtonDown);
    SH_CHECK(buttons({of(PadAction::DodgeLeft), actions.rise}, true) == (kButtonL2 | kButtonUp));
    SH_CHECK(buttons({actions.somersault}, false) == (kButtonDown | kButtonCross));
    SH_CHECK(buttons({actions.somersault}, true) == 0);
    // With a button of its own the hovering stays apart.
    SH_CHECK(static_cast<bool>(input.bind(actions.dive, sh::input::InputSystem::Column::Pad, "pad:leftstick")));
    SH_CHECK(buttons({of(PadAction::Walk), actions.dive}, true) == (kButtonR1 | kButtonDown));
    const auto& all = input.actions();
    const auto info = [&](sh::input::ActionId id) { return all[static_cast<std::size_t>(id)]; };
    SH_CHECK(GameActions::may_share(info(actions.dive), info(of(PadAction::Walk))));
    SH_CHECK(!GameActions::may_share(info(actions.dive), info(actions.rise)));
    SH_CHECK(!GameActions::may_share(info(actions.dive), info(of(PadAction::Shoot))));
    SH_CHECK(!GameActions::may_share(info(actions.dive), info(actions.move_x)));
}

SH_TEST(the_stick_turns_as_far_at_any_frame_rate) {
    sh::input::InputSystem input;
    GameActions actions;
    actions.add(input);
    sh::input::Snapshot snapshot;
    snapshot.actions.resize(input.actions().size());
    snapshot.actions[static_cast<std::size_t>(actions.look_x)].value = 0.8f;
    std::array<float, 2> turned{};
    for (std::size_t i = 0; i < 2; ++i) {
        const int fps = i == 0 ? 60 : 240;
        GameActions::View view;
        for (int picture = 0; picture < fps; ++picture) actions.turn(snapshot, 1.0 / fps, view);
        turned[i] = view.yaw;
    }
    SH_CHECK(turned[0] > 1000.f && std::abs(turned[0] - turned[1]) < 1.f);
}

// Let go and pressed again within one tick: the simulation has to see it up once.
SH_TEST(a_press_between_two_ticks_is_not_lost) {
    PressKeeper keeper;
    SH_CHECK(keeper.step(1, 1) == 1);
    SH_CHECK(keeper.step(1, 0) == 1);
    SH_CHECK(keeper.step(1, 1) == 0);  // again
    SH_CHECK(keeper.step(1, 0) == 1);
    SH_CHECK(keeper.step(0, 0) == 0);
    SH_CHECK(keeper.step(1, 1) == 1);  // a tap
    SH_CHECK(keeper.step(1, 1) == 0);  // and another before the next tick
    SH_CHECK(keeper.step(0, 0) == 1);
    SH_CHECK(keeper.step(0, 0) == 0);
}

SH_TEST(held_directions_repeat) {
    KeyRepeat repeat(24, 4);
    SH_CHECK(repeat.update(kButtonUp, kButtonUp) == kButtonUp);
    int presses = 0;
    for (int i = 0; i < 40; ++i) presses += repeat.update(kButtonUp, 0) != 0 ? 1 : 0;
    SH_CHECK(presses == 5);
    SH_CHECK(repeat.update(0, 0) == 0);
}

SH_TEST(translations_name_actions_that_exist) {
    sh::input::InputSystem input;
    GameActions actions;
    actions.add(input);
    const auto english = table("en");
    const auto russian = table("ru");
    for (const auto* texts : {&english, &russian})
        for (const auto& [key, text] : *texts)
            for (std::size_t at = 0; (at = text.find('{', at)) != std::string::npos; ++at) {
                const std::string name = text.substr(at + 1, text.find('}', at) - at - 1);
                bool found = name.size() == 1 && name[0] >= '0' && name[0] <= '9';  // filled in by the program
                for (const auto& a : input.actions()) found |= a.id == name;
                SH_CHECK(found);
            }
    for (const auto& [key, text] : english) SH_CHECK(russian.contains(key));
    // The label of each action that can be bound has a translation.
    for (const auto& a : input.actions())
        if (!a.axis && a.group != "Pad") SH_CHECK(russian.contains("ui." + a.label));
}

SH_TEST(cheats_hold_the_player) {
    World world(no_files());
    add_player(world);
    Cheats cheats;
    cheats.god = cheats.noclip = true;
    PlayerInput input;
    input.left_y = 127;
    cheats.after_tick(world, input);
    Actor& body = *world.actor(world.player(0).actor);
    SH_CHECK(world.player(0).invulnerable == 1 && body.pos.z == 160 && body.pos.x == 0);
    body.pos.y = 500;  // what falling would do
    input = {};
    input.buttons = kButtonCross;
    cheats.after_tick(world, input);
    SH_CHECK(body.pos.y == -160 && body.pos.z == 160);
}
