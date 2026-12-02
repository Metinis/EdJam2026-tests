// Unit tests for src/game/enemy/enemy_fsm.c, requirement FR-7.
//
// The enemy is always in one of four states. IDLE stands still, HURT screams after it
// first spots the player, CHASE runs at the player and ATTACK swings.
// It moves between them like this:
//
//   IDLE   -> HURT    sees the player
//   IDLE   -> CHASE   gets shot
//   HURT   -> CHASE   scream animation finishes
//   CHASE  -> ATTACK  player is closer than ENEMY_ATTACK_RANGE and ENEMY_ATTACK_HEIGHT
//   CHASE  -> IDLE    player unseen for longer than ENEMY_LOSE_SIGHT_TIME and not close
//   ATTACK -> CHASE   attack animation finishes
//
// The tests follow every arrow once, check that nothing else changes the state, try
// values just inside and just outside each limit, then play one full encounter.
#include "enemy/enemy_fsm.h"
#include "test.h"

// Unset fields are 0/false.
#define SENSES(...) ((EnemySenses){__VA_ARGS__})

#define CLOSE      (ENEMY_ATTACK_RANGE / 2)    // close enough to attack
#define FAR        (ENEMY_ATTACK_RANGE * 10)   // well out of attack range
#define LONG_GONE  (ENEMY_LOSE_SIGHT_TIME + 1) // unseen for longer than the limit
#define FAR_UNSEEN SENSES(.dist = FAR)
#define NUDGE      1e-3f // small step just across a boundary

#define TRANSITION_COUNT 6
static int transitionsCovered;

#define COVER(from, in, to)                                                                        \
    do {                                                                                           \
        EnemyState _got = enemyNextState(from, in);                                                \
        CHECK_EQ_INT(_got, to);                                                                    \
        if (_got == (to) && (from) != (to)) transitionsCovered++;                                  \
    } while (0)

static EnemyState fromChase(EnemySenses s) {
    return enemyNextState(ENEMY_CHASE, s);
}

TEST(t1_idle_sees_player_screams) {
    COVER(ENEMY_IDLE, SENSES(.canSee = true, .dist = FAR), ENEMY_HURT);
}

TEST(t2_idle_shot_starts_chasing) {
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_IDLE), ENEMY_CHASE);
    transitionsCovered++;
}

TEST(t3_scream_done_chases) {
    COVER(ENEMY_HURT, SENSES(.canSee = true, .dist = FAR, .animDone = true), ENEMY_CHASE);
}

TEST(t4_chase_in_range_attacks) {
    COVER(ENEMY_CHASE, SENSES(.canSee = true, .dist = CLOSE), ENEMY_ATTACK);
}

TEST(t5_chase_lost_sight_gives_up) {
    COVER(ENEMY_CHASE, SENSES(.dist = FAR, .lostSightTimer = LONG_GONE), ENEMY_IDLE);
}

TEST(t6_attack_done_chases_again) {
    COVER(ENEMY_ATTACK, SENSES(.canSee = true, .dist = CLOSE, .animDone = true), ENEMY_CHASE);
}

TEST(stays_idle_without_sight) {
    CHECK_EQ_INT(enemyNextState(ENEMY_IDLE, FAR_UNSEEN), ENEMY_IDLE);
}

TEST(scream_not_interrupted_before_clip_ends) {
    CHECK_EQ_INT(enemyNextState(ENEMY_HURT, SENSES(.canSee = true, .dist = CLOSE)), ENEMY_HURT);
}

TEST(attack_not_interrupted_before_clip_ends) {
    EnemySenses gone = SENSES(.dist = FAR, .dy = FAR, .lostSightTimer = LONG_GONE);
    CHECK_EQ_INT(enemyNextState(ENEMY_ATTACK, gone), ENEMY_ATTACK);
}

TEST(keeps_chasing_while_out_of_range) {
    CHECK_EQ_INT(fromChase(SENSES(.canSee = true, .dist = FAR)), ENEMY_CHASE);
}

TEST(shot_while_busy_does_not_change_state) {
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_CHASE), ENEMY_CHASE);
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_ATTACK), ENEMY_ATTACK);
    CHECK_EQ_INT(enemyStateOnShot(ENEMY_HURT), ENEMY_HURT);
}

