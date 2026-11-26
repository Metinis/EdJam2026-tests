// Unit tests for src/game/core/outcome.c  (requirement FR-5, safety)
// Technique: decision table over (alive?, enough cigarettes?, components present?)
// plus a scenario documenting the suspected "win turns into death" defect.
#include "core/outcome.h"
#include "test.h"

static HealthComp hp(f32 h) { return (HealthComp){.health = h, .maxHealth = 100}; }
static CollectorComp cigs(int n) { return (CollectorComp){.cigarettes = n, .timer = 30}; }

TEST(alive_not_enough_cigs_is_none) {
    HealthComp h = hp(50);
    CollectorComp c = cigs(CIGARETTES_TO_WIN - 1);
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_NONE);
}
TEST(exactly_13_cigs_wins) {
    HealthComp h = hp(50);
    CollectorComp c = cigs(CIGARETTES_TO_WIN);
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_WIN);
}
TEST(zero_hp_dies) {
    HealthComp h = hp(0);
    CollectorComp c = cigs(0);
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_DEATH);
}
TEST(tiny_positive_hp_is_alive) {
    HealthComp h = hp(0.001f);
    CollectorComp c = cigs(0);
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_NONE);
}
TEST(missing_components_is_none) {
    CHECK_EQ_INT(gameOutcome(NULL, NULL), OUTCOME_NONE);
}

// FR-5: "once a result is reached it cannot change". Scenario: the player picks
// up the 13th cigarette (WIN), then an enemy that is not gated on
// gameIsPlaying() lands a hit during the end fade. The decision is re-evaluated
// every frame without latching, and death is checked first, so the shown
// result flips to DEATH.
TEST(win_is_not_overturned_by_later_death) {
    HealthComp h = hp(20);
    CollectorComp c = cigs(CIGARETTES_TO_WIN);
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_WIN);
    h.health = 0; // enemy hit after the win
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_WIN);
}

int main(void) {
    printf("== game outcome ==\n");
    RUN(alive_not_enough_cigs_is_none);
    RUN(exactly_13_cigs_wins);
    RUN(zero_hp_dies);
    RUN(tiny_positive_hp_is_alive);
    RUN(missing_components_is_none);
    RUN_XFAIL(win_is_not_overturned_by_later_death,
              "outcome is not latched; death checked before win");
    return TEST_SUMMARY();
}
