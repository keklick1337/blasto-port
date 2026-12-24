#include "framework/sh_test.h"

#include "engine/loop/tick_clock.h"

#include <cmath>

using sh::loop::TickClock;

SH_TEST(ticks_follow_the_time_at_any_frame_rate) {
    for (const double fps : {24.0, 30.0, 59.94, 60.0, 144.0, 1000.0}) {
        TickClock clock(30.0);
        int ticks = 0;
        for (int i = 0; i < static_cast<int>(fps * 10.0); ++i) {
            ticks += clock.advance(1.0 / fps);
            SH_CHECK(clock.alpha() >= 0.f && clock.alpha() <= 1.f);
        }
        SH_CHECK(std::abs(ticks - 300) <= 1);
    }
}

SH_TEST(a_stall_is_dropped_not_caught_up) {
    TickClock clock(30.0, 5);
    SH_CHECK(clock.advance(2.0) == 5);
    SH_CHECK(clock.dropped() == 55);
    SH_CHECK(clock.advance(1.0 / 30.0) <= 2);
}

SH_TEST(pause_and_speed) {
    TickClock clock(30.0);
    clock.set_paused(true);
    SH_CHECK(clock.advance(0.1) == 0);
    clock.set_paused(false);
    clock.set_speed(0.5);
    int ticks = 0;
    for (int i = 0; i < 60; ++i) ticks += clock.advance(1.0 / 30.0);
    SH_CHECK(ticks == 30);
}
