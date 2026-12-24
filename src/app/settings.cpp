#include "app/settings.h"

#include "audio/mixer.h"

namespace blasto::app {

namespace {

float share(const sh::config::IntVar& percent) { return static_cast<float>(percent.get()) / 100.f; }

}  // namespace

Settings::Settings(sh::config::Config& c)
    : config(c),
      renderer(c.add_string("renderer", "gl", "Graphics interface. Read at the start.", {"gl", "vulkan", "sdlgpu"})),
      window_width(c.add_int("window_width", 1280, 320, 16384, "Size of the window. Read at the start.")),
      window_height(c.add_int("window_height", 960, 240, 16384, "Size of the window. Read at the start.")),
      fullscreen(c.add_string("fullscreen", "off", "off, desktop (borderless) or exclusive.",
                              {"off", "desktop", "exclusive"})),
      vsync(c.add_string("vsync", "on", "on, off, or adaptive (a late frame is shown at once).",
                         {"on", "off", "adaptive"})),
      fps_cap(c.add_int("fps_cap", 0, 0, 1000, "Most frames a second; 0 = no limit.")),
      aspect(c.add_string("aspect", "auto", "Shape of the picture: auto (the window's), 4:3, 16:9, 21:9 or any w:h.")),
      render_height(c.add_int("render_height", 0, 0, 8640,
                              "Lines of the 3D picture; 240 = the console's, 0 = the window's times render_scale.")),
      render_scale(c.add_float("render_scale", 1.f, 0.25f, 4.f, "Size of the 3D picture against the window.")),
      msaa(c.add_int("msaa", 4, 0, 8, "Edge smoothing samples: 0, 2, 4 or 8.")),
      hdr(c.add_bool("hdr", false, "Keep light above white until the post-processing (tone mapping). The console cuts it off.")),
      texture_filtering(c.add_string("texture_filtering", "anisotropic", "nearest is the console's look.",
                                     {"nearest", "bilinear", "trilinear", "anisotropic"})),
      anisotropy(c.add_int("anisotropy", 8, 1, 16, "Level of the anisotropic filtering.")),
      smooth_scaling(c.add_bool("smooth_scaling", true, "Filter the 3D picture when its size is not the window's.")),
      smooth_text(c.add_bool("smooth_text", true,
                             "Letters with smooth edges at any size; off: the pixels of the console's fonts.")),
      draw_distance(c.add_float("draw_distance", 1.f, 1.f, 10.f,
                                "How far one sees before the fog, times the console's distance.")),
      distance_fade(c.add_bool("distance_fade", true,
                               "The far end of the world fades into the sky. Off: it ends in the fog, a piece at a time.")),
      clear_glass(c.add_bool("clear_glass", true,
                             "Glass shows its nearest pane, and those behind it faintly. Off: all of them add up.")),
      look(c.add_string("look", "none", "Filter over the picture.",
                        {"none", "crt", "scanlines", "vignette", "grade", "grain", "sharpen", "retro", "cinematic"})),
      look_intensity(c.add_float("look_intensity", 1.f, 0.f, 1.f, "Strength of the filter.")),
      tonemap(c.add_string("tonemap", "none", "Curve for light above white.", {"none", "reinhard", "aces", "filmic"})),
      fxaa(c.add_bool("fxaa", false, "Edge smoothing of the finished picture.")),
      bloom(c.add_float("bloom", 0.f, 0.f, 2.f, "Glow around bright places; 0 = off.")),
      brightness(c.add_float("brightness", 1.f, 0.25f, 2.f, "Brightness of the 3D picture.")),
      contrast(c.add_float("contrast", 1.f, 0.25f, 2.f, "Contrast of the 3D picture.")),
      saturation(c.add_float("saturation", 1.f, 0.f, 2.f, "Saturation of the 3D picture.")),
      gamma(c.add_float("gamma", 1.f, 0.4f, 2.5f, "Gamma of the 3D picture.")),
      volume_master(c.add_int("volume_master", 100, 0, 100, "Volume of everything, percent.")),
      volume_effects(c.add_int("volume_effects", 87, 0, 100, "Sound effects. The console began with 87 percent.")),
      volume_music(c.add_int("volume_music", 87, 0, 100, "Music. The console began with 87 percent.")),
      volume_speech(c.add_int("volume_speech", 100, 0, 100, "Speech.")),
      volume_movies(c.add_int("volume_movies", 100, 0, 100, "Movies.")),
      mono(c.add_bool("mono", false, "The same sound in both ears.")),
      audio_latency(c.add_int("audio_latency", 40, 5, 500, "Milliseconds of sound kept ready. Read at the start.")),
      pause_unfocused(c.add_bool("pause_unfocused", true, "Stop the game while another window has the keyboard.")),
      mouse_sensitivity(c.add_float("mouse_sensitivity", 1.f, 0.05f, 10.f, "Speed of looking with the mouse.")),
      pad_dead_zone(c.add_int("pad_dead_zone", 18, 0, 60, "Stick travel read as centred, percent.")),
      rumble(c.add_bool("rumble", true, "Controller vibration.")),
      pad_names(c.add_string("pad_names", "auto", "Names of the controller's buttons; auto: as on the one in use.",
                             {"auto", "xbox", "playstation", "nintendo"})),
      language(c.add_string("language", "en", "Language of the program's texts (gamedata/text/<language>.json).")),
      show_fps(c.add_int("show_fps", 0, 0, 3, "0 off, 1 frame rate, 2 times and counts, 3 profiler.")),
      console_enabled(c.add_bool("console_enabled", true, "Whether ~ opens the console.")),
      console_scale(c.add_int("console_scale", 0, 0, 8, "Size of the console's text; 0 = by the window.")),
      log(c.add_string("log", "", "Levels of the log by category: \"audio=debug,*=info\"; \"*=debug\" tells all that happens.")),
      log_file(c.add_bool("log_file", true, "Keep a log of each run in logs/ (the last ten); a crash leaves its report there.")),
      vulkan_validation(c.add_bool("vulkan_validation", false, "Vulkan's checks, for developers. Read at the start.")) {}

sh::frame::Settings Settings::frame() const {
    sh::frame::Settings s;
    s.aspect = sh::frame::parse_aspect(aspect.get());
    s.render_height = render_height.get();
    s.render_scale = render_scale.get();
    s.msaa = msaa.get();
    s.hdr = hdr.get();
    const std::string& f = texture_filtering.get();
    s.filtering = f == "bilinear"      ? sh::gfx::Filtering::Bilinear
                  : f == "trilinear"   ? sh::gfx::Filtering::Trilinear
                  : f == "anisotropic" ? sh::gfx::Filtering::Anisotropic
                                       : sh::gfx::Filtering::Nearest;
    s.anisotropy = static_cast<float>(anisotropy.get());
    s.smooth_scaling = smooth_scaling.get();
    s.swap_interval = vsync.get() == "on" ? 1 : vsync.get() == "adaptive" ? -1 : 0;
    s.post.look = sh::post::look_from_name(look.get()).value_or(sh::post::Look::None);
    s.post.look_intensity = look_intensity.get();
    s.post.tonemap = sh::post::tonemap_from_name(tonemap.get()).value_or(sh::post::Tonemap::None);
    s.post.fxaa = fxaa.get();
    s.post.bloom = bloom.get();
    s.post.brightness = brightness.get();
    s.post.contrast = contrast.get();
    s.post.saturation = saturation.get();
    s.post.gamma = gamma.get();
    return s;
}

sh::input::PadSettings Settings::pads() const {
    sh::input::PadSettings s;
    s.dead_zone = pad_dead_zone.get();
    s.rumble = rumble.get();
    using Family = sh::input::PadFamily;
    const std::string& names = pad_names.get();
    if (names != "auto") s.names = names == "playstation" ? Family::PlayStation : names == "nintendo" ? Family::Nintendo : Family::Xbox;
    return s;
}

void Settings::apply_volumes(sh::audio::Mixer& mixer) const {
    using sh::audio::Group;
    mixer.set_master_volume(share(volume_master));
    mixer.set_group_volume(Group::Effects, share(volume_effects));
    mixer.set_group_volume(Group::Interface, share(volume_effects));
    mixer.set_group_volume(Group::Music, share(volume_music) * share(volume_music));  // as the console's library does
    mixer.set_group_volume(Group::Speech, share(volume_speech));
    mixer.set_group_volume(Group::Movie, share(volume_movies));
    mixer.set_mono(mono.get());
}

bool Settings::apply_preset(std::string_view name) {
    const auto p = sh::post::preset(name);
    if (!p) return false;
    look.set(sh::post::look_name(p->look));
    look_intensity.set(p->look_intensity);
    tonemap.set(sh::post::tonemap_name(p->tonemap));
    fxaa.set(p->fxaa);
    bloom.set(p->bloom);
    brightness.set(p->brightness);
    contrast.set(p->contrast);
    saturation.set(p->saturation);
    gamma.set(p->gamma);
    const bool console = name == "original";
    if (console) look.set(sh::post::look_name(sh::post::Look::Retro));
    texture_filtering.set(console ? "nearest" : "anisotropic");
    msaa.set(console ? 0 : 4);
    render_height.set(0);
    smooth_text.set(!console);
    if (console) draw_distance.set(1.f);
    distance_fade.set(!console);
    clear_glass.set(!console);
    return true;
}

// A screen with more points than an eye tells apart, a battery and a small fan-less chip.
void Settings::choose_for_phone() {
    apply_preset("enhanced");
    fps_cap.set(60);
    render_scale.set(1.f);
    msaa.set(4);
    anisotropy.set(4);
    fxaa.set(false);
    bloom.set(0.f);
}

}  // namespace blasto::app
