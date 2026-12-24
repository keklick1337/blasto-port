#include "audio/reverb.h"

#include <algorithm>

namespace sh::audio {
namespace {

constexpr std::int32_t clamp16(std::int32_t v) {
    return v < -0x8000 ? -0x8000 : (v > 0x7FFF ? 0x7FFF : v);
}

constexpr std::int32_t apply_volume(std::int32_t sample, std::int32_t volume) {
    return (sample * volume) >> 15;
}

// Reverb register indices, port order.
enum Rev : std::uint32_t {
    dAPF1, dAPF2, vIIR, vCOMB1, vCOMB2, vCOMB3, vCOMB4, vWALL, vAPF1, vAPF2,
    mLSAME, mRSAME, mLCOMB1, mRCOMB1, mLCOMB2, mRCOMB2, dLSAME, dRSAME, mLDIFF, mRDIFF,
    mLCOMB3, mRCOMB3, mLCOMB4, mRCOMB4, dLDIFF, dRDIFF, mLAPF1, mRAPF1, mLAPF2, mRAPF2, vLIN, vRIN,
};

// Taps of the 39-tap half-band filter that resamples the reverb input and output (psx-spx "Reverb Buffer
// Resampling"): the 20 non-zero even taps; the centre tap is 0x4000.
constexpr std::int32_t kFir[20] = {
    -0x0001, 0x0002, -0x000A, 0x0023, -0x0067, 0x010A, -0x0268, 0x0534, -0x0B90, 0x2806,
    0x2806, -0x0B90, 0x0534, -0x0268, 0x010A, -0x0067, 0x0023, -0x000A, 0x0002, -0x0001,
};

constexpr std::uint32_t kReverbHalfwords = 256 * 1024;
constexpr std::uint32_t kHalfwordMask = kReverbHalfwords - 1;

std::int32_t negate_volume(std::int16_t v) {
    return v == -0x8000 ? 0x7FFF : -static_cast<std::int32_t>(v);
}

}  // namespace

Reverb::Reverb() : memory_(kReverbHalfwords, 0) {}

void Reverb::set_mode(int mode) {
    mode_ = std::clamp(mode, 0, kReverbModes - 1);
    enabled_ = mode_ != 0;
    const ReverbPreset& p = reverb_preset(mode_);
    regs_ = p.regs;
    base_ = (((kReverbHalfwords * 2 - p.work_bytes) >> 3) << 2) & kHalfwordMask;
    current_ = base_;
    std::fill(memory_.begin(), memory_.end(), std::int16_t{0});
    down_ = {};
    up_ = {};
}

void Reverb::set_depth(float left, float right) {
    const auto level = [](float v) { return static_cast<std::int16_t>(std::clamp(v, -1.f, 1.f) * 32767.f); };
    depth_left_ = level(left);
    depth_right_ = level(right);
}

std::int16_t Reverb::read(std::uint32_t reg, std::int32_t extra) const {
    std::uint32_t offset = current_ + (((reg << 2) + static_cast<std::uint32_t>(extra)) & kHalfwordMask);
    if (offset & (kHalfwordMask + 1)) {
        offset += base_;
    }
    offset &= kHalfwordMask;
    return memory_[offset];
}

void Reverb::write(std::uint32_t reg, std::int16_t value) {
    std::uint32_t offset = current_ + ((reg << 2) & kHalfwordMask);
    if (offset & (kHalfwordMask + 1)) {
        offset += base_;
    }
    offset &= kHalfwordMask;
    memory_[offset] = value;
}

// One 44.1 kHz step of the reverb unit: the input is filtered down to 22.05 kHz, the delay network runs on every
// second step, and its output is filtered back up (DuckStation's measured model of the hardware).
void Reverb::tick(std::int32_t in_left, std::int32_t in_right, std::int32_t& out_left, std::int32_t& out_right) {
    const std::int16_t in[2] = {static_cast<std::int16_t>(clamp16(in_left)), static_cast<std::int16_t>(clamp16(in_right))};
    for (int ch = 0; ch < 2; ++ch) {
        down_[ch][phase_ | 0x00] = in[ch];
        down_[ch][phase_ | 0x40] = in[ch];
    }
    std::int32_t out[2];
    const auto r = [&](Rev k) { return static_cast<std::int16_t>(regs_[k]); };
    if (phase_ & 1) {
        std::int32_t down[2];
        for (int ch = 0; ch < 2; ++ch) {
            const std::int16_t* src = &down_[ch][(phase_ - 38) & 0x3F];
            std::int32_t acc = 0x4000 * src[19];
            for (int i = 0; i < 20; ++i) {
                acc += kFir[i] * src[2 * i];
            }
            down[ch] = clamp16(acc >> 15);
        }
        const Rev same[2] = {mLSAME, mRSAME}, dsame[2] = {dLSAME, dRSAME};
        const Rev diff[2] = {mLDIFF, mRDIFF}, ddiff[2] = {dLDIFF, dRDIFF};
        const Rev comb1[2] = {mLCOMB1, mRCOMB1}, comb2[2] = {mLCOMB2, mRCOMB2};
        const Rev comb3[2] = {mLCOMB3, mRCOMB3}, comb4[2] = {mLCOMB4, mRCOMB4};
        const Rev apf1[2] = {mLAPF1, mRAPF1}, apf2[2] = {mLAPF2, mRAPF2}, vin[2] = {vLIN, vRIN};
        const std::int16_t iir = r(vIIR);
        // vIIR = -0x8000 multiplies correctly but negates what is written (psx-spx "Reverb Bugs").
        const auto feedback = [iir](std::int16_t old) -> std::int64_t {
            if (iir == -0x8000) {
                return old == -0x8000 ? 0 : static_cast<std::int64_t>(old) * -65536;
            }
            return static_cast<std::int64_t>(old) * (0x8000 - iir);
        };
        for (int ch = 0; ch < 2; ++ch) {
            const int other = ch ^ 1;
            const std::int32_t input = (down[ch] * r(vin[ch])) >> 14;
            if (enabled_) {
                const std::int32_t same_in = clamp16((((read(regs_[dsame[ch]], 0) * r(vWALL)) >> 14) + input) >> 1);
                const std::int32_t diff_in =
                    clamp16((((read(regs_[ddiff[other]], 0) * r(vWALL)) >> 14) + input) >> 1);
                const std::int32_t same_out = clamp16(
                    (((same_in * iir) >> 14) + static_cast<std::int32_t>(feedback(read(regs_[same[ch]], -1)) >> 14)) >> 1);
                const std::int32_t diff_out = clamp16(
                    (((diff_in * iir) >> 14) + static_cast<std::int32_t>(feedback(read(regs_[diff[ch]], -1)) >> 14)) >> 1);
                write(regs_[same[ch]], static_cast<std::int16_t>(same_out));
                write(regs_[diff[ch]], static_cast<std::int16_t>(diff_out));
            }
            const std::int32_t acc = ((read(regs_[comb1[ch]], 0) * r(vCOMB1)) >> 14) +
                                     ((read(regs_[comb2[ch]], 0) * r(vCOMB2)) >> 14) +
                                     ((read(regs_[comb3[ch]], 0) * r(vCOMB3)) >> 14) +
                                     ((read(regs_[comb4[ch]], 0) * r(vCOMB4)) >> 14);
            const std::int32_t fb_a = read(static_cast<std::uint32_t>(regs_[apf1[ch]] - regs_[dAPF1]), 0);
            const std::int32_t fb_b = read(static_cast<std::uint32_t>(regs_[apf2[ch]] - regs_[dAPF2]), 0);
            const std::int32_t mda = clamp16((acc + ((fb_a * negate_volume(r(vAPF1))) >> 14)) >> 1);
            const std::int32_t mdb =
                clamp16(fb_a + ((((mda * r(vAPF1)) >> 14) + ((fb_b * negate_volume(r(vAPF2))) >> 14)) >> 1));
            const auto up = static_cast<std::int16_t>(clamp16(fb_b + ((mdb * r(vAPF2)) >> 15)));
            up_[ch][(phase_ >> 1) | 0x20] = up;
            up_[ch][phase_ >> 1] = up;
            if (enabled_) {
                write(regs_[apf1[ch]], static_cast<std::int16_t>(mda));
                write(regs_[apf2[ch]], static_cast<std::int16_t>(mdb));
            }
        }
        current_ = (current_ + 1) & kHalfwordMask;
        if (current_ == 0) {
            current_ = base_;
        }
        for (int ch = 0; ch < 2; ++ch) {
            const std::int16_t* src = &up_[ch][((phase_ >> 1) - 19) & 0x1F];
            std::int32_t acc = 0;
            for (int i = 0; i < 20; ++i) {
                acc += kFir[i] * src[i];
            }
            out[ch] = clamp16(acc >> 14);
        }
    } else {
        const std::uint32_t idx = (((phase_ >> 1) - 19) & 0x1F) + 9;
        out[0] = up_[0][idx];
        out[1] = up_[1][idx];
    }
    phase_ = (phase_ + 1) & 0x3F;
    out_left = apply_volume(out[0], depth_left_);
    out_right = apply_volume(out[1], depth_right_);
}

}  // namespace sh::audio
