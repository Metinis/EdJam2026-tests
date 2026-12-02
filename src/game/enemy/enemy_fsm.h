#pragma once

#include <stdbool.h>

#include "types.h"

// Enemy state machine (FR-7), kept pure so it can be unit tested; enemy.c does
// the steering, animation and damage.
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

// Enemies only act while a round is playing and AI isn't switched off (FR-5, G3).
bool enemyAIActive(bool gamePlaying, bool aiOff);
