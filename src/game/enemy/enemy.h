#pragma once
#include "raylib.h"
#include "raymath.h"
#include "types.h"
#include <flecs.h>

extern ECS_COMPONENT_DECLARE(EnemyComp);

typedef enum EnemyState {
    ENEMY_IDLE,
    ENEMY_CHASE,
    ENEMY_ATTACK,
    ENEMY_HURT,
} EnemyState;

typedef struct EnemyComp {
    EnemyState state;
    f32 lostSightTimer;
    f32 sightCheckTimer;
    bool canSeePlayer;
    bool attackHit;
    f32 yaw;
} EnemyComp;

void enemyLoadAssets(Shader lightShader);
void enemyUnloadAssets(void);

ecs_entity_t spawnEnemy(ecs_world_t* world, Vector3 position);

void enemyOnShot(ecs_world_t* world, ecs_entity_t e, f32 damage);

void enemySystem(ecs_iter_t* it);
