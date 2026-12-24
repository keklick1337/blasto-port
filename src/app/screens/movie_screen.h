#pragma once

#include "app/screens/screen.h"
#include "media/fmv/movie.h"

#include <functional>
#include <vector>

namespace blasto::app {

// One movie of convert/movies on the canvas.
class MoviePlayer {
public:
    MoviePlayer() = default;
    MoviePlayer(const MoviePlayer&) = delete;
    MoviePlayer& operator=(const MoviePlayer&) = delete;
    ~MoviePlayer() { stop(); }  // the console can take the screen away in the middle of a movie

    // False when there is no such movie or it cannot be played: the game goes on without it.
    bool start(Services& services, std::string_view name);
    bool playing() const { return movie_ != nullptr && !movie_->finished(); }
    std::uint32_t frame() const { return movie_ ? movie_->frame() : 0; }
    void update(double seconds) { if (movie_) movie_->update(seconds); }
    void draw();
    void stop();

private:
    Services* services_ = nullptr;
    std::unique_ptr<sh::fmv::Movie> movie_;
};

// Plays movies one after the other. A press ends the row, as in the original: what follows a skipped movie is not shown.
// The music of the front end starts at picture `music_frame` of the first one (0 = not).
std::unique_ptr<Screen> make_movie_screen(std::vector<std::string> names, std::function<std::unique_ptr<Screen>()> then,
                                          std::uint32_t music_frame = 0);

}  // namespace blasto::app
