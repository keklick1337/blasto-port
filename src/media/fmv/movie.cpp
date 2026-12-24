#include "media/fmv/movie.h"

#include "engine/log/sh_log.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace sh::fmv {

namespace {

constexpr double kSectorsPerSecond = 150.0;  // the drive at double speed
constexpr std::size_t kPicturesAhead = 6;
constexpr std::size_t kSubheader = 8;

bool picture_sector(const std::uint8_t* s) {
    const std::uint8_t* h = s + kSubheader;
    return (s[2] & 0x04) == 0 && h[0] == 0x60 && h[1] == 0x01 && h[2] == 0x01 && h[3] == 0x80;
}
std::uint32_t frame_number(const std::uint8_t* s) {
    const std::uint8_t* h = s + kSubheader + 8;
    return h[0] | h[1] << 8 | h[2] << 16 | static_cast<std::uint32_t>(h[3]) << 24;
}

}  // namespace

Result<std::unique_ptr<Movie>> Movie::open(const std::filesystem::path& path, audio::Mixer* mixer, float volume) {
    using R = Result<std::unique_ptr<Movie>>;
    std::unique_ptr<Movie> m(new Movie);
    m->name_ = path.filename().string();
    m->file_.open(path, std::ios::binary);
    if (!m->file_) return R::fail("cannot open " + path.string());
    m->mixer_ = mixer;
    m->volume_ = volume;
    if (auto r = m->probe(); !r) return R::fail(m->name_ + ": " + r.error());
    Movie* self = m.get();
    m->stream_ = std::make_unique<StrStream>(
        m->sectors_, [self](std::uint32_t index, std::uint8_t* out) { return self->read_sector(index, out); });
    m->stream_->set_sound_sink([self](const std::uint8_t* sector) { self->on_sound(sector); });
    while (m->read_ahead()) {}
    if (m->ahead_.empty()) return R::fail(m->name_ + ": no pictures in the file");
    SH_LOG_INFO(FMV, "[FMV] %s: %dx%d, %.0f pictures a second, %.1f s, sound %u Hz", m->name_.c_str(), m->width_,
                m->height_, m->rate_, m->length(), m->sound_rate_);
    return R::ok(std::move(m));
}

Movie::~Movie() { stop(); }

Result<void> Movie::probe() {
    static constexpr std::array<std::uint8_t, 12> kSync = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0};
    file_.seekg(0, std::ios::end);
    const auto size = static_cast<std::uint64_t>(file_.tellg());
    std::array<char, 12> head{};
    file_.seekg(0);
    file_.read(head.data(), head.size());
    if (std::memcmp(head.data(), kSync.data(), kSync.size()) != 0) stride_ = kMovieSectorBytes, skip_ = 0;
    sectors_ = static_cast<std::uint32_t>(size / stride_);
    if (sectors_ == 0) return Result<void>::fail("not a movie of the console");

    // The rate is not written anywhere: the drive's 150 sectors a second and the place of the pictures give it.
    std::array<std::uint8_t, kMovieSectorBytes> sector{};
    std::uint32_t first = 0, first_at = 0, last = 0, last_at = 0;
    for (std::uint32_t i = 0; i < std::min(sectors_, 1500u) && read_sector(i, sector.data()); ++i) {
        if (!picture_sector(sector.data())) continue;
        const std::uint32_t n = frame_number(sector.data());
        if (first == 0) first = last = n, first_at = last_at = i;
        else if (n != last) last = n, last_at = i;
    }
    if (last > first) {
        const double measured = (last - first) * kSectorsPerSecond / (last_at - first_at);
        rate_ = measured;
        for (const double usual : {10.0, 12.0, 15.0, 20.0, 24.0, 25.0, 30.0})
            if (std::fabs(measured - usual) < 0.03 * usual) rate_ = usual;
    }
    return Result<void>::ok();
}

bool Movie::read_sector(std::uint32_t index, std::uint8_t* out) {
    file_.clear();
    file_.seekg(static_cast<std::streamoff>(index * static_cast<std::uint64_t>(stride_) + skip_));
    file_.read(reinterpret_cast<char*>(out), static_cast<std::streamsize>(kMovieSectorBytes));
    return file_.gcount() == static_cast<std::streamsize>(kMovieSectorBytes);
}

