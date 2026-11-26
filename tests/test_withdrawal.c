// Unit tests for src/game/player/withdrawal_stage.c  (requirement FR-3)
// Technique: boundary-value analysis around each threshold. The spec says
// "> 0.6 Calm, > 0.35 Craving, > 0.15 Tweaking, otherwise Hallucinating", so each
// boundary value itself belongs to the *more severe* stage.
#include "player/withdrawal_stage.h"
#include "test.h"

#define EPS 1e-4f

TEST(full_timer_is_calm) {
    CHECK_EQ_INT(withdrawalStageFor(1.0f), STAGE_CALM);
}
TEST(calm_craving_boundary) {
    CHECK_EQ_INT(withdrawalStageFor(CRAVING_BELOW + EPS), STAGE_CALM);
    CHECK_EQ_INT(withdrawalStageFor(CRAVING_BELOW), STAGE_CRAVING);
    CHECK_EQ_INT(withdrawalStageFor(CRAVING_BELOW - EPS), STAGE_CRAVING);
}
TEST(craving_tweaking_boundary) {
    CHECK_EQ_INT(withdrawalStageFor(TWEAKING_BELOW + EPS), STAGE_CRAVING);
    CHECK_EQ_INT(withdrawalStageFor(TWEAKING_BELOW), STAGE_TWEAKING);
    CHECK_EQ_INT(withdrawalStageFor(TWEAKING_BELOW - EPS), STAGE_TWEAKING);
}
TEST(tweaking_hallucinating_boundary) {
    CHECK_EQ_INT(withdrawalStageFor(HALLUCINATING_BELOW + EPS), STAGE_TWEAKING);
    CHECK_EQ_INT(withdrawalStageFor(HALLUCINATING_BELOW), STAGE_HALLUCINATING);
    CHECK_EQ_INT(withdrawalStageFor(HALLUCINATING_BELOW - EPS), STAGE_HALLUCINATING);
}
TEST(empty_timer_is_hallucinating) {
    CHECK_EQ_INT(withdrawalStageFor(0.0f), STAGE_HALLUCINATING);
}
// Robustness: fractions outside [0,1] (timer overshoot) still map sensibly.
TEST(out_of_range_fractions) {
    CHECK_EQ_INT(withdrawalStageFor(-0.5f), STAGE_HALLUCINATING);
    CHECK_EQ_INT(withdrawalStageFor(1.5f), STAGE_CALM);
}
// Severity never decreases as the timer runs down (monotonicity property),
// checked over a fine sweep of the whole domain.
TEST(stage_is_monotonic_as_timer_drains) {
    Stage prev = withdrawalStageFor(1.0f);
    for (int i = 1000; i >= 0; --i) {
        Stage s = withdrawalStageFor((f32)i / 1000.0f);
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
