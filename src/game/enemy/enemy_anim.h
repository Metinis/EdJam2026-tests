#pragma once
#include "raylib.h"
#include "types.h"
#include <flecs.h>

extern ECS_COMPONENT_DECLARE(EnemyAnimComp);

typedef enum EnemyClip {
    ENEMY_CLIP_IDLE,
    ENEMY_CLIP_RUN,
    ENEMY_CLIP_ATTACK,
    ENEMY_CLIP_SCREAM,
    ENEMY_CLIP_COUNT,
} EnemyClip;

typedef struct EnemyAnimComp {
    int anim;
    f32 frame;
    bool looping;
    f32 animSpeed;
    bool done;
} EnemyAnimComp;

void enemyAnimLoadAssets(Shader lightShader, f32 halfHeight);
void enemyAnimUnloadAssets(void);

EnemyAnimComp enemyAnimInit(void);
void enemyAnimPlay(EnemyAnimComp* anim, EnemyClip clip, bool loop, f32 speed);
f32 enemyAnimProgress(const EnemyAnimComp* anim);

void enemyAnimSystem(ecs_iter_t* it);
void enemyRenderSystem(ecs_iter_t* it);