void Movie::on_sound(const std::uint8_t* sector) {
    const auto coding = MovieSoundDecoder::coding(sector);
    if (!coding) return;
    const int channels = coding->stereo ? 2 : 1;
    if (!sound_open_) {
        sound_rate_ = coding->sample_rate;
        sound_open_ = true;
        if (mixer_) voice_ = mixer_->open_push(channels, static_cast<int>(sound_rate_), audio::Group::Movie, volume_);
    }
    if (!mixer_) return;
    std::int16_t samples[kMovieSectorSamples];
    const int count = sound_.decode_sector(sector, samples);
    mixer_->push(voice_, {samples, static_cast<std::size_t>(count)});
    samples_pushed_ += static_cast<std::uint64_t>(count / channels);
}

bool Movie::read_ahead() {
    if (read_all_ || ahead_.size() >= kPicturesAhead) return false;
    const auto status = stream_->next(frame_);
    if (status != StrStream::Status::Frame || frame_.width <= 0 || frame_.height <= 0 || frame_.width > 1024 ||
        frame_.height > 1024) {
        if (status != StrStream::Status::End)
            SH_LOG_WARN(FMV, "[FMV] %s: the stream breaks after picture %u", name_.c_str(), shown_);
        read_all_ = true;
        if (mixer_ && sound_open_) mixer_->close_push(voice_);
        return false;
    }
    const std::size_t bytes = static_cast<std::size_t>(frame_.width) * static_cast<std::size_t>(frame_.height) * 3;
    if (width_ != frame_.width || height_ != frame_.height) {
        width_ = frame_.width;
        height_ = frame_.height;
        rgb_.assign(bytes, 0);
    }
    // A picture that does not decode leaves the one before it, as on the console.
    decoder_.decode(frame_.bitstream, frame_.width, frame_.height, rgb_.data());
    ahead_.push_back({frame_.number, rgb_});
    return true;
}

void Movie::update(double seconds) {
    if (finished_) return;
    while (read_ahead()) {}
    if (sound_open_ && mixer_ && samples_heard_ < samples_pushed_) {
        const std::uint64_t heard = mixer_->pushed_frames_played(voice_);
        // An ended stream is forgotten by the mixer and reports nothing.
        const std::uint64_t before = samples_heard_;
        samples_heard_ = heard >= samples_heard_ && mixer_->stream_playing(voice_) ? heard : samples_pushed_;
        // The mixer keeps the last sample until the next one comes. Where the sound ends before the pictures do, none
        // comes, and more is read only when time goes on.
        if (samples_heard_ == before && samples_heard_ + 1 >= samples_pushed_) time_ += seconds;
        time_ = std::max(time_, static_cast<double>(samples_heard_) / sound_rate_);
    } else {
        time_ += seconds;
    }
    const auto due = static_cast<std::uint32_t>(time_ * rate_) + 1;
    while (!ahead_.empty() && ahead_.front().number <= due) {
        shown_ = ahead_.front().number;
        // Only the last due picture is worth converting.
        if (ahead_.size() == 1 || ahead_[1].number > due) {
            const std::vector<std::uint8_t>& rgb = ahead_.front().rgb;
            picture_.resize(rgb.size() / 3 * 4);
            for (std::size_t i = 0, n = rgb.size() / 3; i < n; ++i) {
                std::memcpy(&picture_[i * 4], &rgb[i * 3], 3);
                picture_[i * 4 + 3] = 255;
            }
            fresh_ = true;
        }
        ahead_.pop_front();
        while (read_ahead()) {}
    }
    if (read_all_ && ahead_.empty() && time_ >= shown_ / rate_) stop();
}

void Movie::stop() {
    if (mixer_ && sound_open_) mixer_->stop_stream(voice_, 0.02f);
    sound_open_ = false;
    finished_ = true;
}

double Movie::length() const { return sectors_ / kSectorsPerSecond; }

void Movie::upload(gfx::Textures& textures) {
    if (!fresh_ || picture_.empty()) return;
    fresh_ = false;
    if (textures.width(texture_) != width_ || textures.height(texture_) != height_) {
        release(textures);
        gfx::TextureOptions options;
        options.mips = false;
        options.wrap_u = options.wrap_v = gfx::Wrap::Clamp;
        options.filtering = gfx::Filtering::Bilinear;
        options.name = name_;
        texture_ = textures.create(width_, height_, picture_, options);
    } else {
        textures.update(texture_, 0, 0, width_, height_, picture_);
    }
}

void Movie::release(gfx::Textures& textures) {
    if (texture_) textures.destroy(texture_);
    texture_ = {};
}

}  // namespace sh::fmv