TEST(attack_range_boundary) {
    EnemySenses inside = SENSES(.canSee = true, .dist = ENEMY_ATTACK_RANGE - NUDGE);
    EnemySenses atEdge = SENSES(.canSee = true, .dist = ENEMY_ATTACK_RANGE);
    CHECK_EQ_INT(fromChase(inside), ENEMY_ATTACK);
    CHECK_EQ_INT(fromChase(atEdge), ENEMY_CHASE);
}

TEST(attack_height_boundary) {
    EnemySenses inside = SENSES(.canSee = true, .dist = CLOSE, .dy = ENEMY_ATTACK_HEIGHT - NUDGE);
    EnemySenses atEdge = SENSES(.canSee = true, .dist = CLOSE, .dy = ENEMY_ATTACK_HEIGHT);
    CHECK_EQ_INT(fromChase(inside), ENEMY_ATTACK);
    CHECK_EQ_INT(fromChase(atEdge), ENEMY_CHASE);
}

TEST(lose_sight_boundary) {
    EnemySenses atLimit = SENSES(.dist = FAR, .lostSightTimer = ENEMY_LOSE_SIGHT_TIME);
    EnemySenses past = SENSES(.dist = FAR, .lostSightTimer = ENEMY_LOSE_SIGHT_TIME + NUDGE);
    CHECK_EQ_INT(fromChase(atLimit), ENEMY_CHASE);
    CHECK_EQ_INT(fromChase(past), ENEMY_IDLE);
}

// The next two were added after the systematic mutants. "<" -> "!=" survived because
// no test used a value far above the limit.
TEST(player_far_above_is_not_attacked) {
    EnemySenses above = SENSES(.canSee = true, .dist = CLOSE, .dy = ENEMY_ATTACK_HEIGHT * 4);
    CHECK_EQ_INT(fromChase(above), ENEMY_CHASE);
}

TEST(hit_misses_when_far_out_of_reach) {
    f32 reach = ENEMY_ATTACK_RANGE * ENEMY_ATTACK_REACH;
    CHECK(!enemyAttackLands(reach * 2, 0));
    CHECK(!enemyAttackLands(CLOSE, ENEMY_ATTACK_HEIGHT * 2));
}

TEST(in_range_wins_over_lost_sight) {
    CHECK_EQ_INT(fromChase(SENSES(.dist = CLOSE, .lostSightTimer = LONG_GONE)), ENEMY_ATTACK);
}

TEST(hit_reach_boundary) {
    f32 reach = ENEMY_ATTACK_RANGE * ENEMY_ATTACK_REACH;
    CHECK(enemyAttackLands(reach - NUDGE, 0));
    CHECK(!enemyAttackLands(reach, 0));
    CHECK(!enemyAttackLands(CLOSE, ENEMY_ATTACK_HEIGHT));

    // Reach is longer than the attack range on purpose, so a player who steps back
    // after the swing starts still gets hit.
    CHECK(enemyAttackLands((ENEMY_ATTACK_RANGE + reach) / 2, 0));
}

// Enemies only act while the round is playing and the debug switch is off. Gap G3.
TEST(ai_active_only_while_playing_and_enabled) {
    CHECK(enemyAIActive(true, false));   // playing, AI on
    CHECK(!enemyAIActive(false, false)); // intro or end screen
    CHECK(!enemyAIActive(true, true));   // debug AI off
    CHECK(!enemyAIActive(false, true));
}

TEST(full_encounter_sequence) {
    EnemyState s = ENEMY_IDLE;
    s = enemyNextState(s, SENSES(.canSee = true, .dist = FAR));
    CHECK_EQ_INT(s, ENEMY_HURT);
    s = enemyNextState(s, SENSES(.canSee = true, .dist = FAR, .animDone = true));
    CHECK_EQ_INT(s, ENEMY_CHASE);
    s = enemyNextState(s, SENSES(.canSee = true, .dist = CLOSE));
    CHECK_EQ_INT(s, ENEMY_ATTACK);
    s = enemyNextState(s, SENSES(.canSee = true, .dist = CLOSE, .animDone = true));
    CHECK_EQ_INT(s, ENEMY_CHASE);
    s = enemyNextState(s, SENSES(.dist = FAR, .lostSightTimer = LONG_GONE));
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
    printf("   transition coverage: %d/%d transitions\n", transitionsCovered, TRANSITION_COUNT);
    return TEST_SUMMARY();
}
