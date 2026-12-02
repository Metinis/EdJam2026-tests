// Unit tests for src/game/player/collector_logic.c, requirements FR-4 and FR-5.
// The intro, smoking and pause all count as "timer not active".
#include "player/collector_logic.h"
#include "test.h"

#define FRAME (1.0f / 60.0f)

static CollectorComp fresh(void) {
    return (CollectorComp){.cigarettes = 0, .timer = CIGARETTE_TIME_LIMIT};
}

TEST(timer_runs_while_active) {
    CollectorComp c = fresh();
    f32 dt = 1.0f; // one second
    CHECK(!collectorTick(&c, true, dt));
    CHECK_NEAR(c.timer, CIGARETTE_TIME_LIMIT - dt, FLOAT_TOL);
}

TEST(timer_frozen_while_inactive) {
    CollectorComp c = fresh();
    int pausedSeconds = (int)(10 * CIGARETTE_TIME_LIMIT); // far longer than the timer lasts
    for (int i = 0; i < pausedSeconds; ++i) {
        CHECK(!collectorTick(&c, false, 1.0f));
    }
    CHECK_NEAR(c.timer, CIGARETTE_TIME_LIMIT, FLOAT_TOL);
}

TEST(inactive_empty_timer_does_not_kill) {
    CollectorComp c = {.timer = 0.0f};
    CHECK(!collectorTick(&c, false, FRAME));
}

TEST(just_before_expiry_is_alive) {
    CollectorComp c = {.timer = 2 * FRAME}; // two frames left
    CHECK(!collectorTick(&c, true, FRAME));
    CHECK_NEAR(c.timer, FRAME, FLOAT_TOL);
}

TEST(exact_expiry_kills) {
    CollectorComp c = {.timer = FRAME}; // one frame left
    CHECK(collectorTick(&c, true, FRAME));
    CHECK_NEAR(c.timer, 0.0f, FLOAT_TOL);
}

TEST(overshoot_clamps_timer_to_zero) {
    CollectorComp c = {.timer = FRAME};        // one frame left...
    CHECK(collectorTick(&c, true, 2 * FRAME)); // ...but a long frame passes
    CHECK_NEAR(c.timer, 0.0f, FLOAT_TOL);      // never negative, the HUD bar divides by it
}

TEST(full_timer_lasts_time_limit_at_60fps) {
    CollectorComp c = fresh();
    int frames = 0;
    while (!collectorTick(&c, true, FRAME)) {
        frames++;
    }

    // Float sums may shift the count by one or two frames.
    int expected = (int)lroundf(CIGARETTE_TIME_LIMIT / FRAME);
    CHECK(frames >= expected - 2 && frames <= expected);
}

TEST(pickup_counts_and_refills_timer) {
    CollectorComp c = {.cigarettes = 3, .timer = 2.5f}; // a few collected, timer nearly out
    collectorOnPickup(&c);
    CHECK_EQ_INT(c.cigarettes, 4);
    CHECK_NEAR(c.timer, CIGARETTE_TIME_LIMIT, FLOAT_TOL);
}

TEST(thirteen_pickups_reach_win_count) {
    CollectorComp c = fresh();
    for (int i = 0; i < CIGARETTES_TO_WIN; ++i) {
        collectorTick(&c, true, CIGARETTE_TIME_LIMIT - 1.0f); // picked up just in time
        collectorOnPickup(&c);
    }
    CHECK_EQ_INT(c.cigarettes, CIGARETTES_TO_WIN);
}

int main(void) {
    printf("== collector ==\n");
    RUN(timer_runs_while_active);
    RUN(timer_frozen_while_inactive);
    RUN(inactive_empty_timer_does_not_kill);
    RUN(just_before_expiry_is_alive);
    RUN(exact_expiry_kills);
    RUN(overshoot_clamps_timer_to_zero);
    RUN(full_timer_lasts_time_limit_at_60fps);
    RUN(pickup_counts_and_refills_timer);
    RUN(thirteen_pickups_reach_win_count);
    return TEST_SUMMARY();
}
