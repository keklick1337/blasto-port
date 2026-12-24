// The settings of the program itself (config.cfg); the game registers its own in init().
#pragma once

#include "engine/config/config.h"
#include "input/input.h"
#include "render/frame/renderer.h"

namespace sh::audio {
class Mixer;
}

namespace blasto::app {

struct Settings {
    explicit Settings(sh::config::Config& config);

    sh::frame::Settings frame() const;
    sh::input::PadSettings pads() const;
    void apply_volumes(sh::audio::Mixer& mixer) const;
    // Sets the picture's variables to a named look: original (the console's picture), enhanced, cinematic, crt. False for
    // an unknown name.
    bool apply_preset(std::string_view name);
    void choose_for_phone();

    sh::config::Config& config;
    sh::config::StringVar& renderer;
    sh::config::IntVar &window_width, &window_height;
    sh::config::StringVar& fullscreen;
    sh::config::StringVar& vsync;
    sh::config::IntVar& fps_cap;
    sh::config::StringVar& aspect;
    sh::config::IntVar& render_height;
    sh::config::FloatVar& render_scale;
    sh::config::IntVar& msaa;
    sh::config::BoolVar& hdr;
    sh::config::StringVar& texture_filtering;
    sh::config::IntVar& anisotropy;
    sh::config::BoolVar& smooth_scaling;
    sh::config::BoolVar& smooth_text;
    sh::config::FloatVar& draw_distance;
    sh::config::BoolVar& distance_fade;
    sh::config::BoolVar& clear_glass;
    sh::config::StringVar& look;
    sh::config::FloatVar& look_intensity;
    sh::config::StringVar& tonemap;
    sh::config::BoolVar& fxaa;
    sh::config::FloatVar &bloom, &brightness, &contrast, &saturation, &gamma;
    sh::config::IntVar &volume_master, &volume_effects, &volume_music, &volume_speech, &volume_movies;
    sh::config::BoolVar& mono;
    sh::config::IntVar& audio_latency;
    sh::config::BoolVar& pause_unfocused;
    sh::config::FloatVar& mouse_sensitivity;
    sh::config::IntVar& pad_dead_zone;
    sh::config::BoolVar& rumble;
    sh::config::StringVar& pad_names;
    sh::config::StringVar& language;
    sh::config::IntVar& show_fps;
    sh::config::BoolVar& console_enabled;
    sh::config::IntVar& console_scale;
    sh::config::StringVar& log;
    sh::config::BoolVar& log_file;
    sh::config::BoolVar& vulkan_validation;
};

}  // namespace blasto::app
