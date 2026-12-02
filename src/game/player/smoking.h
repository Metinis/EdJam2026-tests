#pragma once
#include "types.h"
#include <flecs.h>

extern ECS_COMPONENT_DECLARE(SmokingComp);

typedef struct SmokingComp {
    f32 time;
    f32 emitTimer;
} SmokingComp;

void smokingLoadAssets(void);
void smokingUnloadAssets(void);

void smokingStart(ecs_world_t* world, ecs_entity_t player);

void smokingSystem(ecs_iter_t* it);
void smokeSystem(ecs_iter_t* it);
