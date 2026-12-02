// Unit tests for src/game/core/outcome.c, requirement FR-5.
// A decision table over alive, enough cigarettes and components present, plus the
// "win turns into death" scenario from D3.
#include "core/outcome.h"
#include "test.h"

static HealthComp hp(f32 h) {
    return (HealthComp){.health = h, .maxHealth = 100};
}
static CollectorComp cigs(int n) {
    return (CollectorComp){.cigarettes = n, .timer = CIGARETTE_TIME_LIMIT};
}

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

// Added after the systematic mutants. "<=" -> "==" survived because the tests only
// used exactly 0 HP and exactly 13 cigarettes.
TEST(negative_hp_counts_as_dead) {
    HealthComp h = hp(-5.0f);
    CollectorComp c = cigs(0);
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_DEATH);
}

TEST(more_than_13_cigs_still_wins) {
    HealthComp h = hp(50);
    CollectorComp c = cigs(CIGARETTES_TO_WIN + 1); // picked up during the end fade
    CHECK_EQ_INT(gameOutcome(&h, &c), OUTCOME_WIN);
}

TEST(missing_components_is_none) {
    CHECK_EQ_INT(gameOutcome(NULL, NULL), OUTCOME_NONE);
}

// Once a result is reached it cannot change. Regression tests for D3, where the player
// wins and then an enemy hit lands during the end fade.
TEST(win_is_not_overturned_by_later_death) {
    HealthComp h = hp(20);
    CollectorComp c = cigs(CIGARETTES_TO_WIN);
    GameOutcome o = gameOutcomeLatch(OUTCOME_NONE, &h, &c);
    CHECK_EQ_INT(o, OUTCOME_WIN);
    h.health = 0;
    CHECK_EQ_INT(gameOutcomeLatch(o, &h, &c), OUTCOME_WIN);
}

TEST(death_is_not_overturned_by_later_win) {
    HealthComp h = hp(0);
    CollectorComp c = cigs(CIGARETTES_TO_WIN - 1);
    GameOutcome o = gameOutcomeLatch(OUTCOME_NONE, &h, &c);
    CHECK_EQ_INT(o, OUTCOME_DEATH);
    c.cigarettes = CIGARETTES_TO_WIN;
    CHECK_EQ_INT(gameOutcomeLatch(o, &h, &c), OUTCOME_DEATH);
}

// Added after mutant R4, "latch only wins", survived.
TEST(death_stays_latched_even_if_hp_recovers) {
    HealthComp h = hp(0);
    CollectorComp c = cigs(CIGARETTES_TO_WIN);
    GameOutcome o = gameOutcomeLatch(OUTCOME_NONE, &h, &c);
    CHECK_EQ_INT(o, OUTCOME_DEATH);
    h.health = 50; // a future heal or respawn could do this
    CHECK_EQ_INT(gameOutcomeLatch(o, &h, &c), OUTCOME_DEATH);
}

TEST(latch_waits_while_undecided) {
    HealthComp h = hp(50);
    CollectorComp c = cigs(3);
    CHECK_EQ_INT(gameOutcomeLatch(OUTCOME_NONE, &h, &c), OUTCOME_NONE);
}

int main(void) {
    printf("== game outcome ==\n");
    RUN(alive_not_enough_cigs_is_none);
    RUN(exactly_13_cigs_wins);
    RUN(zero_hp_dies);
    RUN(tiny_positive_hp_is_alive);
    RUN(negative_hp_counts_as_dead);
    RUN(more_than_13_cigs_still_wins);
    RUN(missing_components_is_none);
    RUN(win_is_not_overturned_by_later_death);
    RUN(death_is_not_overturned_by_later_win);
    RUN(death_stays_latched_even_if_hp_recovers);
    RUN(latch_waits_while_undecided);
    return TEST_SUMMARY();
}
