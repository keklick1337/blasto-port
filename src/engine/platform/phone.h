// The phone the program runs on: what only its system can do, asked of the activity (android/). Elsewhere every function
// does nothing and answers with nothing, so callers need no #ifdef.
#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

struct SDL_Window;

namespace sh::phone {

#ifdef __ANDROID__
inline constexpr bool kPhone = true;
#else
inline constexpr bool kPhone = false;
#endif

// Before SDL starts: the standard output goes to the system's log, the pictures lie on the long side.
void prepare();

// The folder that stands for the program's: the activity has unpacked gamedata/ and assets/ there.
std::filesystem::path program_folder();

// A static method of the activity: String name(String). Empty when it fails.
std::string call(const char* name, const std::string& argument = {});

// --- the display ---
// Refresh rates it offers at its present size, ascending.
std::vector<int> refresh_rates();
// Pixels at each edge that the camera's hole makes useless: left, top, right, bottom. Asked twice a second at most.
std::array<int, 4> cutout();
// Asks for a rate while the window is shown; 0 = whatever the system likes. The same question again costs nothing.
void ask_refresh_rate(SDL_Window* window, int rate);

// --- what the hand feels ---
void tick();                                      // like a key of the system
void vibrate(int milliseconds, float strength);   // 0..1; 0 ends it

// --- the sound of other programs ---
enum class SoundFocus { Lost, Away, Held };       // Lost for good, Away: it comes back by itself (a call)
void ask_for_sound();
void give_sound_back();
SoundFocus sound_focus();

// Lines for the console, sent by adb to a debug build (tools/android/phone.sh).
std::vector<std::string> take_console_lines();

}  // namespace sh::phone
