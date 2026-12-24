// Plays a movie file of the console (.STR): the file's raw sectors, 2352 bytes each (or 2336 without sync and header).
//
//   auto movie = fmv::Movie::open(path, &mixer);
//   each frame:  movie->update(seconds);  movie->upload(textures);  canvas.sprite(movie->texture(), ...);
//                if (movie->finished()) ...
//
// The sound is the clock: its sectors lie between the picture sectors, a push stream of the mixer plays them and the
// picture belonging to the sample heard is shown. Without a mixer, or once the sound has ended, the seconds given to
// update() are the clock.
#pragma once

#include "audio/mixer.h"
#include "formats/common/status.h"
#include "media/fmv/mdec_decoder.h"
#include "media/fmv/movie_sound.h"
#include "media/fmv/str_stream.h"
#include "render/gfx/textures.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <vector>

namespace sh::fmv {

class Movie {
public:
    static Result<std::unique_ptr<Movie>> open(const std::filesystem::path& file, audio::Mixer* mixer,
                                               float volume = 1.f);
    ~Movie();  // the sound stops too; the texture goes with release()
    Movie(const Movie&) = delete;
    Movie& operator=(const Movie&) = delete;

    void update(double seconds);
    bool finished() const { return finished_; }
    void stop();  // the player skips the movie

    int width() const { return width_; }
    int height() const { return height_; }
    double frames_per_second() const { return rate_; }
    double seconds() const { return time_; }
    double length() const;  // seconds, from the file's size
    std::uint32_t frame() const { return shown_; }  // number of the picture shown, from 1; 0 before the first
    std::span<const std::uint8_t> rgba() const { return picture_; }

    // Gives the current picture to the texture, when there is a new one.
    void upload(gfx::Textures& textures);
    gfx::TextureId texture() const { return texture_; }
    void release(gfx::Textures& textures);

private:
    struct Picture {
        std::uint32_t number = 0;
        std::vector<std::uint8_t> rgb;
    };
    Movie() = default;
    Result<void> probe();
    bool read_sector(std::uint32_t index, std::uint8_t* out);
    bool read_ahead();
    void on_sound(const std::uint8_t* sector);

    std::ifstream file_;
    std::string name_;
    std::size_t stride_ = 2352, skip_ = 16;
    std::uint32_t sectors_ = 0;
    std::unique_ptr<StrStream> stream_;
    StrFrame frame_;
    MdecDecoder decoder_;
    MovieSoundDecoder sound_;
    audio::Mixer* mixer_ = nullptr;
    float volume_ = 1.f;
    audio::StreamId voice_;
    std::uint32_t sound_rate_ = 0;
    bool sound_open_ = false;
    std::uint64_t samples_pushed_ = 0, samples_heard_ = 0;
    std::deque<Picture> ahead_;
    std::vector<std::uint8_t> rgb_, picture_;
    int width_ = 0, height_ = 0;
    double rate_ = 15.0, time_ = 0.0;
    std::uint32_t shown_ = 0;
    bool read_all_ = false, finished_ = false, fresh_ = false;
    gfx::TextureId texture_;
};

}  // namespace sh::fmv
