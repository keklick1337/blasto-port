#include "audio/mixer.h"
#include "disc_data.h"
#include "media/fmv/movie.h"
#include "sh_test.h"

#include <array>
#include <cmath>

namespace {

// Whoever watches a movie of the disc comes to its end, with sound and without. In some the sound ends first.
SH_TEST(movies_end) {
    const auto data = blasto::test::imported_data(BL_WORK_DIR);
    if (data.empty()) SH_SKIP("no imported data");
    int movies = 0;
    for (const auto& entry : std::filesystem::directory_iterator(data / "movies")) {
        for (const bool sound : {false, true}) {
            sh::audio::Mixer mixer;
            auto movie = sh::fmv::Movie::open(entry.path(), sound ? &mixer : nullptr);
            SH_CHECK(static_cast<bool>(movie));
            if (!movie) continue;
            auto& m = *movie.value();
            std::array<std::int16_t, 735 * 2> out{};
            double seconds = 0.0;
            for (; !m.finished() && seconds < m.length() + 10.0; seconds += 1.0 / 60.0) {
                m.update(1.0 / 60.0);
                mixer.render(out.data(), out.size() / 2);
            }
            SH_CHECK(m.finished());
            SH_CHECK(std::abs(seconds - m.length()) < 1.0);
            ++movies;
        }
    }
    SH_CHECK(movies > 0);
}

}  // namespace
