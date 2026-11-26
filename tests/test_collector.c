// Unit tests for src/game/player/collector_logic.c  (requirements FR-4, FR-5)
// Techniques: equivalence partitioning on the "timer active" condition (playing
// vs. intro / smoking / paused, which the system folds into one flag), and
// boundary values on timer expiry.
#include "player/collector_logic.h"
#include "test.h"

static CollectorComp fresh(void) {
    return (CollectorComp){.cigarettes = 0, .timer = CIGARETTE_TIME_LIMIT};
}

// --- FR-5: timer only runs while active ---------------------------------------
TEST(timer_runs_while_active) {
    CollectorComp c = fresh();
    CHECK(!collectorTick(&c, true, 1.0f));
    CHECK_NEAR(c.timer, CIGARETTE_TIME_LIMIT - 1.0f, 1e-5);
}
TEST(timer_frozen_while_inactive) {
    // Covers intro, smoking and debug pause (all map to timerActive = false).
    CollectorComp c = fresh();
    for (int i = 0; i < 1000; ++i) {
        CHECK(!collectorTick(&c, false, 1.0f));
    }
    CHECK_NEAR(c.timer, CIGARETTE_TIME_LIMIT, 1e-6);
}
TEST(inactive_empty_timer_does_not_kill) {
    CollectorComp c = {.timer = 0.0f};
    CHECK(!collectorTick(&c, false, 0.016f));
}

// --- FR-5: expiry boundaries ---------------------------------------------------
TEST(just_before_expiry_is_alive) {
    CollectorComp c = {.timer = 0.02f};
    CHECK(!collectorTick(&c, true, 0.01f));
    CHECK_NEAR(c.timer, 0.01f, 1e-6);
}
TEST(exact_expiry_kills) {
    CollectorComp c = {.timer = 0.5f};
    CHECK(collectorTick(&c, true, 0.5f));
    CHECK_NEAR(c.timer, 0.0f, 1e-6);
}
TEST(overshoot_clamps_timer_to_zero) {
    CollectorComp c = {.timer = 0.01f};
    CHECK(collectorTick(&c, true, 0.1f));
    CHECK_NEAR(c.timer, 0.0f, 1e-6); // never negative (HUD bar uses timer/limit)
}
TEST(full_timer_lasts_30_seconds_at_60fps) {
    CollectorComp c = fresh();
    int frames = 0;
    while (!collectorTick(&c, true, 1.0f / 60.0f)) frames++;
    // 30 s * 60 = 1800 frames; float accumulation may shift it by one frame.
    CHECK(frames >= 1798 && frames <= 1800);
}

// --- FR-4: pickup effects ------------------------------------------------------
TEST(pickup_counts_and_refills_timer) {
    CollectorComp c = {.cigarettes = 3, .timer = 2.5f};
    collectorOnPickup(&c);
    CHECK_EQ_INT(c.cigarettes, 4);
    CHECK_NEAR(c.timer, CIGARETTE_TIME_LIMIT, 1e-6);
}
TEST(thirteen_pickups_reach_win_count) {
    CollectorComp c = fresh();
    for (int i = 0; i < CIGARETTES_TO_WIN; ++i) {
        collectorTick(&c, true, 10.0f); // 10 s between pickups: never expires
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
    RUN(full_timer_lasts_30_seconds_at_60fps);
    RUN(pickup_counts_and_refills_timer);
    RUN(thirteen_pickups_reach_win_count);
    return TEST_SUMMARY();
}
