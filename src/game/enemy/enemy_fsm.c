#include "enemy/enemy_fsm.h"

EnemyState enemyNextState(EnemyState s, EnemySenses in) {
    switch (s) {
    case ENEMY_IDLE:
        return in.canSee ? ENEMY_HURT : ENEMY_IDLE;
    case ENEMY_CHASE:
        if (in.dist < ENEMY_ATTACK_RANGE && in.dy < ENEMY_ATTACK_HEIGHT) {
            return ENEMY_ATTACK;
        }
        if (in.lostSightTimer > ENEMY_LOSE_SIGHT_TIME) {
            return ENEMY_IDLE;
        }
        return ENEMY_CHASE;
    case ENEMY_ATTACK:
    case ENEMY_HURT:
        return in.animDone ? ENEMY_CHASE : s;
    }
    return s;
}

EnemyState enemyStateOnShot(EnemyState s) {
    return s == ENEMY_IDLE ? ENEMY_CHASE : s;
}

bool enemyAIActive(bool gamePlaying, bool aiOff) {
    return gamePlaying && !aiOff;
}

bool enemyAttackLands(f32 dist, f32 dy) {
    return dist < ENEMY_ATTACK_RANGE * ENEMY_ATTACK_REACH && dy < ENEMY_ATTACK_HEIGHT;
}
