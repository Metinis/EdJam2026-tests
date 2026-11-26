// Unit tests for src/game/enemy/enemy_fsm.c  (requirement FR-7)
// Technique: state-transition testing. The transition table below is derived
// from the FR-7 statement; every transition (and every "stay" self-loop) is
// exercised once, then boundary values on the guards, then one full sequence.
//
//   from     event / guard                                to
//   IDLE     sees player                                  HURT (scream)
//   IDLE     shot                                         CHASE
//   HURT     scream clip done                             CHASE
//   CHASE    dist < 2.2 && dy < 1.2                       ATTACK
//   CHASE    lost sight > 6 s (and not in range)          IDLE
//   ATTACK   attack clip done                             CHASE
#include "enemy/enemy_fsm.h"
#include "test.h"

static const EnemySenses FAR_UNSEEN = {.canSee = false, .dist = 30, .dy = 0};
static EnemySenses senses(bool canSee, f32 dist, f32 dy, f32 lost, bool animDone) {
    return (EnemySenses){canSee, dist, dy, lost, animDone};
}

static int transitionsCovered;
#define COVER(from, in, to)                                                              \
    do {                                                                                 \
        EnemyState _got = enemyNextState(from, in);                                      \
        CHECK_EQ_INT(_got, to);                                                          \
        if (_got == (to) && (from) != (to)) transitionsCovered++;                        \
    } while (0)

// --- every transition -------------------------------------------------------------
TEST(t1_idle_sees_player_screams) {
    COVER(ENEMY_IDLE, senses(true, 30, 0, 0, false), ENEMY_HURT);
}
TEST(t2_idle_shot_starts_chasing) {
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_IDLE), ENEMY_CHASE);
    transitionsCovered++;
}
TEST(t3_scream_done_chases) {
    COVER(ENEMY_HURT, senses(true, 10, 0, 0, true), ENEMY_CHASE);
}
TEST(t4_chase_in_range_attacks) {
    COVER(ENEMY_CHASE, senses(true, 1.0f, 0, 0, false), ENEMY_ATTACK);
}
TEST(t5_chase_lost_sight_gives_up) {
    COVER(ENEMY_CHASE, senses(false, 20, 0, 6.5f, false), ENEMY_IDLE);
}
TEST(t6_attack_done_chases_again) {
    COVER(ENEMY_ATTACK, senses(true, 1.0f, 0, 0, true), ENEMY_CHASE);
}

// --- self-loops (no event => no change) -------------------------------------------
TEST(stays_idle_without_sight) {
    CHECK_EQ_INT(enemyNextState(ENEMY_IDLE, FAR_UNSEEN), ENEMY_IDLE);
}
TEST(scream_not_interrupted_before_clip_ends) {
    CHECK_EQ_INT(enemyNextState(ENEMY_HURT, senses(true, 1.0f, 0, 0, false)), ENEMY_HURT);
}
TEST(attack_not_interrupted_before_clip_ends) {
    CHECK_EQ_INT(enemyNextState(ENEMY_ATTACK, senses(false, 30, 5, 10, false)), ENEMY_ATTACK);
}
TEST(keeps_chasing_while_out_of_range) {
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(true, 10, 0, 0, false)), ENEMY_CHASE);
}
TEST(shot_while_busy_does_not_change_state) {
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_CHASE), ENEMY_CHASE);
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_ATTACK), ENEMY_ATTACK);
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_HURT), ENEMY_HURT);
}

