#include "audio/envelope.h"

#include <algorithm>

namespace sh::audio {

// Rates as the ADSR registers give them: (shift << 2) | step. A rate with every bit of its field set never steps.
void Envelope::reset(std::uint8_t r, std::uint8_t rate_mask, bool dec, bool exp) {
    rate_ = r;
    decreasing_ = dec;
    exponential_ = exp;
    counter_ = 0;
    increment_ = 0x8000;
    const std::int32_t base = 7 - (r & 3);
    step_ = dec ? ~base : base;
    if (r < 44) {
        step_ <<= 11 - (r >> 2);
    } else if (r >= 48) {
        increment_ >>= (r >> 2) - 11;
        if ((r & rate_mask) != rate_mask) {
            increment_ = std::max<std::uint32_t>(increment_, 1);
        }
    }
}

void Envelope::step() {
    std::uint32_t inc = increment_;
    std::int32_t s = step_;
    if (exponential_) {
        if (decreasing_) {
            s = (s * level_) >> 15;
        } else if (level_ >= 0x6000) {
            if (rate_ < 40) {
                s >>= 2;
            } else if (rate_ >= 44) {
                inc >>= 2;
            } else {
                s >>= 1;
                inc >>= 1;
            }
        }
    }
    counter_ += inc;
    if (!(counter_ & 0x8000)) {
        return;
    }
    counter_ = 0;
    level_ = static_cast<std::int16_t>(std::clamp<std::int32_t>(level_ + s, 0, 0x7FFF));
}

void Envelope::enter() {
    switch (phase_) {
        case Phase::Off:
            target_ = 0;
            reset(0, 0, false, false);
            break;
        case Phase::Attack:
            target_ = 0x7FFF;
            reset(static_cast<std::uint8_t>((adsr_.adsr1 >> 8) & 0x7F), 0x7F, false, (adsr_.adsr1 & 0x8000) != 0);
            break;
        case Phase::Decay:
            target_ = static_cast<std::int16_t>(std::min<std::int32_t>(((adsr_.adsr1 & 0xF) + 1) * 0x800, 0x7FFF));
            reset(static_cast<std::uint8_t>(((adsr_.adsr1 >> 4) & 0xF) << 2), 0x1F << 2, true, true);
            break;
        case Phase::Sustain:
            target_ = 0;
            reset(static_cast<std::uint8_t>((adsr_.adsr2 >> 6) & 0x7F), 0x7F, (adsr_.adsr2 & 0x4000) != 0,
                             (adsr_.adsr2 & 0x8000) != 0);
            break;
        case Phase::Release:
            target_ = 0;
            reset(static_cast<std::uint8_t>((adsr_.adsr2 & 0x1F) << 2), 0x1F << 2, true, (adsr_.adsr2 & 0x20) != 0);
            break;
    }
}

void Envelope::tick() {
    step();
    if (phase_ == Phase::Sustain) {
        return;
    }
    const bool reached = decreasing_ ? level_ <= target_ : level_ >= target_;
    if (!reached) {
        return;
    }
    switch (phase_) {
        case Phase::Attack: phase_ = Phase::Decay; break;
        case Phase::Decay: phase_ = Phase::Sustain; break;
        case Phase::Release: phase_ = Phase::Off; break;
        default: break;
    }
    enter();
}

void Envelope::start(const Adsr& adsr) {
    adsr_ = adsr;
    level_ = 0;
    phase_ = Phase::Attack;
    enter();
}

void Envelope::release() {
    if (phase_ == Phase::Off || phase_ == Phase::Release) return;
    phase_ = Phase::Release;
    enter();
}

void Envelope::stop() {
    phase_ = Phase::Off;
    level_ = 0;
    enter();
}

void Envelope::set(const Adsr& adsr) {
    adsr_ = adsr;
    if (phase_ != Phase::Off) enter();
}

}  // namespace sh::audio
