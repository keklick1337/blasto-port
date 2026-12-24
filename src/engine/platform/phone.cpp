#include "engine/platform/phone.h"

#include "engine/log/sh_log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <utility>

#ifdef __ANDROID__
#include <android/log.h>
#include <android/native_window.h>
#include <dlfcn.h>
#include <jni.h>
#include <unistd.h>

#include <thread>
#endif

namespace sh::phone {

namespace {

std::atomic<SoundFocus> g_sound_focus{SoundFocus::Held};
#ifdef __ANDROID__
std::mutex g_lines_mutex;
std::vector<std::string> g_lines;

void route_output_to_system_log() {
    static int ends[2] = {-1, -1};
    if (ends[0] >= 0 || pipe(ends) != 0) return;
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    dup2(ends[1], STDOUT_FILENO);
    dup2(ends[1], STDERR_FILENO);
    std::thread([] {
        constexpr std::size_t kLongest = 1000;
        std::string line;
        char chunk[512];
        for (ssize_t n; (n = read(ends[0], chunk, sizeof chunk)) > 0;) {
            for (ssize_t i = 0; i < n; ++i) {
                if (chunk[i] != '\n') line += chunk[i];
                if (chunk[i] != '\n' && line.size() < kLongest) continue;
                __android_log_write(ANDROID_LOG_INFO, "BlastoPC", line.c_str());
                line.clear();
            }
        }
    }).detach();
}

// ANativeWindow_setFrameRate came with Android 11, the program runs from 10 on.
using SetFrameRate = int32_t (*)(ANativeWindow*, float, int8_t);
SetFrameRate set_frame_rate() {
    static const SetFrameRate function = [] {
        void* library = dlopen("libandroid.so", RTLD_NOW);
        return library ? reinterpret_cast<SetFrameRate>(dlsym(library, "ANativeWindow_setFrameRate")) : nullptr;
    }();
    return function;
}
#endif

}  // namespace

void prepare() {
#ifdef __ANDROID__
    route_output_to_system_log();
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");  // a finger is no mouse
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
}

std::filesystem::path program_folder() {
#ifdef __ANDROID__
    if (const char* named = std::getenv("BL_ANDROID_ROOT"); named && *named) return named;
    if (const char* internal = SDL_GetAndroidInternalStoragePath()) return internal;
#endif
    return {};
}

std::string call([[maybe_unused]] const char* name, [[maybe_unused]] const std::string& argument) {
    std::string out;
#ifdef __ANDROID__
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity) return out;
    jclass type = env->GetObjectClass(activity);
    if (jmethodID method = env->GetStaticMethodID(type, name, "(Ljava/lang/String;)Ljava/lang/String;")) {
        jstring text = env->NewStringUTF(argument.c_str());
        auto answer = static_cast<jstring>(env->CallStaticObjectMethod(type, method, text));
        if (answer && !env->ExceptionCheck()) {
            if (const char* chars = env->GetStringUTFChars(answer, nullptr)) {
                out = chars;
                env->ReleaseStringUTFChars(answer, chars);
            }
        }
        if (answer) env->DeleteLocalRef(answer);
        env->DeleteLocalRef(text);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        SH_LOG_WARN(GAME, "the activity failed at %s", name);
    }
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
#endif
    return out;
}

std::vector<int> refresh_rates() {
    std::vector<int> rates;
    const std::string text = call("displayRates");
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t end = std::min(text.find(',', at), text.size());
        const int rate = static_cast<int>(std::lround(std::atof(text.substr(at, end - at).c_str())));
        if (rate > 0 && std::find(rates.begin(), rates.end(), rate) == rates.end()) rates.push_back(rate);
        at = end + 1;
    }
    std::sort(rates.begin(), rates.end());
    return rates;
}

std::array<int, 4> cutout() {
    static std::array<int, 4> known{};
    static std::uint64_t asked = 0;
    const std::uint64_t now = SDL_GetTicks();
    if (!kPhone || (asked != 0 && now - asked < 500)) return known;
    asked = std::max<std::uint64_t>(now, 1);
    std::array<int, 4> got{};
    if (std::sscanf(call("cutout").c_str(), "%d,%d,%d,%d", &got[0], &got[1], &got[2], &got[3]) == 4) known = got;
    return known;
}

void ask_refresh_rate([[maybe_unused]] SDL_Window* window, [[maybe_unused]] int rate) {
#ifdef __ANDROID__
    static void* asked_surface = nullptr;
    static int asked_rate = -1;
    void* surface = window ? SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                    SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr)
                           : nullptr;
    if (!surface || (surface == asked_surface && rate == asked_rate)) return;
    asked_surface = surface;  // a new one after every pause
    asked_rate = rate;
    const SetFrameRate function = set_frame_rate();
    if (!function) return;
    const int32_t answer = function(static_cast<ANativeWindow*>(surface), static_cast<float>(rate),
                                    ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
    SH_LOG_INFO(RENDER, "asked the display for %d Hz%s", rate, answer == 0 ? "" : ": refused");
#endif
}

void tick() { call("tick"); }

void vibrate(int milliseconds, float strength) {
    const int level = std::clamp(static_cast<int>(std::lround(strength * 255.f)), 0, 255);
    if (level == 0) milliseconds = 0;
    call("vibrate", std::to_string(milliseconds) + " " + std::to_string(level));
}

void ask_for_sound() {
    if (kPhone) g_sound_focus = call("soundFocus", "1") == "1" ? SoundFocus::Held : SoundFocus::Lost;
}
void give_sound_back() { call("soundFocus"); }
SoundFocus sound_focus() { return g_sound_focus; }

std::vector<std::string> take_console_lines() {
#ifdef __ANDROID__
    const std::lock_guard lock(g_lines_mutex);
    return std::exchange(g_lines, {});
#else
    return {};
#endif
}

}  // namespace sh::phone

#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL Java_io_github_keklick1337_blastopc_BlastoActivity_nativeSoundFocus(JNIEnv*, jclass,
                                                                                                     jint state) {
    sh::phone::g_sound_focus = static_cast<sh::phone::SoundFocus>(std::clamp(static_cast<int>(state), 0, 2));
}

extern "C" JNIEXPORT void JNICALL Java_io_github_keklick1337_blastopc_BlastoActivity_nativeConsoleLine(JNIEnv* env,
                                                                                                      jclass,
                                                                                                      jstring line) {
    const char* chars = line ? env->GetStringUTFChars(line, nullptr) : nullptr;
    if (!chars) return;
    {
        const std::lock_guard lock(sh::phone::g_lines_mutex);
        sh::phone::g_lines.emplace_back(chars);
    }
    env->ReleaseStringUTFChars(line, chars);
}
#endif
