#pragma once

#include <stdbool.h>

#include "types.h"

// Enemy behaviour state machine (requirement FR-7), pure so every transition can
// be unit tested (tests/test_enemy_fsm.c). enemy.c performs the steering,
// animation and damage for each state.
typedef enum EnemyState {
    ENEMY_IDLE,
    ENEMY_CHASE,
    ENEMY_ATTACK,
    ENEMY_HURT, // the "scream" on first spotting the player
} EnemyState;

#define ENEMY_LOSE_SIGHT_TIME 6.0f  // s without line of sight before giving up
#define ENEMY_ATTACK_RANGE    2.2f  // horizontal m to start an attack
#define ENEMY_ATTACK_HEIGHT   1.2f  // max vertical separation for attacking/hitting
#define ENEMY_ATTACK_REACH    1.25f // the hit lands within RANGE * REACH

typedef struct EnemySenses {
    bool canSee;        // line of sight to the player (sampled every 0.2 s)
    f32 dist;           // horizontal distance to the player
    f32 dy;             // |vertical separation|
    f32 lostSightTimer; // seconds since the player was last seen
    bool animDone;      // the current one-shot clip (scream/attack) finished
} EnemySenses;

EnemyState enemyNextState(EnemyState s, EnemySenses in);
EnemyState enemyStateOnShot(EnemyState s);
bool enemyAttackLands(f32 dist, f32 dy);

// Enemies only think (and so can only hurt the player) while a round is being
// played: not during the intro or the end screen (FR-5, LO4 gap G3), and not
// when AI is switched off from the debug panel.
bool enemyAIActive(bool gamePlaying, bool aiOff);
