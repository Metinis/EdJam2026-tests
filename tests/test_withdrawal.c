// Unit tests for src/game/player/withdrawal_stage.c, requirement FR-3.
// Each threshold is tested just above, on and just below its value. The spec says
// "> 0.6 Calm, > 0.35 Craving, > 0.15 Tweaking, otherwise Hallucinating", so the value
// exactly on a threshold belongs to the more severe stage.
#include "player/withdrawal_stage.h"
#include "test.h"

#define NUDGE 1e-4f // small step just across a boundary

TEST(full_timer_is_calm) {
    CHECK_EQ_INT(withdrawalStageFor(1.0f), STAGE_CALM);
}

TEST(calm_craving_boundary) {
    CHECK_EQ_INT(withdrawalStageFor(CRAVING_BELOW + NUDGE), STAGE_CALM);
    CHECK_EQ_INT(withdrawalStageFor(CRAVING_BELOW), STAGE_CRAVING);
    CHECK_EQ_INT(withdrawalStageFor(CRAVING_BELOW - NUDGE), STAGE_CRAVING);
}

TEST(craving_tweaking_boundary) {
    CHECK_EQ_INT(withdrawalStageFor(TWEAKING_BELOW + NUDGE), STAGE_CRAVING);
    CHECK_EQ_INT(withdrawalStageFor(TWEAKING_BELOW), STAGE_TWEAKING);
    CHECK_EQ_INT(withdrawalStageFor(TWEAKING_BELOW - NUDGE), STAGE_TWEAKING);
}

TEST(tweaking_hallucinating_boundary) {
    CHECK_EQ_INT(withdrawalStageFor(HALLUCINATING_BELOW + NUDGE), STAGE_TWEAKING);
    CHECK_EQ_INT(withdrawalStageFor(HALLUCINATING_BELOW), STAGE_HALLUCINATING);
    CHECK_EQ_INT(withdrawalStageFor(HALLUCINATING_BELOW - NUDGE), STAGE_HALLUCINATING);
}

TEST(empty_timer_is_hallucinating) {
    CHECK_EQ_INT(withdrawalStageFor(0.0f), STAGE_HALLUCINATING);
}

// Fractions outside [0, 1] can happen when the timer overshoots.
TEST(out_of_range_fractions) {
    CHECK_EQ_INT(withdrawalStageFor(-0.5f), STAGE_HALLUCINATING);
    CHECK_EQ_INT(withdrawalStageFor(1.5f), STAGE_CALM);
}

TEST(stage_is_monotonic_as_timer_drains) {
    Stage prev = withdrawalStageFor(1.0f);
    int samples = 1000; // timer fraction checked in steps of 0.001, from full to empty
    for (int i = samples; i >= 0; --i) {
        Stage s = withdrawalStageFor((f32)i / (f32)samples);
        CHECK(s >= prev);
        prev = s;
    }
}

int main(void) {
    printf("== withdrawal stage ==\n");
    RUN(full_timer_is_calm);
    RUN(calm_craving_boundary);
    RUN(craving_tweaking_boundary);
    RUN(tweaking_hallucinating_boundary);
    RUN(empty_timer_is_hallucinating);
    RUN(out_of_range_fractions);
    RUN(stage_is_monotonic_as_timer_drains);
    return TEST_SUMMARY();
}
