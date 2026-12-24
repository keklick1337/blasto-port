#include "engine/loop/frame_pacer.h"
#include "framework/sh_test.h"

#include <algorithm>
#include <random>

using sh::loop::FramePacer;

SH_TEST(pacer_hides_the_jitter_of_the_clock) {
    FramePacer pacer;
    const double period = 1.0 / 60.0;
    pacer.set_period(1.0 / 59.94);  // what the display says; it is not quite so
    std::mt19937 random(5);
    std::uniform_real_distribution<double> late(-0.0025, 0.0025);
    double given = 0.0, real = 0.0, before = 0.0, worst = 0.0;
    for (int i = 1; i <= 6000; ++i) {
        const double now = i * period + late(random);
        const double step = pacer.step(now - before);
        before = now;
        real = i * period;
        given += step;
        if (i > 10) worst = std::max(worst, std::abs(step - period));
    }
    SH_CHECK(worst < 0.0003);
    SH_CHECK(std::abs(given - real) < 0.006);  // and no time is lost
}

SH_TEST(pacer_keeps_a_missed_picture_and_a_stall) {
    FramePacer pacer;
    pacer.set_period(0.01);
    for (int i = 0; i < 20; ++i) pacer.step(0.01);
    SH_CHECK(std::abs(pacer.step(0.0203) - 0.02) < 0.0001);
    SH_CHECK(std::abs(pacer.step(0.5) - 0.5) < 0.001);
    SH_CHECK(std::abs(pacer.step(0.01) - 0.01) < 0.0001);
}

SH_TEST(pacer_without_a_rhythm_changes_nothing) {
    FramePacer pacer;
    SH_CHECK(pacer.step(0.0123) == 0.0123);
    pacer.set_period(1.0 / 60.0);
    pacer.set_period(0.0);
    SH_CHECK(pacer.step(0.0071) == 0.0071);
}