// --- boundary values on the guards -------------------------------------------------
TEST(attack_range_boundary) {
    const f32 e = 1e-3f;
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(true, ENEMY_ATTACK_RANGE - e, 0, 0, 0)),
                 ENEMY_ATTACK);
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(true, ENEMY_ATTACK_RANGE, 0, 0, 0)),
                 ENEMY_CHASE);
}
TEST(attack_height_boundary) {
    const f32 e = 1e-3f;
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(true, 1, ENEMY_ATTACK_HEIGHT - e, 0, 0)),
                 ENEMY_ATTACK);
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(true, 1, ENEMY_ATTACK_HEIGHT, 0, 0)),
                 ENEMY_CHASE);
}
TEST(lose_sight_boundary) {
    const f32 e = 1e-3f;
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(false, 20, 0, ENEMY_LOSE_SIGHT_TIME, 0)),
                 ENEMY_CHASE);
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(false, 20, 0, ENEMY_LOSE_SIGHT_TIME + e, 0)),
                 ENEMY_IDLE);
}
// Added after systematic ROR mutation (LO4 G8): the boundary tests only probed
// values at/just below the guards, so "<" -> "!=" survived. Values far above the
// guard must also be rejected.
TEST(player_far_above_is_not_attacked) {
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(true, 1.0f, 5.0f, 0, false)), ENEMY_CHASE);
}
TEST(hit_misses_when_far_out_of_reach) {
    CHECK(!enemyAttackLands(6.0f, 0));
    CHECK(!enemyAttackLands(1.0f, 3.0f));
}
TEST(in_range_wins_over_lost_sight) {
    // Guard priority: an enemy next to the player attacks even if the sight
    // sample is stale.
    CHECK_EQ_INT(enemyNextState(ENEMY_CHASE, senses(false, 1, 0, 10, false)), ENEMY_ATTACK);
}
TEST(hit_reach_boundary) {
    const f32 reach = ENEMY_ATTACK_RANGE * ENEMY_ATTACK_REACH; // 2.75 m
    CHECK(enemyAttackLands(reach - 1e-3f, 0));
    CHECK(!enemyAttackLands(reach, 0));
    CHECK(!enemyAttackLands(1.0f, ENEMY_ATTACK_HEIGHT));
    // The player may step back after the swing starts but still be hit: the hit
    // reach is deliberately larger than the range that starts an attack.
    CHECK(enemyAttackLands(ENEMY_ATTACK_RANGE + 0.3f, 0));
}

// --- AI gating (FR-5, LO4 gap G3): decision table over 2 conditions -----------
TEST(ai_active_only_while_playing_and_enabled) {
    CHECK(enemyAIActive(true, false));   // playing, AI on
    CHECK(!enemyAIActive(false, false)); // intro or end screen
    CHECK(!enemyAIActive(true, true));   // debug AI off
    CHECK(!enemyAIActive(false, true));
}

// --- one full scenario (sequence) --------------------------------------------------
TEST(full_encounter_sequence) {
    EnemyState s = ENEMY_IDLE;
    s = enemyNextState(s, senses(true, 20, 0, 0, false)); // spots player
    CHECK_EQ_INT(s, ENEMY_HURT);
    s = enemyNextState(s, senses(true, 20, 0, 0, true)); // scream ends
    CHECK_EQ_INT(s, ENEMY_CHASE);
    s = enemyNextState(s, senses(true, 2, 0, 0, false)); // closes in
    CHECK_EQ_INT(s, ENEMY_ATTACK);
    s = enemyNextState(s, senses(true, 2, 0, 0, true)); // swing ends
    CHECK_EQ_INT(s, ENEMY_CHASE);
    s = enemyNextState(s, senses(false, 15, 0, 7, false)); // player escapes
    CHECK_EQ_INT(s, ENEMY_IDLE);
}

int main(void) {
    printf("== enemy FSM ==\n");
    RUN(t1_idle_sees_player_screams);
    RUN(t2_idle_shot_starts_chasing);
    RUN(t3_scream_done_chases);
    RUN(t4_chase_in_range_attacks);
    RUN(t5_chase_lost_sight_gives_up);
    RUN(t6_attack_done_chases_again);
    RUN(stays_idle_without_sight);
    RUN(scream_not_interrupted_before_clip_ends);
    RUN(attack_not_interrupted_before_clip_ends);
    RUN(keeps_chasing_while_out_of_range);
    RUN(shot_while_busy_does_not_change_state);
    RUN(attack_range_boundary);
    RUN(attack_height_boundary);
    RUN(lose_sight_boundary);
    RUN(player_far_above_is_not_attacked);
    RUN(hit_misses_when_far_out_of_reach);
    RUN(in_range_wins_over_lost_sight);
    RUN(hit_reach_boundary);
    RUN(ai_active_only_while_playing_and_enabled);
    RUN(full_encounter_sequence);
    printf("   transition coverage: %d/6 transitions\n", transitionsCovered);
    return TEST_SUMMARY();
}
